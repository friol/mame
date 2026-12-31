// license:BSD-3-Clause
// copyright-holders:friol
/***********************************************************************************************************************************

2017-10-28 Skeleton

Solbourne computer workstation. This looks like the Series 5E which uses the Cypress CY7C601 CPU @ 40MHz.

The machine is built around the KBus, a 64-bit synchronous multiprocessor bus with seven slots. Each board has an identification
PROM which can be read in I/O space 1:

  0x1Saaaaaa   board in slot S, one PROM byte every eight addresses

CPU board
  CY7C601-40GC integer unit and Weitek 3171A-040 FPU, 80 MHz oscillator
  4x 27C010 boot ROM (each byte lane is stored with address lines inverted)
  MK48S74/CY7C185/P4C147 cache and tag RAMs, 2x IDT49C460 ECC units
  IDT6116 diagnostic RAM, two seven segment displays

I/O and graphics board
  VC5146-0001 I/O ASIC (DMA for SCSI and Ethernet, VME interface)
  WD33C93A SCSI, Am7990 LANCE + Am7992 Ethernet
  2x Am8530H SCC with 3.6864 MHz crystal (serial ports, keyboard and mouse)
  RTC58321 real time clock
  28C16 EEPROM: the first half is the ID PROM, the second half holds the configuration variables
  256K monochrome frame buffer, 200 MHz video oscillator

How to install OS/MP 4.1C:
- attach the CD-ROM (SCSI ID 6) and a hard disk image of at least 520 MB (SCSI ID 0)
- at the ROM prompt enter "boot sd.si(0,6,0)Install.Series5"
- in the shell run "format" to select a drive type and to label the disk, then boot the CD-ROM again
- choose "Install Software", with root on sd0a, swap on sd0b and /usr on sd0g, and set the media type to CD-ROM
- back at the ROM prompt, select the hard disk with these commands and then enter "boot"
    setenv DEFAULTROOT sd.si()
    setenv DEFAULTSWAP sd.si(,,1)
    setenv DEFAULTBOOT sd.si()vmunix

TODO:
- VMEbus: only the registers of the address translation RAM are there, the master and slave windows and the interrupts are not
- Ethernet is only tested without a network
- the ID PROMs of the CPU and memory boards are not dumped, minimal ones are made up here

************************************************************************************************************************************/

#include "emu.h"

#include "s5e_cpu.h"
#include "solkbd.h"

#include "bus/nscsi/cd.h"
#include "bus/nscsi/devices.h"
#include "bus/rs232/rs232.h"
#include "cpu/sparc/sparc.h"
#include "machine/am79c90.h"
#include "machine/at28c16.h"
#include "machine/msm58321.h"
#include "machine/nscsi_bus.h"
#include "machine/ram.h"
#include "machine/wd33c9x.h"
#include "machine/z80scc.h"

#include "emupal.h"
#include "screen.h"

#include "multibyte.h"

#define LOG_IO  (1U << 1)

//#define VERBOSE (LOG_GENERAL | LOG_IO)
#include "logmacro.h"


namespace {

class solbourne_state : public driver_device
{
public:
	solbourne_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_board(*this, "cpuboard")
		, m_ram(*this, RAM_TAG)
		, m_eeprom(*this, "eeprom")
		, m_rtc(*this, "rtc")
		, m_scc(*this, "scc%u", 0U)
		, m_kbd(*this, "kbd")
		, m_scsi(*this, "wdc")
		, m_lance(*this, "lance")
		, m_screen(*this, "screen")
		, m_vram(*this, "vram", 0x40000, ENDIANNESS_BIG)
		, m_rom(*this, "maincpu")
		, m_digits(*this, "digit%u", 0U)
	{ }

