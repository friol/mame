// license:GPL-2.0+
// copyright-holders:Dirk Best, R. Belmont, friol
/***************************************************************************

    AT&T UNIX PC series (7300 and 3B1)

    68010 machine built by Convergent Technologies. Runs a port of UNIX
    System V with demand paged virtual memory.

    Memory map (all of it is only accessible in supervisor mode, except for
    080000-3fffff):

    000000-3fffff  Virtual memory, 1024 pages of 4 KB (or ROM after reset)
    400000-4007ff  Page map
    410000         General status register
    420000-427fff  Bitmap
    430000/440000  Bus status registers
    450000         Telephony status
    460000/4d0000  Disk DMA count and address
    470000/4f0000  Printer status and data
    480000/e30000  Real-time clock
    490000         Telephony control
    4a0000         Miscellaneous control
    4b0000         Baud rate generator, dialer
    4c0000         Clear status
    4e0000         Disk control
    800000-803fff  Boot ROM
    c00000-dfffff  Expansion slots
    e00000         Hard disk controller
    e10000         Floppy controller
    e20000         Miscellaneous control 2 (P5.1 and later)
    e40000         General control
    e50000         Serial controller (channel A = RS-232, B = modem)
    e60000         Modem
    e70000         Keyboard controller

    Hard disk images must be CHDs with the geometry given in the volume
    header (big endian words at offset 0x0e: cylinders, heads, sectors), e.g.
    chdman createhd -i disk.img -o disk.chd -chs 1400,16,17 -ss 512

    TODO:
    - The P5.1 logic board uses a WD2010, here it's a WD1010 with one more
      cylinder bit. Its extra commands (ECC) are missing.
    - Modem and telephone lines
    - Expansion slots
    - Memory parity errors
    - Second hard disk
    - Dialer outputs square waves instead of sine waves

    References:
    - AT&T UNIX PC Reference Manual, 999-300-189IS (1986)
    - FreeBee emulator, https://github.com/philpem/freebee

***************************************************************************/


#include "emu.h"

#include "unixpc_kbd.h"

#include "bus/centronics/ctronics.h"
#include "bus/rs232/rs232.h"
#include "cpu/m68000/m68010.h"
#include "imagedev/floppy.h"
#include "imagedev/harddriv.h"
#include "machine/6850acia.h"
#include "machine/74259.h"
#include "machine/bankdev.h"
#include "machine/clock.h"
#include "machine/input_merger.h"
#include "machine/output_latch.h"
#include "machine/ram.h"
#include "machine/tc8250.h"
#include "machine/wd1010.h"
#include "machine/wd_fdc.h"
#include "machine/z80sio.h"
#include "sound/beep.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"

#include "unixpc.lh"

#define LOG_MMU  (1U << 1)
#define LOG_DMA  (1U << 2)
#define LOG_TEL  (1U << 3)

#define VERBOSE (0)
#include "logmacro.h"


/***************************************************************************
    DRIVER STATE
***************************************************************************/

namespace {

class unixpc_state : public driver_device
{
public:
	unixpc_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_iospace(*this, "iospace"),
		m_gcr(*this, "gcr"),
		m_tcr(*this, "tcr"),
		m_mreg(*this, "mreg"),
		m_int02(*this, "int02"),
		m_ram(*this, RAM_TAG),
		m_rtc(*this, "rtc"),
		m_mpsc(*this, "mpsc"),
		m_baudgen(*this, "baudgen"),
		m_wd2797(*this, "wd2797"),
		m_floppy(*this, "wd2797:0"),
		m_hdc(*this, "hdc"),
		m_hdr0(*this, "hdc:0"),
		m_printlatch(*this, "printlatch"),
		m_beep(*this, "beep%u", 0U),
		m_ramromview(*this, "ramromview"),
		m_mapram(*this, "mapram"),
		m_videoram(*this, "videoram")
	{ }

