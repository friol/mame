// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Solbourne Series 5E KBus CPU board

    Everything on the board that surrounds the CY7C601 integer unit: software
    loaded MMU, fault and diagnostic registers, diagnostic RAM, LEDs and the
    serial interrupt controller (SIC).

***************************************************************************/
#ifndef MAME_SOLBOURNE_S5E_CPU_H
#define MAME_SOLBOURNE_S5E_CPU_H

#pragma once

#include "cpu/sparc/sparc.h"
#include "cpu/sparc/sparc_intf.h"


class s5e_cpu_board_device : public device_t, public device_memory_interface, public sparc_mmu_interface
{
public:
	template <typename T>
	s5e_cpu_board_device(const machine_config &mconfig, const char *tag, device_t *owner, T &&cpu_tag)
		: s5e_cpu_board_device(mconfig, tag, owner, u32(0))
	{
		m_cpu.set_tag(std::forward<T>(cpu_tag));
	}
	s5e_cpu_board_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	enum : int
	{
		AS_KBUS_MEM = 0, // cacheable memory
		AS_KBUS_IO  = 1  // I/O spaces, selected by the top four address bits
	};

	auto led_cb() { return m_led_cb.bind(); }
	auto dma_flush_cb() { return m_dma_flush_cb.bind(); }

	void set_slot(unsigned slot) { m_slot = slot; }

	// slave side of the bus, decoded in the I/O space of the board's slot
	u8 cpustat_r();
	void cpustat_w(u8 data);

	// interrupt bus: one line for each of the 16 vectors owned by the system board
	void io_irq_w(int line, int state);
	void io_irq_pulse(int line);
	void io_irq_enable(bool enable);
	void io_irq_target_w(u8 data);
	u8 io_irq_target_r() const { return m_io_target; }

	// called by the bus when nothing answers
	void bus_timeout() { m_timeout = true; }
	u32 dma_r(u32 pa);
	void dma_w(u32 pa, u32 data, u32 mem_mask);

	// a DMA master owns a line that's not in memory yet
	void dma_hold(u32 pa);
	void dma_release() { m_dma_line = 0; }
	bool timeout_occurred() { return std::exchange(m_timeout, false); }

	// CPU side
	void error_w(int state);
	template <bool Insn, bool Super> u32 mem_r(offs_t offset, u32 mem_mask);
	template <bool Insn, bool Super> void mem_w(offs_t offset, u32 data, u32 mem_mask);

	// sparc_mmu_interface implementation
	virtual u32 fetch_insn(const bool supervisor, const u32 offset) override;
	virtual void set_host(sparc_mmu_host_interface *host) override { m_host = host; }
	virtual u32 read_asi(u8 asi, u32 address, u32 mem_mask) override;
	virtual void write_asi(u8 asi, u32 address, u32 data, u32 mem_mask) override;

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual space_config_vector memory_space_config() const override;

private:
	enum mmcr_mask : u8
	{
		MMCR_ME      = 0x01, // MMU enable
		MMCR_CS      = 0x02, // cold start
		MMCR_FIO     = 0x04, // fast I/O enable
		MMCR_PIO     = 0x08, // fast I/O pending
		MMCR_WDEN    = 0x10, // watchdog enable
		MMCR_WTAGCLR = 0x20, // clear bus watcher tags
		MMCR_KCB     = 0x40, // use KCB as check bit source
		MMCR_EE      = 0x80, // ECC enable
	};

	enum fcr_mask : u8
	{
		FCR_TOF   = 0x01, // bus timeout
		FCR_WDOG  = 0x02, // watchdog reset
		FCR_ECCM  = 0x04, // multiple bit ECC error
		FCR_DTRAP = 0x08, // double trap
		FCR_POF   = 0x10, // page invalid
		FCR_WPF   = 0x20, // write protection
		FCR_UPF   = 0x40, // user protection
		FCR_TMISS = 0x80, // TLB miss
	};

