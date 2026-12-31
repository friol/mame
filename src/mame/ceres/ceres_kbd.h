// license:BSD-3-Clause
// copyright-holders:friol
#ifndef MAME_CERES_CERES_KBD_H
#define MAME_CERES_CERES_KBD_H

#pragma once

#include "machine/keyboard.h"

#include "diserial.h"


class ceres_keyboard_device
	: public generic_keyboard_device
	, public device_buffered_serial_interface<16U>
{
public:
	ceres_keyboard_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock = 0);

	auto txd_callback() { return m_txd_cb.bind(); }

	DECLARE_INPUT_CHANGED_MEMBER(special_key);

protected:
	// device_t implementation
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	// generic_keyboard_device implementation
	virtual void send_key(u8 code) override;

	// device_serial_interface implementation
	virtual void tra_callback() override;

private:
	// device_buffered_serial_interface implementation
	virtual void received_byte(u8 byte) override { }

	TIMER_CALLBACK_MEMBER(repeat);

	devcb_write_line m_txd_cb;
	emu_timer *m_repeat_timer;
	u8 m_repeat_code;
};

DECLARE_DEVICE_TYPE(CERES_KEYBOARD, ceres_keyboard_device)

#endif // MAME_CERES_CERES_KBD_H
