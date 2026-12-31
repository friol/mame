// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Solbourne Series 5E KBus CPU board

    The Series 5E does not have a hardware table walker. Translations are
    cached in two 2048 entry direct mapped tables of 8K pages (GTLB, one for
    instructions and one for data) backed by a small first level FTLB, both
    loaded by the TLB miss handler through alternate space stores. Another
    half of the GTLB maps two 16M windows which work even with the MMU
    disabled: 0xfe000000 always addresses I/O space 0 (the boot ROM) and
    0xff000000 always addresses memory.

    When the MMU is disabled all the other addresses go straight to the I/O
    spaces, so that the boot ROM is executed from address 0 after reset.

    The cache is 128K, direct mapped, write back, with physical tags and 32
    byte lines. Every line has valid, own, dirty and corrupt bits. DMA from the
    other boards is kept coherent by snooping: the bus watcher has its own copy
    of the tags.

    Memory is protected by a pair of IDT49C460, with eight check bits for each
    doubleword. Only the check bits forced by software through the KCB register
    are stored here, everything else is always correct.

    Each register on the board has an alternate space of its own at address
    0; the ones narrower than 32 bits read back ones in the unused bits.

    Reference: header files distributed with OS/MP 4.1C (sys/kbus).

    TODO:
    - the FTLB is only visible to diagnostics, normal accesses use the GTLB
    - more than one CPU

***************************************************************************/

#include "emu.h"
#include "s5e_cpu.h"

#include <algorithm>
#include <bit>

#define LOG_LED   (1U << 1)
#define LOG_FAULT (1U << 2)
#define LOG_ASI   (1U << 3)
#define LOG_SIC   (1U << 4)

//#define VERBOSE (LOG_GENERAL | LOG_LED | LOG_ASI)
#include "logmacro.h"


DEFINE_DEVICE_TYPE(S5E_CPU_BOARD, s5e_cpu_board_device, "s5e_cpu_board", "Solbourne Series 5E CPU board")


s5e_cpu_board_device::s5e_cpu_board_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, S5E_CPU_BOARD, tag, owner, clock)
	, device_memory_interface(mconfig, *this)
	, m_cpu(*this, finder_base::DUMMY_TAG)
	, m_led_cb(*this)
	, m_dma_flush_cb(*this)
	, m_mem_config("kbus_mem", ENDIANNESS_BIG, 32, 32)
	, m_io_config("kbus_io", ENDIANNESS_BIG, 32, 32)
	, m_host(nullptr)
	, m_slot(1)
{
}

device_memory_interface::space_config_vector s5e_cpu_board_device::memory_space_config() const
{
	return space_config_vector {
		std::make_pair(AS_KBUS_MEM, &m_mem_config),
		std::make_pair(AS_KBUS_IO,  &m_io_config)
	};
}

void s5e_cpu_board_device::device_start()
{
	space(AS_KBUS_MEM).specific(m_mem);
	space(AS_KBUS_IO).specific(m_io);

	std::fill_n(&m_gtlb_pte[0][0], 2 * GTLB_SIZE, 0);
	std::fill_n(&m_gtlb_tag[0][0], 2 * GTLB_SIZE, 0);
	std::fill_n(&m_gtlb_valid[0][0], 2 * GTLB_SIZE, false);
	std::fill_n(&m_ftlb_pte[0][0], 2 * FTLB_SIZE, 0);
	std::fill_n(&m_ftlb_tag[0][0], 2 * FTLB_SIZE, 0);
	std::fill(std::begin(m_cache_data), std::end(m_cache_data), 0);
	std::fill(std::begin(m_cache_tag), std::end(m_cache_tag), 0);
	std::fill(std::begin(m_cache_state), std::end(m_cache_state), 0);
	std::fill(std::begin(m_watcher_tag), std::end(m_watcher_tag), 0);
	std::fill(std::begin(m_watcher_state), std::end(m_watcher_state), 0);
	std::fill(std::begin(m_ecc_address), std::end(m_ecc_address), ~u32(0));
	std::fill(std::begin(m_ecc_check), std::end(m_ecc_check), 0);
	m_ecc_count = 0;
	m_ecc_locked = false;
	std::fill(std::begin(m_dgram), std::end(m_dgram), 0);

	m_fvar = 0;
	m_ftor = 0;
	m_ftsr = 0;
	m_ftsr_locked = false;
	m_pdr = 0;
	m_fpar = 0;
	m_fes = 0;
	m_kcb = 0;
	m_io_latch = 0;
	m_pdba = 0;
	m_tir = 0;
	m_ftir = 0;
	m_led = 0;
	m_dir = 0;
	m_io_address = 0;
	m_dma_line = 0;
	m_mmcr = 0;
	m_io_irq = 0;
	m_io_target = 0;
	m_io_enable = false;

	m_watchdog = timer_alloc(FUNC(s5e_cpu_board_device::watchdog_expired), this);
	m_fast_io = timer_alloc(FUNC(s5e_cpu_board_device::fast_io_timeout), this);

	save_item(NAME(m_gtlb_pte));
	save_item(NAME(m_gtlb_tag));
	save_item(NAME(m_gtlb_valid));
	save_item(NAME(m_ftlb_pte));
	save_item(NAME(m_ftlb_tag));
	save_item(NAME(m_cache_data));
	save_item(NAME(m_cache_tag));
	save_item(NAME(m_cache_state));
	save_item(NAME(m_watcher_tag));
	save_item(NAME(m_watcher_state));
	save_item(NAME(m_ecc_address));
	save_item(NAME(m_ecc_check));
	save_item(NAME(m_ecc_count));
	save_item(NAME(m_ecc_locked));
	save_item(NAME(m_dgram));
	save_item(NAME(m_mmcr));
	save_item(NAME(m_fcr));
	save_item(NAME(m_fvar));
	save_item(NAME(m_ftor));
	save_item(NAME(m_ftsr));
	save_item(NAME(m_ftsr_locked));
	save_item(NAME(m_pdr));
	save_item(NAME(m_fpar));
	save_item(NAME(m_fes));
	save_item(NAME(m_kcb));
	save_item(NAME(m_io_latch));
	save_item(NAME(m_pdba));
	save_item(NAME(m_tir));
	save_item(NAME(m_ftir));
	save_item(NAME(m_led));
	save_item(NAME(m_cpustat));
	save_item(NAME(m_timeout));
	save_item(NAME(m_io_address));
	save_item(NAME(m_dma_line));
	save_item(NAME(m_dir));
	save_item(NAME(m_ipr));
	save_item(NAME(m_ixr));
	save_item(NAME(m_ipv));
	save_item(NAME(m_itxc));
	save_item(NAME(m_irxc));
	save_item(NAME(m_sic_irq));
	save_item(NAME(m_io_irq));
	save_item(NAME(m_io_target));
	save_item(NAME(m_io_enable));
}

