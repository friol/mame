// license:BSD-3-Clause
// copyright-holders:
/**************************************************************************************************

SiS5595 PCI System I/O (southbridge)

References:
- "SiS5595 PCI System I/O Chipset", Preliminary V2.0, Nov. 2 1998

Predecessor of the SiS950, shares the same PCI ID and most of the legacy blocks but with different
register locations for the vendor specific part.

TODO:
- Internal keyboard controller is HLE (undumped firmware);
- PMU: timers, traps and SMI#;
- ACPI: verify differences against SiS950, SMBus (index/data at base + $38/$39);
- Data Acquisition Module (HW monitor);
- IRQ remapping for USB, ACPI/SCI and DAM/SMBus;
- Serial IRQ, distributed DMA;
- Software reset thru INIT register;

**************************************************************************************************/

#include "emu.h"
#include "sis5595.h"

#define LOG_IO     (1U << 1) // log PCI register accesses
#define LOG_MAP    (1U << 2) // log full remaps

#define VERBOSE (LOG_GENERAL)
//#define LOG_OUTPUT_FUNC osd_printf_info

#include "logmacro.h"

#define LOGIO(...)     LOGMASKED(LOG_IO,   __VA_ARGS__)
#define LOGMAP(...)    LOGMASKED(LOG_MAP,  __VA_ARGS__)

DEFINE_DEVICE_TYPE(SIS5595_LPC, sis5595_lpc_device, "sis5595_lpc", "SiS 5595 PCI-to-ISA Bridge")
DEFINE_DEVICE_TYPE(SIS5595_PMU, sis5595_pmu_device, "sis5595_pmu", "SiS 5595 Power Management Unit")


/*
 * PCI-to-ISA bridge, function 0
 */

sis5595_lpc_device::sis5595_lpc_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: sis950_lpc_device(mconfig, SIS5595_LPC, tag, owner, clock)
	, m_kbdc(*this, "kbdc")
	, m_flash_mask(0x1ffff)
	, m_kbdc_sysflag(false)
	, m_kbdc_write_command(false)
{
}

void sis5595_lpc_device::device_start()
{
	sis950_lpc_device::device_start();

	save_item(NAME(m_regs));
	// battery backed, not cleared at reset
	std::fill(std::begin(m_apc_regs), std::end(m_apc_regs), 0);

	save_item(NAME(m_apc_regs));
	save_item(NAME(m_kbdc_sysflag));
	save_item(NAME(m_kbdc_write_command));
}

void sis5595_lpc_device::device_reset()
{
	std::fill(std::begin(m_regs), std::end(m_regs), 0);
	m_regs[0x40 - 0x40] = 0x08;
	m_regs[0x62 - 0x40] = 0x80;
	m_regs[0x68 - 0x40] = 0x90;
	m_regs[0x69 - 0x40] = 0x02;
	m_regs[0x6a - 0x40] = 0x80;
	m_regs[0x6d - 0x40] = 0x19;
	m_regs[0x70 - 0x40] = 0x12;
	m_regs[0x7e - 0x40] = 0x80;
	m_kbdc_sysflag = false;
	m_kbdc_write_command = false;

	sis950_lpc_device::device_reset();
	m_rtc_reg = 0;
}

