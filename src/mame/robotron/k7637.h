// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Robotron K7637 serial keyboard

***************************************************************************/
#ifndef MAME_ROBOTRON_K7637_H
#define MAME_ROBOTRON_K7637_H

#pragma once

#include "machine/keyboard.h"

#include "diserial.h"


class k7637_device :
	public device_t,
	public device_buffered_serial_interface<16U>,
	protected device_matrix_keyboard_interface<16U>
{
public:
	k7637_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	auto txd_handler() { return m_txd_handler.bind(); }

	void rxd_w(int state) { rx_w(state); }

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;

	virtual void tra_callback() override;
	virtual void received_byte(uint8_t data) override;

	virtual void key_make(uint8_t row, uint8_t column) override;
	virtual void key_repeat(uint8_t row, uint8_t column) override;
	virtual void key_break(uint8_t row, uint8_t column) override;

private:
	void send_key(uint8_t row, uint8_t column);
	void toggle_led(unsigned n);
	void initialize();

	static const uint8_t s_codes[4][128];

	devcb_write_line m_txd_handler;
	output_finder<6> m_leds;

	uint8_t m_led_state;
	bool m_prefix;
	bool m_shift;
	bool m_shift_lock;
	bool m_control;
};

DECLARE_DEVICE_TYPE(K7637, k7637_device)

#endif // MAME_ROBOTRON_K7637_H
