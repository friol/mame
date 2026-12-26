// license:BSD-3-Clause
// copyright-holders:friol
/*****************************************************************************

    ARM Cortex-M3 (ARMv7-M, Thumb-2 only)

    Includes the parts of the System Control Space that belong to the core:
    NVIC, SysTick, SCB and the DWT cycle counter.

    Not implemented:
    - MPU (registers are stored but have no effect)
    - unprivileged execution restrictions
    - fault status reporting (undefined instructions go to HardFault)
    - accurate instruction timing (one cycle per instruction)

*****************************************************************************/

#include "emu.h"
#include "cortexm3.h"
#include "cortexm3d.h"

#include <bit>


DEFINE_DEVICE_TYPE(CORTEXM3, cortexm3_device, "cortexm3", "ARM Cortex-M3")


cortexm3_device::cortexm3_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: cpu_device(mconfig, CORTEXM3, tag, owner, clock)
	, m_program_config("program", ENDIANNESS_LITTLE, 32, 32, 0, address_map_constructor(FUNC(cortexm3_device::internal_map), this))
	, m_init_vtor(0)
	, m_prio_mask(0xf0)
{
}

device_memory_interface::space_config_vector cortexm3_device::memory_space_config() const
{
	return space_config_vector { std::make_pair(AS_PROGRAM, &m_program_config) };
}

std::unique_ptr<util::disasm_interface> cortexm3_device::create_disassembler()
{
	return std::make_unique<cortexm3_disassembler>();
}

void cortexm3_device::internal_map(address_map &map)
{
	map(0x22000000, 0x23ffffff).rw(FUNC(cortexm3_device::bitband_r<0x20000000>), FUNC(cortexm3_device::bitband_w<0x20000000>));
	map(0x42000000, 0x43ffffff).rw(FUNC(cortexm3_device::bitband_r<0x40000000>), FUNC(cortexm3_device::bitband_w<0x40000000>));
	map(0xe0001000, 0xe0001fff).rw(FUNC(cortexm3_device::dwt_r), FUNC(cortexm3_device::dwt_w));
	map(0xe000e000, 0xe000efff).rw(FUNC(cortexm3_device::scs_r), FUNC(cortexm3_device::scs_w));
}

void cortexm3_device::device_start()
{
	space(AS_PROGRAM).cache(m_cache);
	space(AS_PROGRAM).specific(m_program);

	m_systick_timer = timer_alloc(FUNC(cortexm3_device::systick_expired), this);

	std::fill(std::begin(m_r), std::end(m_r), 0);
	m_pc = m_next_pc = m_other_sp = 0;
	std::fill(std::begin(m_line), std::end(m_line), 0);
	std::fill(std::begin(m_scs_regs), std::end(m_scs_regs), 0);

	save_item(NAME(m_r));
	save_item(NAME(m_pc));
	save_item(NAME(m_next_pc));
	save_item(NAME(m_other_sp));
	save_item(NAME(m_psp_active));
	save_item(NAME(m_n));
	save_item(NAME(m_z));
	save_item(NAME(m_c));
	save_item(NAME(m_v));
	save_item(NAME(m_q));
	save_item(NAME(m_itstate));
	save_item(NAME(m_ipsr));
	save_item(NAME(m_primask));
	save_item(NAME(m_faultmask));
	save_item(NAME(m_basepri));
	save_item(NAME(m_control));
	save_item(NAME(m_sleeping));
	save_item(NAME(m_check_exceptions));
	save_item(NAME(m_vtor));
	save_item(NAME(m_prigroup));
	save_item(NAME(m_scr));
	save_item(NAME(m_ccr));
	save_item(NAME(m_shcsr));
	save_item(NAME(m_cpacr));
	save_item(NAME(m_systick_ctrl));
	save_item(NAME(m_systick_load));
	save_item(NAME(m_systick_val));
	save_item(NAME(m_scs_regs));
	save_item(NAME(m_pending));
	save_item(NAME(m_active));
	save_item(NAME(m_enabled));
	save_item(NAME(m_line));
	save_item(NAME(m_prio));

	for (unsigned i = 0; i < 13; i++)
		state_add(i, util::string_format("R%u", i).c_str(), m_r[i]);
	state_add(13, "SP", m_r[13]);
	state_add(14, "LR", m_r[14]);
	state_add(15, "PC", m_pc);
	state_add(16, "IPSR", m_ipsr);
	state_add(STATE_GENPC, "GENPC", m_pc).noshow();
	state_add(STATE_GENPCBASE, "CURPC", m_pc).noshow();

	set_icountptr(m_icount);
}

void cortexm3_device::device_reset()
{
	m_psp_active = false;
	m_n = m_z = m_c = m_v = m_q = false;
	m_itstate = 0;
	m_ipsr = 0;
	m_primask = m_faultmask = m_basepri = m_control = 0;
	m_sleeping = false;
	m_check_exceptions = false;

	m_vtor = m_init_vtor;
	m_prigroup = 0;
	m_scr = 0;
	m_ccr = 0x200; // STKALIGN
	m_shcsr = 0;
	m_cpacr = 0;
	m_systick_ctrl = m_systick_load = m_systick_val = 0;
	m_systick_timer->adjust(attotime::never);

	std::fill(std::begin(m_pending), std::end(m_pending), 0);
	std::fill(std::begin(m_active), std::end(m_active), 0);
	std::fill(std::begin(m_enabled), std::end(m_enabled), 0);
	std::fill(std::begin(m_prio), std::end(m_prio), 0);
	// system exceptions are always enabled
	std::fill_n(std::begin(m_enabled), 16, 1);

	m_r[13] = read32(m_vtor) & ~u32(3);
	m_r[14] = 0xffffffff;
	m_pc = m_next_pc = read32(m_vtor + 4) & ~u32(1);
}


//**************************************************************************
//  BIT-BANDING
//**************************************************************************

// each word of the alias region is one bit of the 1MB region at Base
template <u32 Base>
u32 cortexm3_device::bitband_r(offs_t offset)
{
	return BIT(m_program.read_dword(Base + ((offset >> 3) & ~u32(3))), offset & 31);
}

template <u32 Base>
void cortexm3_device::bitband_w(offs_t offset, u32 data)
{
	u32 const address = Base + ((offset >> 3) & ~u32(3));
	u32 const mask = u32(1) << (offset & 31);
	u32 const previous = m_program.read_dword(address);
	m_program.write_dword(address, BIT(data, 0) ? (previous | mask) : (previous & ~mask));
}


//**************************************************************************
//  SYSTEM CONTROL SPACE
//**************************************************************************

u32 cortexm3_device::dwt_r(offs_t offset)
{
	if (offset == 1) // CYCCNT
		return u32(total_cycles());
	return 0;
}

void cortexm3_device::dwt_w(offs_t offset, u32 data, u32 mem_mask)
{
}

