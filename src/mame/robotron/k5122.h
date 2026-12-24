// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Robotron K5122 AFS floppy disk controller (K1520 bus)

***************************************************************************/
#ifndef MAME_ROBOTRON_K5122_H
#define MAME_ROBOTRON_K5122_H

#pragma once

#include "imagedev/floppy.h"
#include "machine/fdc_pll.h"
#include "machine/z80pio.h"


class k5122_device : public device_t
{
public:
	k5122_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	auto out_int_callback() { return m_out_int_cb.bind(); }
	auto out_busrq_callback() { return m_out_busrq_cb.bind(); }

	void map(address_map &map) ATTR_COLD;

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual void device_post_load() override;
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;

private:
	// everything that has to be restored when the read side ran ahead of time
	struct read_state
	{
		fdc_pll_t pll;
		uint16_t shift = 0;
		uint8_t count = 0;
		bool mark = false;
	};

	void select_w(uint8_t data);
	void control_w(uint8_t data);
	uint8_t status_r();
	void clock_w(uint8_t data);
	uint8_t read_data_r() { return m_read_data; }
	void write_data_w(uint8_t data) { m_write_data = data; }
	void ardy_w(int state);
	void brdy_w(int state);

	void index_w(floppy_image_device *floppy, int state);

	bool active() const { return !BIT(m_control, 3); }
	bool write_enabled() const { return active() && !BIT(m_control, 0); }
	attotime cell_period() const;
	floppy_image_device *write_floppy() const;

	bool read_run(attotime const &limit);
	void read_strobe();
	void write_load();
	void sync();
	void schedule();
	void update_busrq();
	void save_read_state(read_state &state, int index);

	TIMER_CALLBACK_MEMBER(byte_tick);

	devcb_write_line m_out_int_cb;
	devcb_write_line m_out_busrq_cb;

	required_device<z80pio_device> m_pio_control;
	required_device<z80pio_device> m_pio_data;
	required_device_array<floppy_connector, 4> m_connector;

	floppy_image_device *m_floppy;
	emu_timer *m_byte_timer;

	read_state m_cur;
	read_state m_checkpoint;

	uint8_t m_select;
	uint8_t m_control;
	uint8_t m_clock_select;
	uint8_t m_read_data;
	uint8_t m_next_data;
	uint8_t m_write_data;
	uint16_t m_write_shift;
	uint8_t m_write_count;
	bool m_last_bit;
	bool m_byte_pending;
	bool m_writing;
	bool m_ardy;
	bool m_brdy;
	bool m_busrq;
};

DECLARE_DEVICE_TYPE(K5122, k5122_device)

#endif // MAME_ROBOTRON_K5122_H
