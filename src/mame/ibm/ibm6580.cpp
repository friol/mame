// license:BSD-3-Clause
// copyright-holders:Sergey Svishchev
/***************************************************************************

IBM 6580 Displaywriter.

A green-screen dedicated word-processing workstation. It uses 8" floppy
disks. It could have up to 224k of ram.  Consists of:
    Electronics Module 6580
    Display 3300
    Keyboard 5330 [a "beamspring"-type]
    Diskette Unit 6360
Optional:
    Printers: 5215, 5218, 5228
    Printer Sharing feature
    Mag Card Unit
    Asynchronous and Bisynchronous communications features
    66-line display and adapter (800x1056 px, 8x16 character cell)


    All chips have IBM part numbers on them.  F.e. on system board:

    8493077 - 8086
    4178619 - 8251A
    4178617 - 8257-5
    4178623 - 8259A
    4178628 - 8255A-5
    4178625 - 8253-5


    Useful parts of PSM Feb83 (document / PDF page numbers):

    - 6-3/87 -- bus buffers ... separate ... into four sections during BAT
    - 6-5/89 -- irq levels
    - 6-6/90 -- timer tick is 50ms

    IRQ levels:

    0   incoming data for printer sharing/3277 DE
    1   transfer data to commo data link
    2   printer and mag card data xfer
    3   keyboard incoming data
    4   diskette
    5   (not in use)
    6   software timer [50 ms period]
    7   error on commo data link
    NMI "when a dump switch operation is initiated" ["memory record" button]


To do:

- verify all frequency sources, document ROM revisions
- memory size options
- bus errors, interrupts

- 92-key keyboard variant, keyboard click/beep, keyboard layouts

- 25-line video board (sub/superscripts)
- 66-line video board (apparently requires 'new' ROM)

- floppy adapter board, single and double density floppies
- "memory record" (system dump) generation to floppies
- printer
- speaker

- pass RNA with no errors (Resident Non-Automatic Test)
- pass PDD with no errors (Problem Determination Disk)
- pass CED with no errors (Customer Engineering Diagnostics)

Notes on Textpack 1:

- it needs at least 160K of RAM, and stops with a *90x* message otherwise
- press End to save a document and leave the typing screen


Useful documents:

bitsavers://pdf/ibm/6580_Displaywriter/S241-6248-3_Displaywriter_Product_Support_Manual_Feb83.pdf
bitsavers://pdf/ibm/6580_Displaywriter/S241-6248-2_Displaywriter_6360_6580_Product_Support_Manual_May82.pdf
bitsavers://pdf/ibm/6580_Displaywriter/S241-6250-5_Displaywriter_6250_6580_Maintenance_Analysis_Procedures_May82.pdf
http://www.nostalgia8.nl/cpm/ibm/cpm6dwrm.pdf
http://www.kbdbabel.org/schematic/kbdbabel_doc_ibm_displaywriter.pdf
https://docs.google.com/spreadsheets/d/1SYY_HrBqKjSOX9W4fe5xUsjbfiCt0Umjpo4ZIwgG3Nk/edit?usp=sharing


Wanted:

Displaywriter System Manual S544-2023-0 (?) -- mentioned in US patents 4648071 and 5675827
"IBM Displaywriter System Printer Guide," Order No. S544-0861-2, Copyright 1980.
"Displaywriter System Product Support Manual," Order No. S241-6248-1, Copyright 1980


Notes on floppy drive:

    Diskette Unit 6360 models -010, -011 have Type 1D (SS/SD) drives;
    models -020, -021 -- Type 2D (DS/DD).  Each drive has "file control card".


    Useful parts of PSM Feb83 (pdf page numbers):

    - 6-7/91 -- brief description
    - 7-14..20/116..122 -- more detailed description
    - 8-13/161 -- S1 (internal diskette signal cable), system board side
    - 8-16/164 -- 5 (internal diskette signal cable), panel side
    - 8-32/180 -- B1 (diskette signal cable), diskette adapter side
    - 9-10..12/202..204 -- description of RNA tests


    S1 connector has more signals than B1.  Only these are present in B1:

    Address Bit 1-4 -- from host
    Data Bus Bit 0-7 -- bidirectional
    Interrupt 4 -- to host
    I/O Read -- from host
    I/O Write -- from host
    DMA Request -- to host
    DMA Acknowledge -- from host
    Terminal Count -- from host
    Interface Ready -- to host
    Diskette Select -- from host


    Signals between adapter board and file control cards:

    from/to 765:

    write data, inner tracks, write gate, erase gate ->
    write/erase enable, file data <-

    from/to MCU:

    drive present -> ground
    diskette sense <- always ground on 1D; 2D disk index hole sends +5V
    head engage ->
    index (1.5 to 3.0 ms pulse) <-
    select head, switch filter (2D drive) ->


    RNA test L performs in the following sequence:

    1. PORs the Diskette Adapter Cards
    2. Samples the Diskette Index Pulse
    3. Checks the Drive Set Ready Signal
    4. Engages the Read/Write Head
    5. Checks the Write/Erase Enable Line (This ensures the system will not write on the customer's diskette.)
    6. Reads the Track ID
    7. Disengages the Head.


****************************************************************************/

#include "emu.h"

#include "bus/rs232/rs232.h"
#include "cpu/i86/i86.h"
#include "cpu/mcs48/mcs48.h"
#include "imagedev/floppy.h"
#include "formats/flopimg.h"
#include "machine/i8251.h"
#include "machine/i8255.h"
#include "machine/i8257.h"
#include "machine/pic8259.h"
#include "machine/pit8253.h"
#include "ibm6580_kbd.h"
//nclude "machine/ibm6580_fdc.h"
#include "machine/ram.h"
#include "machine/upd765.h"

#include "emupal.h"
#include "screen.h"
#include "softlist_dev.h"

#include "ibm6580.lh"


#define LOG_KEYBOARD  (1U << 1)
#define LOG_DEBUG     (1U << 2)

//#define VERBOSE (LOG_DEBUG)
//#define LOG_OUTPUT_FUNC osd_printf_info
#include "logmacro.h"