u32 cortexm3_device::scs_r(offs_t offset, u32 mem_mask)
{
	u32 const address = offset << 2;

	auto const irq_bits = [] (u8 const (&array)[EXC_COUNT], unsigned word)
	{
		u32 result = 0;
		for (unsigned i = 0; i < 32; i++)
		{
			unsigned const exc = 16 + word * 32 + i;
			if (exc < EXC_COUNT && array[exc])
				result |= u32(1) << i;
		}
		return result;
	};

	if (address >= 0x100 && address < 0x120)
		return irq_bits(m_enabled, (address - 0x100) >> 2);
	if (address >= 0x180 && address < 0x1a0)
		return irq_bits(m_enabled, (address - 0x180) >> 2);
	if (address >= 0x200 && address < 0x220)
		return irq_bits(m_pending, (address - 0x200) >> 2);
	if (address >= 0x280 && address < 0x2a0)
		return irq_bits(m_pending, (address - 0x280) >> 2);
	if (address >= 0x300 && address < 0x320)
		return irq_bits(m_active, (address - 0x300) >> 2);
	if (address >= 0x400 && address < 0x400 + IRQ_COUNT)
	{
		unsigned const exc = 16 + (address - 0x400);
		return m_prio[exc] | (m_prio[exc + 1] << 8) | (m_prio[exc + 2] << 16) | (u32(m_prio[exc + 3]) << 24);
	}

	switch (address)
	{
	case 0x004: // ICTR
		return (IRQ_COUNT - 1) / 32;

	case 0x010: // SYST_CSR
		{
			u32 const result = m_systick_ctrl;
			if (!machine().side_effects_disabled())
				m_systick_ctrl &= ~u32(0x10000);
			return result;
		}

	case 0x014: // SYST_RVR
		return m_systick_load;

	case 0x018: // SYST_CVR
		return systick_current();

	case 0x01c: // SYST_CALIB
		return 0;

	case 0xd00: // CPUID
		return 0x412fc231;

	case 0xd04: // ICSR
		{
			u32 result = m_ipsr;
			int const pending = highest_pending();
			if (pending >= 0)
				result |= u32(pending) << 12;
			for (unsigned i = 16; i < EXC_COUNT; i++)
				if (m_pending[i])
					result |= 1U << 22;
			result |= u32(m_pending[EXC_SYSTICK]) << 26;
			result |= u32(m_pending[EXC_PENDSV]) << 28;
			result |= u32(m_pending[EXC_NMI]) << 31;
			return result;
		}

	case 0xd08: // VTOR
		return m_vtor;

	case 0xd0c: // AIRCR
		return 0xfa050000 | (m_prigroup << 8);

	case 0xd10: // SCR
		return m_scr;

	case 0xd14: // CCR
		return m_ccr;

	case 0xd18: // SHPR1-3
	case 0xd1c:
	case 0xd20:
		{
			unsigned const exc = 4 + (address - 0xd18);
			return m_prio[exc] | (m_prio[exc + 1] << 8) | (m_prio[exc + 2] << 16) | (u32(m_prio[exc + 3]) << 24);
		}

	case 0xd24: // SHCSR
		return m_shcsr;

	case 0xd88: // CPACR
		return m_cpacr;

	default:
		return m_scs_regs[offset];
	}
}

void cortexm3_device::scs_w(offs_t offset, u32 data, u32 mem_mask)
{
	u32 const address = offset << 2;

	m_check_exceptions = true;

	auto const set_irq_bits = [data] (u8 (&array)[EXC_COUNT], unsigned word, u8 value)
	{
		for (unsigned i = 0; i < 32; i++)
		{
			unsigned const exc = 16 + word * 32 + i;
			if (exc < EXC_COUNT && BIT(data, i))
				array[exc] = value;
		}
	};

	if (address >= 0x100 && address < 0x120)
		return set_irq_bits(m_enabled, (address - 0x100) >> 2, 1);
	if (address >= 0x180 && address < 0x1a0)
		return set_irq_bits(m_enabled, (address - 0x180) >> 2, 0);
	if (address >= 0x200 && address < 0x220)
		return set_irq_bits(m_pending, (address - 0x200) >> 2, 1);
	if (address >= 0x280 && address < 0x2a0)
		return set_irq_bits(m_pending, (address - 0x280) >> 2, 0);
	if (address >= 0x400 && address < 0x400 + IRQ_COUNT)
	{
		for (unsigned i = 0; i < 4; i++)
			if (BIT(mem_mask, i * 8, 8))
				m_prio[16 + (address - 0x400) + i] = (data >> (i * 8)) & m_prio_mask;
		return;
	}

	switch (address)
	{
	case 0x010: // SYST_CSR
		{
			bool const was_enabled = BIT(m_systick_ctrl, 0);
			m_systick_ctrl = (m_systick_ctrl & 0x10000) | (data & 7);
			if (!was_enabled && BIT(data, 0))
				systick_start(m_systick_val ? m_systick_val : (m_systick_load + 1));
			else if (was_enabled && !BIT(data, 0))
			{
				m_systick_val = systick_current();
				m_systick_timer->adjust(attotime::never);
			}
		}
		break;

	case 0x014: // SYST_RVR
		COMBINE_DATA(&m_systick_load);
		m_systick_load &= 0x00ffffff;
		break;

	case 0x018: // SYST_CVR - any write clears
		m_systick_val = 0;
		m_systick_ctrl &= ~u32(0x10000);
		if (BIT(m_systick_ctrl, 0))
			systick_start(m_systick_load + 1);
		break;

	case 0xd04: // ICSR
		if (BIT(data, 31))
			m_pending[EXC_NMI] = 1;
		if (BIT(data, 28))
			m_pending[EXC_PENDSV] = 1;
		if (BIT(data, 27))
			m_pending[EXC_PENDSV] = 0;
		if (BIT(data, 26))
			m_pending[EXC_SYSTICK] = 1;
		if (BIT(data, 25))
			m_pending[EXC_SYSTICK] = 0;
		break;

	case 0xd08: // VTOR
		COMBINE_DATA(&m_vtor);
		m_vtor &= 0xffffff80;
		break;

	case 0xd0c: // AIRCR
		if ((data >> 16) == 0x05fa)
		{
			m_prigroup = BIT(data, 8, 3);
			if (BIT(data, 2))
			{
				logerror("system reset requested at %08x\n", m_pc);
				machine().schedule_soft_reset();
			}
		}
		break;

	case 0xd10:
		COMBINE_DATA(&m_scr);
		break;

	case 0xd14:
		COMBINE_DATA(&m_ccr);
		break;

	case 0xd18:
	case 0xd1c:
	case 0xd20:
		for (unsigned i = 0; i < 4; i++)
			if (BIT(mem_mask, i * 8, 8))
				m_prio[4 + (address - 0xd18) + i] = (data >> (i * 8)) & m_prio_mask;
		break;

	case 0xd24:
		COMBINE_DATA(&m_shcsr);
		break;

	case 0xd88:
		COMBINE_DATA(&m_cpacr);
		break;

	case 0xf00: // STIR
		if ((data & 0x1ff) < IRQ_COUNT)
			m_pending[16 + (data & 0x1ff)] = 1;
		break;

	default:
		COMBINE_DATA(&m_scs_regs[offset]);
		break;
	}
}