	void solbourne(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	// KBus slots
	static constexpr unsigned SLOT_CPU = 1;
	static constexpr unsigned SLOT_MEM = 2;
	static constexpr unsigned SLOT_SYS = 7;

	// vectors of the system board interrupts
	enum : int
	{
		IRQ_SCSI  = 1,
		IRQ_ASIC  = 3,
		IRQ_VIDEO = 5,
		IRQ_LANCE = 7,
		IRQ_SCC   = 11,
		IRQ_CLOCK = 13,
	};

	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;
	template <bool Insn, bool Super> void cpu_map(address_map &map) ATTR_COLD;

	u32 rom_r(offs_t offset);
	u32 unmapped_mem_r(offs_t offset);
	void unmapped_mem_w(offs_t offset, u32 data);
	u32 unmapped_io_r(offs_t offset, u32 mem_mask);
	void unmapped_io_w(offs_t offset, u32 data, u32 mem_mask);

	std::vector<u8> make_id_prom(char type, u8 minor, char const *rev, char const *name, u8 extra) ATTR_COLD;
	u8 cpu_id_r(offs_t offset);
	u8 mem_id_r(offs_t offset);
	u8 mem_size_r();
	template <int Reg> u8 mem_reg_r();
	template <int Reg> void mem_reg_w(u8 data);
	void remap_memory();

	u8 eeprom_r(offs_t offset);
	void eeprom_w(offs_t offset, u8 data);
	void sys_reset_w(u8 data);
	u8 rtc_r();
	void rtc_w(u8 data);
	u8 sbir_r();
	u8 sbien_r();
	template <int N> void scc_irq_w(int state);

	void update_kbd();

	u32 asic_r(offs_t offset);
	void asic_w(offs_t offset, u32 data, u32 mem_mask);
	void scsi_flush();
	void scsi_irq_w(int state) { m_board->io_irq_w(IRQ_SCSI, state); }
	void scsi_drq_w(int state);
	void scsi_dma();
	u32 lance_address(offs_t offset) const;
	u16 lance_dma_r(offs_t offset);
	void lance_dma_w(offs_t offset, u16 data, u16 mem_mask);
	u32 io_status_r(offs_t offset);
	void io_reset_w(offs_t offset, u8 data);
	u32 vme_map_r(offs_t offset);
	void vme_map_w(offs_t offset, u32 data, u32 mem_mask);
	TIMER_CALLBACK_MEMBER(clock_tick);

	u8 video_ctrl_r();
	void video_ctrl_w(u8 data);
	u32 fb_r(offs_t offset, u32 mem_mask);
	void fb_w(offs_t offset, u32 data, u32 mem_mask);
	void vblank_w(int state);
	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

	void led_w(u16 data);

	required_device<cy7c601_device> m_maincpu;
	required_device<s5e_cpu_board_device> m_board;
	required_device<ram_device> m_ram;
	required_device<at28c16_device> m_eeprom;
	required_device<msm58321_device> m_rtc;
	required_device_array<z80scc_device, 2> m_scc;
	required_device<solbourne_kbd_device> m_kbd;
	required_device<wd33c93a_device> m_scsi;
	required_device<am7990_device> m_lance;
	required_device<screen_device> m_screen;
	memory_share_creator<u32> m_vram;
	required_region_ptr<u32> m_rom;
	output_finder<2> m_digits;

	std::vector<u8> m_cpu_id;
	std::vector<u8> m_mem_id;

	u8 m_mem_base;
	u8 m_mem_enable;
	u8 m_rtc_data;
	u8 m_scc_irq;
	u8 m_video_ctrl;

	// I/O ASIC
	enum asic_ir_mask : u32
	{
		ASIC_IR_VME     = 0x0001, // VME panic
		ASIC_IR_SCSI    = 0x0002, // SCSI page overflow
		ASIC_IR_SCSI_TO = 0x0004, // SCSI memory error
	};
	u32 m_asic_ir;
	u32 m_lance_rar;
	u32 m_lance_tar[2];
	u32 m_scsi_sar;
	u32 m_scsi_sar_pre;
	u32 m_scsi_ctl;
	u8 m_scsi_buffer[32];
	u32 m_scsi_buffer_mask;
	bool m_scsi_drq;
	bool m_scsi_end;
	std::unique_ptr<u32[]> m_vme_map;
	emu_timer *m_clock_timer;

	// keyboard interface
	u8 m_kbd_clock;
	u8 m_kbd_data;
	u8 m_kbd_txd;
	u8 m_kbd_rts;
	u8 m_kbd_dtr;
	bool m_kbd_transmit;
};


//-------------------------------------------------
//  bus
//-------------------------------------------------

u32 solbourne_state::unmapped_mem_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
		m_board->bus_timeout();
	return 0xffffffff;
}

void solbourne_state::unmapped_mem_w(offs_t offset, u32 data)
{
	m_board->bus_timeout();
}

u32 solbourne_state::unmapped_io_r(offs_t offset, u32 mem_mask)
{
	if (!machine().side_effects_disabled())
	{
		LOGMASKED(LOG_IO, "%s unmapped I/O read %08x & %08x\n", machine().describe_context(), offset << 2, mem_mask);
		m_board->bus_timeout();
	}
	return 0xffffffff;
}

void solbourne_state::unmapped_io_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_IO, "%s unmapped I/O write %08x = %08x & %08x\n", machine().describe_context(), offset << 2, data, mem_mask);
	m_board->bus_timeout();
}

u32 solbourne_state::rom_r(offs_t offset)
{
	// instructions are fetched directly from the ROM, the delay loops of the firmware are right with about 5 clocks per access
	if (!machine().side_effects_disabled())
		m_maincpu->adjust_icount(-4);

	// the image is stored back to front, with byte lane 0 of the CPU in the fourth ROM
	return swapendian_int32(m_rom[~offset & 0x1ffff]);
}

template <bool Insn, bool Super> void solbourne_state::cpu_map(address_map &map)
{
	map(0x00000000, 0xffffffff).rw(m_board, FUNC((s5e_cpu_board_device::mem_r<Insn, Super>)), FUNC((s5e_cpu_board_device::mem_w<Insn, Super>)));
}

void solbourne_state::mem_map(address_map &map)
{
	map(0x00000000, 0xffffffff).rw(FUNC(solbourne_state::unmapped_mem_r), FUNC(solbourne_state::unmapped_mem_w));
}

