// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Brother WP-2450DS

    Word processor with a built-in 5"x9" yellow CRT, 720 KB 3.5" floppy disk
    drive and daisy wheel printer, 1993 (WP-1 beta series, PCB B48J077-1)

    Hardware:

    #1  Hitachi HD63266F floppy disk controller, 16 MHz resonator
    #2  NEC uPD65641GD-036 gate array, 15.33 MHz resonator (dot clock):
        memory decoding, CRT controller, keyboard, motors, buzzer, 1 ms timer
    #3  Hitachi HD64180ZP6 CPU, 12.288 MHz resonator
    #4  Hitachi HM65256BSP-10 32Kx8 pseudo-static RAM (video)
    #5  HD7404P
    #6  Hitachi HN62314BP 512Kx8 mask ROM (program and dictionaries)
    #7  Hitachi HM658128ALP 128Kx8 pseudo-static RAM

    Notes:
    - In typewriter mode, CODE+SHIFT+BACKSPACE starts the self test and
      CODE+SHIFT+RETURN the ROM/RAM check followed by self-printing
    - "Disk Application" runs *.APL programs from an MS-DOS formatted disk

    - The daisy wheel printer types into the printout image as UTF-8 text

    TODO:
    - the only hardware cursor size seen in use is the full cell, the other heights and
      the blink rate are guesses
    - identify the last spokes of the US daisy wheel, add the international one (KB II)
    - the natural keyboard may lose repeated characters

    References:
    - Brother WP-2450DS service manual
    - https://github.com/davidgiven/cpmish/tree/master/arch/brother/wp2450
    - https://github.com/kfazz/brother_wp2540ds

***************************************************************************/

#include "emu.h"

#include "cpu/z180/z180.h"
#include "imagedev/floppy.h"
#include "imagedev/printer.h"
#include "machine/timer.h"
#include "machine/upd765.h"
#include "sound/beep.h"

#include "screen.h"
#include "speaker.h"

#include "unicode.h"

#include <algorithm>

#define LOG_MOTOR (1U << 1)
#define LOG_VIDEO (1U << 2)
#define LOG_PRINT (1U << 3)

#define VERBOSE (0)
#include "logmacro.h"


namespace {

class wp2450_state : public driver_device
{
public:
	wp2450_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_fdc(*this, "fdc"),
		m_floppy(*this, "fdc:0"),
		m_screen(*this, "screen"),
		m_buzzer(*this, "buzzer"),
		m_printer(*this, "printer"),
		m_rom(*this, "maincpu"),
		m_dictbank(*this, "dictbank"),
		m_vram(*this, "vram", 0x8000, ENDIANNESS_LITTLE),
		m_keys(*this, "KO%u", 0U)
	{ }

	void wp2450(machine_config &config) ATTR_COLD;

	int carrier_index_r();

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	static constexpr unsigned BYTES_PER_LINE = 91;
	static constexpr unsigned VISIBLE_LINES = 240;
	static constexpr int CARRIER_RANGE = 12 * 240;

	// a four phase motor driven in half steps
	struct stepper
	{
		u8 phase = 0;
		int update(u8 data);
	};

	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);
	void video_address_w(offs_t offset, u8 data);
	void video_data_w(u8 data);
	u8 video_data_r();
	void video_control_w(u8 data);
	void cursor_address_w(offs_t offset, u8 data);

	u8 keyboard_r();
	void keyboard_w(u8 data);

	void carrier_motor_w(u8 data);
	void wheel_motor_w(u8 data);
	void linefeed_motor_w(u8 data);
	void solenoid_w(u8 data);
	void strike();
	void print_line();

	void fdc_drq_w(int state);
	void fdc_abort_w(u8 data);
	u8 fdc_extstat_r();
	u8 fdc_data_r();
	void fdc_data_w(u8 data);

	void bank_w(u8 data);
	void buzzer_w(u8 data);
	void timer_ack_w(u8 data);
	TIMER_DEVICE_CALLBACK_MEMBER(timer_tick);