//**************************************************************************
//  SYSTICK
//**************************************************************************

void cortexm3_device::systick_start(u32 cycles)
{
	m_systick_val = 0;
	if (cycles > 1)
		m_systick_timer->adjust(cycles_to_attotime(cycles));
	else
		m_systick_timer->adjust(attotime::never);
}

u32 cortexm3_device::systick_current() const
{
	if (!BIT(m_systick_ctrl, 0) || !m_systick_timer->enabled())
		return m_systick_val;
	return u32(attotime_to_cycles(m_systick_timer->remaining())) & 0x00ffffff;
}

TIMER_CALLBACK_MEMBER(cortexm3_device::systick_expired)
{
	m_systick_ctrl |= 0x10000;
	if (BIT(m_systick_ctrl, 1))
		set_pending(EXC_SYSTICK);
	systick_start(m_systick_load + 1);
}


//**************************************************************************
//  EXCEPTIONS
//**************************************************************************

int cortexm3_device::group_priority(unsigned exc) const
{
	if (exc == 1)
		return -3;
	if (exc == EXC_NMI)
		return -2;
	if (exc == EXC_HARDFAULT)
		return -1;
	return m_prio[exc] & (0xff << (m_prigroup + 1));
}

int cortexm3_device::execution_priority() const
{
	int result = 256;
	for (unsigned i = 1; i < EXC_COUNT; i++)
		if (m_active[i])
			result = std::min(result, group_priority(i));
	if (m_basepri)
		result = std::min<int>(result, m_basepri & (0xff << (m_prigroup + 1)));
	if (m_primask)
		result = std::min(result, 0);
	if (m_faultmask)
		result = std::min(result, -1);
	return result;
}

int cortexm3_device::highest_pending() const
{
	int best = -1;
	int best_priority = 0;
	for (unsigned i = 1; i < EXC_COUNT; i++)
	{
		if (m_pending[i] && m_enabled[i])
		{
			// the full priority value orders exceptions within a group
			int const priority = (i < 4) ? group_priority(i) : m_prio[i];
			if (best < 0 || priority < best_priority)
			{
				best = i;
				best_priority = priority;
			}
		}
	}
	return best;
}

void cortexm3_device::set_pending(unsigned exc)
{
	m_pending[exc] = 1;
	m_check_exceptions = true;
}

void cortexm3_device::execute_set_input(int line, int state)
{
	if (line < 0 || line >= IRQ_COUNT)
		return;

	unsigned const exc = 16 + line;
	if (state != CLEAR_LINE && !m_line[exc])
		set_pending(exc);
	m_line[exc] = (state != CLEAR_LINE);
}

void cortexm3_device::check_exceptions()
{
	m_check_exceptions = false;

	int const exc = highest_pending();
	if (exc < 0)
		return;

	m_sleeping = false;
	if (group_priority(exc) < execution_priority())
		exception_entry(exc, m_pc);
}

void cortexm3_device::exception_entry(unsigned exc, u32 return_address)
{
	bool const align = BIT(m_ccr, 9) && BIT(m_r[13], 2);
	u32 const sp = m_r[13] - 0x20 - (align ? 4 : 0);
	u32 const psr = xpsr() | (align ? 0x200 : 0);

	write32(sp + 0x00, m_r[0]);
	write32(sp + 0x04, m_r[1]);
	write32(sp + 0x08, m_r[2]);
	write32(sp + 0x0c, m_r[3]);
	write32(sp + 0x10, m_r[12]);
	write32(sp + 0x14, m_r[14]);
	write32(sp + 0x18, return_address);
	write32(sp + 0x1c, psr);
	m_r[13] = sp;

	m_r[14] = m_ipsr ? 0xfffffff1 : m_psp_active ? 0xfffffffd : 0xfffffff9;

	switch_sp(false);
	m_control &= ~u8(2);
	m_ipsr = exc;
	m_itstate = 0;
	m_pending[exc] = 0;
	m_active[exc] = 1;

	m_pc = m_next_pc = read32(m_vtor + exc * 4) & ~u32(1);
	if (exc >= 16)
		standard_irq_callback(exc - 16, m_pc);
}

void cortexm3_device::exception_return(u32 exc_return)
{
	unsigned const returning = m_ipsr;
	if (returning < EXC_COUNT)
	{
		m_active[returning] = 0;
		// a level-triggered interrupt that is still asserted becomes pending again
		if (returning >= 16 && m_line[returning])
			m_pending[returning] = 1;
	}
	if (returning != EXC_NMI)
		m_faultmask = 0;

	bool const to_thread = BIT(exc_return, 3);
	bool const to_psp = BIT(exc_return, 2);
	if (to_thread && to_psp)
	{
		m_ipsr = 0;
		m_control |= 2;
		switch_sp(true);
	}
	else
	{
		switch_sp(false);
		m_control &= ~u8(2);
	}

	u32 const sp = m_r[13];
	m_r[0] = read32(sp + 0x00);
	m_r[1] = read32(sp + 0x04);
	m_r[2] = read32(sp + 0x08);
	m_r[3] = read32(sp + 0x0c);
	m_r[12] = read32(sp + 0x10);
	m_r[14] = read32(sp + 0x14);
	m_next_pc = read32(sp + 0x18) & ~u32(1);
	u32 const psr = read32(sp + 0x1c);
	m_r[13] = (sp + 0x20) | (BIT(psr, 9) ? 4 : 0);

	set_xpsr_flags(psr);
	m_itstate = (BIT(psr, 10, 6) << 2) | BIT(psr, 25, 2);
	m_ipsr = to_thread ? 0 : (psr & 0x1ff);

	m_check_exceptions = true;
}

void cortexm3_device::fault(const char *reason)
{
	logerror("%s at %08x (LR=%08x SP=%08x)\n", reason, m_pc, m_r[14], m_r[13]);
	if (m_active[EXC_HARDFAULT])
	{
		logerror("fault inside HardFault, CPU locked up\n");
		m_next_pc = m_pc;
		m_icount = 0;
		return;
	}
	exception_entry(EXC_HARDFAULT, m_pc);
}

void cortexm3_device::undefined(u16 hw1, u16 hw2)
{
	logerror("undefined instruction %04x %04x\n", hw1, hw2);
	fault("undefined instruction");
}


//**************************************************************************
//  HELPERS
//**************************************************************************

u32 cortexm3_device::xpsr() const
{
	return (u32(m_n) << 31) | (u32(m_z) << 30) | (u32(m_c) << 29) | (u32(m_v) << 28) | (u32(m_q) << 27)
			| (u32(m_itstate & 3) << 25) | (1 << 24) | (u32(m_itstate >> 2) << 10) | m_ipsr;
}