#define LOGKBD(...) LOGMASKED(LOG_KEYBOARD, __VA_ARGS__)
#define LOGDBG(...) LOGMASKED(LOG_DEBUG, __VA_ARGS__)


/*
 * Diagnostic loopback of the diskette adapter.  In wrap mode the FDC is cut off from the drives:
 * its read data comes from a raw bitstream written by the host, and its index input from two port
 * pins of the adapter MCU.  Modelled as a drive whose "track" is whatever the host has written.
 */
class dw_wrap_drive_device : public floppy_image_device
{
public:
	dw_wrap_drive_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	virtual const char *image_interface() const noexcept override { return nullptr; }

	void data_w(uint8_t data) { m_stream.push_back(data); }
	void index_w(int state);
	attotime play();
	void stop();

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void setup_characteristics() override;

private:
	std::vector<uint8_t> m_stream;
};

DECLARE_DEVICE_TYPE(DW_WRAP_DRIVE, dw_wrap_drive_device)
DEFINE_DEVICE_TYPE(DW_WRAP_DRIVE, dw_wrap_drive_device, "dw_wrap_drive", "Displaywriter diskette adapter wrap")

dw_wrap_drive_device::dw_wrap_drive_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: floppy_image_device(mconfig, DW_WRAP_DRIVE, tag, owner, clock)
{
	set_user_loadable(false);
}

void dw_wrap_drive_device::setup_characteristics()
{
	m_form_factor = floppy_image::FF_8;
	m_tracks = 1;
	m_sides = 1;
	set_rpm(360);
}

void dw_wrap_drive_device::device_start()
{
	floppy_image_device::device_start();
	m_image = std::make_unique<floppy_image>(1, 1, floppy_image::FF_8);
	m_revolution_start_time = attotime::never;
	stop();
}

void dw_wrap_drive_device::index_w(int state)
{
	if (state != m_idx)
	{
		m_idx = state;
		if (!m_cur_index_pulse_cb.isnull())
			m_cur_index_pulse_cb(this, m_idx);
	}
}

// present everything written so far to the FDC; returns the time needed to read it
attotime dw_wrap_drive_device::play()
{
	constexpr int CELL = 200'000'000 / 83'333; // 2 us FM half-cells at 360 rpm

	auto &buf = m_image->get_buffer(0, 0);
	buf.clear();
	uint32_t pos = CELL / 2;
	for (uint8_t const data : m_stream)
		for (int bit = 7; bit >= 0; bit--, pos += CELL)
			if (BIT(data, bit) && pos < 200'000'000)
				buf.push_back(floppy_image::MG_F | pos);
	attotime const length = attotime::from_usec(m_stream.size() * 16);
	m_stream.clear();

	// the FDC may already have looked up to 1 ms ahead
	attotime const lead = attotime::from_usec(1500);
	m_mon = 0;
	m_cache_start_time = m_cache_end_time = attotime::zero;
	m_revolution_start_time = machine().time() + lead;
	return lead + length;
}

void dw_wrap_drive_device::stop()
{
	m_stream.clear();
	m_image->get_buffer(0, 0).clear();
	m_mon = 1;
	m_cache_start_time = m_cache_end_time = attotime::zero;
	m_revolution_start_time = attotime::never;
}


namespace {

#define UPD765_TAG      "upd765"


const uint8_t gfx_expand[16] = {
	0x00,   0x03,   0x0c,   0x0f,
	0x30,   0x33,   0x3c,   0x3f,
	0xc0,   0xc3,   0xcc,   0xcf,
	0xf0,   0xf3,   0xfc,   0xff
};


class ibm6580_state : public driver_device
{
public:
	static constexpr int H_TOTAL = 833;
	static constexpr int V_TOTAL = 429;
	static constexpr int V_VISIBLE = 400;

	ibm6580_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_p_videoram(*this, "videoram")
		, m_ram(*this, RAM_TAG)
		, m_maincpu(*this, "maincpu")
		, m_pic8259(*this, "pic8259")
		, m_pit8253(*this, "pit8253")
		, m_ppi8255(*this, "ppi8255")
		, m_dma8257(*this, "dma8257")
		, m_screen(*this, "screen")
		, m_kbd(*this, "kbd")
		, m_p_chargen(*this, "chargen")
		, m_leds(*this, "led%u", 5U)
		, m_mcu(*this, "mcu")
		, m_mcuppi(*this, "mcuppi")
		, m_fdc(*this, UPD765_TAG)
		, m_wrap(*this, "wrap")
		, m_drive(*this, UPD765_TAG ":%u", 0U)
	{ }

	void ibm6580(machine_config &config);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	void pic_latch_w(uint16_t data);
	void unk_latch_w(uint16_t data);
	void update_irqs();
	void timer_w(int state);
	uint8_t video_status_r();

	void p40_w(offs_t offset, uint8_t data);
	uint8_t p40_r(offs_t offset);

	void gate_open_w(offs_t offset, uint8_t data);
	void gate_close_w(offs_t offset, uint8_t data);

	void video_w(offs_t offset, uint8_t data);
	uint8_t video_r(offs_t offset);
	void vblank_w(int state);

	uint8_t kb_data_r();
	uint8_t ppi_r(offs_t offset);
	void kb_ppi_strobe_w(int state);
	void led_w(uint8_t data);
	void ppi_c_w(uint8_t data);

	void kb_data_w(int state);
	void kb_clock_w(int state);
	void kb_clock_w_internal(int state);
	void kb_strobe_w(int state);

	void floppy_w(offs_t offset, uint8_t data);
	uint8_t floppy_r(offs_t offset);
	static void floppy_formats(format_registration &fr);
	void hrq_w(int state);
	uint8_t memory_read_byte(offs_t offset);
	void memory_write_byte(offs_t offset, uint8_t data);

	uint32_t screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);

	void ibm6580_io(address_map &map) ATTR_COLD;
	void ibm6580_mem(address_map &map) ATTR_COLD;

	void mcu_io(address_map &map) ATTR_COLD;
	void mcu_mem(address_map &map) ATTR_COLD;

