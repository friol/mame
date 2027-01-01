// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI BRIDGE crosstalk to PCI bridge

    Memory map (relative to the widget)

    0000'0000-0000'02ff  registers
    0001'0000-0001'03ff  internal address translation entries
    0002'0000-0002'7fff  PCI type 0 configuration space for devices 0-7
    0002'8000-0002'8fff  PCI type 1 configuration space
    0020'0000-00bf'ffff  programmable device windows (2x2MiB, 6x1MiB)
    00c0'0000-00ff'ffff  external flash
    4000'0000-7fff'ffff  PCI memory space
    1'0000'0000-         PCI I/O space

    Data moves between crosstalk and PCI preserving the value of 32-bit
    words, unless swapping is enabled to preserve byte addresses.

    Sources:
    - Linux arch/mips/include/asm/pci/bridge.h
    - OpenBSD sys/arch/sgi/xbow/xbridgereg.h, xbridge.c
    - IP30 PROM

    TODO:
    - external translation entries
    - error detection and reporting
    - read response buffers have no effect

**********************************************************************/

#include "emu.h"
#include "bridge.h"

#include "cpu/mips/r4000.h"

#define LOG_REG  (1U << 1)
#define LOG_CFG  (1U << 2)
#define LOG_INT  (1U << 3)
#define LOG_DMA  (1U << 4)

#define VERBOSE  (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(SGI_BRIDGE, sgi_bridge_device, "sgi_bridge", "SGI BRIDGE")

// register indexes (byte offset divided by 8)
enum bridge_reg : unsigned
{
	WIDGET_ID        = 0x000 >> 3,
	WIDGET_STATUS    = 0x008 >> 3,
	DIR_MAP          = 0x080 >> 3,
	NIC              = 0x0b0 >> 3,
	PCI_CFG          = 0x0c8 >> 3,
	INT_STATUS       = 0x100 >> 3,
	INT_ENABLE       = 0x108 >> 3,
	INT_RESET        = 0x110 >> 3,
	INT_MODE         = 0x118 >> 3,
	INT_DEVICE       = 0x120 >> 3,
	INT_HOST_ERR     = 0x128 >> 3,
	INT_ADDR0        = 0x130 >> 3,
	DEVICE0          = 0x200 >> 3,
	WR_REQ_BUF0      = 0x240 >> 3,
	WIDGET_CONTROL   = 0x020 >> 3,
};

static constexpr u32 CONTROL_PAGE_SIZE = 0x0020'0000; // 16KiB pages

static constexpr u32 DEVICE_SWAP_PMU = 0x0010'0000;
static constexpr u32 DEVICE_SWAP_DIR = 0x0008'0000;
static constexpr u32 DEVICE_DEV_SWAP = 0x0000'2000;
static constexpr u32 DEVICE_IO_MEM   = 0x0000'1000;
static constexpr u32 DEVICE_BASE     = 0x0000'0fff;

static constexpr u32 DIR_MAP_ADD512  = 0x0002'0000;
static constexpr u32 DIR_MAP_BASE    = 0x0001'ffff;

static constexpr u64 ATE_V           = 0x0000'0000'0000'0001ULL;
static constexpr u64 ATE_ADDRESS     = 0x0000'ffff'ffff'f000ULL;

sgi_bridge_device::sgi_bridge_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, SGI_BRIDGE, tag, owner, clock)
	, m_xio(*this, finder_base::DUMMY_TAG, -1)
	, m_pci(*this, finder_base::DUMMY_TAG)
	, m_nic(*this, finder_base::DUMMY_TAG)
	, m_set_isr_cb(*this)
	, m_clr_isr_cb(*this)
	, m_widget_id(0)
{
}

void sgi_bridge_device::device_start()
{
	std::fill(std::begin(m_ate), std::end(m_ate), 0);
	m_int_line = 0;

	save_item(NAME(m_reg));
	save_item(NAME(m_isr));
	save_item(NAME(m_int_line));
	save_item(NAME(m_ate));
}