void cortexm3_device::set_xpsr_flags(u32 data)
{
	m_n = BIT(data, 31);
	m_z = BIT(data, 30);
	m_c = BIT(data, 29);
	m_v = BIT(data, 28);
	m_q = BIT(data, 27);
}

void cortexm3_device::switch_sp(bool psp)
{
	if (psp != m_psp_active)
	{
		using std::swap;
		swap(m_r[13], m_other_sp);
		m_psp_active = psp;
	}
}

void cortexm3_device::set_reg(unsigned n, u32 data)
{
	if (n == 15)
		branch(data);
	else if (n == 13)
		m_r[13] = data & ~u32(3);
	else
		m_r[n] = data;
}

void cortexm3_device::bx_write_pc(u32 target)
{
	if (m_ipsr && (target >= 0xf0000000))
		exception_return(target);
	else
	{
		if (!BIT(target, 0))
			logerror("interworking branch to ARM state (%08x) at %08x\n", target, m_pc);
		branch(target);
	}
}

bool cortexm3_device::condition(unsigned cond) const
{
	bool result = true;
	switch (cond >> 1)
	{
	case 0: result = m_z; break;
	case 1: result = m_c; break;
	case 2: result = m_n; break;
	case 3: result = m_v; break;
	case 4: result = m_c && !m_z; break;
	case 5: result = m_n == m_v; break;
	case 6: result = (m_n == m_v) && !m_z; break;
	case 7: return true;
	}
	return BIT(cond, 0) ? !result : result;
}

u32 cortexm3_device::add_with_carry(u32 a, u32 b, bool carry_in, bool setflags)
{
	u64 const sum = u64(a) + u64(b) + (carry_in ? 1 : 0);
	u32 const result = u32(sum);
	if (setflags)
	{
		set_nz(result);
		m_c = BIT(sum, 32);
		m_v = BIT(~(a ^ b) & (a ^ result), 31);
	}
	return result;
}

// shift types: 0 = LSL, 1 = LSR, 2 = ASR, 3 = ROR; carry is in/out
u32 cortexm3_device::shift_c(u32 value, unsigned type, unsigned amount, bool &carry)
{
	if (!amount)
		return value;

	switch (type)
	{
	case 0:
		carry = (amount <= 32) ? BIT(value, 32 - amount) : 0;
		return (amount < 32) ? (value << amount) : 0;

	case 1:
		carry = (amount <= 32) ? BIT(value, amount - 1) : 0;
		return (amount < 32) ? (value >> amount) : 0;

	case 2:
		if (amount >= 32)
		{
			carry = BIT(value, 31);
			return carry ? ~u32(0) : 0;
		}
		carry = BIT(value, amount - 1);
		return u32(s32(value) >> amount);

	default:
		{
			unsigned const rotate = amount & 31;
			u32 const result = rotate ? ((value >> rotate) | (value << (32 - rotate))) : value;
			carry = BIT(result, 31);
			return result;
		}
	}
}

// shift as encoded in an immediate field, where zero has special meanings
u32 cortexm3_device::imm_shift_c(u32 value, unsigned type, unsigned imm5, bool &carry)
{
	if (type == 3 && !imm5) // RRX
	{
		u32 const result = (u32(carry) << 31) | (value >> 1);
		carry = BIT(value, 0);
		return result;
	}
	if ((type == 1 || type == 2) && !imm5)
		imm5 = 32;
	return shift_c(value, type, imm5, carry);
}


//**************************************************************************
//  EXECUTION
//**************************************************************************

void cortexm3_device::execute_run()
{
	while (m_icount > 0)
	{
		if (m_check_exceptions)
			check_exceptions();

		if (m_sleeping)
		{
			m_icount = 0;
			break;
		}

		debugger_instruction_hook(m_pc);

		u16 const hw1 = m_cache.read_word(m_pc);
		bool const wide = (hw1 & 0xf800) >= 0xe800;
		m_next_pc = m_pc + (wide ? 4 : 2);

		bool const in_it = m_itstate & 0x0f;
		bool execute = true;
		if (in_it)
		{
			execute = condition(m_itstate >> 4);
			m_itstate = (m_itstate & 7) ? ((m_itstate & 0xe0) | ((m_itstate << 1) & 0x1f)) : 0;
		}

		if (execute)
		{
			if (wide)
				execute_32(hw1, m_cache.read_word(m_pc + 2));
			else
				execute_16(hw1, in_it);
		}

		m_pc = m_next_pc;
		m_icount--;
	}
}