	void unixpc(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	// page status bits in the map
	enum : uint16_t
	{
		PAGE_ACCESSED = 0x4000, // with PAGE_PRESENT: written to
		PAGE_PRESENT  = 0x2000, // on its own: not accessed yet
		PAGE_STATUS   = PAGE_ACCESSED | PAGE_PRESENT,
		PAGE_WRITE    = 0x8000,
		PAGE_NUMBER   = 0x03ff
	};

	// general status register, all but bits 13 and 14 inactive
	static constexpr uint16_t GSR_READ = 0x4000;
	static constexpr uint16_t GSR_NPC  = 0x2000; // non processor cycle
	static constexpr uint16_t GSR_PF   = 0x1000; // page fault, active low
	static constexpr uint16_t GSR_UIE  = 0x0100; // user i/o error, active low

	void unixpc_mem(address_map &map) ATTR_COLD;
	void io_mem(address_map &map) ATTR_COLD;

	// memory management
	bool user_mode() { return !BIT(m_maincpu->get_fc(), 2); }
	void latch_status(offs_t address, uint16_t gsr, uint16_t bsr);
	void bus_error(offs_t address, bool read, uint16_t mem_mask, uint16_t gsr, bool mmu_error);
	void update_page(offs_t address, bool read);
	uint16_t phys_r(offs_t address);
	void phys_w(offs_t address, uint16_t data, uint16_t mem_mask);
	offs_t map_address(offs_t address) { return (offs_t(m_mapram[address >> 12] & PAGE_NUMBER) << 12) | (address & 0xfff); }

	uint16_t ram_mmu_r(offs_t offset, uint16_t mem_mask);
	void ram_mmu_w(offs_t offset, uint16_t data, uint16_t mem_mask);
	uint16_t io_r(offs_t offset, uint16_t mem_mask);
	void io_w(offs_t offset, uint16_t data, uint16_t mem_mask);

	// system registers
	void gcr_w(offs_t offset, uint16_t data);
	void mcr2_w(uint16_t data);
	void romlmap_w(int state);
	void error_enable_w(int state);
	void parity_enable_w(int state);
	void reverse_video_w(int state);
	void clrsint_w(int state);
	void vblank_w(int state);
	uint16_t gsr_r();
	uint16_t bsr0_r();
	uint16_t bsr1_r();
	uint16_t csr_r();
	void csr_w(uint16_t data);

	void rtc_w(uint16_t data);
	void tcr_w(offs_t offset, uint16_t data);
	uint16_t tsr_r();
	uint8_t modem_r(offs_t offset);
	void modem_w(offs_t offset, uint8_t data);
	void baud_dialer_w(offs_t offset, uint16_t data);

	uint16_t line_printer_r();
	void line_printer_w(uint8_t data);
	void printer_ack_w(int state);

	// disks
	void disk_control_w(uint8_t data);
	void hdc_w(offs_t offset, uint8_t data);
	void update_head();
	void wd2797_intrq_w(int state);
	void wd2797_drq_w(int state);
	void wd1010_intrq_w(int state);
	void wd1010_bdrq_w(int state);
	void wd1010_bcr_w(int state);
	uint8_t wd1010_data_r();
	void wd1010_data_w(uint8_t data);

	// disk dma
	uint16_t dma_count_r();
	void dma_count_w(uint16_t data);
	void dma_address_w(offs_t offset, uint16_t data);
	bool dma_active() const { return m_dma_enable && !m_dma_done; }
	bool dma_check();
	uint16_t dma_word_r();
	void dma_word_w(uint16_t data);
	void dma_floppy();
	void dma_harddisk();
	TIMER_CALLBACK_MEMBER(dma_tick);

	uint32_t screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);

	required_device<m68010_device> m_maincpu;
	required_device<address_map_bank_device> m_iospace;
	required_device<ls259_device> m_gcr;
	required_device<ls259_device> m_tcr;
	required_device<output_latch_device> m_mreg;
	required_device<input_merger_device> m_int02;
	required_device<ram_device> m_ram;
	required_device<tc8250_device> m_rtc;
	required_device<upd7201_device> m_mpsc;
	required_device<clock_device> m_baudgen;
	required_device<wd2797_device> m_wd2797;
	required_device<floppy_connector> m_floppy;
	required_device<wd1010_device> m_hdc;
	required_device<harddisk_image_device> m_hdr0;
	required_device<output_latch_device> m_printlatch;
	required_device_array<beep_device, 2> m_beep;
	memory_view m_ramromview;

	required_shared_ptr<uint16_t> m_mapram;
	required_shared_ptr<uint16_t> m_videoram;

	emu_timer *m_dma_timer = nullptr;

	uint16_t *m_ramptr = nullptr;
	uint32_t m_base_size = 0;
	uint32_t m_exp_size = 0;

	bool m_error_enable = false;
	bool m_parity_enable = false;
	bool m_reverse_video = false;
	bool m_error_latched = false;
	uint16_t m_gsr = 0;
	uint16_t m_bsr0 = 0;
	uint16_t m_bsr1 = 0;
	int m_clrsint = 0;
	uint8_t m_mcr2 = 0;
	uint16_t m_dialer = 0;

	uint32_t m_dma_address = 0;
	uint16_t m_dma_count = 0;
	bool m_dma_enable = false;
	bool m_dma_done = false;
	bool m_dma_disk_write = false;

	uint8_t m_disk_control = 0;
	int m_fdc_intrq = 0;
	int m_fdc_drq = 0;
	bool m_fdc_low_byte = false;
	uint16_t m_fdc_word = 0;
	int m_hdc_intrq = 0;
	bool m_hdc_bdrq = false;
	uint8_t m_hdc_buffer[512]{};
	uint16_t m_hdc_index = 0;