void s5e_cpu_board_device::device_reset()
{
	mmcr_w(MMCR_CS);
	fast_io_ack();
	m_fcr = 0;
	m_cpustat = 0x00; // SYSFAIL is asserted until bit 3 is set
	m_timeout = false;

	m_ipr = 0;
	m_ixr = 0;
	m_ipv = 0;
	m_itxc = 0;
	m_irxc = 0;
	m_sic_irq = false;
	m_io_enable = false;
	m_io_latch = 0xffff; // the self test expects to receive every vector once
	sic_update();

	m_ecc_locked = false;
	m_cpu->set_input_line(SPARC_IRQ14, CLEAR_LINE);
}


//-------------------------------------------------
//  MMU
//-------------------------------------------------

bool s5e_cpu_board_device::translate(u32 va, bool insn, bool super, bool write, bool &io, u32 &pa)
{
	unsigned const index = gtlb_index(va);
	u32 const pte = m_gtlb_pte[insn][index];

	if (window(va))
	{
		// translation windows: only the page number is used, users are always locked out
		if (!super)
		{
			fault(FCR_UPF, va);
			return false;
		}
		io = !BIT(va, 24);
		pa = (pte & PTE_PFN) | (va & ~PTE_PFN);
		if (io)
			pa &= 0x0fffffff;
		m_io_address = pa;
		return true;
	}

	if (!(m_mmcr & MMCR_ME))
	{
		io = true;
		pa = va;
		m_io_address = va & 0x0fffffff;
		return true;
	}

	if (!m_gtlb_valid[insn][index] || m_gtlb_tag[insn][index] != (va >> 24))
	{
		fault(FCR_TMISS, va);
		return false;
	}
	if (!(pte & PTE_V))
	{
		fault(FCR_POF, va);
		return false;
	}
	if (!super && (pte & PTE_UP))
	{
		fault(FCR_UPF, va);
		return false;
	}
	if (write && (pte & PTE_RO))
	{
		fault(FCR_WPF, va);
		return false;
	}

	io = pte & PTE_IO;
	pa = (pte & PTE_PFN) | (va & ~PTE_PFN);
	if (io)
	{
		// The bus has 32 address lines in each space, but no board uses the top four.
		// The firmware selects the space with the dedicated field, OS/MP leaves it clear and puts
		// the space in the top bits of the page number, like on the original Series5 (deduced from
		// the software, the firmware never tests a field equal to zero).
		m_io_address = pa;
		if (u8 const space = BIT(pte, 9, 4))
			pa = (u32(space) << 28) | (pa & 0x0fffffff);
	}
	return true;
}

void s5e_cpu_board_device::mmcr_w(u8 data)
{
	if (!(data & MMCR_WDEN))
		m_watchdog->adjust(attotime::never);
	else if (!(m_mmcr & MMCR_WDEN))
		m_watchdog->adjust(WATCHDOG_PERIOD);

	if (data & MMCR_WTAGCLR)
	{
		std::fill(std::begin(m_watcher_tag), std::end(m_watcher_tag), 0);
		std::fill(std::begin(m_watcher_state), std::end(m_watcher_state), 0);
	}

	// the pending bit is read only
	m_mmcr = (m_mmcr & MMCR_PIO) | (data & ~MMCR_PIO);
}

