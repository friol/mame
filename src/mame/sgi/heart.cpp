// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI HEART memory and interrupt controller (IP30)

    HEART connects up to four processors with SDRAM and the crosstalk
    crossbar, where it is always widget 8.

    Physical memory map

    00'0000'0000-00'0000'3fff  alias of the start of memory
    00'0ff0'0000-00'0fff'ffff  HEART registers (processor view)
    00'1000'0000-00'1fff'ffff  small widget windows (16MiB each)
    00'2000'0000-              memory (up to 2GiB)
    w0'0000'0000-wf'ffff'ffff  large widget windows

    Sources:
    - Linux arch/mips/include/asm/sgi/heart.h
    - OpenBSD sys/arch/sgi/xbow/xheartreg.h
    - IP30 PROM

    TODO:
    - error detection and reporting
    - flow control timers
    - more than one processor

**********************************************************************/

#include "emu.h"
#include "heart.h"

#define LOG_REG  (1U << 1)
#define LOG_INT  (1U << 2)
#define LOG_MEM  (1U << 3)

#define VERBOSE  (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(SGI_HEART, sgi_heart_device, "sgi_heart", "SGI HEART")

static constexpr offs_t MEMORY_BASE  = 0x2000'0000;
static constexpr offs_t MEMORY_END   = 0x9fff'ffff;
static constexpr offs_t ALIAS_SIZE   = 0x4000;

static constexpr u64 MODE_COLD_RST = 1ULL << 23;
static constexpr u64 MODE_SW_RST   = 1ULL << 22;

static constexpr u32 MEMCFG_VALID   = 0x8000'0000;

static constexpr u64 ISR_COMPARE = 1ULL << 50;

sgi_heart_device::sgi_heart_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, SGI_HEART, tag, owner, clock)
	, m_space(*this, finder_base::DUMMY_TAG, -1)
	, m_ram_config(*this, finder_base::DUMMY_TAG)
	, m_nic(*this, finder_base::DUMMY_TAG)
	, m_int_cb(*this)
	, m_reset_cb(*this)
	, m_ram_size(0)
	, m_bank{}
{
}