void sgi_bridge_device::device_reset()
{
	std::fill(std::begin(m_reg), std::end(m_reg), 0);
	m_isr = m_int_line;
}

void sgi_bridge_device::map(address_map &map)
{
	map(0x00'0000, 0x00'03ff).rw(FUNC(sgi_bridge_device::widget_r), FUNC(sgi_bridge_device::widget_w));
	map(0x01'0000, 0x01'03ff).rw(FUNC(sgi_bridge_device::ate_r), FUNC(sgi_bridge_device::ate_w));
	map(0x02'0000, 0x02'7fff).rw(FUNC(sgi_bridge_device::config_r), FUNC(sgi_bridge_device::config_w));
	map(0x02'8000, 0x02'8fff).rw(FUNC(sgi_bridge_device::config1_r), FUNC(sgi_bridge_device::config1_w));
	map(0x20'0000, 0x3f'ffff).rw(FUNC(sgi_bridge_device::devio_r<0>), FUNC(sgi_bridge_device::devio_w<0>));
	map(0x40'0000, 0x5f'ffff).rw(FUNC(sgi_bridge_device::devio_r<1>), FUNC(sgi_bridge_device::devio_w<1>));
	map(0x60'0000, 0x6f'ffff).rw(FUNC(sgi_bridge_device::devio_r<2>), FUNC(sgi_bridge_device::devio_w<2>));
	map(0x70'0000, 0x7f'ffff).rw(FUNC(sgi_bridge_device::devio_r<3>), FUNC(sgi_bridge_device::devio_w<3>));
	map(0x80'0000, 0x8f'ffff).rw(FUNC(sgi_bridge_device::devio_r<4>), FUNC(sgi_bridge_device::devio_w<4>));
	map(0x90'0000, 0x9f'ffff).rw(FUNC(sgi_bridge_device::devio_r<5>), FUNC(sgi_bridge_device::devio_w<5>));
	map(0xa0'0000, 0xaf'ffff).rw(FUNC(sgi_bridge_device::devio_r<6>), FUNC(sgi_bridge_device::devio_w<6>));
	map(0xb0'0000, 0xbf'ffff).rw(FUNC(sgi_bridge_device::devio_r<7>), FUNC(sgi_bridge_device::devio_w<7>));
}

void sgi_bridge_device::pci_mem_map(address_map &map)
{
	map(0x0000'0000, 0x0fff'ffff).rw(FUNC(sgi_bridge_device::pci_r<1>), FUNC(sgi_bridge_device::pci_w<1>));
}

void sgi_bridge_device::pci_io_map(address_map &map)
{
	map(0x0000'0000, 0x0fff'ffff).rw(FUNC(sgi_bridge_device::pci_r<2>), FUNC(sgi_bridge_device::pci_w<2>));
}

// only the least significant word of the 64 bit registers is populated
u32 sgi_bridge_device::widget_r(offs_t offset)
{
	unsigned const reg = offset >> 1;

	// the upper word of each register reads as zero
	if (!BIT(offset, 0))
		return 0;

	switch (reg)
	{
	case WIDGET_ID:
		return 0x4c00'206d; // revision D, part 0xc002, manufacturer 0x036
	case WIDGET_STATUS:
		return 0x20; // PCI, not GIO
	case NIC:
		return m_nic ? m_nic->read() : 3;
	case INT_STATUS:
		return m_isr;
	case WIDGET_CONTROL:
		return (m_reg[reg] & ~0xf) | m_widget_id;
	default:
		if (reg >= WR_REQ_BUF0 && reg < WR_REQ_BUF0 + 8)
			return 0;
		return m_reg[reg];
	}
}

