// license:BSD-3-Clause
// copyright-holders:friol
#ifndef MAME_PHILIPS_YES_KBD_H
#define MAME_PHILIPS_YES_KBD_H

#pragma once

#include "machine/keyboard.h"


class yes_keyboard_device : public device_t, protected device_matrix_keyboard_interface<12>
{
public:
	yes_keyboard_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	// asserted while there is a byte to read
	auto strobe_handler() { return m_strobe_cb.bind(); }

	u8 read();
	void reset_w(int state);

protected:
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void key_make(u8 row, u8 column) override;
	virtual void key_repeat(u8 row, u8 column) override;
	virtual void key_break(u8 row, u8 column) override;

private:
	static constexpr unsigned FIFO_SIZE = 16;

	TIMER_CALLBACK_MEMBER(send_next);

	void queue(u8 data);
	void clear();
	static u8 modifier(u8 code);

	devcb_write_line m_strobe_cb;

	emu_timer *m_send_timer;
	u8 m_fifo[FIFO_SIZE];
	u8 m_head;
	u8 m_count;
	u8 m_data;
	u8 m_modifiers;
	bool m_strobe;
	bool m_reset;
};

DECLARE_DEVICE_TYPE(YES_KEYBOARD, yes_keyboard_device)

#endif // MAME_PHILIPS_YES_KBD_H
