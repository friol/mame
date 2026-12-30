// license:BSD-3-Clause
// copyright-holders:Steve Ellenoff, Manuel Abadia, Couriersud

#ifndef MAME_CPU_MCS51_I80C52_H
#define MAME_CPU_MCS51_I80C52_H

#pragma once

#include "i8052.h"

#include "diserial.h"

class i80c52_device : public i8052_device
{
public:
	// construction/destruction
	i80c52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

protected:
	u8 m_saddr, m_saden;

	i80c52_device(const machine_config &mconfig, device_type type, const char *tag, device_t *owner, u32 clock, int program_width);
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;

	virtual void sfr_map(address_map &map) override ATTR_COLD;
	virtual bool manage_idle_on_interrupt(u16 ints) override;

	u8 iph_r();
	void iph_w(u8 data);
	u8 saddr_r();
	void saddr_w(u8 data);
	u8 saden_r();
	void saden_w(u8 data);
};

class i80c32_device : public i80c52_device
{
public:
	// construction/destruction
	i80c32_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);
};

class i87c52_device : public i80c52_device
{
public:
	// construction/destruction
	i87c52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);
};

class i87c51fa_device : public i80c52_device
{
public:
	// construction/destruction
	i87c51fa_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

protected:
	i87c51fa_device(const machine_config &mconfig, device_type type, const char *tag, device_t *owner, u32 clock, int program_width);

	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;
};

class i80c51gb_device : public i87c51fa_device
{
public:
	// construction/destruction
	i80c51gb_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

protected:
	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;
};

class at89c52_device : public i80c52_device
{
public:
	// construction/destruction
	at89c52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);
};

class at89s52_device : public i80c52_device
{
public:
	// construction/destruction
	at89s52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);
};

class ds80c320_device : public i80c52_device, public device_serial_interface
{
public:
	// construction/destruction
	ds80c320_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u64 execute_clocks_to_cycles(u64 clocks) const noexcept override { return (clocks + 4 - 1) / 4; }
	virtual u64 execute_cycles_to_clocks(u64 cycles) const noexcept override { return cycles * 4; }
	virtual u32 execute_max_cycles() const noexcept override { return 9 + 4; } // fully stretched MOVX + irq

	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;

	// second serial port receiver
	virtual void rcv_complete() override;

	virtual void sfr_map(address_map &map) override ATTR_COLD;
	virtual void irqs_complete_and_mask(u16 &ints, u16 int_mask) override;
	virtual u16 interrupt_mask() override;
	virtual void interrupt_taken() override;
	virtual void prepare_instruction(u8 op) override;
	virtual void update_peripherals() override;
	virtual void update_timer_t2(int cycles) override;

private:
	enum {
		CKCON_T2M = 5, // Timer 2 Clock Select
		CKCON_T1M = 4, // Timer 1 Clock Select
		CKCON_T0M = 3, // Timer 0 Clock Select
		CKCON_MD  = 0, // MOVX Stretch (3 bits)
	};

	u8 ckcon_r();
	void ckcon_w(u8 data);
	void ds80c320_th1_w(u8 data);
	void ds80c320_ip_w(u8 data);
	u8 scon1_r();
	void scon1_w(u8 data);
	u8 sbuf1_r();
	void sbuf1_w(u8 data);
	void update_serial1_rate();

	u8 m_ckcon;
	u8 m_scon1;
	u8 m_sbuf1;
	u8 m_timer_divider;
	u32 m_serial1_divider;
};

DECLARE_DEVICE_TYPE(I80C32, i80c32_device)
DECLARE_DEVICE_TYPE(I80C52, i80c52_device)
DECLARE_DEVICE_TYPE(I87C52, i87c52_device)
DECLARE_DEVICE_TYPE(I87C51FA, i87c51fa_device)
DECLARE_DEVICE_TYPE(I80C51GB, i80c51gb_device)
DECLARE_DEVICE_TYPE(AT89C52, at89c52_device)
DECLARE_DEVICE_TYPE(AT89S52, at89s52_device)
DECLARE_DEVICE_TYPE(DS80C320, ds80c320_device)

#endif