	uint16_t m_gate = 0;
	uint8_t m_dma0pg = 0;
	uint8_t m_p40 = 0, m_p4a = 0;
	uint8_t m_irq_test = 0;
	bool m_timer_irq = false, m_timer_out = false;
	uint8_t m_kb_data = 0, m_ppi_c = 0, m_led_state = 0;
	bool m_e000 = false;
	bool m_kb_ppi_strobe = true;
	bool m_kb_data_bit = false, m_kb_strobe = false, m_kb_clock = false;

	uint8_t m_mcu_p1 = 0, m_mcu_p2 = 0;
	uint8_t m_mcuppi_a = 0, m_mcuppi_b = 0, m_mcuppi_c = 0;

	void mcu_io_w(offs_t offset, uint8_t data);
	uint8_t mcu_io_r(offs_t offset);

	void connect_drives();
	void mcuppi_b_w(uint8_t data);
	void mcuppi_c_w(uint8_t data);
	void mcu_p1_w(uint8_t data);
	TIMER_CALLBACK_MEMBER(wrap_play);

	void update_mcu_irq();

	bool write_gate() const { return m_we && !m_wrap_mode; }

	bool m_we = false, m_we_ack = false;
	bool m_wrap_mode = false;
	emu_timer *m_wrap_timer = nullptr;

	bool m_floppy_intrq = false, m_comm_irq = false;
	uint8_t m_floppy_mcu_wrap = 0;
	struct { floppy_image_device *image = nullptr; } m_floppy[2];

	required_shared_ptr<uint16_t> m_p_videoram;
	required_device<ram_device> m_ram;
	required_device<cpu_device> m_maincpu;
	required_device<pic8259_device> m_pic8259;
	required_device<pit8253_device> m_pit8253;
	required_device<i8255_device> m_ppi8255;
	required_device<i8257_device> m_dma8257;
	required_device<screen_device> m_screen;
	required_device<dw_keyboard_device> m_kbd;
	required_region_ptr<u8> m_p_chargen;
	output_finder<4> m_leds;
	required_device<i8048_device> m_mcu;
	required_device<i8255_device> m_mcuppi;
	required_device<upd765a_device> m_fdc;
	required_device<dw_wrap_drive_device> m_wrap;
	required_device_array<floppy_connector, 2> m_drive;
};


void ibm6580_state::p40_w(offs_t offset, uint8_t data)
{
	LOG("___ %02x(%d) <- %02x\n", 0x40 + (offset << 1), offset, data);

	switch (offset)
	{
	case 0: // force IRQ 0-2
		m_p40 = 0x80;
		m_irq_test = (m_irq_test & ~0x07) | (data & 0x07);
		update_irqs();
		break;

	case 1: // force IRQ 3-5
		m_irq_test = (m_irq_test & ~0x38) | ((data & 0x07) << 3);
		update_irqs();
		break;

	case 2:
		if (data)
			m_p40 |= 4;
		break;

	case 3:
		m_dma8257->dreq0_w(BIT(data, 0));
		m_dma8257->dreq1_w(BIT(data, 1));
		m_dma8257->dreq2_w(BIT(data, 2));
		break;

	case 4:
		m_dma8257->dreq3_w(BIT(data, 0));
		break;

	case 5:
		m_p4a = data;
		m_pit8253->write_gate0(BIT(data, 2));
		break;

	case 6:
		m_dma0pg = data;
		break;

	case 7:
		break;

	case 8: // timer interrupt latch
		m_timer_irq = BIT(data, 0);
		update_irqs();
		break;

	case 12:
		if (data)
			m_p40 &= ~0x14;
		break;
	}
}

uint8_t ibm6580_state::p40_r(offs_t offset)
{
	uint8_t data = 0;

	switch (offset)
	{
	case 0:
		data = m_p40 | (m_timer_irq ? 1 : 0);
		if (!machine().side_effects_disabled())
			m_p40 &= ~4;
		break;

	case 8:
		data = m_timer_irq ? 1 : 0;
		break;
	}

	LOGDBG("___ %02x == %02x\n", 0x40 + (offset << 1), data);

	return data;
}

void ibm6580_state::timer_w(int state)
{
	// interrupt is latched when the counter expires
	if (m_timer_out && !state)
	{
		m_timer_irq = true;
		update_irqs();
	}
	m_timer_out = state;
}

void ibm6580_state::update_irqs()
{
	// every level can be forced by software; this is used by the power-on test
	m_pic8259->ir0_w(BIT(m_irq_test, 0));
	m_pic8259->ir1_w(BIT(m_irq_test, 1));
	m_pic8259->ir2_w(BIT(m_irq_test, 2) || m_comm_irq);
	m_pic8259->ir3_w(BIT(m_irq_test, 3) || (BIT(m_ppi_c, 3) && m_kb_ppi_strobe));
	m_pic8259->ir4_w(BIT(m_irq_test, 4) || m_floppy_intrq || (BIT(m_mcuppi_c, 7) == 0));
	m_pic8259->ir5_w(BIT(m_irq_test, 5));
	m_pic8259->ir6_w(m_timer_irq);
	m_pic8259->ir7_w(BIT(m_irq_test, 7));
}

void ibm6580_state::gate_open_w(offs_t offset, uint8_t data)
{
	LOG("___ %02x(%d) <- %02x\n", 0x60 + (offset << 1), offset, data);

	m_gate |= (1 << offset);

	switch (offset)
	{
	case 10:
		m_kbd->reset_w(1);
		break;
	}
}

void ibm6580_state::gate_close_w(offs_t offset, uint8_t data)
{
	LOG("___ %04x(%d) <- %02x\n", 0x8060 + (offset << 1), offset, data);

	m_gate &= ~(1 << offset);

	switch (offset)
	{
	case 10:
		m_kbd->reset_w(0);
		break;
	}
}

void ibm6580_state::video_w(offs_t offset, uint8_t data)
{
	LOG("Video %02x <- %02x\n", 0xe000 + (offset << 1), data);

	switch (offset)
	{
	// some kind of gate
	case 2:
		m_e000 = true;
		break;

	case 4:
		m_e000 = false;
		break;
	}
}

