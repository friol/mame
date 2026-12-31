// license:BSD-3-Clause
// copyright-holders:friol
/*
 * ETH Zürich Ceres serial keyboard (high-level emulation)
 *
 * The keyboard sends 8 bit character codes at 300 baud. The hardware is not
 * documented, so the special key codes come from the software:
 *
 *   - $a4         SETUP (place the Oberon star marker)
 *   - $ac         No Scrl
 *   - $ad         Break
 *   - $c1 to $c4  cursor up, down, right, left
 *   - $ff         enters the interrupt handler's breakpoint trap
 *
 * The CBUG monitor expects even parity while Oberon expects none; sending two
 * stop bits and no parity suits both, as neither checks for parity errors.
 *
 * TODO:
 *   - identify the real keyboard, its layout and remaining special keys
 */

#include "emu.h"
#include "ceres_kbd.h"


DEFINE_DEVICE_TYPE(CERES_KEYBOARD, ceres_keyboard_device, "ceres_kbd", "ETH Zürich Ceres Keyboard (HLE)")


static INPUT_PORTS_START(ceres_keyboard)
	PORT_INCLUDE(generic_keyboard)

	PORT_START("SPECIAL")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_UP)     PORT_NAME("Up")      PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xc1)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_DOWN)   PORT_NAME("Down")    PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xc2)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_RIGHT)  PORT_NAME("Right")   PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xc3)
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LEFT)   PORT_NAME("Left")    PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xc4)
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F1)     PORT_NAME("Setup")   PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xa4)
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F2)     PORT_NAME("No Scrl") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xac)
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F3)     PORT_NAME("Break")   PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xad)
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F4)     PORT_NAME("Abort")   PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres_keyboard_device::special_key), 0xff)
INPUT_PORTS_END


ceres_keyboard_device::ceres_keyboard_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock)
	: generic_keyboard_device(mconfig, CERES_KEYBOARD, tag, owner, clock)
	, device_buffered_serial_interface(mconfig, *this)
	, m_txd_cb(*this)
	, m_repeat_timer(nullptr)
	, m_repeat_code(0)
{
}

ioport_constructor ceres_keyboard_device::device_input_ports() const
{
	return INPUT_PORTS_NAME(ceres_keyboard);
}

void ceres_keyboard_device::device_start()
{
	generic_keyboard_device::device_start();

	m_repeat_timer = timer_alloc(FUNC(ceres_keyboard_device::repeat), this);

	save_item(NAME(m_repeat_code));
}

void ceres_keyboard_device::device_reset()
{
	generic_keyboard_device::device_reset();

	m_repeat_timer->adjust(attotime::never);

	clear_fifo();
	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_2);
	set_tra_rate(300);
	receive_register_reset();
	transmit_register_reset();
	m_txd_cb(1);
}

void ceres_keyboard_device::tra_callback()
{
	m_txd_cb(transmit_register_get_data_bit());
}

void ceres_keyboard_device::send_key(u8 code)
{
	transmit_byte(code);
}

INPUT_CHANGED_MEMBER(ceres_keyboard_device::special_key)
{
	if (newval)
	{
		m_repeat_code = param;
		send_key(m_repeat_code);

		// only the cursor keys repeat
		if ((param & 0xf0) == 0xc0)
			m_repeat_timer->adjust(attotime::from_msec(500), 0, attotime::from_hz(15));
		else
			m_repeat_timer->adjust(attotime::never);
	}
	else if (param == m_repeat_code)
		m_repeat_timer->adjust(attotime::never);
}

TIMER_CALLBACK_MEMBER(ceres_keyboard_device::repeat)
{
	send_key(m_repeat_code);
}