void s5e_cpu_board_device::warm_reset(u8 cause)
{
	// memory and diagnostic RAM survive, the ROM looks for the reason in the fault cause register
	LOG("reset, fault cause %02x address %08x\n", m_fcr | cause, m_fvar);
	m_fcr |= cause;
	m_mmcr &= MMCR_PIO | MMCR_WDEN;
	mmcr_w(0);
	fast_io_ack();
	m_cpu->pulse_input_line(SPARC_RESET, attotime::from_usec(1));
}

void s5e_cpu_board_device::error_w(int state)
{
	// a trap taken with traps disabled stops the processor, the board resets it
	if (state)
		warm_reset(FCR_DTRAP);
}

TIMER_CALLBACK_MEMBER(s5e_cpu_board_device::watchdog_expired)
{
	warm_reset(FCR_WDOG);
}

TIMER_CALLBACK_MEMBER(s5e_cpu_board_device::fast_io_timeout)
{
	m_cpu->set_input_line(SPARC_IRQ8, ASSERT_LINE);
}

void s5e_cpu_board_device::fast_io_ack()
{
	m_mmcr &= ~MMCR_PIO;
	m_fast_io->adjust(attotime::never);
	m_cpu->set_input_line(SPARC_IRQ8, CLEAR_LINE);
}

void s5e_cpu_board_device::fault(u8 cause, u32 va)
{
	if (machine().side_effects_disabled())
		return;

	LOGMASKED(LOG_FAULT, "%s fault %02x at %08x\n", machine().describe_context(), cause, va);
	m_fcr = cause;
	m_fvar = va;
	m_host->set_mae();
}

// keep track of the last bus transaction and compare its address with the watcher tags
void s5e_cpu_board_device::transaction(u8 type, u32 pa, u8 space)
{
	unsigned const line = cache_line(pa);
	u16 const diff = m_watcher_tag[line] ^ (pa >> 17);
	u8 const state = m_watcher_state[line];
	m_pdr = (transaction_pdr(type)) | 0x08 |
			((diff & 0x00ff) ? 0 : 0x01) |
			(((diff & 0x7f00) || !(state & LINE_VALID)) ? 0 : 0x02) |
			((state & LINE_OWN) ? 0 : 0x04);

	// a timeout freezes the status until its address is read
	if (!m_ftsr_locked)
		m_ftsr = (type << 4) | space;
}

void s5e_cpu_board_device::timeout(u32 address)
{
	m_ftor = address;
	m_ftsr_locked = true;
}

void s5e_cpu_board_device::io_transaction(u32 pa, u32 va, bool write)
{
	bool const error = std::exchange(m_timeout, false);
	if (machine().side_effects_disabled())
		return;

	// only the first failed write is recorded (the second half of a doubleword gets here too)
	if (error && write && (m_mmcr & MMCR_PIO))
		return;

	// doubleword accesses have their own transaction type
	u32 const address = m_io_address;
	u8 type = write ? TT_IOW : TT_IOR;
	if (error)
	{
		m_ftsr_locked = false;
		u32 const op = fetch_insn(true, m_cpu->pc() >> 2);
		if (BIT(op, 30, 2) == 3)
		{
			if ((BIT(op, 19, 6) & 0x0b) == 3)
				type = TT_IODW;
			else if (BIT(op, 19, 4) == 0x0d || BIT(op, 19, 4) == 0x0f)
				type = TT_IOR; // read-modify-write
		}
	}
	transaction(type, pa, pa >> 28);
	if (!error) [[likely]]
		return;

	timeout(address);
	if (write && (m_mmcr & MMCR_FIO))
	{
		// fast writes do not wait for the bus, errors are reported by an interrupt
		m_fvar = va;
		m_mmcr |= MMCR_PIO;
		m_fast_io->adjust(attotime::from_usec(5));
	}
	else
	{
		fault(FCR_TOF, va);
	}
}

template <bool Insn, bool Super> u32 s5e_cpu_board_device::mem_r(offs_t offset, u32 mem_mask)
{
	u32 const va = (offset << 2) | (std::countl_zero(mem_mask) >> 3);
	bool io;
	u32 pa;
	if (!translate(va, Insn, Super, false, io, pa))
		return 0;

	if (io)
	{
		u32 const data = m_io.read_dword(pa, mem_mask);
		if (pa >> 28) // the boot ROM is on the board
			io_transaction(pa, va, false);
		return data;
	}

	unsigned const line = cache_line(pa);
	if (!cache_hit(line, pa)) [[unlikely]]
	{
		if (machine().side_effects_disabled())
			return m_mem.read_dword(pa);
		if (!cache_fill(line, pa, va, false))
			return 0;
	}
	return m_cache_data[cache_index(pa)];
}