	required_device<hd64180rp_device> m_maincpu;
	required_device<hd63266f_device> m_fdc;
	required_device<floppy_connector> m_floppy;
	required_device<screen_device> m_screen;
	required_device<beep_device> m_buzzer;
	required_device<printer_image_device> m_printer;
	required_region_ptr<u8> m_rom;
	required_memory_bank m_dictbank;
	memory_share_creator<u8> m_vram;
	required_ioport_array<9> m_keys;

	u16 m_video_address = 0;
	u16 m_cursor_address = 0;
	u8 m_video_control = 0;
	u8 m_key_select = 0;
	bool m_fdc_drq = false;

	stepper m_carrier_motor;
	stepper m_wheel_motor;
	stepper m_linefeed_motor;
	u8 m_solenoid = 0xff;
	int m_carrier = 0;          // 1/240 inch from the left end stop
	int m_wheel = 0;            // 1/4 spoke
	int m_paper = 0;            // half steps, 64 for 1/6 inch
	bool m_ribbon_lifted = false;
	u8 m_line[CARRIER_RANGE / 2 + 1]{}; // spoke + 1 struck at each half step
	int m_line_paper = 0;
};


//**************************************************************************
//  ADDRESS MAPS
//**************************************************************************

void wp2450_state::mem_map(address_map &map)
{
	map(0x00000, 0x01fff).rom();
	map(0x02000, 0x05fff).ram().share("window");
	map(0x06000, 0x3ffff).rom();
	map(0x40000, 0x5ffff).bankr(m_dictbank);
	map(0x60000, 0x61fff).ram();
	map(0x62000, 0x65fff).ram().share("window");
	map(0x66000, 0x71fff).ram();
	map(0x72000, 0x75fff).rom().region("maincpu", 0x02000); // hidden behind the RAM window
	map(0x76000, 0x7ffff).ram();
}

void wp2450_state::io_map(address_map &map)
{
	map.global_mask(0xff);
	map(0x00, 0x3f).noprw(); // CPU internal registers
	map(0x70, 0x71).w(FUNC(wp2450_state::video_address_w));
	map(0x72, 0x72).w(FUNC(wp2450_state::video_data_w));
	map(0x73, 0x73).r(FUNC(wp2450_state::video_data_r));
	map(0x74, 0x74).w(FUNC(wp2450_state::video_control_w));
	map(0x75, 0x76).w(FUNC(wp2450_state::cursor_address_w));
	map(0x78, 0x78).mirror(0x04).r(m_fdc, FUNC(hd63266f_device::msr_r)).w(FUNC(wp2450_state::fdc_abort_w));
	map(0x79, 0x79).mirror(0x04).rw(FUNC(wp2450_state::fdc_data_r), FUNC(wp2450_state::fdc_data_w));
	map(0x7a, 0x7a).mirror(0x04).r(FUNC(wp2450_state::fdc_extstat_r));
	map(0xa8, 0xa8).mirror(0x07).portr("PB");
	map(0xb0, 0xb0).mirror(0x07).portr("PC");
	map(0xb8, 0xb8).mirror(0x07).rw(FUNC(wp2450_state::keyboard_r), FUNC(wp2450_state::keyboard_w));
	map(0xc0, 0xc0).mirror(0x07).w(FUNC(wp2450_state::carrier_motor_w));
	map(0xc8, 0xc8).mirror(0x07).w(FUNC(wp2450_state::wheel_motor_w));
	map(0xd0, 0xd0).mirror(0x07).w(FUNC(wp2450_state::linefeed_motor_w));
	map(0xd8, 0xd8).mirror(0x07).w(FUNC(wp2450_state::solenoid_w));
	map(0xe0, 0xe0).mirror(0x07).w(FUNC(wp2450_state::bank_w));
	map(0xf0, 0xf0).mirror(0x07).w(FUNC(wp2450_state::buzzer_w));
	map(0xf8, 0xf8).mirror(0x07).w(FUNC(wp2450_state::timer_ack_w));
}


//**************************************************************************
//  INPUT DEFINITIONS
//**************************************************************************

