// license:BSD-3-Clause
// copyright-holders:friol
#ifndef MAME_SOLBOURNE_SOLKBD_H
#define MAME_SOLBOURNE_SOLKBD_H

#pragma once

#include "machine/keyboard.h"


class solbourne_kbd_device : public device_t, protected device_matrix_keyboard_interface<8>
{
public:
	solbourne_kbd_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	// open collector outputs
	auto out_clock_cb() { return m_clock_cb.bind(); }
	auto out_data_cb() { return m_data_cb.bind(); }

	// state of the lines as driven by the host
	void clock_w(int state);
	void data_w(int state);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;

	virtual void key_make(u8 row, u8 column) override;
	virtual void key_repeat(u8 row, u8 column) override;
	virtual void key_break(u8 row, u8 column) override;

private:
	enum : u8 { IDLE, SEND, RECEIVE };

	TIMER_CALLBACK_MEMBER(bit_tick);
	TIMER_CALLBACK_MEMBER(self_test_done);

	void set_defaults();
	void queue(u8 data);
	void start();
	void received(u16 frame);
	void command(u8 data);
	void set_clock(int state);
	void set_data(int state);

	static constexpr unsigned QUEUE_SIZE = 32;

	devcb_write_line m_clock_cb;
	devcb_write_line m_data_cb;
	output_finder<4> m_leds;

	emu_timer *m_bit_timer;
	emu_timer *m_test_timer;

	u8 m_queue[QUEUE_SIZE];
	u8 m_head;
	u8 m_count;
	u8 m_last;

	u8 m_state;
	u8 m_phase;
	u16 m_shift;
	u8 m_host_clock;
	u8 m_host_data;

	u8 m_command;
	bool m_enabled;
	bool m_repeat;
	bool m_break;
	u8 m_rate;
};

DECLARE_DEVICE_TYPE(SOLBOURNE_KBD, solbourne_kbd_device)

#endif // MAME_SOLBOURNE_SOLKBD_H
