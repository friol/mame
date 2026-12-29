// license:BSD-3-Clause
// copyright-holders:R. Belmont
/***************************************************************************

    Sharp FontWriter series

    Main CPU: ROMless Mitsubishi M37720
    FDC: NEC 72068 (entire PC controller on a chip)
    512k RAM (more on the FW-700, which clears it up to 0x99fff)
    Custom gate array
    AT28C16 parallel EEPROM
    560x160 (FW-600) or 640x400 (FW-700) dot-matrix LCD

    Gate array (0x280-0x2ff):
    0x280-0x29d  thermal transfer printhead (data, strobe, set-up)
    0x2a0-0x2a1  font decompressor: data and status (bit 0 = data ready, bit 2 = end), fed by DMA3
    0x2b0-0x2b7  8x8 bit matrix transposer, 0x2b8 = mode
    0x2c0-0x2c1  FDC chip select (0x400-0x401 on the FW-700)
    0x2d0        LCD type
    0x2d1        LCD contrast (bits 0-3)
    0x2d2        EEPROM write protect (0xff) / enable (0x00)
    0x2f2        keyboard column select (0-9)
    0x2f3        keyboard rows, 1 = pressed

    CPU peripherals:
    Timer A0     carriage motor, DMA1 feeds the real-time output (P6.0-P6.3)
    Timer A1     paper feed motor, DMA2 feeds the real-time output (P6.4-P6.7)
    Timer A2     beeper (pulse output)
    Timer B0     OS tick
    Timer B2     keyboard scan
    DMA3         memory fills and copies
    P4.6         FDC terminal count
    P10.1        FDD ready

    TODO:
    - Printer: glyph decompression, printhead
    - FW-700: typing in the word processor fails with "Absatz kann nicht eingerichtet werden"
    - Check if "stack in bank FF" bit is used

****************************************************************************/

#include "emu.h"

#include "cpu/m37710/m37710.h"
#include "imagedev/floppy.h"
#include "machine/at28c16.h"
#include "machine/upd765.h"
#include "sound/spkrdev.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"

#include <algorithm>


namespace {

class fontwriter_state : public driver_device
{
public:
	fontwriter_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_eeprom(*this, "at28c16")
		, m_fdc(*this, "fdc")
		, m_floppy(*this, "fdc:0")
		, m_speaker(*this, "speaker")
		, m_vram(*this, "vram")
		, m_keys(*this, "COL%u", 0U)
	{ }

	void fw600(machine_config &config);
	void fw700(machine_config &config);

	int carriage_home_r() { return m_carriage_pos > 0; }

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	void common(machine_config &config, int width, int height);

	void common_map(address_map &map) ATTR_COLD;
	void fw600_map(address_map &map) ATTR_COLD;
	void fw700_map(address_map &map) ATTR_COLD;

	void palette(palette_device &palette) const;
	uint32_t screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);

	uint8_t decompressor_r(offs_t offset);
	void decompressor_w(offs_t offset, uint8_t data);
	void transposer_w(offs_t offset, uint8_t data) { m_transposer[offset] = data; }
	uint8_t transposer_r(offs_t offset);
	void eeprom_protect_w(uint8_t data) { m_eeprom_protect = data; }
	void eeprom_w(offs_t offset, uint8_t data);
	void kbd_column_w(uint8_t data) { m_kbd_column = data; }
	uint8_t kbd_row_r();

	void p4_w(uint8_t data);
	void p6_w(uint8_t data);
	uint8_t p10_r();

	required_device<m37720s1_device> m_maincpu;
	required_device<at28c16_device> m_eeprom;
	required_device<upd72068_device> m_fdc;
	required_device<floppy_connector> m_floppy;
	required_device<speaker_sound_device> m_speaker;
	required_shared_ptr<uint16_t> m_vram;
	required_ioport_array<10> m_keys;

	uint8_t m_decompressor_status = 0;
	uint8_t m_transposer[8]{};
	uint8_t m_eeprom_protect = 0;
	uint8_t m_kbd_column = 0;
	uint8_t m_carriage_phase = 0;
	int32_t m_carriage_pos = 0;
};


void fontwriter_state::machine_start()
{
	save_item(NAME(m_decompressor_status));
	save_item(NAME(m_transposer));
	save_item(NAME(m_eeprom_protect));
	save_item(NAME(m_kbd_column));
	save_item(NAME(m_carriage_phase));
	save_item(NAME(m_carriage_pos));

	m_carriage_pos = 200;
}