static INPUT_PORTS_START( wp2450 )
	PORT_START("PB")
	PORT_CONFNAME(0x01, 0x00, "Top Cover")
	PORT_CONFSETTING(   0x00, "Closed")
	PORT_CONFSETTING(   0x01, "Open")
	PORT_BIT(0x02, IP_ACTIVE_LOW,  IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW,  IPT_CUSTOM) PORT_READ_LINE_MEMBER(FUNC(wp2450_state::carrier_index_r))
	PORT_BIT(0x08, IP_ACTIVE_LOW,  IPT_UNUSED)
	PORT_BIT(0xf0, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("PC") // solder points S0-S5
	PORT_BIT(0x0f, IP_ACTIVE_LOW, IPT_UNUSED) // country, all open: USA
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_CONFNAME(0x20, 0x20, "Page Length")
	PORT_CONFSETTING(   0x20, "70 lines")
	PORT_CONFSETTING(   0x00, "66 lines")
	PORT_BIT(0xc0, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("KO0")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_HOME)       PORT_CHAR(UCHAR_MAMEKEY(HOME)) PORT_NAME("Menu  P Up")
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_M)          PORT_CHAR('m') PORT_CHAR('M')  PORT_NAME("m  M  M Code")
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_COMMA)      PORT_CHAR(',')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_O)          PORT_CHAR('o') PORT_CHAR('O')  PORT_NAME("o  O  Operate")
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_0)          PORT_CHAR('0') PORT_CHAR(')')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS)      PORT_CHAR('-') PORT_CHAR('_')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_P)          PORT_CHAR('p') PORT_CHAR('P')  PORT_NAME("p  P  Print")

	PORT_START("KO1")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_RIGHT)      PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_B)          PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_N)          PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_U)          PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_J)          PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_9)          PORT_CHAR('9') PORT_CHAR('(')  PORT_NAME("9  (  T Clr")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_I)          PORT_CHAR('i') PORT_CHAR('I')  PORT_NAME("i  I  Insert")

	PORT_START("KO2")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_PGUP)       PORT_CHAR(UCHAR_MAMEKEY(PGUP)) PORT_NAME("P Ins  P Break")
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_G)          PORT_CHAR('g') PORT_CHAR('G')  PORT_NAME("g  G  Go To")
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_V)          PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_H)          PORT_CHAR('h') PORT_CHAR('H')  PORT_NAME("h  H  Help")
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_7)          PORT_CHAR('7') PORT_CHAR('&')  PORT_NAME("7  &  T Set")
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_8)          PORT_CHAR('8') PORT_CHAR('*')  PORT_NAME("8  *  DT Set")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Y)          PORT_CHAR('y') PORT_CHAR('Y')

	PORT_START("KO3")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_UP)         PORT_CHAR(UCHAR_MAMEKEY(UP))   PORT_NAME(u8"\u2191  Pre S") // ↑
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_C)          PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F)          PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_T)          PORT_CHAR('t') PORT_CHAR('T')  PORT_NAME("t  T  Temp")
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_6)          PORT_CHAR('6') PORT_CHAR(U'¢')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_5)          PORT_CHAR('5') PORT_CHAR('%')  PORT_NAME("5  %  R Mar")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_R)          PORT_CHAR('r') PORT_CHAR('R')

	PORT_START("KO4")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_TAB)        PORT_CHAR(9)                   PORT_NAME("Tab  P Ind")
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_D)          PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_X)          PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_E)          PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_3)          PORT_CHAR('3') PORT_CHAR('#')  PORT_NAME("3  #  M Rel")
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_4)          PORT_CHAR('4') PORT_CHAR('$')  PORT_NAME("4  $  L Mar")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_W)          PORT_CHAR('w') PORT_CHAR('W')

	PORT_START("KO5")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_STOP)       PORT_CHAR('.')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH)      PORT_CHAR('/') PORT_CHAR('?')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_QUOTE)      PORT_CHAR('\'') PORT_CHAR('"')
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_K)          PORT_CHAR('k') PORT_CHAR('K')  PORT_NAME("k  K  KB")
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_L)          PORT_CHAR('l') PORT_CHAR('L')  PORT_NAME("l  L  L Ind")
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_EQUALS)     PORT_CHAR('=') PORT_CHAR('+')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_TILDE)      PORT_CHAR(U'±') PORT_CHAR(U'°')

	PORT_START("KO6")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_CAPSLOCK)   PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK)) PORT_NAME("Shift Lock  Caps")
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_A)          PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_S)          PORT_CHAR('s') PORT_CHAR('S')  PORT_NAME("s  S  S Code")
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Z)          PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_2)          PORT_CHAR('2') PORT_CHAR('@')  PORT_NAME("2  @  Line")
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_1)          PORT_CHAR('1') PORT_CHAR('!')  PORT_NAME("1  !  Pitch")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Q)          PORT_CHAR('q') PORT_CHAR('Q')

	PORT_START("KO7")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LSHIFT)     PORT_CODE(KEYCODE_RSHIFT)      PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_DEL)        PORT_CHAR(UCHAR_MAMEKEY(DEL))  PORT_NAME("Correct")
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_PGDN)       PORT_CHAR(UCHAR_MAMEKEY(PGDN)) PORT_NAME("Word Out  Line Out")
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SPACE)      PORT_CHAR(' ')
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSPACE)  PORT_CHAR(8)                   PORT_NAME("Backspace  BS 1")
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ESC)        PORT_CHAR(UCHAR_MAMEKEY(ESC))  PORT_NAME("Cancel  P Down")
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F1)         PORT_CHAR(UCHAR_MAMEKEY(F1))   PORT_NAME("TW/WP  Layout")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ENTER)      PORT_CHAR(13)                  PORT_NAME("Return")

	PORT_START("KO8")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LEFT)       PORT_CHAR(UCHAR_MAMEKEY(LEFT))
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_DOWN)       PORT_CHAR(UCHAR_MAMEKEY(DOWN)) PORT_NAME(u8"\u2193  Next S") // ↓
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LCONTROL)   PORT_CHAR(UCHAR_SHIFT_2)       PORT_NAME("Code")
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_OPENBRACE)  PORT_CHAR(U'½') PORT_CHAR(U'¼')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_COLON)      PORT_CHAR(';') PORT_CHAR(':')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F2)         PORT_CHAR(UCHAR_MAMEKEY(F2))   PORT_NAME("File  Gram")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']') PORT_CHAR('[')
INPUT_PORTS_END