void solbourne_state::io_map(address_map &map)
{
	map(0x00000000, 0xffffffff).rw(FUNC(solbourne_state::unmapped_io_r), FUNC(solbourne_state::unmapped_io_w));

	// space 0: boot ROM
	map(0x00000000, 0x0fffffff).r(FUNC(solbourne_state::rom_r)).nopw();

	// space 1: board identification and control
	constexpr offs_t cpu = 0x10000000 | (SLOT_CPU << 24);
	map(cpu + 0x00000, cpu + 0x03fff).r(FUNC(solbourne_state::cpu_id_r));
	map(cpu + 0x04018, cpu + 0x04018).rw(m_board, FUNC(s5e_cpu_board_device::cpustat_r), FUNC(s5e_cpu_board_device::cpustat_w));

	constexpr offs_t mem = 0x10000000 | (SLOT_MEM << 24);
	map(mem + 0x00000, mem + 0x03fff).r(FUNC(solbourne_state::mem_id_r));
	map(mem + 0x10000, mem + 0x10000).r(FUNC(solbourne_state::mem_size_r));
	map(mem + 0x20000, mem + 0x20000).rw(FUNC(solbourne_state::mem_reg_r<0>), FUNC(solbourne_state::mem_reg_w<0>));
	map(mem + 0x30000, mem + 0x30000).rw(FUNC(solbourne_state::mem_reg_r<1>), FUNC(solbourne_state::mem_reg_w<1>));

	constexpr offs_t sys = 0x10000000 | (SLOT_SYS << 24);
	map(sys + 0x000000, sys + 0x003fff).rw(FUNC(solbourne_state::eeprom_r), FUNC(solbourne_state::eeprom_w));
	map(sys + 0x004000, sys + 0x007fff).lr8(NAME([] () -> u8 { return 0xff; })); // PAL with the board information, not present
	map(sys + 0x011000, sys + 0x011000).rw(m_scc[1], FUNC(z80scc_device::cb_r), FUNC(z80scc_device::cb_w));
	map(sys + 0x011010, sys + 0x011010).rw(m_scc[1], FUNC(z80scc_device::db_r), FUNC(z80scc_device::db_w));
	map(sys + 0x011020, sys + 0x011020).rw(m_scc[1], FUNC(z80scc_device::ca_r), FUNC(z80scc_device::ca_w));
	map(sys + 0x011030, sys + 0x011030).rw(m_scc[1], FUNC(z80scc_device::da_r), FUNC(z80scc_device::da_w));
	map(sys + 0x012000, sys + 0x012000).rw(m_scc[0], FUNC(z80scc_device::cb_r), FUNC(z80scc_device::cb_w));
	map(sys + 0x012010, sys + 0x012010).rw(m_scc[0], FUNC(z80scc_device::db_r), FUNC(z80scc_device::db_w));
	map(sys + 0x012020, sys + 0x012020).rw(m_scc[0], FUNC(z80scc_device::ca_r), FUNC(z80scc_device::ca_w));
	map(sys + 0x012030, sys + 0x012030).rw(m_scc[0], FUNC(z80scc_device::da_r), FUNC(z80scc_device::da_w));
	map(sys + 0x020000, sys + 0x020000).rw(FUNC(solbourne_state::rtc_r), FUNC(solbourne_state::rtc_w));
	map(sys + 0x030000, sys + 0x030000).r(FUNC(solbourne_state::sbir_r)).w(m_board, FUNC(s5e_cpu_board_device::io_irq_target_w));
	map(sys + 0x031000, sys + 0x031000).r(FUNC(solbourne_state::sbien_r));
	map(sys + 0x140000, sys + 0x1400ff).r(FUNC(solbourne_state::io_status_r)).w(FUNC(solbourne_state::io_reset_w));
	map(sys + 0x200000, sys + 0x200000).rw(FUNC(solbourne_state::video_ctrl_r), FUNC(solbourne_state::video_ctrl_w));

	// space 8: VME
	map(0x83000000, 0x83ffffff).rw(FUNC(solbourne_state::vme_map_r), FUNC(solbourne_state::vme_map_w));

	// space 9: I/O ASIC
	map(0x90000000, 0x9000003f).rw(FUNC(solbourne_state::asic_r), FUNC(solbourne_state::asic_w));
	map(0x90000800, 0x90000800).rw(m_scsi, FUNC(wd33c93a_device::indir_addr_r), FUNC(wd33c93a_device::indir_addr_w));
	map(0x90000810, 0x90000810).rw(m_scsi, FUNC(wd33c93a_device::indir_reg_r), FUNC(wd33c93a_device::indir_reg_w));
	map(0x90000820, 0x90000820).lrw8( // forces the ASIC to write the data left in its line buffer
			NAME([this] () -> u8 { if (!machine().side_effects_disabled()) scsi_flush(); return 0xff; }),
			NAME([this] (u8 data) { scsi_flush(); }));
	map(0x90001000, 0x9000103f).lrw16(
			NAME([this] (address_space &space, offs_t offset) -> u16 { return m_lance->regs_r(space, BIT(offset, 4)); }),
			NAME([this] (offs_t offset, u16 data) { m_lance->regs_w(BIT(offset, 4), data); }));

	// the frame buffer can be moved to any of the unused spaces
	map(0xa0000000, 0xffffffff).rw(FUNC(solbourne_state::fb_r), FUNC(solbourne_state::fb_w));
}


//-------------------------------------------------
//  CPU and memory boards
//-------------------------------------------------

std::vector<u8> solbourne_state::make_id_prom(char type, u8 minor, char const *rev, char const *name, u8 extra)
{
	std::vector<u8> prom(13);
	prom[0] = type | 0x80; // optional information follows
	prom[1] = minor;
	prom[2] = rev[0];
	prom[3] = rev[1];
	prom.insert(prom.end(), name, name + strlen(name) + 1);
	prom.push_back(extra);
	prom.resize(0x40, 0);
	prom[11] = prom.size();

	u8 sum = 0;
	for (u8 const b : prom)
		sum += b;
	prom[12] = -sum;
	return prom;
}

u8 solbourne_state::cpu_id_r(offs_t offset)
{
	offset >>= 3;
	return (offset < m_cpu_id.size()) ? m_cpu_id[offset] : 0xff;
}

u8 solbourne_state::mem_id_r(offs_t offset)
{
	offset >>= 3;
	return (offset < m_mem_id.size()) ? m_mem_id[offset] : 0xff;
}

u8 solbourne_state::mem_size_r()
{
	return m_ram->size() >> 24;
}

template <int Reg> u8 solbourne_state::mem_reg_r()
{
	return Reg ? m_mem_enable : m_mem_base;
}

template <int Reg> void solbourne_state::mem_reg_w(u8 data)
{
	LOGMASKED(LOG_IO, "%s memory board %s = %02x\n", machine().describe_context(), Reg ? "enable" : "base", data);
	(Reg ? m_mem_enable : m_mem_base) = data;
	remap_memory();
}

