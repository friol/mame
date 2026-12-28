// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    National Semiconductor NS405 Terminal Management Processor (TMP)

***************************************************************************/

#ifndef MAME_CPU_NS405_NS405_H
#define MAME_CPU_NS405_NS405_H

#pragma once


class ns405_device : public cpu_device, public device_video_interface
{
public:
	// address spaces
	enum : int
	{
		AS_DISPLAY = AS_DATA // system bus (display RAM and memory mapped I/O)
	};

	enum : int
	{
		INTR_LINE = 0 // asserted = pin low
	};

	// construction/destruction
	ns405_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	// configuration
	auto port_in_cb() { return m_port_in_cb.bind(); }
	auto port_out_cb() { return m_port_out_cb.bind(); }

	// scan line within the current character row, for external character generators
	u8 scan_count() const { return m_scan; }

	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

protected:
	// device_t implementation
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual const tiny_rom_entry *device_rom_region() const override ATTR_COLD;

	// device_execute_interface implementation
	virtual u64 execute_clocks_to_cycles(u64 clocks) const noexcept override { return (clocks + 15 - 1) / 15; }
	virtual u64 execute_cycles_to_clocks(u64 cycles) const noexcept override { return cycles * 15; }
	virtual u32 execute_max_cycles() const noexcept override { return 4; }
	virtual bool execute_input_edge_triggered(int inputnum) const noexcept override { return false; }
	virtual void execute_run() override;
	virtual void execute_set_input(int inputnum, int state) override;

	// device_memory_interface implementation
	virtual space_config_vector memory_space_config() const override;

	// device_state_interface implementation
	virtual void state_import(const device_state_entry &entry) override;
	virtual void state_string_export(const device_state_entry &entry, std::string &str) const override;

	// device_disasm_interface implementation
	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;

private:
	enum : u8
	{
		PSW_SP = 0x07,
		PSW_MB = 0x18,
		PSW_RB = 0x20,
		PSW_AC = 0x40,
		PSW_CY = 0x80
	};

	enum : u8
	{
		INT_VERTICAL  = 0x01,
		INT_ROW       = 0x02,
		INT_TX_BUFFER = 0x04,
		INT_TX_EMPTY  = 0x08,
		INT_RX_FULL   = 0x10,
		INT_LIGHT_PEN = 0x20,
		INT_TIMER     = 0x40,
		INT_REAL_TIME = 0x80
	};

	// timing chain registers
	enum : u8
	{
		TC_HLR = 0, TC_HBR, TC_HSBR, TC_HSER,
		TC_CSHR_ESF, TC_VLR, TC_VBR, TC_VSBR_VSER, TC_SRBR,
		TC_BLINK, TC_GCR, TC_GRR, TC_USR, TC_CSR
	};

	// CPU helpers
	u8 fetch();
	u8 &reg(unsigned r) { return m_ram[((m_psw & PSW_RB) ? 24 : 0) + r]; }
	u8 &ind(unsigned r) { return m_ram[reg(r) & 0x3f]; }
	u16 acc16() const { return (u16(m_hacc) << 8) | m_a; }
	void set_acc16(u16 data) { m_hacc = data >> 8; m_a = data & 0xff; }
	u16 ptr(unsigned r) { return (u16(m_rext[r]) << 8) | reg(r); }
	void set_ptr(unsigned r, u16 data) { m_rext[r] = data >> 8; reg(r) = data & 0xff; }
	void set_carry(bool state) { if (state) m_psw |= PSW_CY; else m_psw &= ~PSW_CY; }
	void add(u8 data, unsigned carry);
	void inc_reg(u8 &r) { ++r; set_carry(r == 0x00); }
	void dec_reg(u8 &r) { --r; set_carry(r != 0xff); }
	void push();
	void pop(u8 psw_mask);
	void jump(u16 addr) { m_pc = (u16(m_psw & PSW_MB) << 8) | (addr & 0x7ff); }
	void branch(bool taken);
	void movx_w(u16 addr);
	void movx_r(u16 addr);
	bool take_interrupt();
	void burn_cycles(int count);
	void execute_one();

	// video helpers
	unsigned cell_width() const;
	unsigned row_height() const { return (m_tc[TC_CSHR_ESF] >> 4) + 1; }
	unsigned columns() const { return (m_tc[TC_HBR] & 0x7f) + 1; }
	unsigned rows() const { return (m_tc[TC_VBR] & 0x1f) + 1; }
	bool video_enabled() const { return BIT(m_vcr, 5); }
	void update_scr(u8 data);
	void update_vcr(u8 data);
	void update_tc(u8 data);
	void reconfigure_screen();
	void draw_scan(unsigned y);
	void end_of_row(unsigned row);
	void end_of_frame();
	u16 graphics_dots(u8 data) const;
	u16 character_dots(u8 data, unsigned line) const;
	TIMER_CALLBACK_MEMBER(scan_tick);

	address_space_config m_program_config;
	address_space_config m_display_config;
	memory_access<13, 0, 0, ENDIANNESS_LITTLE>::cache m_program;
	memory_access<16, 1, -1, ENDIANNESS_LITTLE>::specific m_display;

	devcb_read8 m_port_in_cb;
	devcb_write8 m_port_out_cb;

	emu_timer *m_scan_timer;
	bitmap_rgb32 m_bitmap;

	int m_icount;

	// CPU state
	u8 m_ram[64];
	u8 m_stack_ext[8];      // the odd stack locations are 10 bits wide
	u16 m_ppc;
	u16 m_pc;
	u8 m_a;
	u8 m_hacc;
	u8 m_psw;
	u8 m_rext[2];           // RA and RB
	bool m_f0, m_f1;
	u8 m_port;

	// timer
	u8 m_timer;
	u8 m_prescaler;
	bool m_timer_running;
	bool m_timer_flag;

	// interrupts
	u8 m_intr;
	u8 m_mask;
	bool m_xi_enabled, m_ii_enabled;
	bool m_in_service;
	int m_intr_line;

	// UART
	u8 m_ucr, m_umx, m_psr, m_baud;

	// video
	u8 m_scr, m_vcr;
	u8 m_tcp;
	u8 m_tc[16];
	u8 m_al[2];
	u8 m_vint;
	u16 m_home, m_begd, m_endd, m_curs, m_srow;
	u16 m_crsr;
	u8 m_scan;
	bool m_underline_on, m_cursor_on;
	u8 m_blink_count;
	bool m_char_blink;
	u16 m_state_acc;
};


DECLARE_DEVICE_TYPE(NS405, ns405_device)

#endif // MAME_CPU_NS405_NS405_H