void sis5595_lpc_device::device_add_mconfig(machine_config &config)
{
	sis950_lpc_device::device_add_mconfig(config);

	config.device_remove("keybc");
	config.device_remove("ps2_con");
	config.device_remove("aux_con");

	KBDC8042(config, m_kbdc);
	m_kbdc->set_keyboard_type(kbdc8042_device::KBDC8042_PS2);
	m_kbdc->set_interrupt_type(kbdc8042_device::KBDC8042_DOUBLE);
	m_kbdc->input_buffer_full_callback().set(m_pic_master, FUNC(pic8259_device::ir1_w));
	m_kbdc->input_buffer_full_mouse_callback().set(m_pic_slave, FUNC(pic8259_device::ir4_w));
	// TODO: should be CPURST or INIT depending on $64 bit 5, BIOS gets lost if only the CPU is restarted
	m_kbdc->system_reset_callback().set([this] (int state) { if (state) m_fast_reset_cb(1); });
	m_kbdc->gate_a20_callback().set(FUNC(sis5595_lpc_device::cpu_a20_w));
	m_kbdc->set_keyboard_tag("at_keyboard");

	at_keyboard_device &at_keyb(AT_KEYB(config, "at_keyboard", pc_keyboard_device::KEYBOARD_TYPE::AT, 1));
	at_keyb.keypress().set(m_kbdc, FUNC(kbdc8042_device::keyboard_w));

	SIS950_ACPI(config, m_acpi);
	m_acpi->smi().set_inputline(m_host_cpu, INPUT_LINE_SMI);
	SIS950_SMBUS(config, m_smbus);
}

void sis5595_lpc_device::config_map(address_map &map)
{
	pci_device::config_map(map);
	map(0x10, 0x33).unmaprw();

//  map(0x46, 0x47) ISA bus control II, DMA clock and wait states
//  map(0x48, 0x4b) ISA to PCI memory region
//  map(0x4c, 0x60) shadow registers for PIC, PIT and RTC index (r/o)
//  map(0x62, 0x62) USB IRQ remap
//  map(0x64, 0x64) INIT enable
//  map(0x68, 0x69) Data Acquisition Module base address
//  map(0x6a, 0x6a) ACPI/SCI IRQ remap
//  map(0x6d, 0x6d) I2C bus control
//  map(0x6e, 0x6f) software IRQ
//  map(0x70, 0x70) keyboard controller
//  map(0x7e, 0x7e) DAM and SMBus IRQ remap
//  map(0x80, 0x84) distributed DMA
//  map(0x88, 0x8c) serial IRQ
	map(0x40, 0xff).rw(FUNC(sis5595_lpc_device::regs_r), FUNC(sis5595_lpc_device::regs_w));
	map(0x40, 0x40).w(FUNC(sis5595_lpc_device::bios_ctrl_w));
	map(0x41, 0x41).rw(FUNC(sis5595_lpc_device::irq_remap_r<IRQ_INTA>), FUNC(sis5595_lpc_device::irq_remap_w<IRQ_INTA>));
	map(0x42, 0x42).rw(FUNC(sis5595_lpc_device::irq_remap_r<IRQ_INTB>), FUNC(sis5595_lpc_device::irq_remap_w<IRQ_INTB>));
	map(0x43, 0x43).rw(FUNC(sis5595_lpc_device::irq_remap_r<IRQ_INTC>), FUNC(sis5595_lpc_device::irq_remap_w<IRQ_INTC>));
	map(0x44, 0x44).rw(FUNC(sis5595_lpc_device::irq_remap_r<IRQ_INTD>), FUNC(sis5595_lpc_device::irq_remap_w<IRQ_INTD>));
	map(0x45, 0x45).w(FUNC(sis5595_lpc_device::isa_ctrl_w));
	map(0x61, 0x61).rw(FUNC(sis5595_lpc_device::irq_remap_r<IRQ_IDE>), FUNC(sis5595_lpc_device::irq_remap_w<IRQ_IDE>));
	map(0x67, 0x67).w(FUNC(sis5595_lpc_device::segments_w));
	map(0x90, 0x91).w(FUNC(sis5595_lpc_device::acpi_base_w));
}

uint8_t sis5595_lpc_device::regs_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
		LOGIO("%s: read [$%02x] %02x\n", machine().describe_context(), offset + 0x40, m_regs[offset]);
	return m_regs[offset];
}

void sis5595_lpc_device::regs_w(offs_t offset, uint8_t data)
{
	LOGIO("%s: write [$%02x] %02x\n", machine().describe_context(), offset + 0x40, data);
	m_regs[offset] = data;
}

