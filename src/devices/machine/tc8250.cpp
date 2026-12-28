// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Toshiba TC8250 Real-Time Clock

    The clock and calendar are held as BCD digits, least significant digit
    first, in registers 0-11. Register 12 is the day of the week (0 = Sunday).

    Bits 2 and 3 of register 9 (tens of months) hold the number of years until
    the next leap year. Bit 1 is set in leap years.

    Writing 1 to bit 1 of register 15 sets the clock to the nearest minute. The
    bit reads as 1 until this is done.

    TODO:
    - Timer output control, other bits of the status register
    - The protect key register is written with 5 before the clock is set and
      with 0 afterwards, but write protection isn't emulated
    - No datasheet available, based on how the AT&T UNIX PC and its diagnostics
      use it

***************************************************************************/

#include "emu.h"
#include "tc8250.h"


DEFINE_DEVICE_TYPE(TC8250, tc8250_device, "tc8250", "Toshiba TC8250 RTC")

tc8250_device::tc8250_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock) :
	device_t(mconfig, TC8250, tag, owner, clock),
	device_rtc_interface(mconfig, *this),
	m_second_timer(nullptr),
	m_address(0),
	m_data(0),
	m_ce(0),
	m_ale(0),
	m_wr(0)
{
}

void tc8250_device::device_start()
{
	std::fill(std::begin(m_regs), std::end(m_regs), 0);

	m_second_timer = timer_alloc(FUNC(tc8250_device::second_tick), this);
	m_second_timer->adjust(clocks_to_attotime(32768), 0, clocks_to_attotime(32768));

	save_item(NAME(m_regs));
	save_item(NAME(m_address));
	save_item(NAME(m_data));
	save_item(NAME(m_ce));
	save_item(NAME(m_ale));
	save_item(NAME(m_wr));
}

TIMER_CALLBACK_MEMBER(tc8250_device::second_tick)
{
	advance_seconds();
}

void tc8250_device::rtc_clock_updated(int year, int month, int day, int day_of_week, int hour, int minute, int second)
{
	auto const set = [this] (unsigned reg, int value) { m_regs[reg] = value % 10; m_regs[reg + 1] = (value / 10) % 10; };

	set(REG_SECOND, second);
	set(REG_MINUTE, minute);
	set(REG_HOUR, hour);
	set(REG_DAY, day);
	set(REG_MONTH, month);
	set(REG_YEAR, year);
	m_regs[REG_MONTH + 1] |= (-year & 3) << 2;
	m_regs[REG_WEEKDAY] = day_of_week - 1;
}

void tc8250_device::ce_w(int state)
{
	m_ce = state;
	update();
}

void tc8250_device::ale_w(int state)
{
	m_ale = state;
	update();
}

void tc8250_device::wr_w(int state)
{
	m_wr = state;
	update();
}

uint8_t tc8250_device::data_r()
{
	uint8_t data = m_regs[m_address];

	// bit 1 of the month tens is set in leap years, when the counter in bits 2 and 3 is zero
	if (m_address == REG_MONTH + 1)
		data = (data & 0x0d) | (BIT(data, 2, 2) ? 0 : 2);

	return data;
}

void tc8250_device::data_w(uint8_t data)
{
	m_data = data & 0x0f;
	update();
}

void tc8250_device::update()
{
	if (m_ale)
	{
		m_address = m_data;
	}
	else if (m_ce && m_wr && m_address == REG_STATUS)
	{
		// the adjustment is immediate
		m_regs[REG_STATUS] = m_data & 0x0d;

		if (BIT(m_data, 1))
			adjust_seconds();
	}
	else if (m_ce && m_wr && m_regs[m_address] != m_data)
	{
		m_regs[m_address] = m_data;

		if (m_address <= REG_WEEKDAY)
			set_time(false, counter(REG_YEAR), m_regs[REG_MONTH] + BIT(m_regs[REG_MONTH + 1], 0) * 10, counter(REG_DAY), m_regs[REG_WEEKDAY] + 1,
					counter(REG_HOUR), counter(REG_MINUTE), counter(REG_SECOND));
	}
}