void solbourne_state::remap_memory()
{
	address_space &space = m_board->space(s5e_cpu_board_device::AS_KBUS_MEM);
	space.install_readwrite_handler(0x00000000, 0xffffffff, read32sm_delegate(*this, FUNC(solbourne_state::unmapped_mem_r)), write32sm_delegate(*this, FUNC(solbourne_state::unmapped_mem_w)));

	u32 const start = (u32(m_mem_base) << 24) & ~(m_ram->size() - 1);
	u32 const end = start | (m_ram->size() - 1);
	if (BIT(m_mem_enable, 0))
		space.install_rom(start, end, m_ram->pointer());
	if (BIT(m_mem_enable, 1))
		space.install_writeonly(start, end, m_ram->pointer());
}

void solbourne_state::led_w(u16 data)
{
	// active low segments
	m_digits[0] = ~data >> 8 & 0xff;
	m_digits[1] = ~data & 0xff;
}


//-------------------------------------------------
//  system board
//-------------------------------------------------

u8 solbourne_state::eeprom_r(offs_t offset)
{
	return m_eeprom->read(offset >> 3);
}

void solbourne_state::eeprom_w(offs_t offset, u8 data)
{
	// byte 1 of the PROM space resets the system, the EEPROM is writable only in the second half
	if (offset == 1)
		sys_reset_w(data);
	else if (offset & 0x2000)
		m_eeprom->write(offset >> 3, data);
}

void solbourne_state::sys_reset_w(u8 data)
{
	LOG("%s system reset\n", machine().describe_context());
	machine().schedule_soft_reset();
}

u8 solbourne_state::rtc_r()
{
	return m_rtc_data;
}

void solbourne_state::rtc_w(u8 data)
{
	m_rtc->stop_w(BIT(data, 7));
	m_rtc->d0_w(BIT(data, 0));
	m_rtc->d1_w(BIT(data, 1));
	m_rtc->d2_w(BIT(data, 2));
	m_rtc->d3_w(BIT(data, 3));
	m_rtc->address_write_w(BIT(data, 4));
	m_rtc->write_w(BIT(data, 6));
	m_rtc->read_w(BIT(data, 5));
}

u8 solbourne_state::sbir_r()
{
	if (!machine().side_effects_disabled())
		m_board->io_irq_enable(false);
	return m_board->io_irq_target_r();
}

u8 solbourne_state::sbien_r()
{
	if (!machine().side_effects_disabled())
		m_board->io_irq_enable(true);
	return m_board->io_irq_target_r();
}

template <int N> void solbourne_state::scc_irq_w(int state)
{
	if (state)
		m_scc_irq |= 1 << N;
	else
		m_scc_irq &= ~(1 << N);
	m_board->io_irq_w(IRQ_SCC, m_scc_irq != 0);
}

void solbourne_state::update_kbd()
{
	/*
	 * The keyboard is connected to channel B of the second SCC, clocked by the
	 * keyboard itself. To send a character the software
	 *  - asserts RTS, pulling down the clock of the keyboard (read back on CTS)
	 *  - writes the character
	 *  - toggles DTR, clocking the transmitter until the start bit is on the
	 *    data line (read back on DCD)
	 *  - releases the clock, the rest of the character is clocked by the keyboard
	 *
	 * The receiver can't see the characters sent to the keyboard, because the
	 * software doesn't discard them. How this is done is unknown.
	 */
	bool const inhibit = !m_kbd_rts;
	if (inhibit)
		m_kbd_transmit = true;

	int const clock = m_kbd_clock && !inhibit;
	int const data = m_kbd_data && m_kbd_txd;

	m_scc[1]->ctsb_w(!clock);
	m_scc[1]->dcdb_w(data);
	m_scc[1]->rxb_w(m_kbd_data || m_kbd_transmit);

	// the serial core shifts data out on the rising edge of the clock and samples it on the falling edge, the SCC does the opposite
	m_scc[1]->rtxcb_w(!(clock || !m_kbd_dtr));
}


TIMER_CALLBACK_MEMBER(solbourne_state::clock_tick)
{
	m_board->io_irq_pulse(IRQ_CLOCK);
}


//-------------------------------------------------
//  I/O ASIC
//-------------------------------------------------

u32 solbourne_state::asic_r(offs_t offset)
{
	switch (offset)
	{
	case 0x0: return m_asic_ir;
	case 0x1: return m_lance_rar;
	case 0x2: return m_lance_tar[0];
	case 0x3: return m_lance_tar[1];
	case 0x4: return m_scsi_sar;
	case 0x5: return m_scsi_ctl;
	case 0xc: return m_scsi_sar_pre;
	default:  return 0;
	}
}

void solbourne_state::asic_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_IO, "%s I/O ASIC register %02x = %08x\n", machine().describe_context(), offset << 2, data);
	switch (offset)
	{
	case 0x0:
		m_asic_ir &= data; // interrupts are cleared by writing zeroes
		m_board->io_irq_w(IRQ_ASIC, m_asic_ir != 0);
		break;
	case 0x1: COMBINE_DATA(&m_lance_rar); break;
	case 0x2: COMBINE_DATA(&m_lance_tar[0]); break;
	case 0x3: COMBINE_DATA(&m_lance_tar[1]); break;
	case 0x4:
		// the software always writes the control register first
		scsi_flush();
		COMBINE_DATA(&m_scsi_sar);
		m_scsi_sar &= 0x7ffff;
		m_asic_ir &= ~ASIC_IR_SCSI;
		m_board->io_irq_w(IRQ_ASIC, m_asic_ir != 0);
		m_scsi_end = false;
		scsi_dma();
		break;
	case 0x5:
		scsi_flush();
		COMBINE_DATA(&m_scsi_ctl);
		m_scsi_ctl &= 0x7fff;
		m_scsi_end = true;
		break;
	case 0xc: COMBINE_DATA(&m_scsi_sar_pre); break;
	}
}