/*
 * $40 BIOS Control
 *
 * x--- ---- ACPI enable
 * ---- xx-- F segment decoding
 * ---- --x- lower BIOS (E segment) enable
 * ---- ---x extended BIOS enable ($fff80000-$fffdffff)
 */
void sis5595_lpc_device::bios_ctrl_w(uint8_t data)
{
	regs_w(0x40 - 0x40, data);
	remap_cb();
}

/*
 * $45 ISA Bus Control I
 *
 * xx-- ---- ISA bus clock select
 * --x- -x-- flash EPROM control
 * ---- x--- RTC extended bank enable
 * ---- --x- Automatic Power Control registers enable
 */
void sis5595_lpc_device::isa_ctrl_w(uint8_t data)
{
	regs_w(0x45 - 0x40, data);
	m_rtc_reg = BIT(data, 3) ? 0x80 : 0x00;
}

// Automatic Power Control registers share the RTC index/data ports, and replace RTC registers $02-$07 when enabled
uint8_t sis5595_lpc_device::rtc_apc_data_r()
{
	if (BIT(m_regs[0x45 - 0x40], 1) && m_rtc_index >= 0x02 && m_rtc_index <= 0x07)
		return m_apc_regs[m_rtc_index - 0x02];

	return rtc_data_r();
}

void sis5595_lpc_device::rtc_apc_data_w(uint8_t data)
{
	if (BIT(m_regs[0x45 - 0x40], 1) && m_rtc_index >= 0x02 && m_rtc_index <= 0x07)
	{
		LOGIO("%s: APC write [$%02x] %02x\n", machine().describe_context(), m_rtc_index, data);
		m_apc_regs[m_rtc_index - 0x02] = data;
	}
	else
		rtc_data_w(data);
}

// $67 bit 1: respond to $ffc00000-$ffdfffff
void sis5595_lpc_device::segments_w(uint8_t data)
{
	regs_w(0x67 - 0x40, data);
	remap_cb();
}

void sis5595_lpc_device::acpi_base_w(offs_t offset, uint8_t data)
{
	// 64 bytes granularity
	regs_w(offset + 0x90 - 0x40, offset ? data : (data & 0xc0));
	m_acpi_base = m_regs[0x90 - 0x40] | (m_regs[0x91 - 0x40] << 8);
	remap_cb();
}

template <uint32_t Base> void sis5595_lpc_device::flash_map(address_map &map)
{
	map(0x00000000, 0x0001ffff).lrw8(
		NAME([this] (offs_t offset) { return m_flash_rom->read((offset | Base) & m_flash_mask); }),
		NAME([this] (offs_t offset, u8 data) { m_flash_rom->write((offset | Base) & m_flash_mask, data); })
	);
}

// The HLE keyboard controller always returns the system flag as set.
// It's actually clear at power on and then follows bit 2 of the command byte, AMIBIOS relies on this for telling
// a cold boot apart.
// TODO: agro BIOS crashes when leaving SETUP. It writes $34 to the command byte and jumps back to POST, which then
// takes a warm start path with an unbalanced stack. A reset is enough to recover.
uint8_t sis5595_lpc_device::kbdc_status_r()
{
	return (m_kbdc->port64_r(0) & ~0x04) | (m_kbdc_sysflag ? 0x04 : 0x00);
}

void sis5595_lpc_device::kbdc_command_w(uint8_t data)
{
	m_kbdc_write_command = data == 0x60;
	m_kbdc->port64_w(0, data);
}

void sis5595_lpc_device::kbdc_data_w(uint8_t data)
{
	if (m_kbdc_write_command)
		m_kbdc_sysflag = BIT(data, 2);
	m_kbdc_write_command = false;
	m_kbdc->port60_w(0, data);
}

