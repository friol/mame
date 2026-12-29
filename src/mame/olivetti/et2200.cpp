// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Olivetti ET 2200 electronic typewriter with "ETV kit" (simulation)

    An office daisywheel typewriter that acts as keyboard and printer of the
    ETV 2900.  No ROMs are dumped.  The protocol was worked out from
    ETV2_DD.SYS, the device driver on the ETV 2900 system disk; the serial
    format is the one programmed by the BIOS, 8 data bits, no parity.  The speed
    of 9600 baud is a guess, from the delay the driver leaves between bytes.

    From the typewriter:
    AA          link established, sent until acknowledged with 81
    00-3F       key pressed
    40-7F       key released
    80-BF       key pressed, second group
    C0-EF       key released, second group
    F0          command received
    F1          printing or movement completed
    F2          precedes the answer to an inquiry
    F3-F8       cover, paper and other conditions (not simulated)

    To the typewriter, with the number of parameter bytes and the reply:
    01  2  -            end of link
    03  0  F2 + 6       margins
    04  0  F1
    05  2  F0           horizontal movement
    06  0  F2 + 2       carriage position
    08  0  F1
    0A  0  F0
    0B  0  F0
    0D  0  F2 + 1
    0E  0  F2 + 1       pitch
    0F  0  F2 + 8       identification
    11  2  F1           character table: count, followed by as many bytes and F1
    12  2  F0           vertical movement
    14  1  F0
    15  0  -
    18  13 F0, F1       print: horizontal and vertical movements before and after,
                        character and attributes
    19  4  F1           print settings
    1A  2  F1
    1E  0  F2 + 3
    1F  0  F2 + 1

    TODO:
    - Most of the values given in answer to the inquiries are made up
    - Printed output
    - Key repeat

***************************************************************************/

#include "emu.h"
#include "et2200.h"

#define LOG_COMMAND (1U << 1)

#define VERBOSE (0)
#include "logmacro.h"


DEFINE_DEVICE_TYPE(ET2200, et2200_device, "et2200", "Olivetti ET 2200 typewriter")


