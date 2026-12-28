// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Olympia Olytext 20 keyboard

***************************************************************************/

#ifndef MAME_OLYMPIAINT_OLYTEXT_KBD_H
#define MAME_OLYMPIAINT_OLYTEXT_KBD_H

#pragma once

#include "machine/keyboard.h"

#include "diserial.h"


class olytext_keyboard_device :
	public device_t,
	public device_buffered_serial_interface<16U>,
	protected device_matrix_keyboard_interface<8U>
{
public:
	olytext_keyboard_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	auto txd_cb() { return m_txd_cb.bind(); }

protected:
	// device_t implementation
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;

	// device_buffered_serial_interface implementation
	virtual void tra_callback() override;
	virtual void received_byte(u8 byte) override { }

	// device_matrix_keyboard_interface implementation
	virtual void key_make(u8 row, u8 column) override;
	virtual void key_repeat(u8 row, u8 column) override;

private:
	void send_key(u8 code);

	devcb_write_line m_txd_cb;
	required_ioport m_modifiers;
};


DECLARE_DEVICE_TYPE(OLYTEXT_KEYBOARD, olytext_keyboard_device)

#endif // MAME_OLYMPIAINT_OLYTEXT_KBD_H
