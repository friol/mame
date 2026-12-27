// license:BSD-3-Clause
// copyright-holders:
/**************************************************************************************************

SiS5591 / SiS5592 PCI A.G.P. and CPU Memory Controller (Socket 7 northbridge)

Usually paired with SiS5595 southbridge, has an integrated SiS5513 IDE controller as function 1 and a
virtual PCI-to-PCI bridge for AGP as device 2.

TODO:
- No datasheet available for this exact part, several registers are just r/w storage;
- DRAM timing and L2 cache registers;
- PCI holes;
- GART;
- AGP bridge: VGA forwarding control;

**************************************************************************************************/

#include "emu.h"
#include "sis5591_host.h"

#define LOG_IO     (1U << 1) // log PCI register accesses
#define LOG_MAP    (1U << 2) // log full remaps

#define VERBOSE (LOG_GENERAL)
//#define LOG_OUTPUT_FUNC osd_printf_info

#include "logmacro.h"

#define LOGIO(...)     LOGMASKED(LOG_IO,   __VA_ARGS__)
#define LOGMAP(...)    LOGMASKED(LOG_MAP,  __VA_ARGS__)

DEFINE_DEVICE_TYPE(SIS5591_HOST, sis5591_host_device, "sis5591_host", "SiS 5591 Host-to-PCI Bridge")
DEFINE_DEVICE_TYPE(SIS5591_AGP,  sis5591_agp_device,  "sis5591_agp",  "SiS 5591 Virtual PCI-to-PCI Bridge (AGP)")


sis5591_host_device::sis5591_host_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: pci_host_device(mconfig, SIS5591_HOST, tag, owner, clock)
	, m_host_cpu(*this, finder_base::DUMMY_TAG)
	, m_ram_size(0)
	, m_gfx_window(0)
	, m_smiact(false)
{
}

void sis5591_host_device::device_start()
{
	pci_host_device::device_start();

	memory_window_start = 0;
	memory_window_end   = 0xffffffff;
	memory_offset       = 0;
	io_window_start = 0;
	io_window_end   = 0xffff;
	io_offset       = 0;

	set_spaces(&m_host_cpu->space(AS_PROGRAM), &m_host_cpu->space(AS_IO));

	m_ram.resize(m_ram_size / 4);

	save_item(NAME(m_ram));
	save_item(NAME(m_regs));
	save_item(NAME(m_agp_command));
	save_item(NAME(m_gfx_window));
	save_item(NAME(m_smiact));
}

void sis5591_host_device::device_reset()
{
	pci_host_device::device_reset();

	command = 0x0005;
	status = 0x0210;

	std::fill(std::begin(m_regs), std::end(m_regs), 0);
	std::fill(std::begin(m_agp_command), std::end(m_agp_command), 0);
	m_regs[0x51 - 0x40] = 0x18;
	m_regs[0x55 - 0x40] = 0x0e;
	m_regs[0x56 - 0x40] = 0x40;
	m_regs[0x58 - 0x40] = 0x50;
	m_regs[0x84 - 0x40] = 0xff;
	m_regs[0x85 - 0x40] = 0xff;
	m_regs[0x86 - 0x40] = 0xff;
	m_gfx_window = 0;
	m_smiact = false;

	remap_cb();
}

void sis5591_host_device::config_map(address_map &map)
{
	pci_host_device::config_map(map);
	map(0x10, 0x13).rw(FUNC(sis5591_host_device::gfx_window_r), FUNC(sis5591_host_device::gfx_window_w));
	map(0x34, 0x34).r(FUNC(sis5591_host_device::capptr_r));

//  map(0x50, 0x5f) host, L2 cache and DRAM timing control
//  map(0x60, 0x62) DRAM bank 0-2 type
//  map(0x63, 0x63) DRAM bank status
//  map(0x68, 0x68) SMRAM control
//  map(0x70, 0x76) shadow RAM control
//  map(0x77, 0x7b) PCI holes
//  map(0x80, 0x8d) PCI arbiter
//  map(0x90, 0x98) GART
	map(0x40, 0xbf).rw(FUNC(sis5591_host_device::regs_r), FUNC(sis5591_host_device::regs_w));
	map(0x60, 0x62).w(FUNC(sis5591_host_device::dram_type_w));
	map(0x63, 0x63).r(FUNC(sis5591_host_device::dram_status_r)).lw8(NAME([] (uint8_t data) { })); // read only
	map(0x68, 0x68).w(FUNC(sis5591_host_device::smram_w));
	map(0x70, 0x76).w(FUNC(sis5591_host_device::shadow_w));

	map(0xc0, 0xc3).r(FUNC(sis5591_host_device::agp_id_r));
	map(0xc4, 0xc7).r(FUNC(sis5591_host_device::agp_status_r));
	map(0xc8, 0xcb).rw(FUNC(sis5591_host_device::agp_command_r), FUNC(sis5591_host_device::agp_command_w));
}

// SMIACT# is canonically active low
void sis5591_host_device::smi_act_w(int state)
{
	m_smiact = bool(state);
	remap_cb();
}

void sis5591_host_device::map_shadow(address_space *memory_space, offs_t start, offs_t end, bool read_enable, bool write_enable)
{
	LOGMAP("- %08x-%08x shadow RAM %c%c\n", start, end, read_enable ? 'r' : '-', write_enable ? 'w' : '-');

	uint32_t *const base = &m_ram[start / 4];

	if (read_enable && write_enable)
	{
		memory_space->install_ram(start, end, base);
	}
	else if (read_enable)
	{
		memory_space->install_rom(start, end, base);
		memory_space->nop_write(start, end);
	}
	else if (write_enable)
	{
		memory_space->install_writeonly(start, end, base);
	}
}