static INPUT_PORTS_START(et2200)
	PORT_START("KEY00")
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x01)
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Q) PORT_CHAR('q') PORT_CHAR('Q') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x02)
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_A) PORT_CHAR('a') PORT_CHAR('A') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x03)
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('@') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x04)
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Z) PORT_CHAR('z') PORT_CHAR('Z') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x05)
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_W) PORT_CHAR('w') PORT_CHAR('W') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x06)
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_S) PORT_CHAR('s') PORT_CHAR('S') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x07)
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x08)
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_X) PORT_CHAR('x') PORT_CHAR('X') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x09)
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_E) PORT_CHAR('e') PORT_CHAR('E') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x0a)
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_D) PORT_CHAR('d') PORT_CHAR('D') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x0b)
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x0c)
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_C) PORT_CHAR('c') PORT_CHAR('C') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x0d)
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_R) PORT_CHAR('r') PORT_CHAR('R') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x0e)
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F) PORT_CHAR('f') PORT_CHAR('F') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x0f)

	PORT_START("KEY10")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x10)
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_V) PORT_CHAR('v') PORT_CHAR('V') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x11)
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_T) PORT_CHAR('t') PORT_CHAR('T') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x12)
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_G) PORT_CHAR('g') PORT_CHAR('G') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x13)
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR('^') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x14)
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_B) PORT_CHAR('b') PORT_CHAR('B') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x15)
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Y) PORT_CHAR('y') PORT_CHAR('Y') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x16)
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_H) PORT_CHAR('h') PORT_CHAR('H') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x17)
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('&') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x18)
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_N) PORT_CHAR('n') PORT_CHAR('N') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x19)
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_U) PORT_CHAR('u') PORT_CHAR('U') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x1a)
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_J) PORT_CHAR('j') PORT_CHAR('J') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x1b)
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('*') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x1c)
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_M) PORT_CHAR('m') PORT_CHAR('M') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x1d)
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_I) PORT_CHAR('i') PORT_CHAR('I') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x1e)
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_K) PORT_CHAR('k') PORT_CHAR('K') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x1f)

	PORT_START("KEY20")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR('(') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x20)
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',') PORT_CHAR('<') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x21)
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_O) PORT_CHAR('o') PORT_CHAR('O') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x22)
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_L) PORT_CHAR('l') PORT_CHAR('L') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x23)
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_0) PORT_CHAR('0') PORT_CHAR(')') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x24)
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_STOP) PORT_CHAR('.') PORT_CHAR('>') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x25)
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_P) PORT_CHAR('p') PORT_CHAR('P') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x26)
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_COLON) PORT_CHAR(';') PORT_CHAR(':') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x27)
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('_') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x28)
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH) PORT_CHAR('/') PORT_CHAR('?') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x29)
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR('[') PORT_CHAR('{') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x2a)
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_QUOTE) PORT_CHAR('\'') PORT_CHAR('"') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x2b)
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_EQUALS) PORT_CHAR('=') PORT_CHAR('+') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x2c)
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']') PORT_CHAR('}') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x2d)
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_TILDE) PORT_CHAR('`') PORT_CHAR('~') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x2e)
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSLASH) PORT_CHAR('\\') PORT_CHAR('|') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x2f)

	PORT_START("KEY30")
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Space") PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x31)

	PORT_START("KEY80")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F3") PORT_CODE(KEYCODE_F3) PORT_CHAR(UCHAR_MAMEKEY(F3)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x80)
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Page Up") PORT_CODE(KEYCODE_PGUP) PORT_CHAR(UCHAR_MAMEKEY(PGUP)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x81)
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Page Down") PORT_CODE(KEYCODE_PGDN) PORT_CHAR(UCHAR_MAMEKEY(PGDN)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x82)
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Scroll Lock") PORT_CODE(KEYCODE_SCRLOCK) PORT_CHAR(UCHAR_MAMEKEY(SCRLOCK)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x83)
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Print") PORT_CODE(KEYCODE_F12) PORT_CHAR(UCHAR_MAMEKEY(F12)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x84)
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Up") PORT_CODE(KEYCODE_UP) PORT_CHAR(UCHAR_MAMEKEY(UP)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x85)
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Down") PORT_CODE(KEYCODE_DOWN) PORT_CHAR(UCHAR_MAMEKEY(DOWN)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x86)
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Right") PORT_CODE(KEYCODE_RIGHT) PORT_CHAR(UCHAR_MAMEKEY(RIGHT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x87)
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Left") PORT_CODE(KEYCODE_LEFT) PORT_CHAR(UCHAR_MAMEKEY(LEFT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x88)
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F10") PORT_CODE(KEYCODE_F10) PORT_CHAR(UCHAR_MAMEKEY(F10)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x89)
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Tab") PORT_CODE(KEYCODE_TAB) PORT_CHAR('\t') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x8a)
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Caps Lock") PORT_CODE(KEYCODE_CAPSLOCK) PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x8b)
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Left Shift") PORT_CODE(KEYCODE_LSHIFT) PORT_CHAR(UCHAR_SHIFT_1) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x8c)
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Command") PORT_CODE(KEYCODE_LCONTROL) PORT_CHAR(UCHAR_SHIFT_2) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x8d)
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Right Shift") PORT_CODE(KEYCODE_RSHIFT) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x8e)
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Code") PORT_CODE(KEYCODE_LALT) PORT_CHAR(UCHAR_MAMEKEY(LALT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x8f)

	PORT_START("KEY90")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Backspace") PORT_CODE(KEYCODE_BACKSPACE) PORT_CHAR(8) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x90)
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Return") PORT_CODE(KEYCODE_ENTER) PORT_CHAR(13) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x92)
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F5") PORT_CODE(KEYCODE_F5) PORT_CHAR(UCHAR_MAMEKEY(F5)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x93)
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("*") PORT_CODE(KEYCODE_ASTERISK) PORT_CHAR(UCHAR_MAMEKEY(ASTERISK)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x94)
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Delete") PORT_CODE(KEYCODE_DEL) PORT_CHAR(UCHAR_MAMEKEY(DEL)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x95)
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad +") PORT_CODE(KEYCODE_PLUS_PAD) PORT_CHAR(UCHAR_MAMEKEY(PLUS_PAD)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x98)
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 5") PORT_CODE(KEYCODE_5_PAD) PORT_CHAR(UCHAR_MAMEKEY(5_PAD)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x99)
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("< >") PORT_CODE(KEYCODE_BACKSLASH2) PORT_CHAR(UCHAR_MAMEKEY(BACKSLASH2)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x9b)
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Esc") PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::key_changed), 0x9c)
	PORT_START("LINK")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Link") PORT_CODE(KEYCODE_F11) PORT_CHAR(UCHAR_MAMEKEY(F11)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(et2200_device::link_key), 0)
INPUT_PORTS_END

ioport_constructor et2200_device::device_input_ports() const
{
	return INPUT_PORTS_NAME(et2200);
}


et2200_device::et2200_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock) :
	device_t(mconfig, ET2200, tag, owner, clock),
	device_serial_interface(mconfig, *this),
	m_txd_cb(*this),
	m_send_timer(nullptr),
	m_link_timer(nullptr),
	m_head(0),
	m_tail(0),
	m_received(0),
	m_expected(0),
	m_table(0),
	m_linked(false)
{
}