void cortexm3_device::execute_16(u16 op, bool in_it)
{
	bool const setflags = !in_it;
	unsigned const rd = op & 7;
	unsigned const rn = BIT(op, 3, 3);
	unsigned const rm = BIT(op, 6, 3);
	unsigned const rdn8 = BIT(op, 8, 3);
	u32 const imm8 = op & 0xff;

	switch (op >> 11)
	{
	case 0x00: case 0x01: case 0x02: // shift by immediate
		{
			bool carry = m_c;
			u32 const result = imm_shift_c(m_r[rn], op >> 11, BIT(op, 6, 5), carry);
			m_r[rd] = result;
			if (setflags)
			{
				set_nz(result);
				m_c = carry;
			}
		}
		break;

	case 0x03: // add/subtract register or 3-bit immediate
		{
			u32 const operand = BIT(op, 10) ? rm : m_r[rm];
			if (BIT(op, 9))
				m_r[rd] = add_with_carry(m_r[rn], ~operand, true, setflags);
			else
				m_r[rd] = add_with_carry(m_r[rn], operand, false, setflags);
		}
		break;

	case 0x04: // MOVS imm8
		m_r[rdn8] = imm8;
		if (setflags)
			set_nz(imm8);
		break;

	case 0x05: // CMP imm8
		add_with_carry(m_r[rdn8], ~imm8, true, true);
		break;

	case 0x06: // ADDS imm8
		m_r[rdn8] = add_with_carry(m_r[rdn8], imm8, false, setflags);
		break;

	case 0x07: // SUBS imm8
		m_r[rdn8] = add_with_carry(m_r[rdn8], ~imm8, true, setflags);
		break;

	case 0x08:
		if (!BIT(op, 10)) // data processing
		{
			u32 const a = m_r[rd];
			u32 const b = m_r[rn];
			bool carry = m_c;
			u32 result;
			switch (BIT(op, 6, 4))
			{
			case 0x0: result = a & b; break;
			case 0x1: result = a ^ b; break;
			case 0x2: result = shift_c(a, 0, b & 0xff, carry); break;
			case 0x3: result = shift_c(a, 1, b & 0xff, carry); break;
			case 0x4: result = shift_c(a, 2, b & 0xff, carry); break;
			case 0x5: m_r[rd] = add_with_carry(a, b, m_c, setflags); return;
			case 0x6: m_r[rd] = add_with_carry(a, ~b, m_c, setflags); return;
			case 0x7: result = shift_c(a, 3, b & 0xff, carry); break;
			case 0x8: set_nz(a & b); return;                                   // TST
			case 0x9: m_r[rd] = add_with_carry(~b, 0, true, setflags); return; // RSB #0
			case 0xa: add_with_carry(a, ~b, true, true); return;               // CMP
			case 0xb: add_with_carry(a, b, false, true); return;               // CMN
			case 0xc: result = a | b; break;
			case 0xd: result = a * b; break;
			case 0xe: result = a & ~b; break;
			default:  result = ~b; break;
			}
			m_r[rd] = result;
			if (setflags)
			{
				set_nz(result);
				m_c = carry;
			}
		}
		else // high register operations and branch exchange
		{
			unsigned const d = rd | (BIT(op, 7) << 3);
			unsigned const m = BIT(op, 3, 4);
			switch (BIT(op, 8, 2))
			{
			case 0: set_reg(d, reg(d) + reg(m)); break;
			case 1: add_with_carry(reg(d), ~reg(m), true, true); break;
			case 2: set_reg(d, reg(m)); break;
			case 3:
				{
					u32 const target = reg(m);
					if (BIT(op, 7)) // BLX
					{
						m_r[14] = (m_pc + 2) | 1;
						branch(target);
					}
					else
						bx_write_pc(target);
				}
				break;
			}
		}
		break;

	case 0x09: // LDR literal
		m_r[rdn8] = read32(((m_pc + 4) & ~u32(3)) + (imm8 << 2));
		break;

	case 0x0a: case 0x0b: // load/store register offset
		{
			u32 const address = m_r[rn] + m_r[rm];
			switch (BIT(op, 9, 3))
			{
			case 0: write32(address, m_r[rd]); break;
			case 1: write16(address, m_r[rd]); break;
			case 2: write8(address, m_r[rd]); break;
			case 3: m_r[rd] = s32(s8(read8(address))); break;
			case 4: m_r[rd] = read32(address); break;
			case 5: m_r[rd] = read16(address); break;
			case 6: m_r[rd] = read8(address); break;
			case 7: m_r[rd] = s32(s16(read16(address))); break;
			}
		}
		break;

	case 0x0c: write32(m_r[rn] + (BIT(op, 6, 5) << 2), m_r[rd]); break;
	case 0x0d: m_r[rd] = read32(m_r[rn] + (BIT(op, 6, 5) << 2)); break;
	case 0x0e: write8(m_r[rn] + BIT(op, 6, 5), m_r[rd]); break;
	case 0x0f: m_r[rd] = read8(m_r[rn] + BIT(op, 6, 5)); break;
	case 0x10: write16(m_r[rn] + (BIT(op, 6, 5) << 1), m_r[rd]); break;
	case 0x11: m_r[rd] = read16(m_r[rn] + (BIT(op, 6, 5) << 1)); break;
	case 0x12: write32(m_r[13] + (imm8 << 2), m_r[rdn8]); break;
	case 0x13: m_r[rdn8] = read32(m_r[13] + (imm8 << 2)); break;
	case 0x14: m_r[rdn8] = ((m_pc + 4) & ~u32(3)) + (imm8 << 2); break; // ADR
	case 0x15: m_r[rdn8] = m_r[13] + (imm8 << 2); break;

	case 0x16: case 0x17:
		execute_misc_16(op);
		break;

	case 0x18: // STMIA
		{
			u32 address = m_r[rdn8];
			for (unsigned i = 0; i < 8; i++)
				if (BIT(op, i))
				{
					write32(address, m_r[i]);
					address += 4;
				}
			m_r[rdn8] = address;
		}
		break;

	case 0x19: // LDMIA
		{
			u32 address = m_r[rdn8];
			for (unsigned i = 0; i < 8; i++)
				if (BIT(op, i))
				{
					m_r[i] = read32(address);
					address += 4;
				}
			if (!BIT(op, rdn8))
				m_r[rdn8] = address;
		}
		break;

	case 0x1a: case 0x1b: // conditional branch and SVC
		{
			unsigned const cond = BIT(op, 8, 4);
			if (cond == 14)
				undefined(op, 0);
			else if (cond == 15)
				set_pending(EXC_SVCALL);
			else if (condition(cond))
				branch(m_pc + 4 + (s32(s8(imm8)) << 1));
		}
		break;

	case 0x1c: // B
		branch(m_pc + 4 + (util::sext(op & 0x7ff, 11) << 1));
		break;

	default:
		undefined(op, 0);
		break;
	}
}

void cortexm3_device::execute_misc_16(u16 op)
{
	unsigned const rd = op & 7;
	unsigned const rm = BIT(op, 3, 3);

	if ((op & 0xf500) == 0xb100) // CBZ/CBNZ
	{
		if ((m_r[rd] == 0) != bool(BIT(op, 11)))
			branch(m_pc + 4 + ((BIT(op, 9) << 6) | (BIT(op, 3, 5) << 1)));
		return;
	}

	switch (BIT(op, 8, 4))
	{
	case 0x0: // ADD/SUB SP
		if (BIT(op, 7))
			m_r[13] -= (op & 0x7f) << 2;
		else
			m_r[13] += (op & 0x7f) << 2;
		break;

	case 0x2: // extends
		switch (BIT(op, 6, 2))
		{
		case 0: m_r[rd] = s32(s16(m_r[rm])); break;
		case 1: m_r[rd] = s32(s8(m_r[rm])); break;
		case 2: m_r[rd] = u16(m_r[rm]); break;
		case 3: m_r[rd] = u8(m_r[rm]); break;
		}
		break;

	case 0x4: case 0x5: // PUSH
		{
			u16 const list = (op & 0xff) | (BIT(op, 8) << 14);
			u32 address = m_r[13] - 4 * std::popcount(u32(list));
			m_r[13] = address;
			for (unsigned i = 0; i < 15; i++)
				if (BIT(list, i))
				{
					write32(address, m_r[i]);
					address += 4;
				}
		}
		break;

	case 0x6: // CPS
		if ((op & 0xffe8) == 0xb660)
		{
			u8 const disable = BIT(op, 4);
			if (BIT(op, 1))
				m_primask = disable;
			if (BIT(op, 0))
				m_faultmask = disable;
			m_check_exceptions = true;
		}
		else
			undefined(op, 0);
		break;

	case 0xa: // reverse
		{
			u32 const value = m_r[rm];
			switch (BIT(op, 6, 2))
			{
			case 0: m_r[rd] = swapendian_int32(value); break;
			case 1: m_r[rd] = ((value & 0x00ff00ff) << 8) | ((value >> 8) & 0x00ff00ff); break;
			case 3: m_r[rd] = s32(s16(swapendian_int16(u16(value)))); break;
			default: undefined(op, 0); break;
			}
		}
		break;

	case 0xc: case 0xd: // POP
		{
			u32 address = m_r[13];
			for (unsigned i = 0; i < 8; i++)
				if (BIT(op, i))
				{
					m_r[i] = read32(address);
					address += 4;
				}
			if (BIT(op, 8))
			{
				u32 const target = read32(address);
				m_r[13] = address + 4;
				bx_write_pc(target);
			}
			else
				m_r[13] = address;
		}
		break;

	case 0xe: // BKPT
		fault("breakpoint");
		break;

	case 0xf: // IT and hints
		if (op & 0x0f)
			m_itstate = op & 0xff;
		else if (BIT(op, 4, 4) == 3) // WFI
		{
			m_sleeping = true;
			m_check_exceptions = true;
		}
		break;

	default:
		undefined(op, 0);
		break;
	}
}

