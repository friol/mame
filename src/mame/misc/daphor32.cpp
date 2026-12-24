// license:BSD-3-Clause
// copyright-holders:Nigel Barnes
/*******************************************************************************

    Daphor 32

    Electrophoresis densitometer: it scans the strips, computes the fractions
    and prints the patient's report. Everything here comes from the program, no
    schematics available.

    Disks are 40 tracks, single sided, 9 sectors of 512 bytes numbered from 0,
    so sector images made for PC disks can't be used. Ctrl-Z in the archive menu
    formats a disk. This version of the program disables the floppy: it writes
    0xff to 0x628b at startup, and the code at 0x00e6 that toggles it isn't
    called anymore ("F = FLOPPY" is still at 0x0003). The archive menu is at
    0x5000, with 0x628b set to 0 it works if called from the debugger.

    TODO:
    - scanner (stepper motors and sensors on PPI2, light level probably measured
      by counting pulses with PIT counter 2)
    - printer (PPI3)
    - latch at 0xa8, value written to 0xbc
    - exact type of the FDC
    - verify source of the video sync bit and clocks
    - use of the EF9364, if any (video is a bitmap, cursor is drawn by software)

*******************************************************************************/

#include "emu.h"

#include "bus/rs232/rs232.h"
#include "cpu/z80/z80.h"
#include "imagedev/floppy.h"
#include "machine/i8251.h"
#include "machine/i8255.h"
#include "machine/pit8253.h"
#include "machine/wd_fdc.h"
#include "video/ef9364.h"

#include "screen.h"


namespace {

class daphor_state : public driver_device
{
public:
	daphor_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		//, m_ef9364(*this, "ef9364")
		, m_maincpu(*this, "maincpu")
		, m_fdc(*this, "fdc")
		, m_floppy(*this, "fdc:0")
		, m_screen(*this, "screen")
		, m_videoram(*this, "videoram")
		, m_palette(*this, "palette")
		, m_kbd_rom(*this, "keyboard")
		, m_modifiers(*this, "MODIFIERS")
	{ }

	void daphor32(machine_config &config);

	DECLARE_INPUT_CHANGED_MEMBER(key_changed);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	uint32_t screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

	void ppi2_portb_w(uint8_t data);
	void ppi3_portb_w(uint8_t data);

	uint8_t ppi1_porta_r();
	uint8_t ppi1_portc_r();
	void ppi1_portb_w(uint8_t data);
	void ppi1_portc_w(uint8_t data);
	uint8_t ppi2_portc_r();
	void ppi2_portc_w(uint8_t data);
	void ppi3_portc_w(uint8_t data);

	uint8_t fdc_status_r();

	//required_device<ef9364_device> m_ef9364;
	required_device<z80_device> m_maincpu;
	required_device<fd1793_device> m_fdc;
	required_device<floppy_connector> m_floppy;
	required_device<screen_device> m_screen;
	required_shared_ptr<uint8_t> m_videoram;
	required_device<palette_device> m_palette;
	required_region_ptr<uint8_t> m_kbd_rom;
	required_ioport m_modifiers;