uint8_t ibm6580_state::video_r(offs_t offset)
{
	uint8_t data = 0;

	switch (offset)
	{
	case 8:
		data = video_status_r();
		break;
	}

	if (offset != 8)
		LOG("Video %02x == %02x\n", 0xe000 + (offset << 1), data);

	return data;
}

uint8_t ibm6580_state::video_status_r()
{
	/*
	    25-line board, 66-line board returns 0x40 in board ID bits.

	    bit     description

	    0       board ID
	    1       field
	    2       horizontal blanking
	    3       vertical sync
	    4       ? toggles when enabled by writing to E004
	    5       ? toggles when enabled by writing to E004
	    7       row currently displayed has bit 13 of its row table entry set
	*/
	uint8_t data = 1;

	// the monitor is interlaced, a field is 214.5 lines long.  screen device draws both fields at once.
	int const field = m_screen->frame_number() & 1;
	int const line = m_screen->vpos();
	int const pos = ((((line * H_TOTAL) + m_screen->hpos()) / 2) + (field ? (H_TOTAL / 2) : 0)) % H_TOTAL;

	if (field)
		data |= 0x02;
	if (pos < 325)
		data |= 0x04;
	if (line >= (V_TOTAL - 10))
		data |= 0x08;
	if (m_e000)
		data |= m_screen->vblank() ? 0x20 : 0x10;

	// row attributes are latched a bit later than horizontal blanking starts
	int const row_pos = (line * H_TOTAL) + m_screen->hpos() - 200;
	if ((row_pos >= 0) && (row_pos < (V_VISIBLE * H_TOTAL)) && BIT(m_p_videoram[row_pos / (16 * H_TOTAL)], 13))
		data |= 0x80;

	return data;
}

void ibm6580_state::vblank_w(int state)
{
//  if (state)
//      m_pic8259->ir6_w(state);

	m_p40 |= m_kbd->memory_record_r();
}

void ibm6580_state::pic_latch_w(uint16_t data)
{
	LOG("PIC latch <- %02x\n", data);

	if (data)
		m_p40 |= 8;

	m_irq_test = (m_irq_test & 0x7f) | (BIT(data, 1) << 7);
	update_irqs();
}

void ibm6580_state::unk_latch_w(uint16_t data)
{
	LOG("UNK latch <- %02x\n", data);

	m_p40 |= 0x10;
}

void ibm6580_state::led_w(uint8_t data)
{
	for (int i = 0; i < 4; i++)
		m_leds[i] = BIT(data, 7 - i);

	if (!BIT(m_p4a, 0))
	{
		kb_clock_w_internal(BIT(data, 1));
	}

	if (data & 0xf)
		return;

	if (data == m_led_state)
		return;

	m_led_state = data;

#ifdef VERBOSE
	switch (data >> 4)
	{
	case 0x1:
		printf ("LED 0 0001: Parity Generator/Checker\n");
		break;

	case 0xe:
		printf ("LED 0 1110: Base RAM\n");
		break;

	case 0x3:
		printf ("LED 0 0011: Processor Extension Test\n");
		break;

	case 0x4:
		printf ("LED 0 0100: Display RAM\n");
		break;

	case 0x5:
		printf ("LED 0 0101: Display Adapter Timing Test, Video Test\n");
		break;

	case 0x6:
		printf ("LED 0 0110: Keyboard Cable Test, Physical Keyboard Test\n");
		break;

	case 0x7:
		printf ("LED 0 0111: DMA Controller Test\n");
		break;

	case 0x8:
		printf ("LED 0 1000: Diskette Module Wrap Test, Adapter Test\n");
		break;

	case 0x9:
		printf ("LED 0 1001: Extra RAM Test\n");
		break;

	case 0xa:
		printf ("LED 0 1010: Bus Time-Out Test\n");
		break;

	case 0xc:
		printf ("LED 0 1100: RAM Addressability Test\n");
		break;

	default:
//      printf ("LED 0x%08x: unknown\n", data);
		break;
	}
#endif
}

void ibm6580_state::ppi_c_w(uint8_t data)
{
	uint8_t diff = m_ppi_c ^ data;

	LOGKBD("PPI Port C %02x <- %02x\n", m_ppi_c, data);

	m_ppi_c = data;
	update_irqs();

	// bit 3 -- mode 1 INTR.A out
	// bit 4 -- mode 1 INTE
	// bit 5 -- mode 1 IBF.A out
	// bit 6 -- I/O out = reset || to data input of keyboard shift register
	// bit 7 -- I/O out = invert bit 6

	// normal operation
	if (BIT(m_p4a, 0))
	{
		// Port A IBF bit
		m_kbd->ack_w(BIT(data, 5));

		// 0 = reset
		m_kbd->reset_w(BIT(data, 6));

		return;
	}

	// self-tests
	m_kb_data_bit = BIT(data, 6) ^ !BIT(m_ppi_c, 7);
	if (BIT(diff, 6)) kb_ppi_strobe_w(!m_kb_data_bit);
}

uint8_t ibm6580_state::kb_data_r()
{
	uint8_t data = m_kb_data;

	LOGKBD("PPI Port A == %02x\n", data);

	return data;
}

uint8_t ibm6580_state::ppi_r(offs_t offset)
{
	uint8_t data = m_ppi8255->read(offset);

	// interrupt request is only set by the trailing edge of the strobe
	if ((offset == 2) && !m_kb_ppi_strobe)
		data &= ~0x08;

	return data;
}

void ibm6580_state::kb_ppi_strobe_w(int state)
{
	m_kb_ppi_strobe = state;
	m_ppi8255->pc4_w(state);
	update_irqs();
}

void ibm6580_state::kb_data_w(int state)
{
	if (!BIT(m_p4a, 0)) return;

	m_kb_data_bit = !state;
}

void ibm6580_state::kb_clock_w(int state)
{
	if (!BIT(m_p4a, 0)) return;

	kb_clock_w_internal(state);
}