void fontwriter_state::machine_reset()
{
	m_decompressor_status = 0;
	m_eeprom_protect = 0xff;
	m_kbd_column = 0;
}


// LCD

void fontwriter_state::palette(palette_device &palette) const
{
	palette.set_pen_color(0, rgb_t(0xb8, 0xc4, 0xb0));
	palette.set_pen_color(1, rgb_t(0x20, 0x28, 0x50));
}

uint32_t fontwriter_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	const int words = screen.visible_area().width() / 16;
	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
		for (int x = cliprect.left(); x <= cliprect.right(); x++)
		{
			// one bit per pixel, bit 7 of the lower byte first, 1 = dark
			const uint16_t data = swapendian_int16(m_vram[y * words + (x >> 4)]);
			bitmap.pix(y, x) = BIT(data, 15 - (x & 15));
		}

	return 0;
}


// gate array

uint8_t fontwriter_state::decompressor_r(offs_t offset)
{
	return (offset == 0) ? 0xff : m_decompressor_status;
}

void fontwriter_state::decompressor_w(offs_t offset, uint8_t data)
{
	// The compressed glyph format is unknown (a two-dimensional code, but not ITU-T T.6).
	// Report the end of the data on the first byte received, the firmware then pads the glyph with 0xff.
	if (offset == 0)
	{
		m_decompressor_status = 0x04;
		m_maincpu->dmareq_w<3>(0);
	}
	else
	{
		m_decompressor_status = 0;
		m_maincpu->dmareq_w<3>(1);
	}
}

uint8_t fontwriter_state::transposer_r(offs_t offset)
{
	// row n of the result is made of bit 7-n of the 8 bytes written
	uint8_t data = 0;
	for (int i = 0; i < 8; i++)
		data |= BIT(m_transposer[i], 7 - offset) << (7 - i);

	return data;
}

uint8_t fontwriter_state::kbd_row_r()
{
	return (m_kbd_column < 10) ? m_keys[m_kbd_column]->read() : 0;
}


void fontwriter_state::eeprom_w(offs_t offset, uint8_t data)
{
	if (m_eeprom_protect == 0)
		m_eeprom->write(offset, data);
	else
		logerror("%s: write to protected EEPROM %03x = %02x\n", machine().describe_context(), offset, data);
}


// CPU ports

void fontwriter_state::p4_w(uint8_t data)
{
	m_fdc->tc_w(BIT(data, 6));
}

void fontwriter_state::p6_w(uint8_t data)
{
	// P6.0-P6.3 drive the carriage stepper motor, position is counted in half steps
	static const uint8_t phases[8] = { 0x4, 0x5, 0x1, 0x9, 0x8, 0xa, 0x2, 0x6 };

	const uint8_t *const found = std::find(std::begin(phases), std::end(phases), data & 0x0f);
	if (found == std::end(phases))
		return; // not energized

	const uint8_t phase = found - phases;
	const int delta = (phase - m_carriage_phase) & 7;
	m_carriage_phase = phase;
	if (delta != 4)
		m_carriage_pos = std::clamp<int32_t>(m_carriage_pos + ((delta < 4) ? delta : (delta - 8)), -64, 8192);
}

uint8_t fontwriter_state::p10_r()
{
	floppy_image_device *const floppy = m_floppy->get_device();

	return (floppy && !floppy->ready_r()) ? 0xff : 0xfd;
}


void fontwriter_state::common_map(address_map &map)
{
	map(0x000280, 0x00029f).ram(); // printhead
	map(0x0002a0, 0x0002a1).rw(FUNC(fontwriter_state::decompressor_r), FUNC(fontwriter_state::decompressor_w));
	map(0x0002a2, 0x0002af).nopw(); // decompressor set-up, 0x2a8-0x2af = f0 c8 e7 13 46 92 db a5
	map(0x0002b0, 0x0002b7).rw(FUNC(fontwriter_state::transposer_r), FUNC(fontwriter_state::transposer_w));
	map(0x0002b8, 0x0002b9).nopw();
	map(0x0002d0, 0x0002d1).nopw();
	map(0x0002d2, 0x0002d2).w(FUNC(fontwriter_state::eeprom_protect_w));
	map(0x0002f0, 0x0002f1).nopr(); // read together with the keyboard, purpose unknown
	map(0x0002f2, 0x0002f2).w(FUNC(fontwriter_state::kbd_column_w));
	map(0x0002f3, 0x0002f3).r(FUNC(fontwriter_state::kbd_row_r));
	map(0x002000, 0x007fff).ram();
	map(0x020000, 0x07ffff).ram().share(m_vram); // LCD frame buffer at the start
	map(0x200000, 0x3fffff).rom().region("maincpu", 0x0000);
	map(0x400000, 0x5fffff).rom().region("maincpu", 0x0000);
}