void sgi_bridge_device::widget_w(offs_t offset, u32 data, u32 mem_mask)
{
	unsigned const reg = offset >> 1;

	LOGMASKED(LOG_REG, "widget_w 0x%03x data 0x%08x (%s)\n", offset << 2, data, machine().describe_context());

	if (!BIT(offset, 0))
		return;

	switch (reg)
	{
	case WIDGET_ID:
	case WIDGET_STATUS:
	case INT_STATUS:
		break;
	case NIC:
		if (m_nic)
			m_nic->write(data);
		break;
	case INT_RESET:
		// clears groups of error interrupts, none of which are implemented
		break;
	case INT_ENABLE:
		{
			u32 const previous = m_isr & m_reg[INT_ENABLE];

			COMBINE_DATA(&m_reg[INT_ENABLE]);
			update_int(previous);
		}
		break;
	default:
		COMBINE_DATA(&m_reg[reg]);
		break;
	}
}

u64 sgi_bridge_device::ate_r(offs_t offset)
{
	return m_ate[offset];
}

void sgi_bridge_device::ate_w(offs_t offset, u64 data, u64 mem_mask)
{
	COMBINE_DATA(&m_ate[offset]);
}

u32 sgi_bridge_device::config_r(offs_t offset, u32 mem_mask)
{
	unsigned const device = BIT(offset, 10, 3);
	unsigned const function = BIT(offset, 6, 3);
	u32 const data = m_pci->config_read(0, (device << 3) | function, (offset & 0x3f) << 2, mem_mask);

	// no device answers: the master abort is returned as an error response
	if (!(offset & 0x3f) && (data & mem_mask) == mem_mask && !machine().side_effects_disabled())
		downcast<r4000_base_device &>(m_xio->device()).bus_error();

	LOGMASKED(LOG_CFG, "config_r %d.%d 0x%02x data 0x%08x (%s)\n", device, function, (offset & 0x3f) << 2, data, machine().describe_context());

	return data;
}

void sgi_bridge_device::config_w(offs_t offset, u32 data, u32 mem_mask)
{
	unsigned const device = BIT(offset, 10, 3);
	unsigned const function = BIT(offset, 6, 3);

	LOGMASKED(LOG_CFG, "config_w %d.%d 0x%02x data 0x%08x mask 0x%08x (%s)\n", device, function, (offset & 0x3f) << 2, data, mem_mask, machine().describe_context());

	m_pci->config_write(0, (device << 3) | function, (offset & 0x3f) << 2, data, mem_mask);
}

u32 sgi_bridge_device::config1_r(offs_t offset, u32 mem_mask)
{
	return m_pci->config_read(BIT(m_reg[PCI_CFG], 16, 8), (BIT(m_reg[PCI_CFG], 11, 5) << 3) | BIT(offset, 6, 3), (offset & 0x3f) << 2, mem_mask);
}

void sgi_bridge_device::config1_w(offs_t offset, u32 data, u32 mem_mask)
{
	m_pci->config_write(BIT(m_reg[PCI_CFG], 16, 8), (BIT(m_reg[PCI_CFG], 11, 5) << 3) | BIT(offset, 6, 3), (offset & 0x3f) << 2, data, mem_mask);
}

template <unsigned Slot> u32 sgi_bridge_device::devio_r(offs_t offset, u32 mem_mask)
{
	// programmed reads across crosstalk and pci stall the processor, approximate latency
	if (!machine().side_effects_disabled())
		downcast<cpu_device &>(m_xio->device()).eat_cycles(150);

	u32 const device = m_reg[DEVICE0 + Slot];
	u32 const address = ((device & DEVICE_BASE) << 20) + (offset << 2);
	address_space &space = m_pci->space((device & DEVICE_IO_MEM) ? 1 : 2);

	if (device & DEVICE_DEV_SWAP)
		return swapendian_int32(space.read_dword(address, swapendian_int32(mem_mask)));
	else
		return space.read_dword(address, mem_mask);
}

template <unsigned Slot> void sgi_bridge_device::devio_w(offs_t offset, u32 data, u32 mem_mask)
{
	u32 const device = m_reg[DEVICE0 + Slot];
	u32 const address = ((device & DEVICE_BASE) << 20) + (offset << 2);
	address_space &space = m_pci->space((device & DEVICE_IO_MEM) ? 1 : 2);

	if (device & DEVICE_DEV_SWAP)
		space.write_dword(address, swapendian_int32(data), swapendian_int32(mem_mask));
	else
		space.write_dword(address, data, mem_mask);
}