void cortexm3_device::execute_32(u16 hw1, u16 hw2)
{
	switch (BIT(hw1, 11, 2))
	{
	case 1:
		if (BIT(hw1, 10))
			undefined(hw1, hw2); // coprocessor
		else if (BIT(hw1, 9))
		{
			// data processing, shifted register
			bool carry = m_c;
			unsigned const imm5 = (BIT(hw2, 12, 3) << 2) | BIT(hw2, 6, 2);
			u32 const operand = imm_shift_c(reg(hw2 & 0xf), BIT(hw2, 4, 2), imm5, carry);
			execute_data_processing(BIT(hw1, 5, 4), BIT(hw1, 4), hw1 & 0xf, BIT(hw2, 8, 4), operand, carry);
		}
		else if (BIT(hw1, 6))
			execute_load_store_dual(hw1, hw2);
		else
			execute_load_store_multiple(hw1, hw2);
		break;

	case 2:
		if (BIT(hw2, 15))
			execute_branch_misc(hw1, hw2);
		else if (BIT(hw1, 9))
			execute_plain_immediate(hw1, hw2);
		else
		{
			// data processing, modified immediate
			u32 const imm12 = (BIT(hw1, 10) << 11) | (BIT(hw2, 12, 3) << 8) | (hw2 & 0xff);
			u32 const imm8 = imm12 & 0xff;
			bool carry = m_c;
			u32 operand;
			if (!BIT(imm12, 10, 2))
			{
				switch (BIT(imm12, 8, 2))
				{
				case 0: operand = imm8; break;
				case 1: operand = (imm8 << 16) | imm8; break;
				case 2: operand = (imm8 << 24) | (imm8 << 8); break;
				default: operand = imm8 * 0x01010101; break;
				}
			}
			else
				operand = shift_c(0x80 | (imm12 & 0x7f), 3, imm12 >> 7, carry);
			execute_data_processing(BIT(hw1, 5, 4), BIT(hw1, 4), hw1 & 0xf, BIT(hw2, 8, 4), operand, carry);
		}
		break;

	case 3:
		if (BIT(hw1, 10))
			undefined(hw1, hw2); // coprocessor
		else if (!BIT(hw1, 9))
			execute_load_store_single(hw1, hw2);
		else if (!BIT(hw1, 8))
			execute_register(hw1, hw2);
		else if (!BIT(hw1, 7))
			execute_multiply(hw1, hw2);
		else
			execute_long_multiply(hw1, hw2);
		break;

	default:
		undefined(hw1, hw2);
		break;
	}
}

void cortexm3_device::execute_data_processing(unsigned op, bool setflags, unsigned rn, unsigned rd, u32 operand, bool shifter_carry)
{
	// Rd = 15 with S set means compare/test; Rn = 15 means move
	bool const discard = (rd == 15) && setflags;
	u32 const a = reg(rn);
	u32 result;

	switch (op)
	{
	case 0x0: result = a & operand; break;                                     // AND/TST
	case 0x1: result = a & ~operand; break;                                    // BIC
	case 0x2: result = (rn == 15) ? operand : (a | operand); break;            // ORR/MOV
	case 0x3: result = (rn == 15) ? ~operand : (a | ~operand); break;          // ORN/MVN
	case 0x4: result = a ^ operand; break;                                     // EOR/TEQ
	case 0x8: result = add_with_carry(a, operand, false, setflags); break;     // ADD/CMN
	case 0xa: result = add_with_carry(a, operand, m_c, setflags); break;       // ADC
	case 0xb: result = add_with_carry(a, ~operand, m_c, setflags); break;      // SBC
	case 0xd: result = add_with_carry(a, ~operand, true, setflags); break;     // SUB/CMP
	case 0xe: result = add_with_carry(~a, operand, true, setflags); break;     // RSB
	default:
		logerror("unimplemented data processing operation %x\n", op);
		fault("undefined instruction");
		return;
	}

	if (setflags && op <= 4)
	{
		set_nz(result);
		m_c = shifter_carry;
	}
	if (!discard)
		set_reg(rd, result);
}

void cortexm3_device::execute_load_store_multiple(u16 hw1, u16 hw2)
{
	unsigned const mode = BIT(hw1, 7, 2);
	bool const writeback = BIT(hw1, 5);
	bool const load = BIT(hw1, 4);
	unsigned const rn = hw1 & 0xf;
	unsigned const count = std::popcount(u32(hw2));

	if (mode != 1 && mode != 2)
		return undefined(hw1, hw2);

	u32 address = (mode == 1) ? m_r[rn] : (m_r[rn] - 4 * count);
	u32 const updated = (mode == 1) ? (m_r[rn] + 4 * count) : address;

	if (load)
	{
		u32 target = 0;
		for (unsigned i = 0; i < 16; i++)
			if (BIT(hw2, i))
			{
				u32 const value = read32(address);
				if (i == 15)
					target = value;
				else
					m_r[i] = value;
				address += 4;
			}
		if (writeback && !BIT(hw2, rn))
			m_r[rn] = updated;
		if (BIT(hw2, 15))
			bx_write_pc(target);
	}
	else
	{
		for (unsigned i = 0; i < 15; i++)
			if (BIT(hw2, i))
			{
				write32(address, m_r[i]);
				address += 4;
			}
		if (writeback)
			m_r[rn] = updated;
	}
}

// load/store dual, exclusive access and table branch
void cortexm3_device::execute_load_store_dual(u16 hw1, u16 hw2)
{
	bool const index = BIT(hw1, 8);
	bool const add = BIT(hw1, 7);
	bool const writeback = BIT(hw1, 5);
	bool const load = BIT(hw1, 4);
	unsigned const rn = hw1 & 0xf;
	unsigned const rt = BIT(hw2, 12, 4);
	unsigned const rt2 = BIT(hw2, 8, 4);
	u32 const imm = (hw2 & 0xff) << 2;

	if (!index && !writeback)
	{
		// exclusive accesses always succeed as there is only one bus master
		if (!add)
		{
			if (load)
				m_r[rt] = read32(m_r[rn] + imm);
			else
			{
				write32(m_r[rn] + imm, m_r[rt]);
				m_r[rt2] = 0;
			}
			return;
		}

		unsigned const op3 = BIT(hw2, 4, 4);
		unsigned const rd = hw2 & 0xf;
		if (load && (op3 == 0 || op3 == 1)) // TBB/TBH
		{
			u32 const offset = op3 ? read16(reg(rn) + (m_r[rd] << 1)) : read8(reg(rn) + m_r[rd]);
			branch(m_pc + 4 + (offset << 1));
		}
		else if (load && op3 == 4)
			m_r[rt] = read8(m_r[rn]);
		else if (load && op3 == 5)
			m_r[rt] = read16(m_r[rn]);
		else if (!load && op3 == 4)
		{
			write8(m_r[rn], m_r[rt]);
			m_r[rd] = 0;
		}
		else if (!load && op3 == 5)
		{
			write16(m_r[rn], m_r[rt]);
			m_r[rd] = 0;
		}
		else
			undefined(hw1, hw2);
		return;
	}

	u32 const base = (rn == 15) ? ((m_pc + 4) & ~u32(3)) : m_r[rn];
	u32 const offset_address = add ? (base + imm) : (base - imm);
	u32 const address = index ? offset_address : base;

	if (load)
	{
		u32 const first = read32(address);
		u32 const second = read32(address + 4);
		if (writeback)
			set_reg(rn, offset_address);
		m_r[rt] = first;
		m_r[rt2] = second;
	}
	else
	{
		write32(address, m_r[rt]);
		write32(address + 4, m_r[rt2]);
		if (writeback)
			set_reg(rn, offset_address);
	}
}