	int m_printer_ack = 1;
	int m_printer_int = 0;
	uint8_t m_printer_status = 0;
};


/***************************************************************************
    MEMORY MANAGEMENT
***************************************************************************/

void unixpc_state::latch_status(offs_t address, uint16_t gsr, uint16_t bsr)
{
	// the first error is held until the status registers are cleared
	if (m_error_latched)
		return;

	m_error_latched = true;
	m_gsr = gsr;
	m_bsr0 = bsr | (address >> 16);
	m_bsr1 = address & 0xffff;
}

void unixpc_state::bus_error(offs_t address, bool read, uint16_t mem_mask, uint16_t gsr, bool mmu_error)
{
	if (machine().side_effects_disabled())
		return;

	// the high byte is at the even address
	if (!ACCESSING_BITS_8_15)
		address |= 1;

	uint16_t bsr = mmu_error ? 0x7c00 : 0xfc00;
	if (!ACCESSING_BITS_8_15)
		bsr |= 0x0200;
	if (!ACCESSING_BITS_0_7)
		bsr |= 0x0100;

	LOGMASKED(LOG_MMU, "%s: bus error, %s %06x, fc %d, gsr %04x\n", machine().describe_context(),
			read ? "read" : "write", address, m_maincpu->get_fc(), gsr);

	latch_status(address, gsr | (read ? GSR_READ : 0), bsr);

	if (m_error_enable)
		m_maincpu->set_buserror_details(address, read, m_maincpu->get_fc(), true);
}

void unixpc_state::update_page(offs_t address, bool read)
{
	uint16_t &page = m_mapram[address >> 12];

	if (!read)
		page |= PAGE_STATUS;
	else if ((page & PAGE_STATUS) == PAGE_PRESENT)
		page = (page & ~PAGE_STATUS) | PAGE_ACCESSED;
}

uint16_t unixpc_state::phys_r(offs_t address)
{
	// memory on the logic board repeats
	if (address < 0x200000)
		return m_ramptr[(address & (m_base_size - 1)) >> 1];
	else if (address - 0x200000 < m_exp_size)
		return m_ramptr[address >> 1];
	else
		return 0xffff;
}

void unixpc_state::phys_w(offs_t address, uint16_t data, uint16_t mem_mask)
{
	if (address < 0x200000 ? address < m_base_size : (address - 0x200000) < m_exp_size)
		COMBINE_DATA(&m_ramptr[address >> 1]);
}

uint16_t unixpc_state::ram_mmu_r(offs_t offset, uint16_t mem_mask)
{
	offs_t const address = offset << 1;

	if (!(m_mapram[address >> 12] & PAGE_STATUS))
	{
		bus_error(address, true, mem_mask, 0x00ff | GSR_UIE, true);
		return 0xffff;
	}

	// the first 512 KB belong to the kernel
	if (address < 0x080000 && user_mode())
	{
		bus_error(address, true, mem_mask, 0x00ff | GSR_PF | GSR_UIE, true);
		return 0xffff;
	}

	if (!machine().side_effects_disabled())
		update_page(address, true);

	return phys_r(map_address(address));
}

void unixpc_state::ram_mmu_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	offs_t const address = offset << 1;

	uint16_t const page = m_mapram[address >> 12];

	if (!(page & PAGE_STATUS))
	{
		bus_error(address, false, mem_mask, 0x00ff | GSR_UIE, true);
		return;
	}

	if ((address < 0x080000 || !(page & PAGE_WRITE)) && user_mode())
	{
		bus_error(address, false, mem_mask, 0x00ff | GSR_PF | GSR_UIE, true);
		return;
	}

	if (!machine().side_effects_disabled())
		update_page(address, false);

	phys_w(map_address(address), data, mem_mask);
}

uint16_t unixpc_state::io_r(offs_t offset, uint16_t mem_mask)
{
	if (user_mode())
	{
		bus_error(0x400000 | (offset << 1), true, mem_mask, 0x00ff | GSR_PF, false);
		return 0xffff;
	}

	return m_iospace->read16(offset, mem_mask);
}

void unixpc_state::io_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (user_mode())
	{
		bus_error(0x400000 | (offset << 1), false, mem_mask, 0x00ff | GSR_PF, false);
		return;
	}

	m_iospace->write16(offset, data, mem_mask);
}


/***************************************************************************
    MACHINE EMULATION
***************************************************************************/

void unixpc_state::machine_start()
{
	m_ramptr = m_ram->pointer<uint16_t>();
	m_base_size = std::min<uint32_t>(m_ram->size(), 0x200000);
	m_exp_size = m_ram->size() - m_base_size;

	// the 68010 can restart instructions after a bus error
	m_maincpu->set_emmu_enable(true);

	m_dma_timer = timer_alloc(FUNC(unixpc_state::dma_tick), this);

	save_item(NAME(m_error_enable));
	save_item(NAME(m_parity_enable));
	save_item(NAME(m_reverse_video));
	save_item(NAME(m_error_latched));
	save_item(NAME(m_gsr));
	save_item(NAME(m_bsr0));
	save_item(NAME(m_bsr1));
	save_item(NAME(m_clrsint));
	save_item(NAME(m_mcr2));
	save_item(NAME(m_dialer));
	save_item(NAME(m_dma_address));
	save_item(NAME(m_dma_count));
	save_item(NAME(m_dma_enable));
	save_item(NAME(m_dma_done));
	save_item(NAME(m_dma_disk_write));
	save_item(NAME(m_disk_control));
	save_item(NAME(m_fdc_intrq));
	save_item(NAME(m_fdc_drq));
	save_item(NAME(m_fdc_low_byte));
	save_item(NAME(m_fdc_word));
	save_item(NAME(m_hdc_intrq));
	save_item(NAME(m_hdc_bdrq));
	save_item(NAME(m_hdc_buffer));
	save_item(NAME(m_hdc_index));
	save_item(NAME(m_printer_ack));
	save_item(NAME(m_printer_int));
	save_item(NAME(m_printer_status));
}