void solbourne_state::scsi_flush()
{
	// data from the SCSI bus is collected in a 32 byte line, that is written when it's complete,
	// when the CPU reads it or when the address registers are written
	if (m_scsi_buffer_mask)
	{
		u32 const line = (m_scsi_sar << 13) | ((m_scsi_ctl >> 2) & 0x1fe0);
		for (unsigned i = 0; i < 32; i += 4)
		{
			u32 mask = 0;
			for (unsigned j = 0; j < 4; j++)
				if (BIT(m_scsi_buffer_mask, i + j))
					mask |= 0xff000000 >> (j * 8);
			if (mask)
				m_board->dma_w(line + i, get_u32be(&m_scsi_buffer[i]), mask);
		}
		m_scsi_buffer_mask = 0;
		m_board->dma_release();
	}
}

void solbourne_state::scsi_drq_w(int state)
{
	m_scsi_drq = state;
	scsi_dma();
}

void solbourne_state::scsi_dma()
{
	if (!m_scsi_drq)
		return;

	if (m_scsi_end)
	{
		// more data after the end of the page
		if (!(m_asic_ir & ASIC_IR_SCSI))
		{
			LOGMASKED(LOG_IO, "SCSI page overflow\n");
			m_asic_ir |= ASIC_IR_SCSI;
			m_board->io_irq_w(IRQ_ASIC, 1);
		}
		return;
	}

	unsigned const offset = (m_scsi_ctl >> 2) & 0x1fff;
	u32 const address = (m_scsi_sar << 13) | offset;
	bool const last = offset == 0x1fff;
	if (BIT(m_scsi_ctl, 0))
	{
		u8 const data = m_board->dma_r(address & ~3) >> (8 * (~address & 3));
		m_scsi_ctl = (m_scsi_ctl & 3) | ((last ? offset : (offset + 1)) << 2); // stops on the last byte of the page
		m_scsi_end = last;
		m_scsi->dma_w(data);
	}
	else
	{
		if (!m_scsi_buffer_mask)
			m_board->dma_hold(address);
		m_scsi_buffer[address & 31] = m_scsi->dma_r();
		m_scsi_buffer_mask |= 1U << (address & 31);
		if ((address & 31) == 31)
			scsi_flush();
		m_scsi_ctl = (m_scsi_ctl & 3) | ((last ? offset : (offset + 1)) << 2);
		m_scsi_end = last;
	}
}

u32 solbourne_state::lance_address(offs_t offset) const
{
	// 0x0000-0x7fff receive buffers, 0x8000-0xbfff initialization block and rings, 0xc000-0xffff transmit buffers
	if ((offset & 0xc000) == 0xc000)
		return (m_lance_tar[BIT(offset, 13)] << 13) | (offset & 0x1fff);
	else
		return (m_lance_rar << 15) | (offset & (BIT(offset, 15) ? 0x3fff : 0x7fff));
}

u16 solbourne_state::lance_dma_r(offs_t offset)
{
	u32 const address = lance_address(offset);
	return m_board->dma_r(address & ~3) >> (BIT(address, 1) ? 0 : 16);
}

void solbourne_state::lance_dma_w(offs_t offset, u16 data, u16 mem_mask)
{
	u32 const address = lance_address(offset);
	unsigned const shift = BIT(address, 1) ? 0 : 16;
	m_board->dma_w(address & ~3, u32(data) << shift, u32(mem_mask) << shift);
}

u32 solbourne_state::io_status_r(offs_t offset)
{
	// bit 31 VME interrupt pending for the level selected by the address, bit 30 SCSI prefetch done
	return 0x40000000;
}

void solbourne_state::io_reset_w(offs_t offset, u8 data)
{
	LOGMASKED(LOG_IO, "%s I/O reset %02x\n", machine().describe_context(), offset);
	if (BIT(offset, 4))
	{
		m_asic_ir = 0;
		m_scsi_ctl = 0;
		m_scsi_buffer_mask = 0;
		m_board->dma_release();
		m_scsi_end = true;
		m_board->io_irq_w(IRQ_ASIC, 0);
	}
	if (BIT(offset, 5))
	{
		m_scsi->bus_reset_w(1);
		m_scsi->bus_reset_w(0);
		m_scsi->reset_w(1);
		m_scsi->reset_w(0);
	}
	if (BIT(offset, 7))
	{
		m_lance->reset_w(0);
		m_lance->reset_w(1);
	}
}

u32 solbourne_state::vme_map_r(offs_t offset)
{
	return m_vme_map[offset >> 11];
}

void solbourne_state::vme_map_w(offs_t offset, u32 data, u32 mem_mask)
{
	COMBINE_DATA(&m_vme_map[offset >> 11]);
}


//-------------------------------------------------
//  video
//-------------------------------------------------

u8 solbourne_state::video_ctrl_r()
{
	return (m_video_ctrl & 0xfe) | (m_screen->vblank() ? 1 : 0);
}

void solbourne_state::video_ctrl_w(u8 data)
{
	LOGMASKED(LOG_IO, "%s video control %02x\n", machine().describe_context(), data);
	if (BIT(m_video_ctrl ^ data, 4))
	{
		if (BIT(data, 4))
			m_screen->configure(2160, 1346, rectangle(0, 1599, 0, 1279), attotime::from_ticks(2160 * 1346, 200'000'000));
		else
			m_screen->configure(1600, 947, rectangle(0, 1151, 0, 899), attotime::from_ticks(1600 * 947, 100'000'000));
	}
	m_video_ctrl = data;
	if (!BIT(m_video_ctrl, 5))
		m_board->io_irq_w(IRQ_VIDEO, 0);
}