void sgi_heart_device::configure_banks()
{
	// fill banks starting from the largest supported size
	u32 offset = 0;
	for (bank_config &bank : m_bank)
	{
		u32 const remaining = m_ram_size - offset;

		if (remaining >= 0x2000'0000)
			bank = { 0x2000'0000, offset, 5, true };
		else if (remaining >= 0x1000'0000)
			bank = { 0x1000'0000, offset, 5, false };
		else if (remaining >= 0x0800'0000)
			bank = { 0x0800'0000, offset, 4, true };
		else if (remaining >= 0x0400'0000)
			bank = { 0x0400'0000, offset, 4, false };
		else
			bank = { 0, offset, 0, false };

		offset += bank.size;
	}
}

void sgi_heart_device::device_start()
{
	if (!m_ram_config->started())
		throw device_missing_dependencies();

	m_ram_size = m_ram_config->size();
	configure_banks();

	m_ram = make_unique_clear<u64[]>(m_ram_size / 8);
	m_timer = timer_alloc(FUNC(sgi_heart_device::compare_match), this);

	std::fill(std::begin(m_reg), std::end(m_reg), 0);
	std::fill(std::begin(m_memcfg), std::end(m_memcfg), 0);
	std::fill(std::begin(m_widget), std::end(m_widget), 0);

	m_count_offset = 0;
	m_int_state = 0;

	save_pointer(NAME(m_ram), m_ram_size / 8);
	save_item(NAME(m_mode));
	save_item(NAME(m_memcfg));
	save_item(NAME(m_reg));
	save_item(NAME(m_imr));
	save_item(NAME(m_isr));
	save_item(NAME(m_cause));
	save_item(NAME(m_compare));
	save_item(NAME(m_count_offset));
	save_item(NAME(m_widget));
	save_item(NAME(m_int_state));

	machine().save().register_postload(save_prepost_delegate(FUNC(sgi_heart_device::update_memory), this));
}

void sgi_heart_device::device_reset()
{
	m_mode = 0;
	std::fill(std::begin(m_imr), std::end(m_imr), 0);
	m_isr = 0;
	m_cause = 0;
	m_compare = 0;

	update_timer();
	update_int();
}

void sgi_heart_device::piu_map(address_map &map)
{
	map(0x00000, 0x00007).rw(FUNC(sgi_heart_device::mode_r), FUNC(sgi_heart_device::mode_w));
	map(0x00008, 0x0000f).rw(FUNC(sgi_heart_device::reg_r<SDRAM_MODE>), FUNC(sgi_heart_device::reg_w<SDRAM_MODE>));
	map(0x00010, 0x00017).rw(FUNC(sgi_heart_device::reg_r<MEM_REF>), FUNC(sgi_heart_device::reg_w<MEM_REF>));
	map(0x00018, 0x0001f).rw(FUNC(sgi_heart_device::reg_r<MEM_REQ_ARB>), FUNC(sgi_heart_device::reg_w<MEM_REQ_ARB>));
	map(0x00020, 0x0003f).rw(FUNC(sgi_heart_device::memcfg_r), FUNC(sgi_heart_device::memcfg_w));
	map(0x00040, 0x00047).rw(FUNC(sgi_heart_device::reg_r<FC_MODE>), FUNC(sgi_heart_device::reg_w<FC_MODE>));
	map(0x00048, 0x0004f).rw(FUNC(sgi_heart_device::reg_r<FC_TIMER_LIMIT>), FUNC(sgi_heart_device::reg_w<FC_TIMER_LIMIT>));
	map(0x00050, 0x00057).rw(FUNC(sgi_heart_device::reg_r<FC0_ADDR>), FUNC(sgi_heart_device::reg_w<FC0_ADDR>));
	map(0x00058, 0x0005f).rw(FUNC(sgi_heart_device::reg_r<FC1_ADDR>), FUNC(sgi_heart_device::reg_w<FC1_ADDR>));
	map(0x00060, 0x00067).rw(FUNC(sgi_heart_device::reg_r<FC0_CREDIT>), FUNC(sgi_heart_device::reg_w<FC0_CREDIT>));
	map(0x00068, 0x0006f).rw(FUNC(sgi_heart_device::reg_r<FC1_CREDIT>), FUNC(sgi_heart_device::reg_w<FC1_CREDIT>));
	map(0x00070, 0x00077).rw(FUNC(sgi_heart_device::reg_r<FC0_TIMER>), FUNC(sgi_heart_device::reg_w<FC0_TIMER>));
	map(0x00078, 0x0007f).rw(FUNC(sgi_heart_device::reg_r<FC1_TIMER>), FUNC(sgi_heart_device::reg_w<FC1_TIMER>));
	map(0x00080, 0x00087).r(FUNC(sgi_heart_device::status_r));
	map(0x00088, 0x0008f).rw(FUNC(sgi_heart_device::reg_r<BERR_ADDR>), FUNC(sgi_heart_device::reg_w<BERR_ADDR>));
	map(0x00090, 0x00097).rw(FUNC(sgi_heart_device::reg_r<BERR_MISC>), FUNC(sgi_heart_device::reg_w<BERR_MISC>));
	map(0x00098, 0x0009f).rw(FUNC(sgi_heart_device::reg_r<MEMERR_ADDR>), FUNC(sgi_heart_device::reg_w<MEMERR_ADDR>));
	map(0x000a0, 0x000a7).rw(FUNC(sgi_heart_device::reg_r<MEMERR_DATA>), FUNC(sgi_heart_device::reg_w<MEMERR_DATA>));
	map(0x000a8, 0x000af).rw(FUNC(sgi_heart_device::reg_r<PIUR_ACC_ERR>), FUNC(sgi_heart_device::reg_w<PIUR_ACC_ERR>));
	map(0x000b0, 0x000b7).rw(FUNC(sgi_heart_device::reg_r<MLAN_CLK_DIV>), FUNC(sgi_heart_device::reg_w<MLAN_CLK_DIV>));
	map(0x000b8, 0x000bf).rw(FUNC(sgi_heart_device::mlan_ctl_r), FUNC(sgi_heart_device::mlan_ctl_w));

	map(0x10000, 0x1001f).rw(FUNC(sgi_heart_device::imr_r), FUNC(sgi_heart_device::imr_w));
	map(0x10020, 0x10027).w(FUNC(sgi_heart_device::set_isr_w));
	map(0x10028, 0x1002f).w(FUNC(sgi_heart_device::clr_isr_w));
	map(0x10030, 0x10037).r(FUNC(sgi_heart_device::isr_r));
	map(0x10038, 0x1003f).r(FUNC(sgi_heart_device::imsr_r));
	map(0x10040, 0x10047).rw(FUNC(sgi_heart_device::cause_r), FUNC(sgi_heart_device::cause_w));

	map(0x20000, 0x20007).rw(FUNC(sgi_heart_device::count_r), FUNC(sgi_heart_device::count_w));
	map(0x30000, 0x30007).rw(FUNC(sgi_heart_device::compare_r), FUNC(sgi_heart_device::compare_w));
	map(0x40000, 0x40007).rw(FUNC(sgi_heart_device::reg_r<TRIGGER>), FUNC(sgi_heart_device::reg_w<TRIGGER>));
	map(0x50000, 0x50007).lr64(NAME([] () -> u64 { return 0; })); // processor number
	map(0x60000, 0x60007).lrw64(NAME([] () -> u64 { return 0; }), NAME([] (u64 data) { })); // sync
}

void sgi_heart_device::widget_map(address_map &map)
{
	map(0x0000, 0x007f).rw(FUNC(sgi_heart_device::widget_r), FUNC(sgi_heart_device::widget_w));
}

u64 sgi_heart_device::mode_r()
{
	return m_mode;
}

void sgi_heart_device::mode_w(offs_t offset, u64 data, u64 mem_mask)
{
	LOGMASKED(LOG_REG, "mode_w 0x%016x (%s)\n", data, machine().describe_context());

	COMBINE_DATA(&m_mode);

	if (m_mode & (MODE_COLD_RST | MODE_SW_RST))
	{
		m_mode &= ~(MODE_COLD_RST | MODE_SW_RST);
		m_reset_cb(1);
	}
}

u32 sgi_heart_device::memcfg_r(offs_t offset)
{
	return m_memcfg[offset];
}

void sgi_heart_device::memcfg_w(offs_t offset, u32 data, u32 mem_mask)
{
	COMBINE_DATA(&m_memcfg[offset]);
	LOGMASKED(LOG_MEM, "memcfg_w %d data 0x%08x (%s)\n", offset, m_memcfg[offset], machine().describe_context());

	update_memory();
}

/*
 * Each valid bank decodes a naturally aligned region. The base has seven
 * usable bits in units of 32MiB, relative to the start of memory; the PROM
 * uses the upper 2GiB while sizing memory, and moves everything down when
 * done. Both halves are mapped to the same emulated addresses, relying on the
 * upper addresses being folded by the processor.
 */
void sgi_heart_device::update_memory()
{
	m_space->unmap_readwrite(MEMORY_BASE, MEMORY_END);
	m_space->unmap_readwrite(0, ALIAS_SIZE - 1);

	for (unsigned i = 0; i < std::size(m_bank); i++)
	{
		bank_config const &bank = m_bank[i];
		u32 const config = m_memcfg[i];

		if (!(config & MEMCFG_VALID) || !bank.size)
			continue;

		u64 const size = u64(BIT(config, 16, 6) + 1) << 25;
		offs_t const start = MEMORY_BASE + (BIT(config, 0, 6) << 25);
		offs_t const end = std::min<u64>(start + size - 1, MEMORY_END);

		if (BIT(config, 22, 3) == bank.density)
		{
			// repeat if configured for more memory than installed
			for (u64 base = start; base < end; base += bank.size)
				m_space->install_ram(base, std::min<u64>(base + bank.size - 1, end), &m_ram[bank.offset / 8]);

			if (start == MEMORY_BASE)
				m_space->install_ram(0, ALIAS_SIZE - 1, &m_ram[bank.offset / 8]);
		}
		else
		{
			// mismatched row and column configuration
			switch (i)
			{
			case 0: m_space->install_readwrite_handler(start, end, emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_r<0>)), emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_w<0>))); break;
			case 1: m_space->install_readwrite_handler(start, end, emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_r<1>)), emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_w<1>))); break;
			case 2: m_space->install_readwrite_handler(start, end, emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_r<2>)), emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_w<2>))); break;
			case 3: m_space->install_readwrite_handler(start, end, emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_r<3>)), emu::rw_delegate(*this, FUNC(sgi_heart_device::probe_w<3>))); break;
			}
		}
	}
}

