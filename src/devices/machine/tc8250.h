// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Toshiba TC8250 Real-Time Clock

    4-bit multiplexed address/data bus

***************************************************************************/

#ifndef MAME_MACHINE_TC8250_H
#define MAME_MACHINE_TC8250_H

#pragma once

#include "dirtc.h"


class tc8250_device : public device_t, public device_rtc_interface
{
public:
	tc8250_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock);

	void ce_w(int state);
	void ale_w(int state);
	void wr_w(int state);

	uint8_t data_r();
	void data_w(uint8_t data);

protected:
	// device_t implementation
	virtual void device_start() override ATTR_COLD;

	// device_rtc_interface implementation
	virtual bool rtc_feature_leap_year() const override { return true; }
	virtual void rtc_clock_updated(int year, int month, int day, int day_of_week, int hour, int minute, int second) override;

private:
	enum : unsigned
	{
		REG_SECOND = 0,
		REG_MINUTE = 2,
		REG_HOUR = 4,
		REG_DAY = 6,
		REG_MONTH = 8,
		REG_YEAR = 10,
		REG_WEEKDAY = 12,
		REG_TOUT = 13,
		REG_PROTECT = 14,
		REG_STATUS = 15
	};

	TIMER_CALLBACK_MEMBER(second_tick);

	void update();
	int counter(unsigned reg) const { return m_regs[reg] + m_regs[reg + 1] * 10; }

	emu_timer *m_second_timer;

	uint8_t m_regs[16];
	uint8_t m_address;
	uint8_t m_data;
	int m_ce;
	int m_ale;
	int m_wr;
};

DECLARE_DEVICE_TYPE(TC8250, tc8250_device)

#endif // MAME_MACHINE_TC8250_H