template <bool Insn, bool Super> void s5e_cpu_board_device::mem_w(offs_t offset, u32 data, u32 mem_mask)
{
	u32 const va = (offset << 2) | (std::countl_zero(mem_mask) >> 3);
	bool io;
	u32 pa;
	if (!translate(va, Insn, Super, true, io, pa))
		return;

	if (io)
	{
		// only the frame buffer takes doublewords, everything else leaves them unanswered
		u32 const address = m_io_address;
		u32 const op = (pa < 0xa0000000) ? fetch_insn(true, m_cpu->pc() >> 2) : 0;
		m_io_address = address; // changed by the fetch
		if (BIT(op, 30, 2) == 3 && (BIT(op, 19, 6) & 0x0b) == 3)
			bus_timeout();
		else
			m_io.write_dword(pa, data, mem_mask);
		if (pa >> 28)
			io_transaction(pa, va, true);
		return;
	}

	unsigned const line = cache_line(pa);
	if (!cache_hit(line, pa)) [[unlikely]]
	{
		if (!cache_fill(line, pa, va, true))
			return;
	}
	COMBINE_DATA(&m_cache_data[cache_index(pa)]);
	if (!(m_cache_state[line] & LINE_OWN)) [[unlikely]]
	{
		transaction(TT_RI, pa, 0);
		m_watcher_state[line] |= LINE_OWN;
	}
	m_cache_state[line] |= LINE_OWN | LINE_DIRTY;
}

template u32 s5e_cpu_board_device::mem_r<false, false>(offs_t offset, u32 mem_mask);
template u32 s5e_cpu_board_device::mem_r<false, true >(offs_t offset, u32 mem_mask);
template u32 s5e_cpu_board_device::mem_r<true,  false>(offs_t offset, u32 mem_mask);
template u32 s5e_cpu_board_device::mem_r<true,  true >(offs_t offset, u32 mem_mask);
template void s5e_cpu_board_device::mem_w<false, false>(offs_t offset, u32 data, u32 mem_mask);
template void s5e_cpu_board_device::mem_w<false, true >(offs_t offset, u32 data, u32 mem_mask);
template void s5e_cpu_board_device::mem_w<true,  false>(offs_t offset, u32 data, u32 mem_mask);
template void s5e_cpu_board_device::mem_w<true,  true >(offs_t offset, u32 data, u32 mem_mask);

u32 s5e_cpu_board_device::fetch_insn(const bool supervisor, const u32 offset)
{
	return supervisor ? mem_r<true, true>(offset, 0xffffffff) : mem_r<true, false>(offset, 0xffffffff);
}



//-------------------------------------------------
//  cache
//-------------------------------------------------

void s5e_cpu_board_device::cache_flush(unsigned line)
{
	if ((m_cache_state[line] & (LINE_VALID | LINE_DIRTY)) == (LINE_VALID | LINE_DIRTY))
	{
		u32 const pa = (u32(m_cache_tag[line]) << 17) | (line << 5);
		u32 const *const data = &m_cache_data[line << 3];
		for (unsigned i = 0; i < 8; i++)
			m_mem.write_dword(pa + (i << 2), data[i]);
		m_timeout = false;
		m_cache_state[line] &= ~LINE_DIRTY;

		if (m_ecc_count || (m_mmcr & MMCR_KCB)) [[unlikely]]
		{
			for (unsigned i = 0; i < 8; i += 2)
				ecc_store(pa + (i << 2), (u64(data[i]) << 32) | data[i + 1]);
		}
	}
}

bool s5e_cpu_board_device::cache_fill(unsigned line, u32 pa, u32 va, bool own)
{
	cache_flush(line);
	m_cache_state[line] = 0;
	m_cache_tag[line] = pa >> 17;

	// a read is answered by the DMA master that owns the line, a write takes the line away
	if (!own && m_dma_line == ((pa & ~0x1f) | 1)) [[unlikely]]
		m_dma_flush_cb(1);

	u8 const type = own ? TT_RI : TT_CR;
	u32 *const data = &m_cache_data[line << 3];
	for (unsigned i = 0; i < 8; i++)
	{
		data[i] = m_mem.read_dword((pa & ~0x1f) | (i << 2));
		if (m_timeout) [[unlikely]]
		{
			m_timeout = false;
			m_ftsr_locked = false;
			transaction(type, pa, 0);
			timeout(pa);
			fault(FCR_TOF, va);
			return false;
		}
	}

	transaction(type, pa, 0);
	m_watcher_tag[line] = pa >> 17;
	m_watcher_state[line] = LINE_VALID | (own ? LINE_OWN : 0);

	if (m_ecc_count && (m_mmcr & MMCR_EE)) [[unlikely]]
	{
		for (unsigned i = 0; i < 8; i += 2)
		{
			if (!ecc_load((pa & ~0x1f) | (i << 2), data[i], data[i + 1]))
			{
				timeout(pa);
				fault(FCR_ECCM, va);
				return false;
			}
		}
	}

	m_cache_state[line] = LINE_VALID | (own ? LINE_OWN : 0);
	return true;
}