void unixpc_state::machine_reset()
{
	m_ramromview.select(0);
	m_error_latched = false;
	m_dma_enable = false;
	m_dma_done = false;
	m_fdc_low_byte = false;
	m_mcr2 = 0;

	m_mreg->write(0);
	disk_control_w(0);

	for (auto &beep : m_beep)
		beep->set_state(0);
}

void unixpc_state::gcr_w(offs_t offset, uint16_t data)
{
	m_gcr->write_bit(offset >> 11, BIT(data, 15));
}

void unixpc_state::romlmap_w(int state)
{
	m_ramromview.select(state ? 1 : 0);
}

void unixpc_state::error_enable_w(int state)
{
	m_error_enable = state;
}

void unixpc_state::parity_enable_w(int state)
{
	m_parity_enable = state;
}

void unixpc_state::reverse_video_w(int state)
{
	m_reverse_video = state;
}

void unixpc_state::mcr2_w(uint16_t data)
{
	// 4  feedback to the telephony status register, identifies the P5.1 PAL
	// 1  second hard disk select
	// 0  hard disk head select bit 3
	m_mcr2 = data & 0xff;
	update_head();
}

void unixpc_state::vblank_w(int state)
{
	if (state && m_clrsint)
		m_maincpu->set_input_line(M68K_IRQ_6, ASSERT_LINE);
}

void unixpc_state::clrsint_w(int state)
{
	m_clrsint = state;

	if (!state)
		m_maincpu->set_input_line(M68K_IRQ_6, CLEAR_LINE);
}

uint16_t unixpc_state::gsr_r()
{
	uint16_t data = m_error_latched ? m_gsr : (0x00ff | GSR_READ | GSR_PF | GSR_UIE);

	// parity enable also shows up in bit 15 on later boards
	if (m_parity_enable)
		data |= 0x8400;

	if (m_printer_int)
		data |= 0x0200;

	return data;
}

uint16_t unixpc_state::bsr0_r()
{
	return m_error_latched ? m_bsr0 : (m_bsr0 | 0x8000);
}

uint16_t unixpc_state::bsr1_r()
{
	return m_bsr1;
}

uint16_t unixpc_state::csr_r()
{
	if (!machine().side_effects_disabled())
		csr_w(0);

	return 0xffff;
}

void unixpc_state::csr_w(uint16_t data)
{
	m_error_latched = false;
	m_maincpu->set_input_line(M68K_IRQ_7, CLEAR_LINE);
}

void unixpc_state::rtc_w(uint16_t data)
{
	m_rtc->data_w(BIT(data, 8, 4));
	m_rtc->ale_w(BIT(data, 14));
	m_rtc->wr_w(BIT(data, 13));
	m_rtc->ce_w(BIT(data, 15));
}


/***************************************************************************
    TELEPHONY
***************************************************************************/

void unixpc_state::tcr_w(offs_t offset, uint16_t data)
{
	LOGMASKED(LOG_TEL, "Telephony control %d = %d\n", offset >> 11, BIT(data, 14));
	m_tcr->write_bit(offset >> 11, BIT(data, 14));
}

uint16_t unixpc_state::tsr_r()
{
	// 4  feedback from mcr2
	// 3  message waiting
	// 2  line 2 ring (active low)
	// 1  line 1 ring (active low)
	// 0  handset off hook (active low)
	return 0x0f | (m_mcr2 & 0x10);
}

uint8_t unixpc_state::modem_r(offs_t offset)
{
	switch (offset >> 11)
	{
	case 0x2: // modem status
		return 0xff; // not present

	case 0x3: // lamps and relays
	case 0xa: // transceiver status
		return 0x00;
	}

	return 0xff;
}

void unixpc_state::modem_w(offs_t offset, uint8_t data)
{
	LOGMASKED(LOG_TEL, "Modem register %x = %02x\n", offset >> 11, data);
}

void unixpc_state::baud_dialer_w(offs_t offset, uint16_t data)
{
	// the data is taken from the address bus
	uint8_t const value = offset & 0xff;

	switch (BIT(offset, 9, 2))
	{
	case 0: // rs-232 baud rate generator
		m_baudgen->set_period(value ? attotime::from_hz(19.6608_MHz_XTAL / 16) * (4 * value) : attotime::never);
		break;

	case 1: // dialer, low byte
		m_dialer = (m_dialer & 0xff00) | value;
		break;

	case 2: // dialer, high byte
		m_dialer = (m_dialer & 0x00ff) | (value << 8);
		LOGMASKED(LOG_TEL, "Dialer = %04x\n", m_dialer);

		// the two frequencies used for the keys of a telephone
		static constexpr int ROW_FREQ[4] = { 697, 770, 852, 941 };
		static constexpr int COLUMN_FREQ[4] = { 1209, 1477, 1336, 1336 };

		// bit 9 connects the speaker
		bool const enable = (m_dialer & 0x00ff) && BIT(m_dialer, 9);
		m_beep[0]->set_clock(ROW_FREQ[BIT(m_dialer, 0, 2)]);
		m_beep[1]->set_clock(COLUMN_FREQ[BIT(m_dialer, 2, 2)]);
		m_beep[0]->set_state(enable);
		m_beep[1]->set_state(enable);
		break;
	}
}


