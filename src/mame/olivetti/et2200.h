// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Olivetti ET 2200 electronic typewriter with "ETV kit" (simulation)

***************************************************************************/
#ifndef MAME_OLIVETTI_ET2200_H
#define MAME_OLIVETTI_ET2200_H

#pragma once

#include "diserial.h"

class et2200_device : public device_t, public device_serial_interface
{
public:
	et2200_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	auto txd_callback() { return m_txd_cb.bind(); }
	void rxd_w(int state) { rx_w(state); }

	DECLARE_INPUT_CHANGED_MEMBER(key_changed);
	DECLARE_INPUT_CHANGED_MEMBER(link_key);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;

	virtual void tra_callback() override;
	virtual void rcv_complete() override;

private:
	void queue(u8 data);
	void reply(std::initializer_list<u8> data);
	void execute();
	TIMER_CALLBACK_MEMBER(send_tick);
	TIMER_CALLBACK_MEMBER(link_tick);

	devcb_write_line m_txd_cb;
	emu_timer *m_send_timer;
	emu_timer *m_link_timer;

	u8 m_fifo[64];
	u8 m_head;
	u8 m_tail;
	u8 m_block[256];
	u16 m_received;
	u16 m_expected;
	u16 m_table;
	bool m_linked;
};

DECLARE_DEVICE_TYPE(ET2200, et2200_device)

#endif // MAME_OLIVETTI_ET2200_H