u8 wp2450_state::keyboard_r()
{
	return (m_key_select < m_keys.size()) ? m_keys[m_key_select]->read() : 0xff;
}

void wp2450_state::keyboard_w(u8 data)
{
	m_key_select = data & 0x0f;
}


//**************************************************************************
//  VIDEO
//**************************************************************************

void wp2450_state::video_address_w(offs_t offset, u8 data)
{
	if (offset)
		m_video_address = (data << 8) | (m_video_address & 0x00ff);
	else
		m_video_address = (m_video_address & 0xff00) | data;
}

void wp2450_state::video_data_w(u8 data)
{
	m_vram[m_video_address & 0x7fff] = data;

	if (!BIT(m_video_control, 3))
		m_video_address++;
}

u8 wp2450_state::video_data_r()
{
	u8 const data = m_vram[m_video_address & 0x7fff];

	if (!machine().side_effects_disabled() && !BIT(m_video_control, 2))
		m_video_address++;

	return data;
}

void wp2450_state::cursor_address_w(offs_t offset, u8 data)
{
	if (offset)
		m_cursor_address = (data << 8) | (m_cursor_address & 0x00ff);
	else
		m_cursor_address = (m_cursor_address & 0xff00) | data;

	LOGMASKED(LOG_VIDEO, "cursor address %04x (row %d column %d)\n", m_cursor_address, m_cursor_address >> 8, m_cursor_address & 0xff);
}

// 7-------  cursor enable
// -6------  cursor blink
// --54----  cursor size
// ----3---  disable address increment after write
// -----2--  disable address increment after read
// ------1-  display enable
// -------0  reverse video

void wp2450_state::video_control_w(u8 data)
{
	if ((m_video_control ^ data) & 0xf3)
		LOGMASKED(LOG_VIDEO, "%s: video control %02x\n", machine().describe_context(), data);

	m_video_control = data;
}

