// license:BSD-3-Clause
// copyright-holders:friol
/*****************************************************************************

    ARM Cortex-M3 (ARMv7-M, Thumb-2 only)

*****************************************************************************/

#ifndef MAME_CPU_CORTEXM_CORTEXM3_H
#define MAME_CPU_CORTEXM_CORTEXM3_H

#pragma once

class cortexm3_device : public cpu_device
{
public:
	static constexpr unsigned IRQ_COUNT = 240;

	cortexm3_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	// vector table address used at reset
	void set_init_vtor(u32 vtor) { m_init_vtor = vtor; }
	// number of implemented priority bits (3-8)
	void set_priority_bits(unsigned bits) { m_prio_mask = u8(0xff << (8 - bits)); }

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u32 execute_min_cycles() const noexcept override { return 1; }
	virtual u32 execute_max_cycles() const noexcept override { return 16; }
	virtual void execute_run() override;
	virtual void execute_set_input(int line, int state) override;

	virtual space_config_vector memory_space_config() const override;

	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;

private:
	static constexpr unsigned EXC_COUNT = 16 + IRQ_COUNT;
	enum : unsigned { EXC_NMI = 2, EXC_HARDFAULT = 3, EXC_SVCALL = 11, EXC_PENDSV = 14, EXC_SYSTICK = 15 };

	address_space_config m_program_config;
	memory_access<32, 2, 0, ENDIANNESS_LITTLE>::cache m_cache;
	memory_access<32, 2, 0, ENDIANNESS_LITTLE>::specific m_program;

	emu_timer *m_systick_timer;

	// core registers
	u32 m_r[16];
	u32 m_pc;           // address of the instruction being executed
	u32 m_next_pc;
	u32 m_other_sp;     // the stack pointer not currently in r13
	bool m_psp_active;
	bool m_n, m_z, m_c, m_v, m_q;
	u8 m_itstate;
	u16 m_ipsr;
	u8 m_primask, m_faultmask, m_basepri, m_control;
	bool m_sleeping;
	bool m_check_exceptions;
	int m_icount;

	// system control space
	u32 m_init_vtor;
	u8 m_prio_mask;
	u32 m_vtor, m_prigroup, m_scr, m_ccr, m_shcsr, m_cpacr;
	u32 m_systick_ctrl, m_systick_load, m_systick_val;
	u32 m_scs_regs[0x400];
	u8 m_pending[EXC_COUNT];
	u8 m_active[EXC_COUNT];
	u8 m_enabled[EXC_COUNT];
	u8 m_line[EXC_COUNT];
	u8 m_prio[EXC_COUNT];

	void internal_map(address_map &map) ATTR_COLD;
	u32 scs_r(offs_t offset, u32 mem_mask = ~0);
	void scs_w(offs_t offset, u32 data, u32 mem_mask = ~0);
	u32 dwt_r(offs_t offset);
	void dwt_w(offs_t offset, u32 data, u32 mem_mask = ~0);
	template <u32 Base> u32 bitband_r(offs_t offset);
	template <u32 Base> void bitband_w(offs_t offset, u32 data);

	TIMER_CALLBACK_MEMBER(systick_expired);
	void systick_start(u32 cycles);
	u32 systick_current() const;

	// exceptions
	int group_priority(unsigned exc) const;
	int execution_priority() const;
	int highest_pending() const;
	void set_pending(unsigned exc);
	void check_exceptions();
	void exception_entry(unsigned exc, u32 return_address);
	void exception_return(u32 exc_return);
	void fault(const char *reason);

	// helpers
	u32 xpsr() const;
	void set_xpsr_flags(u32 data);
	void switch_sp(bool psp);
	u32 reg(unsigned n) const { return (n == 15) ? (m_pc + 4) : m_r[n]; }
	void set_reg(unsigned n, u32 data);
	void branch(u32 target) { m_next_pc = target & ~u32(1); }
	void bx_write_pc(u32 target);
	bool condition(unsigned cond) const;
	void set_nz(u32 result) { m_n = BIT(result, 31); m_z = !result; }
	u32 add_with_carry(u32 a, u32 b, bool carry_in, bool setflags);
	static u32 shift_c(u32 value, unsigned type, unsigned amount, bool &carry);
	static u32 imm_shift_c(u32 value, unsigned type, unsigned imm5, bool &carry);

	u32 read8(u32 address) { return m_program.read_byte(address); }
	u32 read16(u32 address) { return m_program.read_word_unaligned(address); }
	u32 read32(u32 address) { return m_program.read_dword_unaligned(address); }
	void write8(u32 address, u32 data) { m_program.write_byte(address, data); }
	void write16(u32 address, u32 data) { m_program.write_word_unaligned(address, data); }
	void write32(u32 address, u32 data) { m_program.write_dword_unaligned(address, data); }

	// instruction execution
	void execute_16(u16 op, bool in_it);
	void execute_misc_16(u16 op);
	void execute_32(u16 hw1, u16 hw2);
	void execute_load_store_multiple(u16 hw1, u16 hw2);
	void execute_load_store_dual(u16 hw1, u16 hw2);
	void execute_data_processing(unsigned op, bool setflags, unsigned rn, unsigned rd, u32 operand, bool shifter_carry);
	void execute_plain_immediate(u16 hw1, u16 hw2);
	void execute_branch_misc(u16 hw1, u16 hw2);
	void execute_load_store_single(u16 hw1, u16 hw2);
	void execute_register(u16 hw1, u16 hw2);
	void execute_multiply(u16 hw1, u16 hw2);
	void execute_long_multiply(u16 hw1, u16 hw2);
	void undefined(u16 hw1, u16 hw2);
};

DECLARE_DEVICE_TYPE(CORTEXM3, cortexm3_device)

#endif // MAME_CPU_CORTEXM_CORTEXM3_H