void ibm6580_state::kb_clock_w_internal(int state)
{
	if (m_kb_clock == state) return;
	m_kb_clock = state;

	if (!state)
	{
		m_kb_data = (m_kb_data >> 1) | (m_kb_data_bit << 7);
		LOGKBD("Kbd clock %d data %d -> %02x\n", state, m_kb_data_bit, m_kb_data);
	}
}

void ibm6580_state::kb_strobe_w(int state)
{
	if (!BIT(m_p4a, 0)) return;

	if (m_kb_strobe != state)
	LOGKBD("Kbd strobe %d data %02x\n", state, m_kb_data);
	m_kb_strobe = state;
	if (!state)
	{
		LOGKBD("Kbd enqueue %02x (m_ppi_c %02x)\n", m_kb_data, m_ppi_c);
	}
	kb_ppi_strobe_w(m_kb_strobe);
}

void ibm6580_state::hrq_w(int state)
{
	m_maincpu->set_input_line(INPUT_LINE_HALT, state);
	m_dma8257->hlda_w(state);
}

uint8_t ibm6580_state::memory_read_byte(offs_t offset)
{
	address_space& prog_space = m_maincpu->space(AS_PROGRAM);
	return prog_space.read_byte(offset | (m_dma0pg << 16));
}

void ibm6580_state::memory_write_byte(offs_t offset, uint8_t data)
{
	address_space& prog_space = m_maincpu->space(AS_PROGRAM);
	prog_space.write_byte(offset | (m_dma0pg << 16), data);
}

// floppy adapter board

void ibm6580_state::mcu_io_w(offs_t offset, uint8_t data)
{
	LOGDBG("MCU IO %02x(%d) <- %02x\n", m_mcu_p1, m_mcu_p1 & 7, data);

	switch (m_mcu_p1 & 7)
	{
	case 0: case 1: case 2: case 3:
		m_mcuppi->write(m_mcu_p1, data);
		break;
	}
}

uint8_t ibm6580_state::mcu_io_r(offs_t offset)
{
	uint8_t data = 0;

	switch (m_mcu_p1 & 7)
	{
	case 0: case 1: case 2: case 3:
		data = m_mcuppi->read(m_mcu_p1);
		break;
	}

	LOGDBG("MCU IO %02x(%d) == %02x at %s\n", m_mcu_p1, m_mcu_p1 & 7, data, machine().describe_context());

	return data;
}

void ibm6580_state::connect_drives()
{
	for (int unit = 0; unit < 4; unit++)
		m_fdc->set_floppy(unit, (unit < 2) ? m_floppy[unit].image : nullptr);
}

// bit 2 = 1, bit 6 = 0 while the host tests the adapter
void ibm6580_state::mcuppi_b_w(uint8_t data)
{
	m_mcuppi_b = data;

	bool const wrap = (data & 0x44) == 0x04;
	if (wrap != m_wrap_mode)
	{
		m_wrap_mode = wrap;
		m_wrap->stop();
		m_wrap->index_w(0);
		update_mcu_irq();
		if (wrap)
			m_fdc->set_floppy(m_wrap);
		else
			connect_drives();
	}
}

void ibm6580_state::mcu_p1_w(uint8_t data)
{
	m_mcu_p1 = data;
	if (m_wrap_mode)
		m_wrap->index_w((data & 0x18) != 0x18);
}

// The host writes the bitstream without polling, faster than it is shifted out, so the adapter
// must be inserting wait states.  Approximate that by holding the CPU after the last byte.
TIMER_CALLBACK_MEMBER(ibm6580_state::wrap_play)
{
	if (param)
	{
		m_wrap->stop(); // the bitstream is only sent once
	}
	else
	{
		attotime const length = m_wrap->play();
		m_maincpu->spin_until_time(length);
		m_wrap_timer->adjust(length, 1);
	}
}

void ibm6580_state::mcuppi_c_w(uint8_t data)
{
	LOGDBG("MCU PPI PC <- %02x\n", data);
	m_mcuppi_c = data;
	update_mcu_irq();
	update_irqs();
}

// The MCU is interrupted by the mailbox, and by changes of the FDC's write enable output until it
// switches the erase current (P2 bit 2, active low) accordingly.
void ibm6580_state::update_mcu_irq()
{
	bool const change = write_gate() != m_we_ack;
	m_mcu->set_input_line(MCS48_INPUT_IRQ, (BIT(m_mcuppi_c, 3) || change) ? ASSERT_LINE : CLEAR_LINE);
}

// what happens on access to odd address ?
void ibm6580_state::floppy_w(offs_t offset, uint8_t data)
{
	LOG("Floppy %s %02x <- %02x\n", machine().describe_context(), 0x8150 + (offset << 1), data);

	switch (offset)
	{
	case 0: // 8150 -- mcu reset?
		m_mcu->pulse_input_line(INPUT_LINE_RESET, attotime::zero);
		break;

	case 1: // 8152 -- fdc reset?  status not checked
		m_fdc->reset_w(1);
		m_fdc->reset_w(0);
		break;

	case 2: // 8154
		if (BIT(m_gate, 14))
			m_floppy_mcu_wrap = data;
		if (m_wrap_mode)
		{
			m_wrap->data_w(data);
			m_wrap_timer->adjust(attotime::from_usec(50));
		}
		break;

	case 5: // 815A
		m_fdc->fifo_w(data);
		break;

	case 6: // 815C
		m_mcuppi_a = data;
		m_mcuppi->pc4_w(1);
		m_mcuppi->pc4_w(0);
		break;
	}
}

uint8_t ibm6580_state::floppy_r(offs_t offset)
{
	uint8_t data = 0;

	switch (offset)
	{
	case 0: // 8150
		// bit 3 -- ready for wrap data
		// bit 4 -- no interrupt pending (neither FDC nor MCU message)
		// bit 5 -- command not yet taken by the MCU
		// bit 6 -- no message from the MCU
		data = 0x08 | (BIT(m_mcuppi_c, 7) << 6) | (m_mcuppi_c & 0x20);
		if (!m_floppy_intrq && BIT(m_mcuppi_c, 7))
			data |= 0x10;
		break;

	case 3: // 8156
		if (BIT(m_gate, 14))
			data = m_floppy_mcu_wrap << 2;
		break;

	case 4: // 8158
		data = m_fdc->msr_r();
		break;

	case 5: // 815a
		data = m_fdc->fifo_r();
		break;

	case 6: // 815c
		data = m_mcuppi->acka_r();
		break;
	}

	LOG("Floppy %s %02x == %02x\n", machine().describe_context(), 0x8150 + (offset << 1), data);

	return data;
}