// error detection and correction

u8 s5e_cpu_board_device::ecc_generate(u64 data)
{
	// modified Hamming code of the IDT49C460
	return
			((std::popcount(data & 0xb4d1'b4d1'4b2e'4b2eU) & 1) << 0) |
			((std::popcount(data & 0x1557'1557'1557'1557U) & 1) << 1) |
			((std::popcount(data & 0xa699'a699'a699'a699U) & 1) << 2) |
			((std::popcount(data & 0x38e3'38e3'38e3'38e3U) & 1) << 3) |
			((std::popcount(data & 0xc0fc'c0fc'c0fc'c0fcU) & 1) << 4) |
			((std::popcount(data & 0xff00'ff00'ff00'ff00U) & 1) << 5) |
			((std::popcount(data & 0xff00'00ff'ff00'00ffU) & 1) << 6) |
			((std::popcount(data & 0x00ff'ff00'ff00'00ffU) & 1) << 7);
}

void s5e_cpu_board_device::ecc_store(u32 pa, u64 data)
{
	u32 *const end = &m_ecc_address[m_ecc_count];
	u32 *const entry = std::find(&m_ecc_address[0], end, pa);
	unsigned const index = entry - &m_ecc_address[0];

	u8 const check = ecc_generate(data) ^ ECC_INVERT;
	if (!(m_mmcr & MMCR_KCB) || m_kcb == check)
	{
		if (entry != end)
		{
			m_ecc_count--;
			m_ecc_address[index] = m_ecc_address[m_ecc_count];
			m_ecc_check[index] = m_ecc_check[m_ecc_count];
		}
	}
	else if (index < std::size(m_ecc_address))
	{
		m_ecc_address[index] = pa;
		m_ecc_check[index] = m_kcb;
		if (entry == end)
			m_ecc_count++;
	}
	else
	{
		LOG("too many doublewords with a wrong check code\n");
	}
}

bool s5e_cpu_board_device::ecc_load(u32 pa, u32 &high, u32 &low)
{
	u32 const *const end = &m_ecc_address[m_ecc_count];
	u32 const *const entry = std::find(const_cast<u32 const *>(&m_ecc_address[0]), end, pa);
	if (entry == end)
		return true;

	u64 data = (u64(high) << 32) | low;
	u8 const syndrome = m_ecc_check[entry - &m_ecc_address[0]] ^ ecc_generate(data) ^ ECC_INVERT;
	if (!syndrome)
		return true;

	// the first error is held until its address is read
	if (!m_ecc_locked)
	{
		m_ecc_locked = true;
		m_fpar = pa;
		m_fes = syndrome;
	}

	// a single bit set in the syndrome is an error in the check bits
	bool corrected = !(syndrome & (syndrome - 1));
	for (unsigned i = 0; !corrected && i < 64; i++)
	{
		if (ecc_generate(u64(1) << i) == syndrome)
		{
			data ^= u64(1) << i;
			high = data >> 32;
			low = data;
			corrected = true;
		}
	}
	if (corrected)
		m_cpu->set_input_line(SPARC_IRQ14, ASSERT_LINE);
	return corrected;
}

// accesses by the other bus masters

u32 s5e_cpu_board_device::dma_r(u32 pa)
{
	unsigned const line = cache_line(pa);
	return cache_hit(line, pa) ? m_cache_data[cache_index(pa)] : m_mem.read_dword(pa);
}

void s5e_cpu_board_device::dma_w(u32 pa, u32 data, u32 mem_mask)
{
	unsigned const line = cache_line(pa);
	if (cache_hit(line, pa))
	{
		cache_flush(line);
		m_cache_state[line] = 0;
	}
	m_mem.write_dword(pa, data, mem_mask);
}

void s5e_cpu_board_device::dma_hold(u32 pa)
{
	unsigned const line = cache_line(pa);
	if (cache_hit(line, pa))
	{
		cache_flush(line);
		m_cache_state[line] = 0;
	}
	m_dma_line = (pa & ~0x1f) | 1;
}

// diagnostic accesses ignore the TLB tags and never raise exceptions

u32 s5e_cpu_board_device::test_translate(bool insn, u32 va)
{
	if (!window(va) && !(m_mmcr & MMCR_ME))
		return va;
	return (m_gtlb_pte[insn][gtlb_index(va)] & PTE_PFN) | (va & ~PTE_PFN);
}

void s5e_cpu_board_device::update_tir(bool insn, u32 va)
{
	unsigned const g = gtlb_index(va);
	u32 const gpte = m_gtlb_pte[insn][g];
	u8 const gdiff = m_gtlb_tag[insn][g] ^ (va >> 24);

	unsigned const f = BIT(va, 13, 7);
	u32 const fpte = m_ftlb_pte[insn][f];
	u16 const fdiff = m_ftlb_tag[insn][f] ^ (va >> 20);

	u32 const pa = test_translate(insn, va);
	unsigned const line = cache_line(pa);
	u16 const cdiff = m_cache_tag[line] ^ (pa >> 17);
	u8 const state = m_cache_state[line];

	m_tir =
			((state & LINE_OWN) ? TIR_POWN : 0) |
			((cdiff & 0x000f) ? 0 : TIR_CM0) |
			((cdiff & 0x00f0) ? 0 : TIR_CM1) |
			((cdiff & 0x0f00) ? 0 : TIR_CM2) |
			(((cdiff & 0x7000) || !(state & LINE_VALID)) ? 0 : TIR_CM3) |
			((state & LINE_DIRTY) ? TIR_DIRTY : 0) |
			((state & LINE_CORRUPT) ? TIR_CORRUPT : 0) |
			((fdiff & 0x00f) ? 0 : TIR_FM0) |
			((fdiff & 0x0f0) ? 0 : TIR_FM1) |
			((fdiff & 0xf00) ? 0 : TIR_FM3) |
			(((fpte & (PTE_V | PTE_IO | PTE_TLBINV)) == PTE_V) ? TIR_FM2 : 0) |
			((fpte & PTE_RO) ? TIR_FWP : 0) |
			((fpte & PTE_UP) ? TIR_FUP : 0) |
			((fpte >> 29) << 20) |
			((gdiff & 0x0f) ? 0 : TIR_GM0) |
			((gdiff & 0xf0) ? 0 : TIR_GM1) |
			(m_gtlb_valid[insn][g] ? TIR_GM2 : 0) |
			((gpte & PTE_IO) ? TIR_GIO : 0) |
			((gpte & PTE_UP) ? TIR_GUP : 0) |
			((gpte & PTE_RO) ? TIR_GWP : 0) |
			((gpte & PTE_V)  ? TIR_GPV : 0);
	m_ftir = (fpte & PTE_PFN) << 3;
}

u32 s5e_cpu_board_device::cache_test_r(u8 asi, u32 address)
{
	bool const insn = !(asi & CTEST_DATA);
	if ((asi & CTEST_ET) && !machine().side_effects_disabled())
		update_tir(insn, address);
	return m_cache_data[cache_index(test_translate(insn, address))];
}

void s5e_cpu_board_device::cache_test_w(u8 asi, u32 address, u32 data, u32 mem_mask)
{
	bool const insn = !(asi & CTEST_DATA);
	if (asi & CTEST_ET)
		update_tir(insn, address);

	u32 const pa = test_translate(insn, address);
	COMBINE_DATA(&m_cache_data[cache_index(pa)]);
	u8 &state = m_cache_state[cache_line(pa)];
	state = (state & ~LINE_DIRTY) | ((asi & CTEST_SD) ? LINE_DIRTY : 0);
}

void s5e_cpu_board_device::cache_tag_w(u8 asi, u32 address)
{
	u32 const pa = test_translate(!(asi & CTEST_DATA), address);
	unsigned const line = cache_line(pa);
	m_cache_tag[line] = pa >> 17;
	m_cache_state[line] =
			(m_cache_state[line] & ~(LINE_VALID | LINE_OWN)) |
			(BIT(asi, 3) ? LINE_VALID : 0) |
			(BIT(asi, 1) ? LINE_OWN : 0);
}


// transactions looped back from the bus to the watcher

void s5e_cpu_board_device::diagnostic_transaction(u32 address)
{
	u32 const pa = test_translate(false, address);
	unsigned const line = cache_line(pa);
	if (BIT(address, 2))
	{
		m_watcher_tag[line] = pa >> 17;
		m_watcher_state[line] = (BIT(address, 0) ? LINE_VALID : 0) | (BIT(address, 1) ? LINE_OWN : 0);
	}
	else if (cache_hit(line, pa) && (m_cache_state[line] & LINE_OWN))
	{
		// the owner has to supply the data
		transaction(TT_WI, pa, 0);
		cache_flush(line);
		m_cache_state[line] = 0;
	}
	else
	{
		transaction(TT_PROBE, pa, 0);
	}
}


//-------------------------------------------------
//  TLB maintenance
//-------------------------------------------------

void s5e_cpu_board_device::gtlb_w(bool insn, u32 va, u32 pte)
{
	unsigned const f = BIT(va, 13, 7);
	m_ftlb_pte[insn][f] = pte;
	m_ftlb_tag[insn][f] = va >> 20;

	unsigned const index = gtlb_index(va);
	m_gtlb_pte[insn][index] = pte;
	m_gtlb_tag[insn][index] = va >> 24;
	m_gtlb_valid[insn][index] = !(pte & PTE_TLBINV);
}

u32 s5e_cpu_board_device::gtlb_r(bool insn, u32 va)
{
	if (!machine().side_effects_disabled())
		update_tir(insn, va);

	return m_gtlb_pte[insn][gtlb_index(va)];
}

void s5e_cpu_board_device::gtlb_flush()
{
	std::fill_n(&m_gtlb_tag[0][0], 2 * GTLB_SIZE, 0);
	std::fill_n(&m_gtlb_valid[0][0], 2 * GTLB_SIZE, false);
}

void s5e_cpu_board_device::ftlb_flush()
{
	std::fill_n(&m_ftlb_pte[0][0], 2 * FTLB_SIZE, 0);
	std::fill_n(&m_ftlb_tag[0][0], 2 * FTLB_SIZE, 0);
}


//-------------------------------------------------
//  alternate spaces
//-------------------------------------------------

u32 s5e_cpu_board_device::read_asi(u8 asi, u32 address, u32 mem_mask)
{
	// the registers can be read with any size at address 0
	auto const reg8 = [mem_mask] (u32 data) { return (mem_mask == 0xffffffff) ? (data | 0xffffff00) : ((data & 0xff) * 0x01010101); };
	auto const reg16 = [mem_mask] (u32 data) { return (mem_mask == 0xffffffff) ? (data | 0xffff0000) : ((data & 0xffff) * 0x00010001); };
	bool const live = !machine().side_effects_disabled();

	if ((asi & 0xc0) == 0x40)
		return cache_test_r(asi, address);

	switch (asi)
	{
	case 0x80: // reading the control register rearms the watchdog
		if (live && (m_mmcr & MMCR_WDEN))
			m_watchdog->adjust(WATCHDOG_PERIOD);
		return reg8(m_mmcr);
	case 0x81: return reg8(m_fcr);
	case 0x82: return m_fvar;
	case 0x83: return m_pdba;
	case 0x84: return m_tir;
	case 0x85: return m_ftir;

	case 0xb1: return gtlb_r(true, address);
	case 0xb3: return gtlb_r(false, address);

	case 0xb5: // flush RAM, a copy of the cache tags
		{
			unsigned const line = cache_line(test_translate(true, address));
			return (u32(m_cache_tag[line]) << 17) | (line << 5);
		}
	case 0xc0: // board ID: slot, diagnostic switch, NMI, SYSFAIL and burn-in jumper
		return reg16(m_slot | 0x10 | ((m_cpustat & 0x04) ? 0 : 0x20) | ((m_cpustat & 0x08) ? 0x40 : 0) | 0x80);

	case 0xc8: return reg8(m_dir);
	case 0xc9: return reg16(m_ixr);
	case 0xca: return reg8(m_itxc | 0xfc);
	case 0xcb: return reg8(m_ipr);
	case 0xcc:
		{
			u32 const data = reg16(m_ipv);
			if (live)
			{
				LOGMASKED(LOG_SIC, "%s acknowledge %04x\n", machine().describe_context(), m_ipv);
				m_sic_irq = false;
				sic_update();
			}
			return data;
		}
	case 0xcd: return reg8(m_irxc | 0xfc);
	case 0xec: return reg16(m_ipv);

	case 0xcf: return 0xffffffff; // idle cache data bus

	case 0xd3: // also releases the fast I/O interrupt
		if (live)
		{
			fast_io_ack();
			m_ftsr_locked = false;
		}
		return m_ftor;
	case 0xd4: return reg16((m_pdr << 8) | m_ftsr);

	case 0xd0: // also releases the corrected error interrupt
		if (live)
		{
			m_ecc_locked = false;
			m_cpu->set_input_line(SPARC_IRQ14, CLEAR_LINE);
		}
		return m_fpar;
	case 0xd1: return reg16(m_fes);

	case 0xf4:
		if (live)
			diagnostic_transaction(address | (std::countl_zero(mem_mask) >> 3));
		return 0xffffffff;

	case 0xe0: return reg8(m_dgram[BIT(address, 2, 11)]);

	case 0xd8: // trigger for a logic analyzer, no effect
		return 0xffffffff;

	default:
		if (live)
			LOGMASKED(LOG_ASI, "%s read asi %02x address %08x mask %08x\n", machine().describe_context(), asi, address, mem_mask);
		return 0xffffffff;
	}
}

void s5e_cpu_board_device::write_asi(u8 asi, u32 address, u32 data, u32 mem_mask)
{
	// move the bits driven by byte and halfword stores to the bottom of the register
	u32 const value = (data & mem_mask) >> std::countr_zero(mem_mask);

	if ((asi & 0xc0) == 0x40)
	{
		cache_test_w(asi, address, data, mem_mask);
		return;
	}

	switch (asi)
	{
	case 0x80:
		mmcr_w(value);
		break;
	case 0x81:
		m_fcr = value;
		break;
	case 0x83:
		m_pdba = data;
		break;
	case 0x84: // arms the test information register
		m_tir = 0;
		break;

	case 0x85:
		gtlb_flush();
		break;
	case 0x86:
		ftlb_flush();
		break;
	case 0x87:
		gtlb_flush();
		ftlb_flush();
		break;

	case 0x90: case 0x92: case 0x98: case 0x9a:
		cache_tag_w(asi, address);
		break;
	case 0x94: // invalidate the whole cache
		std::fill(std::begin(m_cache_tag), std::end(m_cache_tag), 0);
		for (u8 &state : m_cache_state)
			state &= ~LINE_VALID;
		break;

	case 0xa8:
		gtlb_w(true, address, data);
		break;
	case 0xaa:
		gtlb_w(false, address, data);
		break;

	case 0xc1:
		if (m_led != u16(value))
			LOGMASKED(LOG_LED, "%s led %04x\n", machine().describe_context(), value);
		m_led = value;
		m_led_cb(m_led);
		break;

	case 0xc8:
		m_dir = value;
		break;
	case 0xc9:
		m_ixr = value;
		break;
	case 0xca:
		if (value & ITXC_X)
			m_itxc = ITXC_X;
		else
			m_itxc &= ~ITXC_X;
		sic_update();
		break;
	case 0xcb:
		m_ipr = value;
		sic_update();
		break;
	case 0xcc:
		m_ipv = value;
		break;
	case 0xcd:
		// enabling the receiver again releases the last vector
		m_irxc = (value & IRXC_E) ? IRXC_E : (m_irxc & IRXC_P);
		sic_update();
		break;

	case 0xd2:
		m_kcb = value;
		break;

	case 0xd8: // logic analyzer trigger
		break;

	case 0xf8:
		m_cache_state[cache_line(test_translate(false, address))] &= ~LINE_CORRUPT;
		break;
	case 0xf9:
		m_cache_state[cache_line(test_translate(false, address))] |= LINE_CORRUPT;
		break;

	case 0xe0:
		m_dgram[BIT(address, 2, 11)] = value;
		break;

	default:
		LOGMASKED(LOG_ASI, "%s write asi %02x address %08x data %08x mask %08x\n", machine().describe_context(), asi, address, data, mem_mask);
		break;
	}
}


//-------------------------------------------------
//  bus side registers
//-------------------------------------------------

u8 s5e_cpu_board_device::cpustat_r()
{
	return m_cpustat;
}

void s5e_cpu_board_device::cpustat_w(u8 data)
{
	m_cpustat = data;
}


//-------------------------------------------------
//  serial interrupt controller
//
//  A message is accepted when the receiver is enabled and its level is higher
//  than the current priority. The receiver is then disabled until the vector
//  has been read and the enable bit is set again.
//-------------------------------------------------

void s5e_cpu_board_device::io_irq_pulse(int line)
{
	m_io_latch |= 1 << line;
	sic_update();
}

void s5e_cpu_board_device::io_irq_w(int line, int state)
{
	// a message is sent each time a line becomes active, the CPU never acknowledges it to the system board
	u16 const mask = 1 << line;
	if (state && !(m_io_irq & mask))
	{
		m_io_irq |= mask;
		m_io_latch |= mask;
	}
	else if (!state && (m_io_irq & mask))
	{
		m_io_irq &= ~mask;
		m_io_latch &= ~mask;
	}
	sic_update();
}

void s5e_cpu_board_device::io_irq_enable(bool enable)
{
	m_io_enable = enable;
	sic_update();
}

void s5e_cpu_board_device::io_irq_target_w(u8 data)
{
	m_io_target = data;
	sic_update();
}

void s5e_cpu_board_device::sic_update()
{
	if ((m_irxc & (IRXC_E | IRXC_P)) == IRXC_E)
	{
		// directed messages carry the identifier of the destination
		auto const accepted =
				[this] (u16 message)
				{
					return (message >> 8) > m_ipr && (!BIT(message, 6) || (message & 0x3f) == (m_dir & 0x3f));
				};

		// the system board sends one message at a time, the highest pending vector first
		u16 const io_pending = m_io_enable ? m_io_latch : 0;
		unsigned const io_line = io_pending ? (std::bit_width(io_pending) - 1) : 0;
		u16 const io_message = io_pending ? ((0x80 | io_line) << 8) | (m_io_target & 0x7f) : 0;
		u16 const cpu_message = (m_itxc & ITXC_X) ? m_ixr : 0;

		if (cpu_message > io_message && accepted(cpu_message))
		{
			m_ipv = cpu_message;
			m_irxc = IRXC_P;
			m_itxc = ITXC_G;
		}
		else if (io_message && accepted(io_message))
		{
			m_ipv = io_message;
			m_io_latch &= ~(1 << io_line);
			m_irxc = IRXC_P;
		}
		else if (cpu_message && accepted(cpu_message))
		{
			m_ipv = cpu_message;
			m_irxc = IRXC_P;
			m_itxc = ITXC_G;
		}

		if (m_irxc & IRXC_P)
		{
			LOGMASKED(LOG_SIC, "interrupt %04x\n", m_ipv);
			m_sic_irq = true;
		}
	}

	m_cpu->set_input_line(SPARC_IRQ12, m_sic_irq ? ASSERT_LINE : CLEAR_LINE);
}