	uint8_t m_kbd_data;
	uint8_t m_kbd_key;
};


void daphor_state::mem_map(address_map &map)
{
	map(0x0000, 0x5fff).rom().region("maincpu", 0);
	map(0x6000, 0xc7ff).ram(); // 13x 2K, same as checked by the RAM test
	map(0xe000, 0xffff).ram().share(m_videoram);
}

void daphor_state::io_map(address_map &map)
{
	map.global_mask(0xff);
	map(0x80, 0x81).rw("uart", FUNC(i8251_device::read), FUNC(i8251_device::write));
	map(0x88, 0x8b).rw("pit", FUNC(pit8253_device::read), FUNC(pit8253_device::write));
	map(0x90, 0x93).rw("ppi1", FUNC(i8255_device::read), FUNC(i8255_device::write));
	map(0x98, 0x9b).rw("ppi2", FUNC(i8255_device::read), FUNC(i8255_device::write));
	map(0xa0, 0xa3).rw("ppi3", FUNC(i8255_device::read), FUNC(i8255_device::write));
	map(0xb8, 0xbb).rw(m_fdc, FUNC(fd1793_device::read), FUNC(fd1793_device::write));
	map(0xbc, 0xbc).r(FUNC(daphor_state::fdc_status_r)).nopw(); // always written with 0 before a restore or format
}


INPUT_CHANGED_MEMBER(daphor_state::key_changed)
{
	if (newval)
	{
		// A7-A8: control and shift (active low), A5-A6: row, A0-A3: column
		uint8_t const code = m_kbd_rom[(m_modifiers->read() << 7) | 0x10 | param];
		if (code)
		{
			// strobe is active for as long as the key is held
			m_kbd_data = code | 0x80;
			m_kbd_key = param;
		}
	}
	else if (param == m_kbd_key)
	{
		m_kbd_data &= 0x7f;
	}
}


uint8_t daphor_state::fdc_status_r()
{
	return (m_fdc->drq_r() << 1) | m_fdc->intrq_r();
}


uint8_t daphor_state::ppi1_porta_r()
{
	return m_kbd_data;
}

void daphor_state::ppi1_portb_w(uint8_t data)
{
	logerror("%s ppi1_portb_w: %02x\n", machine().describe_context(), data);
}

uint8_t daphor_state::ppi1_portc_r()
{
	// the program waits for the start of an active low pulse before it writes to the screen
	return m_screen->vblank() ? 0x00 : 0x01;
}

void daphor_state::ppi1_portc_w(uint8_t data)
{
	logerror("%s ppi1_portc_w: %02x\n", machine().describe_context(), data);
}


void daphor_state::ppi2_portb_w(uint8_t data)
{
	logerror("%s ppi2_portb_w: %02x\n", machine().describe_context(), data);
}

uint8_t daphor_state::ppi2_portc_r()
{
	// Scanner sensors, fixed at the values that end the homing done at startup.
	// If it doesn't end then the timer interrupt is left enabled, and the cursor
	// gets drawn while the program is printing.
	// bit 0-2  current sector - 1
	// bit 3    sector in position
	// bit 4    stepper motor not at home
	// bit 5    longitudinal motor moving?
	// bit 6    longitudinal motor at home
	return 0x4b;
}

void daphor_state::ppi2_portc_w(uint8_t data)
{
	logerror("%s ppi2_portc_w: %02x\n", machine().describe_context(), data);
}


void daphor_state::ppi3_portb_w(uint8_t data)
{
	logerror("%s ppi3_portb_w: %02x\n", machine().describe_context(), data);
}

void daphor_state::ppi3_portc_w(uint8_t data)
{
	logerror("%s ppi3_portc_w: %02x\n", machine().describe_context(), data);
}


void daphor_state::machine_start()
{
	m_kbd_data = 0x00;
	m_kbd_key = 0xff;

	save_item(NAME(m_kbd_data));
	save_item(NAME(m_kbd_key));
}

void daphor_state::machine_reset()
{
	// drive control is unknown
	floppy_image_device *const floppy = m_floppy->get_device();
	m_fdc->set_floppy(floppy);
	if (floppy)
	{
		floppy->mon_w(0);
		floppy->ss_w(0);
	}
}


uint32_t daphor_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	const rgb_t *palette = m_palette->palette()->entry_list_raw();

	for (int y = 0; y < 256; y++)
	{
		uint32_t *scanline = &bitmap.pix(y);
		for (int x = 0; x < 32; x++)
		{
			uint8_t const pixels = m_videoram[(y * 32) + x];

			*scanline++ = palette[BIT(pixels, 0)];
			*scanline++ = palette[BIT(pixels, 1)];
			*scanline++ = palette[BIT(pixels, 2)];
			*scanline++ = palette[BIT(pixels, 3)];
			*scanline++ = palette[BIT(pixels, 4)];
			*scanline++ = palette[BIT(pixels, 5)];
			*scanline++ = palette[BIT(pixels, 6)];
			*scanline++ = palette[BIT(pixels, 7)];
		}
	}

	return 0;
}