void ibm6580_state::ibm6580_mem(address_map &map)
{
	map.unmap_value_high();
	map(0x90000, 0x90001).w(FUNC(ibm6580_state::unk_latch_w));
	map(0xef000, 0xeffff).ram().share("videoram");  // 66-line vram starts at 0xec000
	map(0xfc000, 0xfffff).rom().region("user1", 0);
}

void ibm6580_state::ibm6580_io(address_map &map)
{
	map.unmap_value_high();
	map(0x0000, 0x0007).rw(m_pic8259, FUNC(pic8259_device::read), FUNC(pic8259_device::write)).umask16(0x00ff);
	map(0x0008, 0x000f).w(FUNC(ibm6580_state::pic_latch_w));
	map(0x0010, 0x0017).r(FUNC(ibm6580_state::ppi_r)).w(m_ppi8255, FUNC(i8255_device::write)).umask16(0x00ff);
	map(0x0020, 0x003f).rw(m_dma8257, FUNC(i8257_device::read), FUNC(i8257_device::write)).umask16(0x00ff);
	map(0x0040, 0x005f).rw(FUNC(ibm6580_state::p40_r), FUNC(ibm6580_state::p40_w)).umask16(0x00ff);
	map(0x0060, 0x007f).w(FUNC(ibm6580_state::gate_open_w)).umask16(0xff);
	map(0x0120, 0x0127).rw(m_pit8253, FUNC(pit8253_device::read), FUNC(pit8253_device::write)).umask16(0x00ff);
	map(0x0140, 0x0143).rw("upd8251a", FUNC(i8251_device::read), FUNC(i8251_device::write)).umask16(0x00ff);
	map(0x0160, 0x0163).rw("upd8251b", FUNC(i8251_device::read), FUNC(i8251_device::write)).umask16(0x00ff);
	map(0x4000, 0x400f).unmaprw(); // bus error reporting?
	map(0x5000, 0x500f).unmaprw(); // bus error reporting?
	map(0x6000, 0x601f).unmaprw();
	map(0x8060, 0x807f).w(FUNC(ibm6580_state::gate_close_w)).umask16(0xff);
	map(0x8150, 0x815f).rw(FUNC(ibm6580_state::floppy_r), FUNC(ibm6580_state::floppy_w)).umask16(0x00ff);  // HLE of floppy board
	map(0x81a0, 0x81af).unmaprw();
	map(0xc000, 0xc00f).unmaprw();
	map(0xe000, 0xe02f).rw(FUNC(ibm6580_state::video_r), FUNC(ibm6580_state::video_w)).umask16(0x00ff);
}

void ibm6580_state::mcu_mem(address_map &map)
{
	map.unmap_value_high();
	map(0x000, 0x7ff).rom().region("mcu", 0);
}

void ibm6580_state::mcu_io(address_map &map)
{
	map(0x00, 0xff).rw(FUNC(ibm6580_state::mcu_io_r), FUNC(ibm6580_state::mcu_io_w));
}


uint32_t ibm6580_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	uint16_t sy=0;

	uint8_t fg = 1, bg = 0;

	for (uint8_t y = 0; y < 25; y++)
	{
		// video memory starts with a table of pointers to each row; bit 15 blanks the row
		uint16_t const ma = m_p_videoram[y] & 0x7ff;
		bool const blank = BIT(m_p_videoram[y], 15);

		for (uint8_t ra = 0; ra < 16; ra++)
		{
			uint16_t *p = &bitmap.pix(sy++);

			if (blank)
			{
				std::fill_n(p, 80 * 8, bg);
			}
			else if (m_p_videoram[ma] & 0x100)
			{
				// graphics mode
				for (uint16_t x = ma; x < ma + 80; x++)
				{
					uint8_t const chr = m_p_videoram[x & 0x7ff];
					uint8_t const attr = m_p_videoram[x & 0x7ff] >> 8;
					uint8_t gfx;

					switch ((x == ma) ? 8 : (ra >> 1)) // first word is only a control word
					{
					case 0:
						gfx = gfx_expand[chr & 15];
						break;

					case 2:
						gfx = gfx_expand[chr >> 4];
						break;

					case 4:
						gfx = gfx_expand[attr & 15];
						break;

					case 6:
						gfx = gfx_expand[attr >> 4];
						break;

					default:
						gfx = 0;
						break;
					}

					/* Display a scanline of a character */
					for (int i = 7; i >= 0; i--)
					{
						*p++ = BIT(gfx, i) ? fg : bg;
					}
				}
			}
			else
			{
				// text mode
				bool eol = false;
				for (uint16_t x = ma; x < ma + 80; x++)
				{
					uint8_t const chr = m_p_videoram[x & 0x7ff];
					uint8_t attr = m_p_videoram[x & 0x7ff] >> 8;
					uint16_t ca = (chr<<4);
					uint8_t gfx;

					// font 2
					if (attr & 0x02)
						ca += 0x1000;
#if 0
					// superscript
					if (attr & 0x20)
						ca |= (ra < 13) ? ra + 3 : 0;
					// subscript
					if (attr & 0x40)
						ca |= (ra > 2) ? ra - 3 : 0;
#endif

					gfx = eol ? 0 : m_p_chargen[ca | ra];
					if (eol)
						attr = 0;

					// underline, cursor
					if (((attr & 0x08) && (ra == 13)) || ((attr & 0x04) && (ra == 14)))
						gfx = 0xff;

					// reverse video
					if (attr & 0x10)
						gfx ^= 255;

					// intense
					if (attr & 0x04)
						fg = 2;
					else
						fg = 1;

					/* Display a scanline of a character */
					for (int i = 7; i >= 0; i--)
					{
						*p++ = BIT(gfx, i) ? fg : bg;
					}

					// the rest of the row is blanked after an end of line mark
					if (attr & 0x80)
						eol = true;
				}
			}
		}
	}
	return 0;
}