// data processing with plain binary immediate
void cortexm3_device::execute_plain_immediate(u16 hw1, u16 hw2)
{
	unsigned const rn = hw1 & 0xf;
	unsigned const rd = BIT(hw2, 8, 4);
	u32 const imm12 = (BIT(hw1, 10) << 11) | (BIT(hw2, 12, 3) << 8) | (hw2 & 0xff);
	unsigned const lsb = (BIT(hw2, 12, 3) << 2) | BIT(hw2, 6, 2);
	unsigned const field = hw2 & 0x1f;

	switch (BIT(hw1, 4, 5))
	{
	case 0x00: // ADDW/ADR
		set_reg(rd, ((rn == 15) ? ((m_pc + 4) & ~u32(3)) : m_r[rn]) + imm12);
		break;

	case 0x0a: // SUBW/ADR
		set_reg(rd, ((rn == 15) ? ((m_pc + 4) & ~u32(3)) : m_r[rn]) - imm12);
		break;

	case 0x04: // MOVW
		set_reg(rd, (rn << 12) | imm12);
		break;

	case 0x0c: // MOVT
		set_reg(rd, (m_r[rd] & 0xffff) | (((rn << 12) | imm12) << 16));
		break;

	case 0x10: case 0x12: // SSAT
	case 0x18: case 0x1a: // USAT
		{
			bool carry = false;
			s32 const value = s32(imm_shift_c(m_r[rn], BIT(hw1, 5) ? 2 : 0, lsb, carry));
			bool const is_unsigned = BIT(hw1, 7);
			s64 const low = is_unsigned ? 0 : -(s64(1) << field);
			s64 const high = (s64(1) << field) - 1;
			s64 const result = std::clamp<s64>(value, low, high);
			if (result != value)
				m_q = true;
			set_reg(rd, u32(result));
		}
		break;

	case 0x14: case 0x1c: // SBFX/UBFX
		{
			unsigned const width = field + 1;
			u32 value = m_r[rn] >> lsb;
			if (width < 32)
				value &= (u32(1) << width) - 1;
			if (!BIT(hw1, 7) && width < 32)
				value = util::sext(value, width);
			set_reg(rd, value);
		}
		break;

	case 0x16: // BFI/BFC
		if (field >= lsb)
		{
			unsigned const width = field - lsb + 1;
			u32 const mask = ((width < 32) ? ((u32(1) << width) - 1) : ~u32(0)) << lsb;
			u32 const source = (rn == 15) ? 0 : (m_r[rn] << lsb);
			set_reg(rd, (m_r[rd] & ~mask) | (source & mask));
		}
		break;

	default:
		undefined(hw1, hw2);
		break;
	}
}

void cortexm3_device::execute_branch_misc(u16 hw1, u16 hw2)
{
	u32 const s = BIT(hw1, 10);
	u32 const j1 = BIT(hw2, 13);
	u32 const j2 = BIT(hw2, 11);
	u32 const imm11 = hw2 & 0x7ff;

	if (BIT(hw2, 12)) // B.W and BL
	{
		u32 const i1 = j1 ^ s ^ 1;
		u32 const i2 = j2 ^ s ^ 1;
		u32 const imm = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3ff) << 12) | (imm11 << 1);
		if (BIT(hw2, 14))
			m_r[14] = (m_pc + 4) | 1;
		branch(m_pc + 4 + util::sext(imm, 25));
		return;
	}

	if (BIT(hw2, 14))
		return undefined(hw1, hw2);

	if (BIT(hw1, 7, 3) != 7) // conditional B.W
	{
		u32 const imm = (s << 20) | (j2 << 19) | (j1 << 18) | ((hw1 & 0x3f) << 12) | (imm11 << 1);
		if (condition(BIT(hw1, 6, 4)))
			branch(m_pc + 4 + util::sext(imm, 21));
		return;
	}

	unsigned const sysm = hw2 & 0xff;
	switch (BIT(hw1, 4, 7))
	{
	case 0x38: case 0x39: // MSR
		{
			u32 const data = m_r[hw1 & 0xf];
			switch (sysm)
			{
			case 0: case 1: case 2: case 3: set_xpsr_flags(data); break;
			case 5: case 6: case 7: break;
			case 8: (m_psp_active ? m_other_sp : m_r[13]) = data & ~u32(3); break;
			case 9: (m_psp_active ? m_r[13] : m_other_sp) = data & ~u32(3); break;
			case 16: m_primask = data & 1; break;
			case 17: m_basepri = data & m_prio_mask; break;
			case 18:
				if ((data & m_prio_mask) && (!m_basepri || (data & m_prio_mask) < m_basepri))
					m_basepri = data & m_prio_mask;
				break;
			case 19: m_faultmask = data & 1; break;
			case 20:
				m_control = (m_control & 2) | (data & 1);
				if (!m_ipsr)
				{
					m_control = data & 3;
					switch_sp(BIT(data, 1));
				}
				break;
			default: logerror("MSR to unknown register %u at %08x\n", sysm, m_pc); break;
			}
			m_check_exceptions = true;
		}
		break;

	case 0x3a: // hints
		if (sysm == 3) // WFI
		{
			m_sleeping = true;
			m_check_exceptions = true;
		}
		break;

	case 0x3b: // CLREX, DSB, DMB, ISB
		break;

	case 0x3e: case 0x3f: // MRS
		{
			u32 data = 0;
			switch (sysm)
			{
			case 0: case 1: case 2: case 3: data = xpsr() & 0xf8000000; [[fallthrough]];
			case 5: case 6: case 7:
				if (BIT(sysm, 0))
					data |= m_ipsr;
				break;
			case 8: data = m_psp_active ? m_other_sp : m_r[13]; break;
			case 9: data = m_psp_active ? m_r[13] : m_other_sp; break;
			case 16: data = m_primask; break;
			case 17: case 18: data = m_basepri; break;
			case 19: data = m_faultmask; break;
			case 20: data = m_control; break;
			default: logerror("MRS from unknown register %u at %08x\n", sysm, m_pc); break;
			}
			set_reg(BIT(hw2, 8, 4), data);
		}
		break;

	default:
		undefined(hw1, hw2);
		break;
	}
}