// Positions come from the keyboard ROM, which has a second Z (0x04) and colon (0x6b) too
static INPUT_PORTS_START(daphor32)
	PORT_START("ROW0")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x00) PORT_CODE(KEYCODE_V) PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x01) PORT_CODE(KEYCODE_C) PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x02) PORT_CODE(KEYCODE_X) PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x03) PORT_CODE(KEYCODE_Z) PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x09) PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x0a) PORT_CODE(KEYCODE_SLASH) PORT_CHAR('/') PORT_CHAR('?')
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x0b) PORT_CODE(KEYCODE_STOP) PORT_CHAR('.') PORT_CHAR('>')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x0c) PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',') PORT_CHAR('<')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x0d) PORT_CODE(KEYCODE_M) PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x0e) PORT_CODE(KEYCODE_N) PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x0f) PORT_CODE(KEYCODE_B) PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT(0x01f0, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("ROW1")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x20) PORT_CODE(KEYCODE_T) PORT_CHAR('t') PORT_CHAR('T')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x21) PORT_CODE(KEYCODE_R) PORT_CHAR('r') PORT_CHAR('R')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x22) PORT_CODE(KEYCODE_E) PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x23) PORT_CODE(KEYCODE_W) PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x24) PORT_CODE(KEYCODE_Q) PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x25) PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC)) PORT_NAME("Esc")
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x28) PORT_CODE(KEYCODE_ENTER) PORT_CHAR(13)
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x29) PORT_CODE(KEYCODE_BACKSLASH) PORT_CHAR('|')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x2a) PORT_CODE(KEYCODE_MINUS_PAD) PORT_NAME("- = (2nd)")
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x2b) PORT_CODE(KEYCODE_P) PORT_CHAR('p') PORT_CHAR('P')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x2c) PORT_CODE(KEYCODE_O) PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x2d) PORT_CODE(KEYCODE_I) PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x2e) PORT_CODE(KEYCODE_U) PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x2f) PORT_CODE(KEYCODE_Y) PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT(0x00c0, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("ROW2")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x40) PORT_CODE(KEYCODE_G) PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x41) PORT_CODE(KEYCODE_F) PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x42) PORT_CODE(KEYCODE_D) PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x43) PORT_CODE(KEYCODE_S) PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x44) PORT_CODE(KEYCODE_A) PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x48) PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']')
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x49) PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR('[')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x4a) PORT_CODE(KEYCODE_BACKSPACE) PORT_CHAR(8) PORT_NAME("Delete")
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x4b) PORT_CODE(KEYCODE_COLON) PORT_CHAR(';') PORT_CHAR('+')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x4c) PORT_CODE(KEYCODE_L) PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x4d) PORT_CODE(KEYCODE_K) PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x4e) PORT_CODE(KEYCODE_J) PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x4f) PORT_CODE(KEYCODE_H) PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT(0x00e0, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("ROW3")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x60) PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR('&')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x61) PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x62) PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x63) PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x64) PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('"')
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x65) PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x69) PORT_CODE(KEYCODE_QUOTE) PORT_CHAR(':') PORT_CHAR('*')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x6a) PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('=')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x6c) PORT_CODE(KEYCODE_0) PORT_CHAR('0')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x6d) PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR(')')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x6e) PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('(')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(daphor_state::key_changed), 0x6f) PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('\'')
	PORT_BIT(0x09c0, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("MODIFIERS")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LSHIFT) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LCONTROL) PORT_CODE(KEYCODE_RCONTROL) PORT_CHAR(UCHAR_SHIFT_2)
INPUT_PORTS_END


static void daphor32_floppies(device_slot_interface &device)
{
	device.option_add("525ssdd", FLOPPY_525_SSDD);
}