u32 wp2450_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	if (!BIT(m_video_control, 1))
	{
		bitmap.fill(rgb_t::black(), cliprect);
		return 0;
	}

	// character row in the high byte and column in the low byte, rows are 16 lines high
	static constexpr int cursor_top[4] = { 0, 14, 8, 0 };
	int const cursor_line = (m_cursor_address >> 8) * 16;
	int const cursor_column = m_cursor_address & 0xff;
	int const cursor_first = cursor_line + cursor_top[BIT(m_video_control, 4, 2)];
	bool const cursor_on = BIT(m_video_control, 7) && (!BIT(m_video_control, 6) || BIT(screen.frame_number(), 5));
	u8 const reverse = BIT(m_video_control, 0) ? 0xff : 0x00;

	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
	{
		u32 *dest = &bitmap.pix(y);

		for (int x = 0; x < BYTES_PER_LINE; x++)
		{
			u8 data = m_vram[y * BYTES_PER_LINE + x] ^ reverse;

			if (cursor_on && x == cursor_column && y >= cursor_first && y < cursor_line + 16)
				data ^= 0xff;

			for (int b = 7; b >= 0; b--)
				*dest++ = BIT(data, b) ? rgb_t::white() : rgb_t::black();
		}
	}

	return 0;
}


//**************************************************************************
//  PRINTER MECHANISM
//**************************************************************************

// returns the signed number of half steps; phases are active low, A is bit 3
int wp2450_state::stepper::update(u8 data)
{
	// phases       none ABCD                      ABC,ABD.. are not used
	static constexpr s8 position[16] = { -1, -1, -1, 2, -1, -1, 0, 1, -1, 4, -1, 3, 6, 5, 7, -1 };

	int const next = position[data & 0x0f];
	if (next < 0)
		return 0;

	int delta = (next - phase) & 7;
	phase = next;

	if (delta == 4)
		return 0; // no net torque

	return (delta > 4) ? delta - 8 : delta;
}

int wp2450_state::carrier_index_r()
{
	// closed near the left end, and also while the correction tape is raised
	return (m_carrier <= 2 * 20) || m_ribbon_lifted;
}

void wp2450_state::carrier_motor_w(u8 data)
{
	m_carrier = std::clamp(m_carrier + m_carrier_motor.update(data), 0, CARRIER_RANGE);
	LOGMASKED(LOG_MOTOR, "%s: carrier %x -> %d\n", machine().describe_context(), data & 0x0f, m_carrier);
}

void wp2450_state::wheel_motor_w(u8 data)
{
	m_wheel = (m_wheel + 384 + m_wheel_motor.update(data)) % 384;
	LOGMASKED(LOG_MOTOR, "%s: wheel %x -> %d\n", machine().describe_context(), data & 0x0f, m_wheel);
}

void wp2450_state::linefeed_motor_w(u8 data)
{
	m_paper -= m_linefeed_motor.update(data);

	if (m_paper - m_line_paper >= 48)
	{
		print_line();
		m_line_paper += 64;
	}
	else if (m_paper - m_line_paper <= -48)
	{
		// rolled back, the printout can only go forward
		if (std::any_of(std::begin(m_line), std::end(m_line), [] (u8 spoke) { return spoke != 0; }))
			print_line();
		m_line_paper -= 64;
	}

	LOGMASKED(LOG_MOTOR, "%s: line feed %x -> %d\n", machine().describe_context(), data & 0x0f, m_paper);
}

// ----3---  wheel motor full power
// -----2--  correction magnet, active low
// ------1-  ribbon (hammer) magnet, active low
// -------0  DC motor

void wp2450_state::solenoid_w(u8 data)
{
	u8 const energized = m_solenoid & ~data;
	m_solenoid = data;

	// the first activation raises the correction tape, the second one lowers it
	if (BIT(energized, 2))
		m_ribbon_lifted = !m_ribbon_lifted;

	// the magnet is pulsed to strike small characters softly, further pulses find the same spoke in place
	if (BIT(energized, 1))
		strike();
}

void wp2450_state::strike()
{
	LOGMASKED(LOG_PRINT, "strike: carrier %d wheel %d paper %d%s\n", m_carrier, m_wheel, m_paper, m_ribbon_lifted ? " (correction)" : "");

	static constexpr int UNDERSCORE = 55 + 1;
	int const spoke = (m_wheel / 4) + 1;
	int position = m_carrier / 2;

	// bold characters are struck twice with a slight offset
	for (int i = std::max(position - 2, 0); i <= std::min<int>(position + 2, std::size(m_line) - 1); i++)
	{
		if (m_line[i])
			position = i;
	}

	if (m_ribbon_lifted)
		m_line[position] = 0;
	else if (!m_line[position] || spoke != UNDERSCORE)
		m_line[position] = spoke;
}

