// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    AT&T UNIX PC keyboard and mouse

***************************************************************************/

#ifndef MAME_ATT_UNIXPC_KBD_H
#define MAME_ATT_UNIXPC_KBD_H

#pragma once

#include "diserial.h"


class unixpc_keyboard_device : public device_t, public device_buffered_serial_interface<64U>
{
public:
	unixpc_keyboard_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	auto txd_handler() { return m_txd_handler.bind(); }

	void rxd_w(int state) { device_buffered_serial_interface::rx_w(state); }

protected:
	// device_t implementation
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	// device_serial_interface implementation
	virtual void tra_callback() override;

private:
	virtual void received_byte(uint8_t byte) override;

	TIMER_CALLBACK_MEMBER(scan);
	void scan_mouse();
	void scan_keys();
	void reset_state();

	required_ioport_array<8> m_keys;
	required_ioport m_mouse_x;
	required_ioport m_mouse_y;
	required_ioport m_mouse_buttons;
	output_finder<2> m_leds;
	devcb_write_line m_txd_handler;

	emu_timer *m_scan_timer;

	uint16_t m_key_state[8];
	uint8_t m_last_x;
	uint8_t m_last_y;
	uint8_t m_last_buttons;
	bool m_mouse_enabled;
	bool m_mouse_mode;
};

DECLARE_DEVICE_TYPE(UNIXPC_KEYBOARD, unixpc_keyboard_device)

#endif // MAME_ATT_UNIXPC_KBD_H