void daphor_state::daphor32(machine_config &config)
{
	Z80(config, m_maincpu, 4_MHz_XTAL);
	m_maincpu->set_addrmap(AS_PROGRAM, &daphor_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &daphor_state::io_map);

	i8251_device &uart(I8251(config, "uart"));
	uart.txd_handler().set("computer", FUNC(rs232_port_device::write_txd));
	uart.dtr_handler().set("computer", FUNC(rs232_port_device::write_dtr));
	uart.rts_handler().set("computer", FUNC(rs232_port_device::write_rts));

	rs232_port_device &computer(RS232_PORT(config, "computer", default_rs232_devices, nullptr));
	computer.rxd_handler().set("uart", FUNC(i8251_device::write_rxd));
	computer.cts_handler().set("uart", FUNC(i8251_device::write_cts));
	computer.dsr_handler().set("uart", FUNC(i8251_device::write_dsr));

	pit8253_device &pit(PIT8253(config, "pit"));
	pit.set_clk<0>(4_MHz_XTAL / 2); // divided by 13 for 9600 baud (x16)
	pit.set_clk<1>(4_MHz_XTAL / 2);
	pit.out_handler<0>().set("uart", FUNC(i8251_device::write_txc));
	pit.out_handler<0>().append("uart", FUNC(i8251_device::write_rxc));
	pit.out_handler<1>().set_inputline(m_maincpu, INPUT_LINE_IRQ0);

	i8255_device &ppi1(I8255(config, "ppi1"));
	ppi1.in_pa_callback().set(FUNC(daphor_state::ppi1_porta_r)); // keyboard
	ppi1.out_pb_callback().set(FUNC(daphor_state::ppi1_portb_w));
	ppi1.in_pc_callback().set(FUNC(daphor_state::ppi1_portc_r));
	ppi1.out_pc_callback().set(FUNC(daphor_state::ppi1_portc_w));

	i8255_device &ppi2(I8255(config, "ppi2"));
	//ppi2.out_pa_callback().set_log("PPI2 - unmapped write port A");
	ppi2.out_pb_callback().set(FUNC(daphor_state::ppi2_portb_w));
	ppi2.in_pc_callback().set(FUNC(daphor_state::ppi2_portc_r));
	ppi2.out_pc_callback().set(FUNC(daphor_state::ppi2_portc_w));

	i8255_device &ppi3(I8255(config, "ppi3"));
	ppi3.out_pa_callback().set([this](uint8_t data) { logerror("%s ppi3 - unmapped write port A %02x\n", machine().describe_context(), data); });
	ppi3.out_pb_callback().set(FUNC(daphor_state::ppi3_portb_w));
	//ppi3.in_pc_callback().set_log("ppi3 - unmapped read port C");
	ppi3.out_pc_callback().set(FUNC(daphor_state::ppi3_portc_w));

	FD1793(config, m_fdc, 4_MHz_XTAL / 4);
	FLOPPY_CONNECTOR(config, m_floppy, daphor32_floppies, "525ssdd", floppy_image_device::default_mfm_floppy_formats).enable_sound(true);

	SCREEN(config, m_screen);
	m_screen->set_refresh_hz(50);
	m_screen->set_vblank_time(ATTOSECONDS_IN_USEC(3584));
	m_screen->set_screen_update(FUNC(daphor_state::screen_update));
	//m_screen->set_screen_update("ef9364", FUNC(ef9364_device::screen_update));
	m_screen->set_size(32 * 8, 312);
	m_screen->set_visarea(0, 32 * 8 - 1, 0, 256 - 1);

	PALETTE(config, "palette", palette_device::MONOCHROME);

	//EF9364(config, m_ef9364, 1.008_MHz_XTAL);
	//m_ef9364->set_screen("screen");
	//m_ef9364->set_palette_tag("palette");
	//m_ef9364->set_nb_of_pages(1);
}


ROM_START(daphor32)
	ROM_REGION(0x6000, "maincpu", 0)
	ROM_LOAD("1_d32.m1", 0x0000, 0x1000, CRC(b72a2cfc) SHA1(e56c1bc5b6c81dd0d5ec7d651332f0035a11d06b))
	ROM_LOAD("2_d32.m2", 0x1000, 0x1000, CRC(6d18ae5b) SHA1(bdccf5eaa98050d2557d73397a27287da0ac01cd))
	ROM_LOAD("3_d32.m3", 0x2000, 0x1000, CRC(076510dd) SHA1(7d1f26f6833da663b73d7572f46870268e33d688))
	ROM_LOAD("4_d32.m4", 0x3000, 0x1000, CRC(d9f8f700) SHA1(62d44ef8db0bcf725aa065e0145b6f64ad19f545))
	ROM_LOAD("5_d32.m5", 0x4000, 0x2000, CRC(fe18f9e0) SHA1(a49949e380b230d6e1fac9b95b93831376dadf19))

	ROM_REGION(0x800, "ef9364", ROMREGION_ERASE00)

	ROM_REGION(0x1000, "keyboard", 0)
	ROM_LOAD("k.bin", 0x0000, 0x1000, CRC(728227f0) SHA1(b488f269da08cfd3aa3f5cd631506f63a7822b9b))

	ROM_REGION(0x0800, "prom", 0)
	ROM_LOAD("63s281.bin", 0x0000, 0x0800, CRC(32a86e40) SHA1(0dff63d8ed33f6b8cce6f342ef6a40065323a6d5))
ROM_END

} // anonymous namespace


//    YEAR  NAME      PARENT  COMPAT  MACHINE    INPUT     CLASS          INIT         COMPANY          FULLNAME      FLAGS
COMP( 1983, daphor32, 0,      0,      daphor32,  daphor32, daphor_state,  empty_init,  "Dasit S.p.A.",  "Daphor 32",  MACHINE_NO_SOUND_HW | MACHINE_NOT_WORKING )