u32 solbourne_state::fb_r(offs_t offset, u32 mem_mask)
{
	offs_t const address = 0xa0000000 + (offset << 2);
	if (BIT(m_video_ctrl, 7) && (address >> 28) == (8 | BIT(m_video_ctrl, 1, 3)) && !(address & 0x0ffc0000))
		return m_vram[offset & 0xffff];
	return unmapped_io_r(address >> 2, mem_mask);
}

void solbourne_state::fb_w(offs_t offset, u32 data, u32 mem_mask)
{
	offs_t const address = 0xa0000000 + (offset << 2);
	if (BIT(m_video_ctrl, 7) && (address >> 28) == (8 | BIT(m_video_ctrl, 1, 3)) && !(address & 0x0ffc0000))
		COMBINE_DATA(&m_vram[offset & 0xffff]);
	else
		unmapped_io_w(address >> 2, data, mem_mask);
}

void solbourne_state::vblank_w(int state)
{
	if (state && BIT(m_video_ctrl, 5))
		m_board->io_irq_w(IRQ_VIDEO, 1);
}

u32 solbourne_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	if (!BIT(m_video_ctrl, 6))
	{
		bitmap.fill(rgb_t::black(), cliprect);
		return 0;
	}

	unsigned const stride = (BIT(m_video_ctrl, 4) ? 1600 : 1152) / 32;
	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
	{
		u32 *const line = &bitmap.pix(y);
		for (int x = cliprect.left(); x <= cliprect.right(); x++)
			line[x] = BIT(m_vram[y * stride + (x >> 5)], ~x & 31) ? rgb_t::black() : rgb_t::white();
	}
	return 0;
}


//-------------------------------------------------
//  machine
//-------------------------------------------------

void solbourne_state::machine_start()
{
	m_cpu_id = make_id_prom('P', 2, "AA", "Cypress CPU Board", 0);
	// the size is in megabytes; boards of type 3 and later have its base 2 logarithm but version 3.4 does not know them
	m_mem_id = make_id_prom('M', 2, "AA", "Memory Board", m_ram->size() >> 20);

	m_mem_base = 0;
	m_mem_enable = 0;
	m_rtc_data = 0xf0;
	m_scc_irq = 0;
	m_video_ctrl = 0;
	m_kbd_clock = m_kbd_data = m_kbd_txd = m_kbd_rts = m_kbd_dtr = 1;
	m_kbd_transmit = false;
	m_asic_ir = 0;
	m_lance_rar = 0;
	m_lance_tar[0] = m_lance_tar[1] = 0;
	m_scsi_sar = 0;
	m_scsi_sar_pre = 0;
	m_scsi_ctl = 0;
	std::fill(std::begin(m_scsi_buffer), std::end(m_scsi_buffer), 0);
	m_scsi_buffer_mask = 0;
	m_scsi_drq = false;
	m_scsi_end = true;
	m_vme_map = make_unique_clear<u32[]>(2048);

	m_clock_timer = timer_alloc(FUNC(solbourne_state::clock_tick), this);
	m_clock_timer->adjust(attotime::from_hz(100), 0, attotime::from_hz(100));

	save_item(NAME(m_asic_ir));
	save_item(NAME(m_lance_rar));
	save_item(NAME(m_lance_tar));
	save_item(NAME(m_scsi_sar));
	save_item(NAME(m_scsi_sar_pre));
	save_item(NAME(m_scsi_ctl));
	save_item(NAME(m_scsi_buffer));
	save_item(NAME(m_scsi_buffer_mask));
	save_item(NAME(m_scsi_drq));
	save_item(NAME(m_scsi_end));
	save_pointer(NAME(m_vme_map), 2048);
	save_item(NAME(m_kbd_clock));
	save_item(NAME(m_kbd_data));
	save_item(NAME(m_kbd_txd));
	save_item(NAME(m_kbd_rts));
	save_item(NAME(m_kbd_dtr));
	save_item(NAME(m_kbd_transmit));
	save_item(NAME(m_mem_base));
	save_item(NAME(m_mem_enable));
	save_item(NAME(m_rtc_data));
	save_item(NAME(m_scc_irq));
	save_item(NAME(m_video_ctrl));
	machine().save().register_postload(save_prepost_delegate(FUNC(solbourne_state::remap_memory), this));
}

void solbourne_state::machine_reset()
{
	m_mem_base = 0;
	m_mem_enable = 0;
	remap_memory();
	video_ctrl_w(0);
	update_kbd();
	io_reset_w(0xf0, 0);

	m_rtc->cs1_w(1);
	m_rtc->cs2_w(1);
	m_rtc->test_w(0);
}

static INPUT_PORTS_START( solbourne )
INPUT_PORTS_END

