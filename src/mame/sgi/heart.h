// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI HEART memory and interrupt controller (IP30)

**********************************************************************/

#ifndef MAME_SGI_HEART_H
#define MAME_SGI_HEART_H

#pragma once

#include "sgi_nic.h"

#include "machine/ram.h"

class sgi_heart_device : public device_t
{
public:
	template <typename T, typename U>
	sgi_heart_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock, T &&cpu_tag, U &&ram_tag)
		: sgi_heart_device(mconfig, tag, owner, clock)
	{
		m_space.set_tag(std::forward<T>(cpu_tag), 0);
		m_ram_config.set_tag(std::forward<U>(ram_tag));
	}
	sgi_heart_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	// interrupt outputs correspond with processor inputs IP2 through IP6
	template <unsigned Line> auto out_int_cb() { return m_int_cb[Line].bind(); }
	auto out_reset_cb() { return m_reset_cb.bind(); }

	template <typename T> void set_nic_tag(T &&tag) { m_nic.set_tag(std::forward<T>(tag)); }

	void piu_map(address_map &map) ATTR_COLD;
	void widget_map(address_map &map) ATTR_COLD;

	// crosstalk interrupt packets
	void set_isr(unsigned vector);
	void clear_isr(unsigned vector);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	// physical memory configuration of one pair of DIMMs
	struct bank_config
	{
		u32 size;    // total size in bytes, zero if absent
		u32 offset;  // offset in the memory array
		u8 density;  // density code programmed in the configuration register
		bool sides;  // double sided
	};

	u64 mode_r();
	void mode_w(offs_t offset, u64 data, u64 mem_mask);
	template <unsigned Reg> u64 reg_r() { return m_reg[Reg]; }
	template <unsigned Reg> void reg_w(offs_t offset, u64 data, u64 mem_mask) { COMBINE_DATA(&m_reg[Reg]); }
	u32 memcfg_r(offs_t offset);
	void memcfg_w(offs_t offset, u32 data, u32 mem_mask);
	u64 status_r();
	u64 mlan_ctl_r();
	void mlan_ctl_w(offs_t offset, u64 data, u64 mem_mask);

	u64 imr_r(offs_t offset);
	void imr_w(offs_t offset, u64 data, u64 mem_mask);
	void set_isr_w(offs_t offset, u64 data, u64 mem_mask);
	void clr_isr_w(offs_t offset, u64 data, u64 mem_mask);
	u64 isr_r();
	u64 imsr_r();
	u64 cause_r();
	void cause_w(offs_t offset, u64 data, u64 mem_mask);

	u64 count_r();
	void count_w(offs_t offset, u64 data, u64 mem_mask);
	u64 compare_r();
	void compare_w(offs_t offset, u64 data, u64 mem_mask);
	TIMER_CALLBACK_MEMBER(compare_match);

	u32 widget_r(offs_t offset);
	void widget_w(offs_t offset, u32 data, u32 mem_mask);

	void configure_banks();
	void update_memory();
	void update_timer();
	void update_int();

	u32 probe_offset(bank_config const &bank, offs_t offset) const;
	template <unsigned Bank> u64 probe_r(offs_t offset);
	template <unsigned Bank> void probe_w(offs_t offset, u64 data, u64 mem_mask);

	required_address_space m_space;
	required_device<ram_device> m_ram_config;
	required_device<sgi_nic_device> m_nic;

	devcb_write_line::array<5> m_int_cb;
	devcb_write_line m_reset_cb;

	emu_timer *m_timer;

	std::unique_ptr<u64[]> m_ram;
	u32 m_ram_size;
	bank_config m_bank[4];

	enum reg : unsigned
	{
		SDRAM_MODE,
		MEM_REF,
		MEM_REQ_ARB,
		FC_MODE,
		FC_TIMER_LIMIT,
		FC0_ADDR,
		FC1_ADDR,
		FC0_CREDIT,
		FC1_CREDIT,
		FC0_TIMER,
		FC1_TIMER,
		BERR_ADDR,
		BERR_MISC,
		MEMERR_ADDR,
		MEMERR_DATA,
		PIUR_ACC_ERR,
		MLAN_CLK_DIV,
		TRIGGER,

		REG_COUNT
	};

	u64 m_mode;
	u32 m_memcfg[8];
	u64 m_reg[REG_COUNT];
	u64 m_imr[4];
	u64 m_isr;
	u64 m_cause;
	u32 m_compare;
	s64 m_count_offset;
	u32 m_widget[16];
	u8 m_int_state;
};

DECLARE_DEVICE_TYPE(SGI_HEART, sgi_heart_device)

#endif // MAME_SGI_HEART_H