void fontwriter_state::fw600_map(address_map &map)
{
	common_map(map);
	map(0x0002c0, 0x0002c1).m(m_fdc, FUNC(upd72068_device::map));
	map(0x000800, 0x000fff).r(m_eeprom, FUNC(at28c16_device::read)).w(FUNC(fontwriter_state::eeprom_w));
	map(0x008000, 0x00ffff).rom().region("maincpu", 0x1f8000);
}

void fontwriter_state::fw700_map(address_map &map)
{
	common_map(map);
	map(0x000400, 0x000401).m(m_fdc, FUNC(upd72068_device::map));
	map(0x080000, 0x099fff).ram();
	map(0x008000, 0x00ffff).rom().region("maincpu", 0x0000);
	map(0x100000, 0x1007ff).r(m_eeprom, FUNC(at28c16_device::read)).w(FUNC(fontwriter_state::eeprom_w));
}


static INPUT_PORTS_START( fontwriter )
	// column order and key attributes match the tables in the firmware (0x00cac5)
	PORT_START("COL0")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Menu (Left)") PORT_CODE(KEYCODE_LALT)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Help") PORT_CODE(KEYCODE_F1)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Page Down") PORT_CODE(KEYCODE_PGDN) PORT_CHAR(UCHAR_MAMEKEY(PGDN))
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Menu (Right)") PORT_CODE(KEYCODE_RALT)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Left") PORT_CODE(KEYCODE_LEFT) PORT_CHAR(UCHAR_MAMEKEY(LEFT))

	PORT_START("COL1")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_Z) PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_X) PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_C) PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_V) PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_M) PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',') PORT_CHAR(',')
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_STOP) PORT_CHAR('.') PORT_CHAR('.')
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_SLASH) PORT_CHAR('/') PORT_CHAR('?')

	PORT_START("COL2")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Shift") PORT_CODE(KEYCODE_LSHIFT) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Control (Left)") PORT_CODE(KEYCODE_LCONTROL) PORT_CHAR(UCHAR_SHIFT_2)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Control (Right)") PORT_CODE(KEYCODE_RCONTROL)
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("COL3")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('@')
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('&')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('*')
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR('(')
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_0) PORT_CHAR('0') PORT_CHAR(')')

	PORT_START("COL4")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Caps Lock") PORT_CODE(KEYCODE_CAPSLOCK) PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK))
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Code II") PORT_CODE(KEYCODE_F2)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Block") PORT_CODE(KEYCODE_F3)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_G) PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_H) PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Cancel") PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC))
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_QUOTE) PORT_CHAR('\'') PORT_CHAR('"')

	PORT_START("COL5")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_A) PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_S) PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_D) PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_F) PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_J) PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_K) PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_L) PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_COLON) PORT_CHAR(';') PORT_CHAR(':')

	PORT_START("COL6")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_Q) PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_W) PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_E) PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_R) PORT_CHAR('r') PORT_CHAR('R')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_U) PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_I) PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_O) PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_P) PORT_CHAR('p') PORT_CHAR('P')

	PORT_START("COL7")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_TILDE) PORT_CHAR('`') PORT_CHAR('~')
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Home") PORT_CODE(KEYCODE_HOME) PORT_CHAR(UCHAR_MAMEKEY(HOME))
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Edit / Del") PORT_CODE(KEYCODE_DEL) PORT_CHAR(UCHAR_MAMEKEY(DEL))
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR('^')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Page Up") PORT_CODE(KEYCODE_PGUP) PORT_CHAR(UCHAR_MAMEKEY(PGUP))
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_EQUALS) PORT_CHAR('=') PORT_CHAR('+')
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('_')

	PORT_START("COL8")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Tab") PORT_CODE(KEYCODE_TAB) PORT_CHAR(9)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("End") PORT_CODE(KEYCODE_END) PORT_CHAR(UCHAR_MAMEKEY(END))
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Return") PORT_CODE(KEYCODE_ENTER) PORT_CHAR(13)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_T) PORT_CHAR('t') PORT_CHAR('T')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_Y) PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Up") PORT_CODE(KEYCODE_UP) PORT_CHAR(UCHAR_MAMEKEY(UP))
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR('[') PORT_CHAR(']')

	PORT_START("COL9")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Down") PORT_CODE(KEYCODE_DOWN) PORT_CHAR(UCHAR_MAMEKEY(DOWN))
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Space") PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ')
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_B) PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_N) PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Right") PORT_CODE(KEYCODE_RIGHT) PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Backspace") PORT_CODE(KEYCODE_BACKSPACE) PORT_CHAR(8)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("P7")
	PORT_BIT( 0x07, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_UNUSED )  // sampled by the OS tick, low = error 6
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_UNUSED )  // printer sensor
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_MEMBER(FUNC(fontwriter_state::carriage_home_r)) // 0 = carriage at the home position
	PORT_BIT( 0x40, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_UNUSED ) // sampled by the OS tick, high = error 2