	enum pte_mask : u32
	{
		PTE_V      = 0x00000001,
		PTE_RO     = 0x00000008,
		PTE_UP     = 0x00000010,
		PTE_IO     = 0x00000020,
		PTE_TLBINV = 0x00000080,
		PTE_PFN    = 0xffffe000,
	};

	enum tir_mask : u32
	{
		TIR_POWN = 0x00000001, // cache line owned
		TIR_CM0  = 0x00000002, // cache match, PA 20:17
		TIR_CM1  = 0x00000004, // cache match, PA 24:21
		TIR_CM2  = 0x00000008, // cache match, PA 28:25
		TIR_CM3  = 0x00080000, // cache match, PA 31:29 and valid
		TIR_FM0  = 0x00000010, // FTLB match, VA 23:20
		TIR_FM1  = 0x00000020, // FTLB match, VA 27:24
		TIR_FM2  = 0x00000040, // FTLB entry valid
		TIR_FM3  = 0x00040000, // FTLB match, VA 31:28
		TIR_FWP  = 0x00000080,
		TIR_FUP  = 0x00000100,
		TIR_GM0  = 0x00000200, // GTLB match, VA 27:24
		TIR_GM1  = 0x00000400, // GTLB match, VA 31:28
		TIR_GM2  = 0x00000800, // GTLB entry valid
		TIR_GIO  = 0x00001000,
		TIR_GUP  = 0x00002000,
		TIR_GWP  = 0x00004000,
		TIR_GPV  = 0x00008000,
		TIR_DIRTY   = 0x00010000,
		TIR_CORRUPT = 0x00020000,
	};

	// cache test alternate spaces (0x40-0x7f)
	enum ctest_mask : u8
	{
		CTEST_DATA = 0x02, // use the data TLB
		CTEST_SD   = 0x08, // set the dirty bit on writes
		CTEST_NX   = 0x10, // no exception on TLB miss
		CTEST_ET   = 0x20, // update the test information register
	};

	enum line_state : u8
	{
		LINE_VALID   = 0x01,
		LINE_OWN     = 0x02,
		LINE_DIRTY   = 0x04,
		LINE_CORRUPT = 0x08,
	};

	// bus transactions, as seen by the bus watcher and by the timeout logic
	enum : u8
	{
		TT_CR    = 0x1, // cacheable read
		TT_WI    = 0x2, // write and invalidate
		TT_RI    = 0x3, // read and invalidate
		TT_PROBE = 0x7,
		TT_IOW   = 0x8, // I/O write
		TT_IOR   = 0x9, // I/O read
		TT_IODW  = 0xe, // I/O doubleword
	};
	static constexpr u8 transaction_pdr(u8 type)
	{
		// the bus watcher encodes the same transactions in another way
		switch (type)
		{
		case TT_CR:   return 0x90;
		case TT_WI:   return 0xb0;
		case TT_RI:   return 0x80;
		case TT_IOW:  return 0xd0;
		case TT_IOR:  return 0xc0;
		case TT_IODW: return 0x50;
		default:      return 0x60;
		}
	}

	enum irxc_mask : u8 { IRXC_E = 0x01, IRXC_P = 0x02 };
	enum itxc_mask : u8 { ITXC_X = 0x01, ITXC_G = 0x02 };