void sis5595_lpc_device::map_extra(uint64_t memory_window_start, uint64_t memory_window_end, uint64_t memory_offset, address_space *memory_space,
							uint64_t io_window_start, uint64_t io_window_end, uint64_t io_offset, address_space *io_space)
{
	uint8_t const bios_ctrl = m_regs[0x40 - 0x40];

	m_isabus->remap(AS_PROGRAM, 0, 1 << 24);
	m_isabus->remap(AS_IO, 0, 0xffff);
	io_space->install_device(0, 0x07ff, *this, static_cast<void (sis5595_lpc_device::*)(address_map &)>(&sis5595_lpc_device::io_map));
	io_space->install_readwrite_handler(0x0071, 0x0071, read8smo_delegate(*this, FUNC(sis5595_lpc_device::rtc_apc_data_r)), write8smo_delegate(*this, FUNC(sis5595_lpc_device::rtc_apc_data_w)));
	io_space->install_readwrite_handler(0x0060, 0x0060, read8sm_delegate(*m_kbdc, FUNC(kbdc8042_device::port60_r)), write8smo_delegate(*this, FUNC(sis5595_lpc_device::kbdc_data_w)));
	io_space->install_readwrite_handler(0x0064, 0x0064, read8smo_delegate(*this, FUNC(sis5595_lpc_device::kbdc_status_r)), write8smo_delegate(*this, FUNC(sis5595_lpc_device::kbdc_command_w)));

	LOGMAP("LPC remap (BIOS control %02x, ACPI base %04x)\n", bios_ctrl, m_acpi_base);

	if (BIT(bios_ctrl, 7) && m_acpi_base)
		m_acpi->map_device(memory_window_start, memory_window_end, 0, memory_space, io_window_start, io_window_end, m_acpi_base, io_space);

	// TODO: E segment is conditional to bit 1, but it's unknown who responds otherwise
	memory_space->install_device(0x000e0000, 0x000fffff, *this, &sis5595_lpc_device::flash_map<0x60000>);
	if (BIT(bios_ctrl, 0))
	{
		memory_space->install_device(0xfff80000, 0xfff9ffff, *this, &sis5595_lpc_device::flash_map<0x00000>);
		memory_space->install_device(0xfffa0000, 0xfffbffff, *this, &sis5595_lpc_device::flash_map<0x20000>);
		memory_space->install_device(0xfffc0000, 0xfffdffff, *this, &sis5595_lpc_device::flash_map<0x40000>);
	}
	memory_space->install_device(0xfffe0000, 0xffffffff, *this, &sis5595_lpc_device::flash_map<0x60000>);
}


/*
 * PMU, function 1
 */

sis5595_pmu_device::sis5595_pmu_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: pci_device(mconfig, SIS5595_PMU, tag, owner, clock)
{
	set_ids(0x10390009, 0x00, 0xff0000, 0x00);
}

void sis5595_pmu_device::device_start()
{
	pci_device::device_start();

	save_item(NAME(m_regs));
}

void sis5595_pmu_device::device_reset()
{
	pci_device::device_reset();

	command = 0;
	status = 0x0200;
	std::fill(std::begin(m_regs), std::end(m_regs), 0);
}

void sis5595_pmu_device::config_map(address_map &map)
{
	pci_device::config_map(map);
	map(0x10, 0x33).unmaprw();
	map(0x40, 0xff).rw(FUNC(sis5595_pmu_device::regs_r), FUNC(sis5595_pmu_device::regs_w));
}

uint8_t sis5595_pmu_device::regs_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
		LOGIO("%s: read [$%02x] %02x\n", machine().describe_context(), offset + 0x40, m_regs[offset]);
	return m_regs[offset];
}

void sis5595_pmu_device::regs_w(offs_t offset, uint8_t data)
{
	LOGIO("%s: write [$%02x] %02x\n", machine().describe_context(), offset + 0x40, data);
	// SMI#/SCI request status is write-1-to-clear
	if (offset >= 0x64 - 0x40 && offset <= 0x67 - 0x40)
		m_regs[offset] &= ~data;
	else
		m_regs[offset] = data;
}