INPUT_PORTS_END


static void fontwriter_floppies(device_slot_interface &device)
{
	device.option_add("35dd", FLOPPY_35_DD);
}

void fontwriter_state::common(machine_config &config, int width, int height)
{
	M37720S1(config, m_maincpu, 16_MHz_XTAL);
	m_maincpu->p4_out_cb().set(FUNC(fontwriter_state::p4_w));
	m_maincpu->p6_out_cb().set(FUNC(fontwriter_state::p6_w));
	m_maincpu->p7_in_cb().set_ioport("P7");
	m_maincpu->p10_in_cb().set(FUNC(fontwriter_state::p10_r));
	m_maincpu->ta_out_cb<2>().set(m_speaker, FUNC(speaker_sound_device::level_w));

	AT28C16(config, m_eeprom);

	UPD72068(config, m_fdc, 16_MHz_XTAL);
	FLOPPY_CONNECTOR(config, m_floppy, fontwriter_floppies, "35dd", floppy_image_device::default_pc_floppy_formats).enable_sound(true);

	screen_device &screen(SCREEN(config, "screen").set_lcd());
	screen.set_refresh_hz(60); // not measured
	screen.set_size(width, height);
	screen.set_visarea_full();
	screen.set_screen_update(FUNC(fontwriter_state::screen_update));
	screen.set_palette("palette");

	PALETTE(config, "palette", FUNC(fontwriter_state::palette), 2);

	SPEAKER(config, "mono").front_center();
	SPEAKER_SOUND(config, m_speaker).add_route(ALL_OUTPUTS, "mono", 0.50);
}

void fontwriter_state::fw600(machine_config &config)
{
	common(config, 560, 160);
	m_maincpu->set_addrmap(AS_PROGRAM, &fontwriter_state::fw600_map);
}

void fontwriter_state::fw700(machine_config &config)
{
	common(config, 640, 400);
	m_maincpu->set_addrmap(AS_PROGRAM, &fontwriter_state::fw700_map);
}


ROM_START(fw600)
	ROM_REGION16_LE(0x200000, "maincpu", 0) // M37720 program ROM
	ROM_LOAD( "lh5388n5.bin", 0x000000, 0x100000, CRC(3bcc5c19) SHA1(510e3795faf18e10f2fef69110f96183e7cfee35) )
	ROM_LOAD( "lh5388n9.bin", 0x100000, 0x100000, CRC(be2198df) SHA1(9e42f3a933c6f247c452910af3a2e9196291574a) )

	ROM_REGION(0x800, "at28c16", 0) // AT28C16 parallel EEPROM
	ROM_LOAD( "at28c16.bin",  0x000000, 0x000800, CRC(a84eafd9) SHA1(12503a71e98f80819959d41643b1d2773739b923) )
ROM_END

ROM_START(fw700ger)
	ROM_REGION16_LE(0x200000, "maincpu", 0) // M37720 program ROM
	ROM_LOAD( "lh5370pd.ic7", 0x000000, 0x200000, CRC(29083e13) SHA1(7e1605f91b53580e75f638f9e6b0917305c35f84) )

	ROM_REGION(0x800, "at28c16", ROMREGION_ERASEFF) // AT28C16 parallel EEPROM, not dumped
ROM_END

} // anonymous namespace


//    YEAR  NAME      PARENT  COMPAT  MACHINE  INPUT       CLASS             INIT        COMPANY  FULLNAME                      FLAGS
SYST( 1994, fw600,    0,      0,      fw600,   fontwriter, fontwriter_state, empty_init, "Sharp", "FontWriter FW-600",          MACHINE_NOT_WORKING )
SYST( 1994, fw700ger, 0,      0,      fw700,   fontwriter, fontwriter_state, empty_init, "Sharp", "FontWriter FW-700 (German)", MACHINE_NOT_WORKING )