	static constexpr attotime WATCHDOG_PERIOD = attotime::from_usec(419'430); // 2^24 clocks fits the limits of the self test, about 300 to 450 ms

	static constexpr unsigned GTLB_SIZE = 0x1000;
	static constexpr unsigned FTLB_SIZE = 0x80;
	static constexpr unsigned CACHE_LINES = 0x1000;

	// entries 0x800-0xfff are the translation windows at 0xfe000000 and 0xff000000
	static constexpr bool window(u32 va) { return (va >> 25) == 0x7f; }
	static constexpr unsigned gtlb_index(u32 va) { return BIT(va, 13, 11) | (window(va) ? 0x800 : 0); }

	bool translate(u32 va, bool insn, bool super, bool write, bool &io, u32 &pa);
	void fault(u8 cause, u32 va);
	void transaction(u8 type, u32 pa, u8 space);
	void timeout(u32 address);
	void io_transaction(u32 pa, u32 va, bool write);
	void mmcr_w(u8 data);
	void warm_reset(u8 cause);
	TIMER_CALLBACK_MEMBER(watchdog_expired);
	TIMER_CALLBACK_MEMBER(fast_io_timeout);
	void fast_io_ack();
	void gtlb_w(bool insn, u32 va, u32 pte);
	u32 gtlb_r(bool insn, u32 va);
	void gtlb_flush();
	void ftlb_flush();

	static constexpr unsigned cache_line(u32 pa) { return BIT(pa, 5, 12); }
	static constexpr unsigned cache_index(u32 pa) { return BIT(pa, 2, 15); }
	bool cache_hit(unsigned line, u32 pa) const { return (m_cache_state[line] & LINE_VALID) && m_cache_tag[line] == (pa >> 17); }
	void cache_flush(unsigned line);
	bool cache_fill(unsigned line, u32 pa, u32 va, bool own);

	static u8 ecc_generate(u64 data);
	void ecc_store(u32 pa, u64 data);
	bool ecc_load(u32 pa, u32 &high, u32 &low);

	void diagnostic_transaction(u32 address);
	u32 test_translate(bool insn, u32 va);
	void update_tir(bool insn, u32 va);
	u32 cache_test_r(u8 asi, u32 address);
	void cache_test_w(u8 asi, u32 address, u32 data, u32 mem_mask);
	void cache_tag_w(u8 asi, u32 address);

	void sic_update();

	required_device<cpu_device> m_cpu;
	devcb_write16 m_led_cb;
	devcb_write_line m_dma_flush_cb;

	address_space_config m_mem_config;
	address_space_config m_io_config;

	memory_access<32, 2, 0, ENDIANNESS_BIG>::specific m_mem;
	memory_access<32, 2, 0, ENDIANNESS_BIG>::specific m_io;

	emu_timer *m_watchdog;
	emu_timer *m_fast_io;

	sparc_mmu_host_interface *m_host;
	unsigned m_slot;

	u32 m_gtlb_pte[2][GTLB_SIZE];
	u8 m_gtlb_tag[2][GTLB_SIZE];
	bool m_gtlb_valid[2][GTLB_SIZE];

	u32 m_ftlb_pte[2][FTLB_SIZE];
	u16 m_ftlb_tag[2][FTLB_SIZE];

	u32 m_cache_data[CACHE_LINES * 8];
	u16 m_cache_tag[CACHE_LINES];
	u8 m_cache_state[CACHE_LINES];

	u16 m_watcher_tag[CACHE_LINES];
	u8 m_watcher_state[CACHE_LINES];

	// doublewords stored with check bits which don't match the data
	static constexpr u8 ECC_INVERT = 0x0c;
	u32 m_ecc_address[64];
	u8 m_ecc_check[64];
	u32 m_ecc_count;
	bool m_ecc_locked;

	u8 m_dgram[0x800];

	u8 m_mmcr;
	u8 m_fcr;
	u32 m_fvar;
	u32 m_ftor;
	u8 m_ftsr;
	bool m_ftsr_locked;
	u8 m_pdr;
	u32 m_fpar;
	u8 m_fes;
	u8 m_kcb;
	u32 m_pdba;
	u32 m_tir;
	u32 m_ftir;
	u16 m_led;
	u8 m_cpustat;
	bool m_timeout;
	u32 m_io_address;
	u32 m_dma_line;

	// serial interrupt controller
	u8 m_dir;
	u8 m_ipr;
	u16 m_ixr;
	u16 m_ipv;
	u8 m_itxc;
	u8 m_irxc;
	bool m_sic_irq;
	u16 m_io_irq;
	u16 m_io_latch;
	u8 m_io_target;
	bool m_io_enable;
};

DECLARE_DEVICE_TYPE(S5E_CPU_BOARD, s5e_cpu_board_device)

#endif // MAME_SOLBOURNE_S5E_CPU_H