/***************************************************************************
    PRINTER
***************************************************************************/

uint16_t unixpc_state::line_printer_r()
{
	// 7  busy
	// 6  selected
	// 5  no paper
	// 4  error (active low)
	// 3  floppy interrupt
	// 2  hard disk interrupt
	// 1  parity error (active low)
	// 0  dial tone (active low)
	return m_printer_status | (m_fdc_intrq << 3) | (m_hdc_intrq << 2) | 0x03;
}

void unixpc_state::line_printer_w(uint8_t data)
{
	m_printer_int = 0;
	m_int02->in_w<2>(0);
	m_printlatch->write(data);
}

void unixpc_state::printer_ack_w(int state)
{
	if (state && !m_printer_ack)
	{
		m_printer_int = 1;
		m_int02->in_w<2>(1);
	}

	m_printer_ack = state;
}


/***************************************************************************
    DISK DMA
***************************************************************************/

uint16_t unixpc_state::dma_count_r()
{
	// bit 15 = no over- or underrun
	return 0xc000 | m_dma_count;
}

void unixpc_state::dma_count_w(uint16_t data)
{
	LOGMASKED(LOG_DMA, "DMA %s, address %06x, count %04x\n", BIT(data, 15) ? "on" : "off", m_dma_address, data & 0x3fff);

	// enabling dma causes a dummy cycle, which counts
	m_dma_enable = BIT(data, 15);
	m_dma_count = data & 0x3fff;
	m_dma_done = m_dma_count == 0x3fff;
	if (!m_dma_done)
		m_dma_count++;
	m_fdc_low_byte = false;

	m_dma_timer->adjust(attotime::zero);
}

void unixpc_state::dma_address_w(offs_t offset, uint16_t data)
{
	// the data is taken from the address bus
	if (BIT(offset, 13))
		m_dma_address = (m_dma_address & 0x0001fe) | (BIT(offset, 0, 13) << 9);
	else
		m_dma_address = (m_dma_address & 0x3ffe00) | (BIT(offset, 0, 8) << 1);
}

bool unixpc_state::dma_check()
{
	if (m_mapram[m_dma_address >> 12] & PAGE_STATUS)
		return true;

	// page fault, the cycle is completed but the word is lost
	if (!m_error_latched)
	{
		LOGMASKED(LOG_DMA, "DMA page fault at %06x\n", m_dma_address);
		latch_status(m_dma_address, 0x00ff | GSR_NPC | GSR_UIE | (m_dma_disk_write ? GSR_READ : 0), 0x3c00);

		if (m_error_enable)
			m_maincpu->set_input_line(M68K_IRQ_7, ASSERT_LINE);
	}

	return false;
}

uint16_t unixpc_state::dma_word_r()
{
	uint16_t data = 0xffff;
	if (dma_check())
	{
		update_page(m_dma_address, true);
		data = phys_r(map_address(m_dma_address));
	}

	m_dma_address = (m_dma_address + 2) & 0x3ffffe;
	if (m_dma_count == 0x3fff)
		m_dma_done = true;
	else
		m_dma_count++;

	return data;
}

void unixpc_state::dma_word_w(uint16_t data)
{
	if (dma_check())
	{
		update_page(m_dma_address, false);
		phys_w(map_address(m_dma_address), data, 0xffff);
	}

	m_dma_address = (m_dma_address + 2) & 0x3ffffe;
	if (m_dma_count == 0x3fff)
		m_dma_done = true;
	else
		m_dma_count++;
}

TIMER_CALLBACK_MEMBER(unixpc_state::dma_tick)
{
	dma_floppy();
	dma_harddisk();
}

void unixpc_state::dma_floppy()
{
	while (m_fdc_drq && (dma_active() || m_fdc_low_byte))
	{
		if (m_dma_disk_write)
		{
			if (!m_fdc_low_byte)
				m_fdc_word = dma_word_r();
			m_fdc_low_byte = !m_fdc_low_byte;
			m_wd2797->data_w(m_fdc_low_byte ? m_fdc_word >> 8 : m_fdc_word & 0xff);
		}
		else
		{
			m_fdc_word = (m_fdc_word << 8) | m_wd2797->data_r();
			m_fdc_low_byte = !m_fdc_low_byte;
			if (!m_fdc_low_byte)
				dma_word_w(m_fdc_word);
		}
	}
}

void unixpc_state::dma_harddisk()
{
	if (!m_hdc_bdrq)
		return;

	while (m_hdc_index < 512 && dma_active())
	{
		if (m_dma_disk_write)
		{
			uint16_t const data = dma_word_r();
			m_hdc_buffer[m_hdc_index++] = data >> 8;
			m_hdc_buffer[m_hdc_index++] = data & 0xff;
		}
		else
		{
			uint16_t const data = (m_hdc_buffer[m_hdc_index] << 8) | m_hdc_buffer[m_hdc_index + 1];
			m_hdc_index += 2;
			dma_word_w(data);
		}
	}

	// the controller is never held up, even if there was no dma
	m_hdc_bdrq = false;
	m_hdc->brdy_w(1);
}