void ibm6580_state::machine_start()
{
	m_maincpu->space(AS_PROGRAM).install_ram(0, m_ram->size() - 1, m_ram->pointer());

	m_fdc->set_rate(500000); // FIXME: workaround

	m_wrap_timer = timer_alloc(FUNC(ibm6580_state::wrap_play), this);

	m_floppy[0].image = m_fdc->subdevice<floppy_connector>("0")->get_device();
	m_floppy[1].image = m_fdc->subdevice<floppy_connector>("1")->get_device();

	memset(m_p_videoram, 0x0, 0x1000);
}

void ibm6580_state::machine_reset()
{
	m_p40 = m_p4a = m_gate = m_ppi_c = m_led_state = 0;
	m_mcu_p1 = m_mcu_p2 = 0xff;
	m_mcuppi_a = m_mcuppi_b = m_mcuppi_c = 0;
	m_e000 = false;
	m_kb_data_bit = false;
	m_kb_clock = false;
	m_kb_strobe = true;
	m_kb_ppi_strobe = true;
	m_kb_data = 0;

	m_pit8253->write_gate0(0);
	m_timer_irq = false;
	m_irq_test = 0;

	m_p40 |= m_kbd->memory_record_r();

	m_wrap_mode = false;
	m_wrap_timer->adjust(attotime::never);
	m_wrap->stop();

	m_we = m_we_ack = false;

	connect_drives();
}

static void dw_floppies(device_slot_interface &device)
{
	device.option_add("8sssd", IBM_6360);
}

void ibm6580_state::ibm6580(machine_config &config)
{
	I8086(config, m_maincpu, 14.7456_MHz_XTAL / 3); // XTAL is confirmed, divisor is not
	m_maincpu->set_addrmap(AS_PROGRAM, &ibm6580_state::ibm6580_mem);
	m_maincpu->set_addrmap(AS_IO, &ibm6580_state::ibm6580_io);
	m_maincpu->set_irq_acknowledge_callback("pic8259", FUNC(pic8259_device::inta_cb));

	// DMA tests need this
	config.set_perfect_quantum(m_maincpu);

	RAM(config, RAM_TAG).set_default_size("256K").set_extra_options("128K,160K,192K,224K,320K,384K");

	SCREEN(config, m_screen).set_color(rgb_t::green());
	// interlaced, 15 kHz horizontal and 70 Hz field rate.  derived from the limits used by the power-on test.
	m_screen->set_raw(25_MHz_XTAL, H_TOTAL, 0, 640, V_TOTAL, 0, V_VISIBLE);
	m_screen->set_screen_update(FUNC(ibm6580_state::screen_update));
	m_screen->set_palette("palette");
	m_screen->screen_vblank().set(FUNC(ibm6580_state::vblank_w));

	config.set_default_layout(layout_ibm6580);

	PALETTE(config, "palette", palette_device::MONOCHROME_HIGHLIGHT);

	PIC8259(config, m_pic8259);
	m_pic8259->out_int_callback().set_inputline(m_maincpu, 0);

	I8255(config, m_ppi8255);
	m_ppi8255->in_pa_callback().set(FUNC(ibm6580_state::kb_data_r));
	m_ppi8255->out_pb_callback().set(FUNC(ibm6580_state::led_w));
	m_ppi8255->out_pc_callback().set(FUNC(ibm6580_state::ppi_c_w));
	m_ppi8255->tri_pa_callback().set_constant(0);
	m_ppi8255->tri_pc_callback().set_constant(0);

	PIT8253(config, m_pit8253);
	m_pit8253->set_clk<0>(14.7456_MHz_XTAL / 120); // derived from the limits used by the power-on test
	m_pit8253->out_handler<0>().set(FUNC(ibm6580_state::timer_w));

	DW_KEYBOARD(config, m_kbd);
	m_kbd->out_data_handler().set(FUNC(ibm6580_state::kb_data_w));
	m_kbd->out_clock_handler().set(FUNC(ibm6580_state::kb_clock_w));
	m_kbd->out_strobe_handler().set(FUNC(ibm6580_state::kb_strobe_w));

	I8257(config, m_dma8257, 14.7456_MHz_XTAL / 3);
	m_dma8257->out_hrq_cb().set(FUNC(ibm6580_state::hrq_w));
	m_dma8257->out_tc_cb().set(m_fdc, FUNC(upd765a_device::tc_line_w));
	m_dma8257->in_memr_cb().set(FUNC(ibm6580_state::memory_read_byte));
	m_dma8257->out_memw_cb().set(FUNC(ibm6580_state::memory_write_byte));
	m_dma8257->in_ior_cb<0>().set(m_fdc, FUNC(upd765a_device::dma_r));
	m_dma8257->out_iow_cb<0>().set(m_fdc, FUNC(upd765a_device::dma_w));
	m_dma8257->verify_cb<0>().set(m_fdc, FUNC(upd765a_device::dma_r)); // Textpack verifies formatted tracks this way

	i8251_device &upd8251a(I8251(config, "upd8251a"));
	upd8251a.txd_handler().set("rs232a", FUNC(rs232_port_device::write_txd));
	upd8251a.dtr_handler().set("rs232a", FUNC(rs232_port_device::write_dtr));
	upd8251a.rts_handler().set("rs232a", FUNC(rs232_port_device::write_rts));
	upd8251a.rxrdy_handler().set(m_pic8259, FUNC(pic8259_device::ir2_w));
	upd8251a.txrdy_handler().set(m_pic8259, FUNC(pic8259_device::ir2_w));

	rs232_port_device &rs232a(RS232_PORT(config, "rs232a", default_rs232_devices, nullptr));
	rs232a.rxd_handler().set("upd8251a", FUNC(i8251_device::write_rxd));
	rs232a.dsr_handler().set("upd8251a", FUNC(i8251_device::write_dsr));
	rs232a.cts_handler().set("upd8251a", FUNC(i8251_device::write_cts));

	i8251_device &upd8251b(I8251(config, "upd8251b"));
	upd8251b.txd_handler().set("rs232b", FUNC(rs232_port_device::write_txd));
	upd8251b.dtr_handler().set("rs232b", FUNC(rs232_port_device::write_dtr));
	upd8251b.rts_handler().set("rs232b", FUNC(rs232_port_device::write_rts));
	upd8251b.rxrdy_handler().set(m_pic8259, FUNC(pic8259_device::ir2_w));
	upd8251b.txrdy_handler().set(m_pic8259, FUNC(pic8259_device::ir2_w));

	rs232_port_device &rs232b(RS232_PORT(config, "rs232b", default_rs232_devices, nullptr));
	rs232b.rxd_handler().set("upd8251b", FUNC(i8251_device::write_rxd));
	rs232b.dsr_handler().set("upd8251b", FUNC(i8251_device::write_dsr));
	rs232b.cts_handler().set("upd8251b", FUNC(i8251_device::write_cts));

	// floppy adapter card (in the drive)

	I8048(config, m_mcu, 24_MHz_XTAL / 4); // divisor derived from the firmware's drive speed limits
	m_mcu->set_addrmap(AS_PROGRAM, &ibm6580_state::mcu_mem);
	m_mcu->set_addrmap(AS_IO, &ibm6580_state::mcu_io);
	m_mcu->p1_in_cb().set([this] () -> uint8_t
	{
		if (m_wrap_mode)
			return m_mcu_p1;
		// bits 3,4 - index (active low); bits 5,6 - high if the drive is missing.  The firmware also
		// expects bits 5,6 to be high while the write or erase current is on.
		bool const writing = m_we || !BIT(m_mcu_p2, 2);
		uint8_t data = 0xff;
		for (int i = 0; i < 2; i++)
			if (m_floppy[i].image)
				data &= ~((m_floppy[i].image->idx_r() ? 0x08 : 0) << i) & ~(writing ? 0 : (0x20 << i));
		return data;
	});
	m_mcu->p2_out_cb().set([this] (uint8_t data)
	{
		m_mcu_p2 = data;
		if (write_gate() != bool(BIT(data, 2)))
			m_we_ack = write_gate();
		update_mcu_irq();
	});
	m_mcu->t0_in_cb().set([this] () { return int(write_gate()); });
	m_mcu->p1_out_cb().set(FUNC(ibm6580_state::mcu_p1_w));

	I8255(config, m_mcuppi);
	m_mcuppi->in_pa_callback().set([this] () { LOGDBG("MCU PPI read A: %02X\n", m_mcuppi_a); return m_mcuppi_a; });
	m_mcuppi->out_pb_callback().set(FUNC(ibm6580_state::mcuppi_b_w));
	m_mcuppi->out_pc_callback().set(FUNC(ibm6580_state::mcuppi_c_w));

	// NEC D765D.   READY and SELECT likely not connected.   SEEK, STEP and DIR likely connected to MCU.
	UPD765A(config, m_fdc, 24_MHz_XTAL / 3, false, false);
	m_fdc->intrq_wr_callback().set([this] (int state)
	{
		m_floppy_intrq = state;
		update_irqs();
	});
	m_fdc->we_wr_callback().set([this] (int state)
	{
		m_we = state;
		update_mcu_irq();
	});
	m_fdc->drq_wr_callback().set(m_dma8257, FUNC(i8257_device::dreq0_w));
	FLOPPY_CONNECTOR(config, m_drive[0], dw_floppies, "8sssd", floppy_image_device::default_mfm_floppy_formats);
	FLOPPY_CONNECTOR(config, m_drive[1], dw_floppies, "8sssd", floppy_image_device::default_mfm_floppy_formats);

	DW_WRAP_DRIVE(config, m_wrap);

	SOFTWARE_LIST(config, "flop_list").set_original("ibm6580");
}