template <unsigned Space> u32 sgi_bridge_device::pci_r(offs_t offset, u32 mem_mask)
{
	return m_pci->space(Space).read_dword(offset << 2, mem_mask);
}

template <unsigned Space> void sgi_bridge_device::pci_w(offs_t offset, u32 data, u32 mem_mask)
{
	m_pci->space(Space).write_dword(offset << 2, data, mem_mask);
}

bool sgi_bridge_device::dma_translate(unsigned slot, u64 &address, bool &swap)
{
	if (address >> 32)
	{
		// 64-bit direct mapped: target widget in 63:60, attributes in 59:48
		swap = m_reg[DEVICE0 + slot] & DEVICE_SWAP_DIR;
		address &= 0x0000'ffff'ffff'ffffULL;
	}
	else if (BIT(address, 31))
	{
		// 32-bit direct mapped
		u64 base = u64(m_reg[DIR_MAP] & DIR_MAP_BASE) << 31;
		if (m_reg[DIR_MAP] & DIR_MAP_ADD512)
			base += 0x2000'0000;

		swap = m_reg[DEVICE0 + slot] & DEVICE_SWAP_DIR;
		address = base + (address & 0x7fff'ffff);
	}
	else if (BIT(address, 30))
	{
		// 32-bit page mapped
		unsigned const shift = (m_reg[WIDGET_CONTROL] & CONTROL_PAGE_SIZE) ? 14 : 12;
		u32 const mask = (1U << shift) - 1;
		u32 const page = (address & 0x3fff'ffff) >> shift;

		if (page >= std::size(m_ate) || !(m_ate[page] & ATE_V))
		{
			logerror("dma slot %d address 0x%08x not mapped\n", slot, address);
			return false;
		}

		swap = m_reg[DEVICE0 + slot] & DEVICE_SWAP_PMU;
		address = (m_ate[page] & ATE_ADDRESS & ~u64(mask)) | (address & mask);
	}
	else
	{
		logerror("dma slot %d address 0x%08x invalid\n", slot, address);
		return false;
	}

	if (address >> 32)
	{
		logerror("dma slot %d crosstalk address 0x%012x not supported\n", slot, address);
		return false;
	}

	return true;
}

u32 sgi_bridge_device::dma_r(unsigned slot, u64 address, u32 mem_mask)
{
	bool swap = false;

	if (!dma_translate(slot, address, swap))
		return ~u32(0);

	u32 const data = m_xio->read_dword(address, swap ? swapendian_int32(mem_mask) : mem_mask);

	return swap ? swapendian_int32(data) : data;
}

void sgi_bridge_device::dma_w(unsigned slot, u64 address, u32 data, u32 mem_mask)
{
	bool swap = false;

	if (!dma_translate(slot, address, swap))
		return;

	if (swap)
		m_xio->write_dword(address, swapendian_int32(data), swapendian_int32(mem_mask));
	else
		m_xio->write_dword(address, data, mem_mask);
}

void sgi_bridge_device::set_int(unsigned line, int state)
{
	if (state == BIT(m_int_line, line))
		return;

	LOGMASKED(LOG_INT, "interrupt line %d state %d\n", line, state);

	u32 const previous = m_isr & m_reg[INT_ENABLE];

	if (state)
		m_int_line |= 1U << line;
	else
		m_int_line &= ~(1U << line);

	m_isr = (m_isr & ~0xffU) | m_int_line;
	update_int(previous);
}

// send crosstalk interrupt packets when enabled interrupts change state
void sgi_bridge_device::update_int(u32 previous)
{
	u32 const current = m_isr & m_reg[INT_ENABLE];

	for (unsigned i = 0; i < 8; i++)
	{
		u8 const vector = m_reg[INT_ADDR0 + i];

		if (BIT(current & ~previous, i))
			m_set_isr_cb(vector);
		else if (BIT(previous & ~current, i) && BIT(m_reg[INT_MODE], i))
			m_clr_isr_cb(vector);
	}
}