void et2200_device::device_start()
{
	m_send_timer = timer_alloc(FUNC(et2200_device::send_tick), this);
	m_link_timer = timer_alloc(FUNC(et2200_device::link_tick), this);

	std::fill(std::begin(m_fifo), std::end(m_fifo), 0);
	std::fill(std::begin(m_block), std::end(m_block), 0);

	save_item(NAME(m_fifo));
	save_item(NAME(m_head));
	save_item(NAME(m_tail));
	save_item(NAME(m_block));
	save_item(NAME(m_received));
	save_item(NAME(m_expected));
	save_item(NAME(m_table));
	save_item(NAME(m_linked));
}

void et2200_device::device_reset()
{
	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_1);
	set_rate(9600);
	receive_register_reset();
	transmit_register_reset();
	m_txd_cb(1);

	m_head = m_tail = 0;
	m_received = m_expected = m_table = 0;
	m_linked = false;

	m_send_timer->adjust(attotime::from_msec(4), 0, attotime::from_msec(4));
	m_link_timer->adjust(attotime::from_msec(500), 0, attotime::from_msec(500));
}


//**************************************************************************
//  TRANSMISSION
//**************************************************************************

void et2200_device::tra_callback()
{
	m_txd_cb(transmit_register_get_data_bit());
}

void et2200_device::queue(u8 data)
{
	u8 const next = (m_head + 1) % std::size(m_fifo);
	if (next != m_tail)
	{
		m_fifo[m_head] = data;
		m_head = next;
	}
}

void et2200_device::reply(std::initializer_list<u8> data)
{
	for (u8 const b : data)
		queue(b);
}

TIMER_CALLBACK_MEMBER(et2200_device::send_tick)
{
	if (m_head != m_tail && is_transmit_register_empty())
	{
		transmit_register_setup(m_fifo[m_tail]);
		m_tail = (m_tail + 1) % std::size(m_fifo);
	}
}

// the operator would press a key once the system unit asks for it
TIMER_CALLBACK_MEMBER(et2200_device::link_tick)
{
	if (m_linked)
		m_link_timer->adjust(attotime::never);
	else if (m_head == m_tail)
		queue(0xaa);
}

INPUT_CHANGED_MEMBER(et2200_device::link_key)
{
	if (newval)
		queue(0xaa);
}

INPUT_CHANGED_MEMBER(et2200_device::key_changed)
{
	if (m_linked)
		queue(param | (newval ? 0x00 : 0x40));
}


//**************************************************************************
//  RECEPTION
//**************************************************************************

void et2200_device::rcv_complete()
{
	receive_register_extract();
	u8 const data = get_received_char();

	// contents of a character table
	if (m_table)
	{
		if (!--m_table)
			queue(0xf1);
		return;
	}

	if (!m_received)
	{
		switch (data)
		{
		case 0x01: case 0x05: case 0x11: case 0x12: case 0x1a:
			m_expected = 3;
			break;
		case 0x14:
			m_expected = 2;
			break;
		case 0x18:
			m_expected = 14;
			break;
		case 0x19:
			m_expected = 5;
			break;
		default:
			m_expected = 1;
			break;
		}
	}

	m_block[m_received++] = data;
	if (m_received == m_expected)
	{
		m_received = 0;
		execute();
	}
}

void et2200_device::execute()
{
	std::string params;
	for (int i = 1; i < m_expected; i++)
		params += util::string_format(" %02x", m_block[i]);
	LOGMASKED(LOG_COMMAND, "command %02x%s\n", m_block[0], params);

	switch (m_block[0])
	{
	case 0x81:
		m_linked = true;
		m_head = m_tail; // drop any other link request
		queue(0xf0);
		break;

	case 0x01:
		m_linked = false;
		break;

	case 0x05: case 0x0a: case 0x0b: case 0x12: case 0x14:
		queue(0xf0);
		break;

	case 0x04: case 0x08: case 0x19: case 0x1a:
		queue(0xf1);
		break;

	case 0x11:
		m_table = m_block[1];
		queue(0xf1);
		break;

	case 0x18:
		reply({ 0xf0, 0xf1 });
		break;

	case 0x03:
		reply({ 0xf2, 0x3c, 0x00, 0xc0, 0x03, 0x00, 0x00 });
		break;

	case 0x06:
		reply({ 0xf2, 0x3c, 0x00 });
		break;

	case 0x0d: case 0x0e: case 0x1f:
		reply({ 0xf2, 0x00 });
		break;

	case 0x0f:
		reply({ 0xf2, 0x01, 0x88, 0x00, 0x00, 0x00, 0x2f, 0x00, 0x00 });
		break;

	case 0x1e:
		reply({ 0xf2, 0x00, 0x00, 0x00 });
		break;

	case 0x15:
		break;

	default:
		logerror("unknown command %02x\n", m_block[0]);
		break;
	}
}