/* ROM definition */
ROM_START( ibm6580 )
	ROM_REGION16_LE( 0x4000, "user1", 0 )
	ROM_DEFAULT_BIOS("old")

	ROM_SYSTEM_BIOS(0, "old", "old bios - 1981")
	ROMX_LOAD("8493823_8k.bin", 0x0001, 0x2000, CRC(aa5524c0) SHA1(9938f2a82828b17966cb0be7fdbf73803c1f10d3), ROM_SKIP(1) | ROM_BIOS(0))
	ROMX_LOAD("8493822_8k.bin", 0x0000, 0x2000, CRC(90e7e73a) SHA1(d3ee7a4d2cb8f4920b5d95e8c7f4fef06599d24e), ROM_SKIP(1) | ROM_BIOS(0))

	ROM_SYSTEM_BIOS(1, "new", "new bios - 1983?")
	// was downloaded via DDT86
	ROMX_LOAD( "dwrom16kb.bin", 0x0000, 0x4000, BAD_DUMP CRC(ced87929) SHA1(907a46f288809bc93a1f59f3fbef18bd44be42d9), ROM_BIOS(1))

	ROM_REGION( 0x2000, "chargen", 0 )
	ROM_LOAD( "8493383_chr.bin", 0x0000, 0x2000, CRC(779044df) SHA1(95ec46f9edf4d44c5dd3c955c73e00754d58e180))

	ROM_REGION( 0x800, "mcu", 0 )
	ROM_LOAD( "4430030_flp_8041.bin", 0x0000, 0x0400, CRC(2bb96799) SHA1(e30b0f2d790197f290858eab74ad5e151ded78c3))
ROM_END

} // anonymous namespace

/* Driver */

/*    YEAR  NAME     PARENT  COMPAT  MACHINE  INPUT  CLASS          INIT        COMPANY  FULLNAME                  FLAGS */
COMP( 1980, ibm6580, 0,      0,      ibm6580, 0,     ibm6580_state, empty_init, "IBM",   "IBM 6580 Displaywriter", MACHINE_NO_SOUND)
