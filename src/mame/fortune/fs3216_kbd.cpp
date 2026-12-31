// license:BSD-3-Clause
// copyright-holders:friol
/****************************************************************************

    Fortune Systems 32:16 keyboard (high-level emulation)

    The keyboard talks to the computer at 2400 baud. Most keys send ASCII
    codes, while special keys send $01, a letter and $0d. The codes are
    listed in the FOR:PRO termcap entry for the console:

        a-p         F1 to F16
        q           Execute
        w x y z     cursor left, up, down, right
        @ ?         Help, Home

    The computer sends $07 to sound the bell.

    TODO:
    - only the codes are known, not the actual layout
    - shifted function keys are assumed to send capital letters, which the
      boot ROM also accepts for Execute
    - bell pitch and duration are guesses

****************************************************************************/

#include "emu.h"
#include "fs3216_kbd.h"

#include "speaker.h"


DEFINE_DEVICE_TYPE(FS3216_KEYBOARD, fs3216_keyboard_device, "fs3216_kbd", "Fortune Systems 32:16 Keyboard (HLE)")


#define FS3216_KEY(bit, code, name, param) \
	PORT_BIT(1U << (bit), IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(code) PORT_NAME(name) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(fs3216_keyboard_device::special_key), param)

static INPUT_PORTS_START(fs3216_keyboard)
	PORT_INCLUDE(generic_keyboard)

	PORT_START("SPECIAL1")
	FS3216_KEY( 0, KEYCODE_F1,        "F1",      'a')
	FS3216_KEY( 1, KEYCODE_F2,        "F2",      'b')
	FS3216_KEY( 2, KEYCODE_F3,        "F3",      'c')
	FS3216_KEY( 3, KEYCODE_F4,        "F4",      'd')
	FS3216_KEY( 4, KEYCODE_F5,        "F5",      'e')
	FS3216_KEY( 5, KEYCODE_F6,        "F6",      'f')
	FS3216_KEY( 6, KEYCODE_F7,        "F7",      'g')
	FS3216_KEY( 7, KEYCODE_F8,        "F8",      'h')
	FS3216_KEY( 8, KEYCODE_F9,        "F9",      'i')
	FS3216_KEY( 9, KEYCODE_F10,       "F10",     'j')
	FS3216_KEY(10, KEYCODE_F11,       "F11",     'k')
	FS3216_KEY(11, KEYCODE_F12,       "F12",     'l')
	FS3216_KEY(12, KEYCODE_F13,       "F13",     'm')
	FS3216_KEY(13, KEYCODE_F14,       "F14",     'n')
	FS3216_KEY(14, KEYCODE_F15,       "F15",     'o')
	FS3216_KEY(15, KEYCODE_SCRLOCK,   "F16",     'p')

	PORT_START("SPECIAL2")
	FS3216_KEY( 0, KEYCODE_ENTER_PAD, "Execute", 'q')
	FS3216_KEY( 1, KEYCODE_LEFT,      "Left",    'w')
	FS3216_KEY( 2, KEYCODE_UP,        "Up",      'x')
	FS3216_KEY( 3, KEYCODE_DOWN,      "Down",    'y')
	FS3216_KEY( 4, KEYCODE_RIGHT,     "Right",   'z')
	FS3216_KEY( 5, KEYCODE_END,       "Help",    '@')
	FS3216_KEY( 6, KEYCODE_HOME,      "Home",    '?')
INPUT_PORTS_END


fs3216_keyboard_device::fs3216_keyboard_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock)
	: generic_keyboard_device(mconfig, FS3216_KEYBOARD, tag, owner, clock)
	, device_buffered_serial_interface(mconfig, *this)
	, m_beeper(*this, "beeper")
	, m_modifiers(*this, "GENKBD_MOD")
	, m_txd_cb(*this)
	, m_repeat_timer(nullptr)
	, m_bell_timer(nullptr)
	, m_repeat_code(0)
{
}

ioport_constructor fs3216_keyboard_device::device_input_ports() const
{
	return INPUT_PORTS_NAME(fs3216_keyboard);
}

void fs3216_keyboard_device::device_add_mconfig(machine_config &config)
{
	SPEAKER(config, "mono").front_center();
	BEEP(config, m_beeper, 1000).add_route(ALL_OUTPUTS, "mono", 0.25);
}

void fs3216_keyboard_device::device_start()
{
	generic_keyboard_device::device_start();

	m_repeat_timer = timer_alloc(FUNC(fs3216_keyboard_device::repeat), this);
	m_bell_timer = timer_alloc(FUNC(fs3216_keyboard_device::bell_off), this);

	save_item(NAME(m_repeat_code));
}

void fs3216_keyboard_device::device_reset()
{
	generic_keyboard_device::device_reset();

	m_repeat_timer->adjust(attotime::never);
	m_bell_timer->adjust(attotime::never);
	m_beeper->set_state(0);

	clear_fifo();
	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_1);
	set_rate(2400);
	receive_register_reset();
	transmit_register_reset();
	m_txd_cb(1);
}

void fs3216_keyboard_device::tra_callback()
{
	m_txd_cb(transmit_register_get_data_bit());
}

void fs3216_keyboard_device::received_byte(u8 byte)
{
	if ((byte & 0x7f) == 0x07)
	{
		m_beeper->set_state(1);
		m_bell_timer->adjust(attotime::from_msec(100));
	}
}

void fs3216_keyboard_device::send_key(u8 code)
{
	transmit_byte(code);
}

void fs3216_keyboard_device::send_special(u8 code)
{
	transmit_byte(0x01);
	transmit_byte(code);
	transmit_byte(0x0d);
}

INPUT_CHANGED_MEMBER(fs3216_keyboard_device::special_key)
{
	if (newval)
	{
		m_repeat_code = param;
		if (BIT(m_modifiers->read(), 1) && param >= 'a' && param <= 'q')
			m_repeat_code &= ~0x20;
		send_special(m_repeat_code);

		// only the cursor keys repeat
		if (param >= 'w' && param <= 'z')
			m_repeat_timer->adjust(attotime::from_msec(500), 0, attotime::from_hz(15));
		else
			m_repeat_timer->adjust(attotime::never);
	}
	else if ((param & ~0x20) == (m_repeat_code & ~0x20))
		m_repeat_timer->adjust(attotime::never);
}

TIMER_CALLBACK_MEMBER(fs3216_keyboard_device::repeat)
{
	send_special(m_repeat_code);
}

TIMER_CALLBACK_MEMBER(fs3216_keyboard_device::bell_off)
{
	m_beeper->set_state(0);
}