void sis5591_host_device::map_extra(
	uint64_t memory_window_start, uint64_t memory_window_end, uint64_t memory_offset, address_space *memory_space,
	uint64_t io_window_start, uint64_t io_window_end, uint64_t io_offset, address_space *io_space
)
{
	io_space->install_device(0, 0xffff, *static_cast<pci_host_device *>(this), &pci_host_device::io_configuration_access_map);

	regenerate_config_mapping();

	memory_space->install_ram(0x00000000, 0x0009ffff, &m_ram[0]);
	memory_space->install_ram(0x00100000, m_ram_size - 1, &m_ram[0x00100000 / 4]);

	// $70-$75: 32KB each at $c0000-$effff, upper nibble for first 16KB
	// x-x- ---- read / write enable
	// ---- x-x- read / write enable
	for (int i = 0; i < 6; i++)
	{
		uint8_t const ctrl = m_regs[0x70 - 0x40 + i];
		offs_t const start = 0xc0000 + i * 0x8000;

		map_shadow(memory_space, start,          start + 0x3fff, BIT(ctrl, 7), BIT(ctrl, 5));
		map_shadow(memory_space, start + 0x4000, start + 0x7fff, BIT(ctrl, 3), BIT(ctrl, 1));
	}

	// $76: $f0000-$fffff as a whole
	uint8_t const ctrl = m_regs[0x76 - 0x40];
	map_shadow(memory_space, 0xf0000, 0xfffff, BIT(ctrl, 7), BIT(ctrl, 5));

	// SMRAM, bit 4 allows access outside of SMM
	uint8_t const smram = m_regs[0x68 - 0x40];
	if (m_smiact || BIT(smram, 4))
	{
		static constexpr offs_t host_base[4] = { 0xe0000, 0xe0000, 0xe0000, 0xa0000 };
		static constexpr offs_t ram_base[4]  = { 0xe0000, 0xa0000, 0xb0000, 0xa0000 };
		static constexpr offs_t size[4]      = { 0x08000, 0x08000, 0x08000, 0x10000 };

		int const mode = smram >> 6;
		LOGMAP("- SMRAM mode %d at %08x\n", mode, host_base[mode]);
		memory_space->install_ram(host_base[mode], host_base[mode] + size[mode] - 1, &m_ram[ram_base[mode] / 4]);
	}
}

uint8_t sis5591_host_device::regs_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
		LOGIO("%s: read [$%02x] %02x\n", machine().describe_context(), offset + 0x40, m_regs[offset]);
	return m_regs[offset];
}

void sis5591_host_device::regs_w(offs_t offset, uint8_t data)
{
	LOGIO("%s: write [$%02x] %02x\n", machine().describe_context(), offset + 0x40, data);
	m_regs[offset] = data;
}

/*
 * $60-$62 DRAM bank type
 *
 * 11-- ---- SDRAM
 * --x- ---- double sided
 * ---- xxxx row/column configuration
 *
 * BIOS probes the configuration by checking how addresses wrap around. This isn't emulated, always return the
 * installed type for the populated bank instead.
 */
void sis5591_host_device::dram_type_w(offs_t offset, uint8_t data)
{
	if (offset == 0)
	{
		switch (m_ram_size >> 20)
		{
			case   8: data = 0xc0; break;
			case  16: data = 0xe0; break;
			case  32: data = 0xe4; break;
			case  64: data = 0xe2; break;
			case 128: data = 0xe6; break;
			case 256: data = 0xea; break;
		}
	}
	regs_w(offset + 0x60 - 0x40, data);
}

uint8_t sis5591_host_device::dram_status_r()
{
	// single bank populated
	return 0x01;
}

void sis5591_host_device::smram_w(uint8_t data)
{
	regs_w(0x68 - 0x40, data);
	remap_cb();
}

void sis5591_host_device::shadow_w(offs_t offset, uint8_t data)
{
	regs_w(offset + 0x70 - 0x40, data);
	remap_cb();
}

// graphic window for GART, size is selected by $94 bits 6-4
uint32_t sis5591_host_device::gfx_window_r()
{
	return m_gfx_window;
}

void sis5591_host_device::gfx_window_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	COMBINE_DATA(&m_gfx_window);
	int const size = BIT(m_regs[0x94 - 0x40], 4, 3);
	m_gfx_window &= ~((0x400000U << std::min(size, 6)) - 1);
}

uint8_t sis5591_host_device::capptr_r()
{
	return 0xc0;
}

uint32_t sis5591_host_device::agp_id_r()
{
	// AGP v1.0, no next capability
	return 0x00100002;
}

uint32_t sis5591_host_device::agp_status_r()
{
	// 32 requests, SBA capable, 1X and 2X transfer rates
	return 0x1f000203;
}

uint8_t sis5591_host_device::agp_command_r(offs_t offset)
{
	return m_agp_command[offset];
}

void sis5591_host_device::agp_command_w(offs_t offset, uint8_t data)
{
	LOGIO("%s: AGP command [$%02x] %02x\n", machine().describe_context(), offset + 0xc8, data);
	m_agp_command[offset] = data;
}


/*
 * AGP bridge
 */

sis5591_agp_device::sis5591_agp_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: pci_bridge_device(mconfig, SIS5591_AGP, tag, owner, clock)
{
	set_ids_bridge(0x10390001, 0x00);
}

void sis5591_agp_device::device_start()
{
	pci_bridge_device::device_start();

	command = 0;
	command_mask = 0x27;
	status = 0;
}