/***************************************************************************
    DISKS
***************************************************************************/

void unixpc_state::update_head()
{
	m_hdc->head_w((BIT(m_mcr2, 0) << 3) | BIT(m_disk_control, 0, 3));
	m_hdc->drdy_w(BIT(m_disk_control, 3) && !BIT(m_mcr2, 1) && m_hdr0->exists());
}

void unixpc_state::disk_control_w(uint8_t data)
{
	// 7  floppy controller reset (active low)
	// 6  floppy select
	// 5  floppy motor
	// 4  hard disk controller reset (active low)
	// 3  hard disk select
	// 2  hard disk head select
	// 1  "
	// 0  "
	m_disk_control = data;

	update_head();

	m_hdc->mr_w(!BIT(data, 4));

	floppy_image_device *const floppy = m_floppy->get_device();
	if (floppy)
		floppy->mon_w(!BIT(data, 5));

	m_wd2797->set_floppy(BIT(data, 6) ? floppy : nullptr);
	m_wd2797->mr_w(BIT(data, 7));
}

void unixpc_state::wd2797_intrq_w(int state)
{
	m_fdc_intrq = state;
	m_int02->in_w<1>(state);
}

void unixpc_state::wd2797_drq_w(int state)
{
	m_fdc_drq = state;

	if (state)
		m_dma_timer->adjust(attotime::zero);
}

void unixpc_state::hdc_w(offs_t offset, uint8_t data)
{
	// UNIX puts bit 3 of the head number into bit 5 of the sector number, also when it
	// formats the disk. Images only hold the sectors in physical order.
	if (offset == 3)
		data &= 0x1f;

	// The P5.1 board has a WD2010, which UNIX tells from a WD1010 by the third bit of this register
	if (offset == 5)
		data &= 0x07;

	m_hdc->write(offset, data);
}

void unixpc_state::wd1010_intrq_w(int state)
{
	m_hdc_intrq = state;
	m_int02->in_w<0>(state);
}

void unixpc_state::wd1010_bdrq_w(int state)
{
	m_hdc_bdrq = state;

	if (state)
	{
		// one word per microsecond
		m_hdc->brdy_w(0);
		m_hdc_index = 0;
		m_dma_timer->adjust(attotime::from_usec(256));
	}
}

void unixpc_state::wd1010_bcr_w(int state)
{
	if (state)
		m_hdc_index = 0;
}

uint8_t unixpc_state::wd1010_data_r()
{
	uint8_t const data = m_hdc_buffer[m_hdc_index];
	m_hdc_index = (m_hdc_index + 1) % 512;

	// the buffer has to be filled again for the next sector
	if (m_hdc_index == 0)
		m_hdc->brdy_w(0);

	return data;
}

void unixpc_state::wd1010_data_w(uint8_t data)
{
	m_hdc_buffer[m_hdc_index] = data;
	m_hdc_index = (m_hdc_index + 1) % 512;
}


/***************************************************************************
    VIDEO
***************************************************************************/

uint32_t unixpc_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	for (int y = cliprect.min_y; y <= cliprect.max_y; y++)
	{
		uint16_t *dest = &bitmap.pix(y);

		for (int x = 0; x < 720 / 16; x++)
		{
			uint16_t const data = m_videoram[y * (720 / 16) + x] ^ (m_reverse_video ? 0xffff : 0x0000);

			for (int b = 0; b < 16; b++)
				*dest++ = BIT(data, b);
		}
	}

	return 0;
}


/***************************************************************************
    ADDRESS MAPS
***************************************************************************/

void unixpc_state::unixpc_mem(address_map &map)
{
	map(0x000000, 0x3fffff).view(m_ramromview);
	m_ramromview[0](0x000000, 0x003fff).mirror(0x3fc000).rom().region("bootrom", 0);
	m_ramromview[1](0x000000, 0x3fffff).rw(FUNC(unixpc_state::ram_mmu_r), FUNC(unixpc_state::ram_mmu_w));
	map(0x400000, 0xffffff).rw(FUNC(unixpc_state::io_r), FUNC(unixpc_state::io_w));
}