void solbourne_state::solbourne(machine_config &config)
{
	CY7C601(config, m_maincpu, 80_MHz_XTAL / 2);
	m_maincpu->set_addrmap(0x18, &solbourne_state::cpu_map<true,  false>);
	m_maincpu->set_addrmap(0x19, &solbourne_state::cpu_map<true,  true>);
	m_maincpu->set_addrmap(0x1a, &solbourne_state::cpu_map<false, false>);
	m_maincpu->set_addrmap(0x1b, &solbourne_state::cpu_map<false, true>);
	m_maincpu->set_mmu(m_board);
	m_maincpu->error_cb().set(m_board, FUNC(s5e_cpu_board_device::error_w));

	S5E_CPU_BOARD(config, m_board, m_maincpu);
	m_board->set_addrmap(s5e_cpu_board_device::AS_KBUS_MEM, &solbourne_state::mem_map);
	m_board->set_addrmap(s5e_cpu_board_device::AS_KBUS_IO, &solbourne_state::io_map);
	m_board->set_slot(SLOT_CPU);
	m_board->led_cb().set(FUNC(solbourne_state::led_w));
	m_board->dma_flush_cb().set([this] (int state) { scsi_flush(); });

	RAM(config, m_ram).set_default_size("32M").set_extra_options("16M,64M,128M").set_default_value(0);

	AT28C16(config, m_eeprom);

	MSM58321(config, m_rtc, 32.768_kHz_XTAL);
	m_rtc->set_year0(1968);
	m_rtc->set_default_24h(true);
	m_rtc->d0_handler().set([this] (int state) { m_rtc_data = (m_rtc_data & ~1) | (state << 0); });
	m_rtc->d1_handler().set([this] (int state) { m_rtc_data = (m_rtc_data & ~2) | (state << 1); });
	m_rtc->d2_handler().set([this] (int state) { m_rtc_data = (m_rtc_data & ~4) | (state << 2); });
	m_rtc->d3_handler().set([this] (int state) { m_rtc_data = (m_rtc_data & ~8) | (state << 3); });

	SCC8530(config, m_scc[0], 3.6864_MHz_XTAL);
	m_scc[0]->configure_channels(3'686'400, 0, 3'686'400, 0);
	m_scc[0]->out_int_callback().set(FUNC(solbourne_state::scc_irq_w<0>));
	m_scc[0]->out_txda_callback().set("ttya", FUNC(rs232_port_device::write_txd));
	m_scc[0]->out_dtra_callback().set("ttya", FUNC(rs232_port_device::write_dtr));
	m_scc[0]->out_rtsa_callback().set("ttya", FUNC(rs232_port_device::write_rts));
	m_scc[0]->out_txdb_callback().set("ttyb", FUNC(rs232_port_device::write_txd));
	m_scc[0]->out_dtrb_callback().set("ttyb", FUNC(rs232_port_device::write_dtr));
	m_scc[0]->out_rtsb_callback().set("ttyb", FUNC(rs232_port_device::write_rts));

	SCC8530(config, m_scc[1], 3.6864_MHz_XTAL);
	m_scc[1]->configure_channels(3'686'400, 0, 0, 0);
	m_scc[1]->out_int_callback().set(FUNC(solbourne_state::scc_irq_w<1>));
	m_scc[1]->out_txda_callback().set("mouse", FUNC(rs232_port_device::write_txd));
	m_scc[1]->out_txdb_callback().set([this] (int state) { m_kbd_txd = state; m_kbd->data_w(state); update_kbd(); });
	m_scc[1]->out_dtrb_callback().set([this] (int state) { m_kbd_dtr = state; update_kbd(); });
	m_scc[1]->out_rtsb_callback().set([this] (int state) { m_kbd_rts = state; update_kbd(); m_kbd->clock_w(state); });

	auto &scsi(NSCSI_BUS(config, "scsi"));
	NSCSI_CONNECTOR(config, "scsi:0", default_scsi_devices, "harddisk");
	for (char const *slot : { "scsi:1", "scsi:2", "scsi:3", "scsi:4", "scsi:5" })
		NSCSI_CONNECTOR(config, slot, default_scsi_devices, nullptr);
	NSCSI_CONNECTOR(config, "scsi:6", default_scsi_devices, "cdrom");
	for (char const *slot : { "scsi:0", "scsi:1", "scsi:2", "scsi:3", "scsi:4", "scsi:5", "scsi:6" })
	{
		// the drives sold with these machines have a jumper to select 512 byte blocks
		subdevice<nscsi_connector>(slot)->set_option_machine_config("cdrom",
				[] (device_t *device)
				{
					downcast<nscsi_cdrom_device &>(*device).set_block_size(512);
				});
	}

	WD33C93A(config, m_scsi, 20'000'000); // clock reported by OS/MP
	scsi.set_external_device(7, m_scsi);
	m_scsi->irq_cb().set(FUNC(solbourne_state::scsi_irq_w));
	m_scsi->drq_cb().set(FUNC(solbourne_state::scsi_drq_w));

	AM7990(config, m_lance, 20_MHz_XTAL / 2);
	m_lance->intr_out().set([this] (int state) { m_board->io_irq_w(IRQ_LANCE, !state); });
	m_lance->dma_in().set(FUNC(solbourne_state::lance_dma_r));
	m_lance->dma_out().set(FUNC(solbourne_state::lance_dma_w));

	SOLBOURNE_KBD(config, m_kbd);
	m_kbd->out_clock_cb().set([this] (int state) { m_kbd_clock = state; update_kbd(); });
	m_kbd->out_data_cb().set(
			[this] (int state)
			{
				// the acknowledge ends the transmission
				if (state && !m_kbd_data && m_kbd_clock)
					m_kbd_transmit = false;
				m_kbd_data = state;
				update_kbd();
			});

	rs232_port_device &mouse(RS232_PORT(config, "mouse", default_rs232_devices, "msystems_mouse"));
	mouse.rxd_handler().set(m_scc[1], FUNC(z80scc_device::rxa_w));

	rs232_port_device &ttya(RS232_PORT(config, "ttya", default_rs232_devices, nullptr));
	ttya.rxd_handler().set(m_scc[0], FUNC(z80scc_device::rxa_w));
	ttya.cts_handler().set(m_scc[0], FUNC(z80scc_device::ctsa_w));
	ttya.dcd_handler().set(m_scc[0], FUNC(z80scc_device::dcda_w));

	rs232_port_device &ttyb(RS232_PORT(config, "ttyb", default_rs232_devices, nullptr));
	ttyb.rxd_handler().set(m_scc[0], FUNC(z80scc_device::rxb_w));
	ttyb.cts_handler().set(m_scc[0], FUNC(z80scc_device::ctsb_w));
	ttyb.dcd_handler().set(m_scc[0], FUNC(z80scc_device::dcdb_w));

	SCREEN(config, m_screen);
	m_screen->set_raw(200_MHz_XTAL / 2, 1600, 0, 1152, 947, 0, 900); // total size is a guess
	m_screen->set_screen_update(FUNC(solbourne_state::screen_update));
	m_screen->screen_vblank().set(FUNC(solbourne_state::vblank_w));
}