/*
 * The PROM configures the largest supported geometry and then finds which
 * address lines have an effect to identify the installed parts:
 *
 *   bit 27: only connected for the highest density
 *   bit 26: selects the side for the lower densities
 *   bit 25: unused by the lowest density
 *   bit 8:  selects an internal bank for four bank parts
 *
 * The exact mapping of the other lines is unknown, but it's not observable.
 */
u32 sgi_heart_device::probe_offset(bank_config const &bank, offs_t offset) const
{
	u32 address = (offset << 3) & 0x01ff'ffff;

	if (BIT(offset, 25 - 3) && (bank.density & 3))
		address |= 1U << 25;
	if (BIT(offset, 26 - 3) && bank.sides)
		address |= 1U << 26;

	return (bank.offset + address) / 8;
}

template <unsigned Bank> u64 sgi_heart_device::probe_r(offs_t offset)
{
	return m_ram[probe_offset(m_bank[Bank], offset)];
}

template <unsigned Bank> void sgi_heart_device::probe_w(offs_t offset, u64 data, u64 mem_mask)
{
	COMBINE_DATA(&m_ram[probe_offset(m_bank[Bank], offset)]);
}

u64 sgi_heart_device::status_r()
{
	// big endian, processor 0 present, widget 8
	return 0x118;
}