void cortexm3_device::execute_load_store_single(u16 hw1, u16 hw2)
{
	unsigned const size = BIT(hw1, 5, 2);
	bool const is_signed = BIT(hw1, 8);
	bool const load = BIT(hw1, 4);
	unsigned const rn = hw1 & 0xf;
	unsigned const rt = BIT(hw2, 12, 4);

	if (size == 3 || (is_signed && (!load || size == 2)) || (!load && rn == 15))
		return undefined(hw1, hw2);

	u32 address;
	u32 writeback_address = 0;
	bool writeback = false;

	if (rn == 15)
	{
		u32 const base = (m_pc + 4) & ~u32(3);
		address = BIT(hw1, 7) ? (base + (hw2 & 0xfff)) : (base - (hw2 & 0xfff));
	}
	else if (BIT(hw1, 7))
		address = m_r[rn] + (hw2 & 0xfff);
	else if (BIT(hw2, 11))
	{
		u32 const offset_address = BIT(hw2, 9) ? (m_r[rn] + (hw2 & 0xff)) : (m_r[rn] - (hw2 & 0xff));
		address = BIT(hw2, 10) ? offset_address : m_r[rn];
		writeback = BIT(hw2, 8);
		writeback_address = offset_address;
	}
	else
		address = m_r[rn] + (m_r[hw2 & 0xf] << BIT(hw2, 4, 2));

	if (!load)
	{
		u32 const data = m_r[rt];
		switch (size)
		{
		case 0: write8(address, data); break;
		case 1: write16(address, data); break;
		default: write32(address, data); break;
		}
		if (writeback)
			set_reg(rn, writeback_address);
		return;
	}

	// byte and halfword loads to PC are preload hints
	if (rt == 15 && size != 2)
		return;

	u32 data;
	switch (size)
	{
	case 0: data = is_signed ? u32(s32(s8(read8(address)))) : read8(address); break;
	case 1: data = is_signed ? u32(s32(s16(read16(address)))) : read16(address); break;
	default: data = read32(address); break;
	}
	if (writeback)
		set_reg(rn, writeback_address);
	if (rt == 15)
		bx_write_pc(data);
	else
		set_reg(rt, data);
}

// data processing (register): shifts, extends and miscellaneous operations
void cortexm3_device::execute_register(u16 hw1, u16 hw2)
{
	unsigned const rn = hw1 & 0xf;
	unsigned const rd = BIT(hw2, 8, 4);
	unsigned const rm = hw2 & 0xf;

	if (BIT(hw2, 12, 4) != 0xf)
		return undefined(hw1, hw2);

	if (!BIT(hw2, 7))
	{
		if (BIT(hw1, 7) || BIT(hw2, 4, 3))
			return undefined(hw1, hw2);

		bool carry = m_c;
		u32 const result = shift_c(m_r[rn], BIT(hw1, 5, 2), m_r[rm] & 0xff, carry);
		set_reg(rd, result);
		if (BIT(hw1, 4))
		{
			set_nz(result);
			m_c = carry;
		}
	}
	else if (!BIT(hw1, 7))
	{
		unsigned const rotate = BIT(hw2, 4, 2) * 8;
		u32 const value = rotate ? ((m_r[rm] >> rotate) | (m_r[rm] << (32 - rotate))) : m_r[rm];
		u32 result;
		switch (BIT(hw1, 4, 3))
		{
		case 0: result = s32(s16(value)); break;
		case 1: result = u16(value); break;
		case 4: result = s32(s8(value)); break;
		case 5: result = u8(value); break;
		default: return undefined(hw1, hw2);
		}
		set_reg(rd, (rn == 15) ? result : (m_r[rn] + result));
	}
	else
	{
		unsigned const op1 = BIT(hw1, 4, 3);
		unsigned const op2 = BIT(hw2, 4, 2);
		u32 const value = m_r[rm];
		if (op1 == 1 && op2 == 0) // REV
			set_reg(rd, swapendian_int32(value));
		else if (op1 == 1 && op2 == 1) // REV16
			set_reg(rd, ((value & 0x00ff00ff) << 8) | ((value >> 8) & 0x00ff00ff));
		else if (op1 == 1 && op2 == 2) // RBIT
			set_reg(rd, bitswap<32>(value, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31));
		else if (op1 == 1 && op2 == 3) // REVSH
			set_reg(rd, s32(s16(swapendian_int16(u16(value)))));
		else if (op1 == 3 && op2 == 0) // CLZ
			set_reg(rd, std::countl_zero(value));
		else
			undefined(hw1, hw2);
	}
}

void cortexm3_device::execute_multiply(u16 hw1, u16 hw2)
{
	unsigned const rn = hw1 & 0xf;
	unsigned const ra = BIT(hw2, 12, 4);
	unsigned const rd = BIT(hw2, 8, 4);
	unsigned const rm = hw2 & 0xf;

	if (BIT(hw1, 4, 3) || BIT(hw2, 6, 2) || BIT(hw2, 5))
		return undefined(hw1, hw2);

	u32 const product = m_r[rn] * m_r[rm];
	if (BIT(hw2, 4)) // MLS
		set_reg(rd, m_r[ra] - product);
	else
		set_reg(rd, (ra == 15) ? product : (m_r[ra] + product));
}

void cortexm3_device::execute_long_multiply(u16 hw1, u16 hw2)
{
	unsigned const op1 = BIT(hw1, 4, 3);
	unsigned const rn = hw1 & 0xf;
	unsigned const lo = BIT(hw2, 12, 4);
	unsigned const hi = BIT(hw2, 8, 4);
	unsigned const rm = hw2 & 0xf;

	u32 const a = m_r[rn];
	u32 const b = m_r[rm];
	u64 result;

	switch (op1)
	{
	case 0: result = u64(s64(s32(a)) * s64(s32(b))); break;  // SMULL
	case 2: result = u64(a) * u64(b); break;                 // UMULL
	case 4: result = u64(s64(s32(a)) * s64(s32(b))) + ((u64(m_r[hi]) << 32) | m_r[lo]); break; // SMLAL
	case 6: result = u64(a) * u64(b) + ((u64(m_r[hi]) << 32) | m_r[lo]); break;                 // UMLAL

	case 1: // SDIV
		if (!b)
			set_reg(hi, 0);
		else if (a == 0x80000000 && b == 0xffffffff)
			set_reg(hi, a);
		else
			set_reg(hi, u32(s32(a) / s32(b)));
		return;

	case 3: // UDIV
		set_reg(hi, b ? (a / b) : 0);
		return;

	default:
		return undefined(hw1, hw2);
	}

	set_reg(lo, u32(result));
	set_reg(hi, u32(result >> 32));
}