void unixpc_state::io_mem(address_map &map)
{
	// 000000 here is 400000 for the cpu
	map.unmap_value_high();
	map(0x000000, 0x0007ff).mirror(0x00f800).ram().share(m_mapram);
	map(0x010000, 0x010001).r(FUNC(unixpc_state::gsr_r));
	map(0x020000, 0x027fff).mirror(0x008000).ram().share(m_videoram);
	map(0x030000, 0x030001).r(FUNC(unixpc_state::bsr0_r));
	map(0x040000, 0x040001).r(FUNC(unixpc_state::bsr1_r));
	map(0x050000, 0x050001).r(FUNC(unixpc_state::tsr_r));
	map(0x060000, 0x060001).rw(FUNC(unixpc_state::dma_count_r), FUNC(unixpc_state::dma_count_w));
	map(0x070000, 0x070001).r(FUNC(unixpc_state::line_printer_r));
	map(0x080000, 0x080001).w(FUNC(unixpc_state::rtc_w));
	map(0x090000, 0x097fff).mirror(0x008000).w(FUNC(unixpc_state::tcr_w));
	map(0x0a0000, 0x0a0000).w(m_mreg, FUNC(output_latch_device::write));
	map(0x0b0000, 0x0b0fff).mirror(0x00f000).w(FUNC(unixpc_state::baud_dialer_w));
	map(0x0c0000, 0x0c0001).rw(FUNC(unixpc_state::csr_r), FUNC(unixpc_state::csr_w));
	map(0x0d0000, 0x0d7fff).mirror(0x008000).w(FUNC(unixpc_state::dma_address_w));
	map(0x0e0001, 0x0e0001).w(FUNC(unixpc_state::disk_control_w)).cswidth(16);
	map(0x0f0001, 0x0f0001).w(FUNC(unixpc_state::line_printer_w));
	map(0x400000, 0x403fff).mirror(0x3fc000).rom().region("bootrom", 0);
	map(0xa00000, 0xa0000f).r(m_hdc, FUNC(wd1010_device::read)).w(FUNC(unixpc_state::hdc_w)).umask16(0x00ff);
	map(0xa10000, 0xa10007).rw(m_wd2797, FUNC(wd_fdc_device_base::read), FUNC(wd_fdc_device_base::write)).umask16(0x00ff);
	map(0xa20000, 0xa20001).w(FUNC(unixpc_state::mcr2_w));
	map(0xa30001, 0xa30001).r(m_rtc, FUNC(tc8250_device::data_r));
	map(0xa40000, 0xa47fff).mirror(0x008000).w(FUNC(unixpc_state::gcr_w));
	map(0xa50000, 0xa50007).rw(m_mpsc, FUNC(upd7201_device::cd_ba_r), FUNC(upd7201_device::cd_ba_w)).umask16(0x00ff);
	map(0xa60000, 0xa6ffff).rw(FUNC(unixpc_state::modem_r), FUNC(unixpc_state::modem_w)).umask16(0x00ff);
	map(0xa70000, 0xa70003).rw("kbc", FUNC(acia6850_device::read), FUNC(acia6850_device::write)).umask16(0xff00);
}


/***************************************************************************
    MACHINE DRIVERS
***************************************************************************/

static void unixpc_floppies(device_slot_interface &device)
{
	device.option_add("525dd", FLOPPY_525_DD);
}