void wp2450_state::print_line()
{
	// US daisy wheel, worked out by typing each character. A few spokes have not been identified.
	static constexpr char16_t wheel[96] =
	{
		'a', 'i', 'o', 'c', 't', 'm', 'l', 'h', 'p', 'n', 'b', 'f',
		'g', 'u', 'k', 'v', 'd', 'y', 'z', 'q', 'x', 'j', 'w', '/',
		'%', '1', '3', '2', '4', '5', '6', '7', '8', '0', '9', '$',
		0xbd, 0xfffd, 0xbc, '#', 0xfffd, 0xb1, 0xfffd, 0xa2, 0xfffd, 0xfffd, '@', '!',
		']', 0xb0, '[', 0xfffd, 'R', '\'', 'Q', '_', 'O', 'J', 'G', '?',
		'D', '"', 'C', '-', 'F', 'E', '=', 'B', 'V', '&', 'Y', 'A',
		'T', 'L', 'S', 'P', 'Z', '*', 'X', '+', 'K', ')', 'H', '(',
		'U', 'I', 'N', ';', 'W', ':', 'M', ',', '.', 'e', 'r', 's'
	};

	// find the pitch, 10, 12 or 15 characters per inch
	int pitch = 0;
	for (int candidate : { 12, 10, 8 })
	{
		int last = -1;
		bool fits = true;
		for (int i = 0; i < int(std::size(m_line)); i++)
		{
			if (m_line[i])
			{
				if (last >= 0 && ((i - last) % candidate))
					fits = false;
				last = i;
			}
		}
		if (fits)
		{
			pitch = candidate;
			break;
		}
	}
	if (!pitch)
		pitch = 8; // proportional spacing

	int column = 0;
	for (int i = 0; i < int(std::size(m_line)); i++)
	{
		if (!m_line[i])
			continue;

		for ( ; column < i / pitch; column++)
			m_printer->output(' ');

		for (char const c : utf8_from_uchar(wheel[m_line[i] - 1]))
			m_printer->output(c);
		column++;
		m_line[i] = 0;
	}
	m_printer->output('\n');
}


//**************************************************************************
//  MACHINE EMULATION
//**************************************************************************

// the CPU has no DMA acknowledge, it addresses the data register during a transfer too
void wp2450_state::fdc_drq_w(int state)
{
	m_fdc_drq = bool(state);
	m_maincpu->set_input_line(Z180_INPUT_LINE_DREQ0, state);
}

// Besides the documented abort command (ff), the software writes e1 to switch the motor on and
// d1 to switch it off. It then waits for the drive to be ready before issuing any command, so
// the motor control of the FDC device, which is triggered by commands, comes too late.
void wp2450_state::fdc_abort_w(u8 data)
{
	floppy_image_device *const floppy = m_floppy->get_device();

	if (data == 0xe1 || data == 0xd1)
	{
		if (floppy)
			floppy->mon_w(data == 0xd1);
	}
	else
		m_fdc->abort_w(data);
}

u8 wp2450_state::fdc_extstat_r()
{
	floppy_image_device *const floppy = m_floppy->get_device();

	// bit 0 is the motor of drive 0
	return (m_fdc->extstat_r() & 0xfe) | ((floppy && !floppy->mon_r()) ? 0x01 : 0x00);
}

u8 wp2450_state::fdc_data_r()
{
	return m_fdc_drq ? m_fdc->dma_r() : m_fdc->fifo_r();
}

void wp2450_state::fdc_data_w(u8 data)
{
	if (m_fdc_drq)
		m_fdc->dma_w(data);
	else
		m_fdc->fifo_w(data);
}

void wp2450_state::bank_w(u8 data)
{
	// expansion to 1 MB, this ROM is half the size
	m_dictbank->set_entry(data & 0x03);
}

void wp2450_state::buzzer_w(u8 data)
{
	m_buzzer->set_state(BIT(~data, 0));
}