u64 sgi_heart_device::mlan_ctl_r()
{
	return m_nic->read();
}

void sgi_heart_device::mlan_ctl_w(offs_t offset, u64 data, u64 mem_mask)
{
	m_nic->write(data);
}

u64 sgi_heart_device::imr_r(offs_t offset)
{
	return m_imr[offset];
}

void sgi_heart_device::imr_w(offs_t offset, u64 data, u64 mem_mask)
{
	LOGMASKED(LOG_INT, "imr_w %d data 0x%016x (%s)\n", offset, data, machine().describe_context());

	COMBINE_DATA(&m_imr[offset]);
	update_int();
}

void sgi_heart_device::set_isr_w(offs_t offset, u64 data, u64 mem_mask)
{
	m_isr |= data & mem_mask;
	update_int();
}

void sgi_heart_device::clr_isr_w(offs_t offset, u64 data, u64 mem_mask)
{
	m_isr &= ~(data & mem_mask);
	update_int();
}

u64 sgi_heart_device::isr_r()
{
	return m_isr;
}

u64 sgi_heart_device::imsr_r()
{
	return m_isr & m_imr[0];
}

u64 sgi_heart_device::cause_r()
{
	return m_cause;
}

void sgi_heart_device::cause_w(offs_t offset, u64 data, u64 mem_mask)
{
	m_cause &= ~(data & mem_mask);
}

void sgi_heart_device::set_isr(unsigned vector)
{
	LOGMASKED(LOG_INT, "set interrupt %d\n", vector);

	m_isr |= 1ULL << (vector & 0x3f);
	update_int();
}

void sgi_heart_device::clear_isr(unsigned vector)
{
	LOGMASKED(LOG_INT, "clear interrupt %d\n", vector);

	m_isr &= ~(1ULL << (vector & 0x3f));
	update_int();
}

void sgi_heart_device::update_int()
{
	static constexpr u64 s_level_mask[5] =
	{
		0x0000'0000'0000'ffffULL,
		0x0000'0000'ffff'0000ULL,
		0x0003'ffff'0000'0000ULL,
		0x0004'0000'0000'0000ULL,
		0xfff8'0000'0000'0000ULL,
	};

	u64 const active = m_isr & m_imr[0];

	for (unsigned i = 0; i < std::size(s_level_mask); i++)
	{
		bool const state = active & s_level_mask[i];

		if (state != BIT(m_int_state, i))
		{
			m_int_state ^= 1U << i;
			m_int_cb[i](state);
		}
	}
}

u64 sgi_heart_device::count_r()
{
	// uncached accesses stall the processor, approximate latency
	if (!machine().side_effects_disabled())
		downcast<cpu_device &>(m_space->device()).eat_cycles(50);

	// 52 bit counter
	return (machine().time().as_ticks(clock()) + m_count_offset) & 0x000f'ffff'ffff'ffffULL;
}

void sgi_heart_device::count_w(offs_t offset, u64 data, u64 mem_mask)
{
	m_count_offset = data - machine().time().as_ticks(clock());
	update_timer();
}

u64 sgi_heart_device::compare_r()
{
	return m_compare;
}

void sgi_heart_device::compare_w(offs_t offset, u64 data, u64 mem_mask)
{
	m_compare = data & 0x00ff'ffff;
	update_timer();
}

void sgi_heart_device::update_timer()
{
	u32 delta = (m_compare - u32(count_r())) & 0x00ff'ffff;
	if (!delta)
		delta = 0x0100'0000;

	m_timer->adjust(attotime::from_ticks(delta, clock()), 0, attotime::from_ticks(0x0100'0000, clock()));
}

TIMER_CALLBACK_MEMBER(sgi_heart_device::compare_match)
{
	m_isr |= ISR_COMPARE;
	update_int();
}

// only the least significant word of the 64 bit widget registers is populated
u32 sgi_heart_device::widget_r(offs_t offset)
{
	if (!BIT(offset, 0))
		return 0;

	switch (offset >> 1)
	{
	case 0x00: return 0x6c00106d; // revision F, part 0xc001, manufacturer 0x036
	default:   return m_widget[offset >> 1];
	}
}

void sgi_heart_device::widget_w(offs_t offset, u32 data, u32 mem_mask)
{
	if (!BIT(offset, 0))
		return;

	if ((offset >> 1) == 0x0c)
		m_widget[offset >> 1] &= ~(data & mem_mask); // error type, write one to clear
	else
		COMBINE_DATA(&m_widget[offset >> 1]);
}