void unixpc_state::unixpc(machine_config &config)
{
	// basic machine hardware
	M68010(config, m_maincpu, 40_MHz_XTAL / 4);
	m_maincpu->set_addrmap(AS_PROGRAM, &unixpc_state::unixpc_mem);

	ADDRESS_MAP_BANK(config, m_iospace).set_map(&unixpc_state::io_mem).set_options(ENDIANNESS_BIG, 16, 24);

	LS259(config, m_gcr); // 7K
	m_gcr->q_out_cb<0>().set(FUNC(unixpc_state::error_enable_w));
	m_gcr->q_out_cb<1>().set(FUNC(unixpc_state::parity_enable_w));
	m_gcr->q_out_cb<3>().set(FUNC(unixpc_state::romlmap_w));
	m_gcr->q_out_cb<7>().set(FUNC(unixpc_state::reverse_video_w));

	LS259(config, m_tcr); // 10K

	INPUT_MERGER_ANY_HIGH(config, m_int02); // 26H pins 3-6
	m_int02->output_handler().set_inputline(m_maincpu, M68K_IRQ_2);

	OUTPUT_LATCH(config, m_mreg);
	m_mreg->bit_handler<0>().set_output("led_0").invert();
	m_mreg->bit_handler<1>().set_output("led_1").invert();
	m_mreg->bit_handler<2>().set_output("led_2").invert();
	m_mreg->bit_handler<3>().set_output("led_3").invert();
	// bit 4 (D12) = 0 = modem baud rate from UART clock inputs, 1 = baud from programmable timer
	m_mreg->bit_handler<5>().set("printer", FUNC(centronics_device::write_strobe)).invert();
	m_mreg->bit_handler<6>().set([this] (int state) { m_dma_disk_write = state; });
	m_mreg->bit_handler<7>().set(FUNC(unixpc_state::clrsint_w));

	// video hardware
	screen_device &screen(SCREEN(config, "screen"));
	screen.set_screen_update(FUNC(unixpc_state::screen_update));
	screen.set_raw(40_MHz_XTAL / 2, 896, 0, 720, 372, 0, 348);
	screen.set_palette("palette");
	screen.screen_vblank().set(FUNC(unixpc_state::vblank_w));

	config.set_default_layout(layout_unixpc);

	PALETTE(config, "palette", palette_device::MONOCHROME);

	// sound hardware
	SPEAKER(config, "mono").front_center();
	for (auto &beep : m_beep)
		BEEP(config, beep, 0).add_route(ALL_OUTPUTS, "mono", 0.25);

	// up to 2 MB on the logic board, more on expansion cards
	RAM(config, m_ram).set_default_size("2M").set_extra_options("512K,1M,2560K,3M,3584K,4M");

	// floppy
	WD2797(config, m_wd2797, 40_MHz_XTAL / 40); // 1PCK (CPU clock) divided by custom DMA chip
	m_wd2797->intrq_wr_callback().set(FUNC(unixpc_state::wd2797_intrq_w));
	m_wd2797->drq_wr_callback().set(FUNC(unixpc_state::wd2797_drq_w));
	FLOPPY_CONNECTOR(config, m_floppy, unixpc_floppies, "525dd", floppy_image_device::default_pc_floppy_formats);

	WD1010(config, m_hdc, 40_MHz_XTAL / 8);
	m_hdc->out_intrq_callback().set(FUNC(unixpc_state::wd1010_intrq_w));
	m_hdc->out_bdrq_callback().set(FUNC(unixpc_state::wd1010_bdrq_w));
	m_hdc->out_bcr_callback().set(FUNC(unixpc_state::wd1010_bcr_w));
	m_hdc->in_data_callback().set(FUNC(unixpc_state::wd1010_data_r));
	m_hdc->out_data_callback().set(FUNC(unixpc_state::wd1010_data_w));
	HARDDISK(config, m_hdr0, 0);

	// serial
	UPD7201(config, m_mpsc, 19.6608_MHz_XTAL / 8);
	m_mpsc->out_txda_callback().set("rs232", FUNC(rs232_port_device::write_txd));
	m_mpsc->out_dtra_callback().set("rs232", FUNC(rs232_port_device::write_dtr));
	m_mpsc->out_rtsa_callback().set("rs232", FUNC(rs232_port_device::write_rts));
	m_mpsc->out_int_callback().set_inputline(m_maincpu, M68K_IRQ_4);

	CLOCK(config, m_baudgen, 0);
	m_baudgen->signal_handler().set(m_mpsc, FUNC(upd7201_device::txca_w));
	m_baudgen->signal_handler().append(m_mpsc, FUNC(upd7201_device::rxca_w));

	rs232_port_device &rs232(RS232_PORT(config, "rs232", default_rs232_devices, nullptr));
	rs232.rxd_handler().set(m_mpsc, FUNC(upd7201_device::rxa_w));
	rs232.dcd_handler().set(m_mpsc, FUNC(upd7201_device::dcda_w));
	rs232.cts_handler().set(m_mpsc, FUNC(upd7201_device::ctsa_w));
	rs232.dsr_handler().set(m_mpsc, FUNC(upd7201_device::ctsb_w));
	rs232.ri_handler().set(m_mpsc, FUNC(upd7201_device::dcdb_w));

	// keyboard
	acia6850_device &kbc(ACIA6850(config, "kbc"));
	kbc.irq_handler().set_inputline(m_maincpu, M68K_IRQ_3);
	kbc.txd_handler().set("kbd", FUNC(unixpc_keyboard_device::rxd_w));

	clock_device &kbdclock(CLOCK(config, "kbdclock", 1200 * 16));
	kbdclock.signal_handler().set("kbc", FUNC(acia6850_device::write_txc));
	kbdclock.signal_handler().append("kbc", FUNC(acia6850_device::write_rxc));

	unixpc_keyboard_device &kbd(UNIXPC_KEYBOARD(config, "kbd"));
	kbd.txd_handler().set("kbc", FUNC(acia6850_device::write_rxd));

	TC8250(config, m_rtc, 32.768_kHz_XTAL);

	// printer
	centronics_device &printer(CENTRONICS(config, "printer", centronics_devices, nullptr));
	printer.ack_handler().set(FUNC(unixpc_state::printer_ack_w));
	printer.busy_handler().set([this] (int state) { m_printer_status = (m_printer_status & ~0x80) | (state << 7); });
	printer.select_handler().set([this] (int state) { m_printer_status = (m_printer_status & ~0x40) | (state << 6); });
	printer.perror_handler().set([this] (int state) { m_printer_status = (m_printer_status & ~0x20) | (state << 5); });
	printer.fault_handler().set([this] (int state) { m_printer_status = (m_printer_status & ~0x10) | (state << 4); });
	OUTPUT_LATCH(config, m_printlatch);
	printer.set_output_latch(*m_printlatch);
}


/***************************************************************************
    ROM DEFINITIONS
***************************************************************************/

// ROMs were provided by Michael Lee und imaged by Philip Pemberton
ROM_START( 3b1 )
	ROM_REGION16_BE(0x4000, "bootrom", 0)
	ROM_LOAD16_BYTE("72-00617.15c", 0x000000, 0x002000, CRC(4e93ff40) SHA1(1a97c8d32ec862f7f5fa1032f1688b76ea0672cc))
	ROM_LOAD16_BYTE("72-00616.14c", 0x000001, 0x002000, CRC(c61f7ae0) SHA1(ab3ac29935a2a587a083c4d175a5376badd39058))
ROM_END

} // anonymous namespace

/***************************************************************************
    GAME DRIVERS
***************************************************************************/

//    YEAR  NAME  PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY  FULLNAME             FLAGS
COMP( 1985, 3b1,  0,      0,      unixpc,  0,      unixpc_state, empty_init, "AT&T",  "UNIX PC Model 3B1", MACHINE_IMPERFECT_SOUND | MACHINE_SUPPORTS_SAVE )