ROM_START( sols5e )
	ROM_REGION32_BE( 0x80000, "maincpu", 0 )
	ROM_DEFAULT_BIOS("v36b")
	ROM_SYSTEM_BIOS(0, "v34", "Version 3.4")
	ROMX_LOAD( "s5e_3.4_8e36_00.bin", 0x000000, 0x020000, CRC(bc44765a) SHA1(3727af2e683d7cdd4c65865268c689533758c6bb), ROM_SKIP(3) | ROM_BIOS(0) )
	ROMX_LOAD( "s5e_3.4_6d2e_01.bin", 0x000001, 0x020000, CRC(9c1f95ab) SHA1(73d416ba50c2b448b6e69cd30909d6dfe46f9265), ROM_SKIP(3) | ROM_BIOS(0) )
	ROMX_LOAD( "s5e_3.4_eaa8_02.bin", 0x000002, 0x020000, CRC(4b6ee28a) SHA1(c7d5d588a0bec7fc996daef6a76151bf763b5f1c), ROM_SKIP(3) | ROM_BIOS(0) )
	ROMX_LOAD( "s5e_3.4_3a44_03.bin", 0x000003, 0x020000, CRC(cb5dc0ca) SHA1(7fd94f26a9aa605b8ca6a444a131e8011b681d1b), ROM_SKIP(3) | ROM_BIOS(0) )
	ROM_SYSTEM_BIOS(1, "v35", "Version 3.5")
	ROMX_LOAD( "s5e_3.5_8e0a_00.bin", 0x000000, 0x020000, CRC(60e7c977) SHA1(ac9e3219b6e190cfe912b751cbfe835adf045ab9), ROM_SKIP(3) | ROM_BIOS(1) )
	ROMX_LOAD( "s5e_3.5_2306_01.bin", 0x000001, 0x020000, CRC(935f2d7f) SHA1(5b302701c6bfd7d0156120d474ba1e6df74bdee4), ROM_SKIP(3) | ROM_BIOS(1) )
	ROMX_LOAD( "s5e_3.5_a5aa_02.bin", 0x000002, 0x020000, CRC(b381cfdd) SHA1(90e91aaaff76f8ffcca692aa20750c2afd7c3c93), ROM_SKIP(3) | ROM_BIOS(1) )
	ROMX_LOAD( "s5e_3.5_93bc_03.bin", 0x000003, 0x020000, CRC(ec92be58) SHA1(e645d1573bc9e5b34707d1556df4edf43632b09e), ROM_SKIP(3) | ROM_BIOS(1) )
	ROM_SYSTEM_BIOS(2, "v36b", "Version 3.6b")
	ROMX_LOAD( "s5e_3.6b_45aa_00.bin", 0x000000, 0x020000, CRC(52315d71) SHA1(4e6cdfadd1c8a1dd39f6e1b9e09a90f1d9e6b54c), ROM_SKIP(3) | ROM_BIOS(2) )
	ROMX_LOAD( "s5e_3.6b_fdd0_01.bin", 0x000001, 0x020000, CRC(454e8e62) SHA1(dba27acd4abd5e9873dacfaff982c59175de34f6), ROM_SKIP(3) | ROM_BIOS(2) )
	ROMX_LOAD( "s5e_3.6b_623a_02.bin", 0x000002, 0x020000, CRC(56c582fb) SHA1(367b2a9bedf5e5fc7a2aa1f7a05e8c1101b09dd7), ROM_SKIP(3) | ROM_BIOS(2) )
	ROMX_LOAD( "s5e_3.6b_d732_03.bin", 0x000003, 0x020000, CRC(bb6ce8d6) SHA1(6d83e28f9ebac794ad05f47bdd578ef9c1e07de8), ROM_SKIP(3) | ROM_BIOS(2) )

	ROM_REGION( 0x800, "eeprom", 0 )
	ROM_LOAD( "10454id.bin",  0x000000, 0x000800, CRC(c94b3371) SHA1(9ef9792ffe26302965023041a969d57749d101f7) ) // Series5E/900

	ROM_REGION( 0x1800, "others", 0 )
	ROM_LOAD( "channel_exp_2816.bin", 0x000000, 0x000800, CRC(f9ac0bc6) SHA1(685c2425f58e3c861df4f9f37f39bae343567e13) ) // KBus Multi-Channel Accelerator Board
	ROM_LOAD( "10812id.bin",  0x000800, 0x000800, CRC(07645046) SHA1(673b0be54daf0b890580c8244926835ed323a270) ) // another system board
	ROM_LOAD( "30341id.bin",  0x001000, 0x000800, CRC(cdf8cffe) SHA1(725279d995100a37c8a01edfdb3af71332a55c89) ) // system board from a Series6/604
ROM_END

} // anonymous namespace


COMP( 1990, sols5e, 0, 0, solbourne, solbourne, solbourne_state, empty_init, "Solbourne Computer Inc", "Series 5E Computer Workstation", MACHINE_NO_SOUND_HW )