void wp2450_state::timer_ack_w(u8 data)
{
	m_maincpu->set_input_line(INPUT_LINE_IRQ1, CLEAR_LINE);
}

TIMER_DEVICE_CALLBACK_MEMBER(wp2450_state::timer_tick)
{
	m_maincpu->set_input_line(INPUT_LINE_IRQ1, ASSERT_LINE);
}

void wp2450_state::machine_start()
{
	m_dictbank->configure_entries(0, 4, &m_rom[0], 0x20000);

	// wherever the last user left it
	m_carrier = 2 * 240;

	save_item(NAME(m_video_address));
	save_item(NAME(m_cursor_address));
	save_item(NAME(m_video_control));
	save_item(NAME(m_key_select));
	save_item(NAME(m_fdc_drq));
	save_item(NAME(m_carrier_motor.phase));
	save_item(NAME(m_wheel_motor.phase));
	save_item(NAME(m_linefeed_motor.phase));
	save_item(NAME(m_solenoid));
	save_item(NAME(m_carrier));
	save_item(NAME(m_wheel));
	save_item(NAME(m_paper));
	save_item(NAME(m_ribbon_lifted));
	save_item(NAME(m_line));
	save_item(NAME(m_line_paper));
}

void wp2450_state::machine_reset()
{
	m_video_control = 0;
	m_key_select = 0;
	m_solenoid = 0xff;
	m_dictbank->set_entry(2);
	m_buzzer->set_state(0);
	m_maincpu->set_input_line(INPUT_LINE_IRQ1, CLEAR_LINE);
}


//**************************************************************************
//  MACHINE DEFINITIONS
//**************************************************************************

static void wp2450_floppies(device_slot_interface &device)
{
	device.option_add("35dd", FLOPPY_35_DD);
}

void wp2450_state::wp2450(machine_config &config)
{
	HD64180RP(config, m_maincpu, 12.288_MHz_XTAL / 2);
	m_maincpu->set_addrmap(AS_PROGRAM, &wp2450_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &wp2450_state::io_map);
	// use the end of TEND0: the CPU core asserts it while still waiting for the last DREQ0,
	// and the FDC must get or give the last byte before the transfer is terminated
	m_maincpu->tend0_wr_callback().set(m_fdc, FUNC(hd63266f_device::tc_line_w)).invert();

	TIMER(config, "timer").configure_periodic(FUNC(wp2450_state::timer_tick), attotime::from_hz(1000));

	SCREEN(config, m_screen);
	m_screen->set_raw(15'330'000, 118 * 8, 0, BYTES_PER_LINE * 8, 270, 0, VISIBLE_LINES);
	m_screen->set_physical_aspect(187, 72);
	m_screen->set_color(rgb_t(0xff, 0xe0, 0x30));
	m_screen->set_screen_update(FUNC(wp2450_state::screen_update));

	SPEAKER(config, "mono").front_center();
	BEEP(config, m_buzzer, 4'000).add_route(ALL_OUTPUTS, "mono", 0.5);

	PRINTER(config, m_printer);

	HD63266F(config, m_fdc, 16_MHz_XTAL);
	m_fdc->drq_wr_callback().set(FUNC(wp2450_state::fdc_drq_w));
	m_fdc->inp_rd_callback().set([this] () { return m_floppy->get_device() ? m_floppy->get_device()->dskchg_r() : 1; });
	FLOPPY_CONNECTOR(config, m_floppy, wp2450_floppies, "35dd", floppy_image_device::default_pc_floppy_formats).enable_sound(true);
}


//**************************************************************************
//  ROM DEFINITIONS
//**************************************************************************

ROM_START( wp2450ds )
	ROM_REGION(0x80000, "maincpu", 0)
	ROM_LOAD("ua8504001.6", 0x00000, 0x80000, CRC(c515ab07) SHA1(2e99eb22e9e8ed613d1490f56b2a9296474db2e0))
ROM_END

} // anonymous namespace


//    YEAR  NAME      PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY    FULLNAME     FLAGS
COMP( 1993, wp2450ds, 0,      0,      wp2450,  wp2450, wp2450_state, empty_init, "Brother", "WP-2450DS", MACHINE_SUPPORTS_SAVE )
