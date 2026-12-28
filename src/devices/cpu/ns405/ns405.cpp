// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    National Semiconductor NS405 Terminal Management Processor (TMP)

    A CPU derived from the 8048 together with a CRT controller, a
    character generator, a UART and a 16-bit display memory bus in a
    single 48-pin package.  Main differences from the 8048:
    - 8K program space in four banks, external only on the parts sold
    - the high accumulator (HACC) extends A for 16-bit transfers
    - R0 and R1 have extension registers (RA and RB) that are shared
      between the two register banks
    - increments and decrements affect the carry flag, it is set by a
      decrement if there is no borrow (like the addition of 0xff)
    - one interrupt for eight internal sources

    Reference: NS405-Series data sheet, TL/DD/5526

    TODO:
    - the UART is not emulated, only its registers can be written
    - light pen and HOLD/HLDA are not emulated
    - the internal character generator is not dumped, a generic 5x7
      font is used in its place
    - wait states when CPU and video compete for the display memory

***************************************************************************/

#include "emu.h"
#include "ns405.h"

#include "ns405d.h"

#include "screen.h"

#include <algorithm>

//#define VERBOSE 1
#include "logmacro.h"


DEFINE_DEVICE_TYPE(NS405, ns405_device, "ns405", "National Semiconductor NS405 TMP")


namespace {

ROM_START( ns405 )
	ROM_REGION( 0x800, "chargen", 0 ) // 128 characters, 7x11
	ROM_LOAD( "ns405.chr", 0x000, 0x800, NO_DUMP )
ROM_END

// Placeholder for the internal character generator, columns from left to right, LSB at the top
const u8 f_font[96][5] =
{
	{ 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x5f, 0x00, 0x00 }, { 0x00, 0x07, 0x00, 0x07, 0x00 }, { 0x14, 0x7f, 0x14, 0x7f, 0x14 },
	{ 0x24, 0x2a, 0x7f, 0x2a, 0x12 }, { 0x23, 0x13, 0x08, 0x64, 0x62 }, { 0x36, 0x49, 0x55, 0x22, 0x50 }, { 0x00, 0x05, 0x03, 0x00, 0x00 },
	{ 0x00, 0x1c, 0x22, 0x41, 0x00 }, { 0x00, 0x41, 0x22, 0x1c, 0x00 }, { 0x14, 0x08, 0x3e, 0x08, 0x14 }, { 0x08, 0x08, 0x3e, 0x08, 0x08 },
	{ 0x00, 0x50, 0x30, 0x00, 0x00 }, { 0x08, 0x08, 0x08, 0x08, 0x08 }, { 0x00, 0x60, 0x60, 0x00, 0x00 }, { 0x20, 0x10, 0x08, 0x04, 0x02 },
	{ 0x3e, 0x51, 0x49, 0x45, 0x3e }, { 0x00, 0x42, 0x7f, 0x40, 0x00 }, { 0x42, 0x61, 0x51, 0x49, 0x46 }, { 0x21, 0x41, 0x45, 0x4b, 0x31 },
	{ 0x18, 0x14, 0x12, 0x7f, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3c, 0x4a, 0x49, 0x49, 0x30 }, { 0x01, 0x71, 0x09, 0x05, 0x03 },
	{ 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x06, 0x49, 0x49, 0x29, 0x1e }, { 0x00, 0x36, 0x36, 0x00, 0x00 }, { 0x00, 0x56, 0x36, 0x00, 0x00 },
	{ 0x08, 0x14, 0x22, 0x41, 0x00 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0x00, 0x41, 0x22, 0x14, 0x08 }, { 0x02, 0x01, 0x51, 0x09, 0x06 },
	{ 0x32, 0x49, 0x79, 0x41, 0x3e }, { 0x7e, 0x11, 0x11, 0x11, 0x7e }, { 0x7f, 0x49, 0x49, 0x49, 0x36 }, { 0x3e, 0x41, 0x41, 0x41, 0x22 },
	{ 0x7f, 0x41, 0x41, 0x22, 0x1c }, { 0x7f, 0x49, 0x49, 0x49, 0x41 }, { 0x7f, 0x09, 0x09, 0x09, 0x01 }, { 0x3e, 0x41, 0x49, 0x49, 0x7a },
	{ 0x7f, 0x08, 0x08, 0x08, 0x7f }, { 0x00, 0x41, 0x7f, 0x41, 0x00 }, { 0x20, 0x40, 0x41, 0x3f, 0x01 }, { 0x7f, 0x08, 0x14, 0x22, 0x41 },
	{ 0x7f, 0x40, 0x40, 0x40, 0x40 }, { 0x7f, 0x02, 0x0c, 0x02, 0x7f }, { 0x7f, 0x04, 0x08, 0x10, 0x7f }, { 0x3e, 0x41, 0x41, 0x41, 0x3e },
	{ 0x7f, 0x09, 0x09, 0x09, 0x06 }, { 0x3e, 0x41, 0x51, 0x21, 0x5e }, { 0x7f, 0x09, 0x19, 0x29, 0x46 }, { 0x46, 0x49, 0x49, 0x49, 0x31 },
	{ 0x01, 0x01, 0x7f, 0x01, 0x01 }, { 0x3f, 0x40, 0x40, 0x40, 0x3f }, { 0x1f, 0x20, 0x40, 0x20, 0x1f }, { 0x3f, 0x40, 0x38, 0x40, 0x3f },
	{ 0x63, 0x14, 0x08, 0x14, 0x63 }, { 0x07, 0x08, 0x70, 0x08, 0x07 }, { 0x61, 0x51, 0x49, 0x45, 0x43 }, { 0x00, 0x7f, 0x41, 0x41, 0x00 },
	{ 0x02, 0x04, 0x08, 0x10, 0x20 }, { 0x00, 0x41, 0x41, 0x7f, 0x00 }, { 0x04, 0x02, 0x01, 0x02, 0x04 }, { 0x40, 0x40, 0x40, 0x40, 0x40 },
	{ 0x00, 0x01, 0x02, 0x04, 0x00 }, { 0x20, 0x54, 0x54, 0x54, 0x78 }, { 0x7f, 0x48, 0x44, 0x44, 0x38 }, { 0x38, 0x44, 0x44, 0x44, 0x20 },
	{ 0x38, 0x44, 0x44, 0x48, 0x7f }, { 0x38, 0x54, 0x54, 0x54, 0x18 }, { 0x08, 0x7e, 0x09, 0x01, 0x02 }, { 0x0c, 0x52, 0x52, 0x52, 0x3e },
	{ 0x7f, 0x08, 0x04, 0x04, 0x78 }, { 0x00, 0x44, 0x7d, 0x40, 0x00 }, { 0x20, 0x40, 0x44, 0x3d, 0x00 }, { 0x7f, 0x10, 0x28, 0x44, 0x00 },
	{ 0x00, 0x41, 0x7f, 0x40, 0x00 }, { 0x7c, 0x04, 0x18, 0x04, 0x78 }, { 0x7c, 0x08, 0x04, 0x04, 0x78 }, { 0x38, 0x44, 0x44, 0x44, 0x38 },
	{ 0x7c, 0x14, 0x14, 0x14, 0x08 }, { 0x08, 0x14, 0x14, 0x18, 0x7c }, { 0x7c, 0x08, 0x04, 0x04, 0x08 }, { 0x48, 0x54, 0x54, 0x54, 0x20 },
	{ 0x04, 0x3f, 0x44, 0x40, 0x20 }, { 0x3c, 0x40, 0x40, 0x20, 0x7c }, { 0x1c, 0x20, 0x40, 0x20, 0x1c }, { 0x3c, 0x40, 0x30, 0x40, 0x3c },
	{ 0x44, 0x28, 0x10, 0x28, 0x44 }, { 0x0c, 0x50, 0x50, 0x50, 0x3c }, { 0x44, 0x64, 0x54, 0x4c, 0x44 }, { 0x00, 0x08, 0x36, 0x41, 0x00 },
	{ 0x00, 0x00, 0x7f, 0x00, 0x00 }, { 0x00, 0x41, 0x36, 0x08, 0x00 }, { 0x08, 0x04, 0x08, 0x10, 0x08 }, { 0x7f, 0x7f, 0x7f, 0x7f, 0x7f }
};

} // anonymous namespace


ns405_device::ns405_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock) :
	cpu_device(mconfig, NS405, tag, owner, clock),
	device_video_interface(mconfig, *this),
	m_program_config("program", ENDIANNESS_LITTLE, 8, 13, 0),
	m_display_config("display", ENDIANNESS_LITTLE, 16, 16, -1),
	m_port_in_cb(*this, 0xff),
	m_port_out_cb(*this),
	m_scan_timer(nullptr),
	m_icount(0)
{
}

const tiny_rom_entry *ns405_device::device_rom_region() const
{
	return ROM_NAME(ns405);
}

device_memory_interface::space_config_vector ns405_device::memory_space_config() const
{
	return space_config_vector {
			std::make_pair(AS_PROGRAM, &m_program_config),
			std::make_pair(AS_DISPLAY, &m_display_config) };
}

std::unique_ptr<util::disasm_interface> ns405_device::create_disassembler()
{
	return std::make_unique<ns405_disassembler>();
}


//**************************************************************************
//  INITIALISATION AND STATE
//**************************************************************************

void ns405_device::device_start()
{
	space(AS_PROGRAM).cache(m_program);
	space(AS_DISPLAY).specific(m_display);

	set_icountptr(m_icount);

	m_scan_timer = timer_alloc(FUNC(ns405_device::scan_tick), this);

	// only the registers listed in the data sheet are initialised by reset
	std::fill(std::begin(m_ram), std::end(m_ram), 0);
	std::fill(std::begin(m_stack_ext), std::end(m_stack_ext), 0);
	std::fill(std::begin(m_rext), std::end(m_rext), 0);
	std::fill(std::begin(m_tc), std::end(m_tc), 0);
	std::fill(std::begin(m_al), std::end(m_al), 0xff);
	m_a = m_hacc = 0;
	m_port = 0xff;
	m_timer = m_prescaler = 0;
	m_mask = 0;
	m_intr_line = CLEAR_LINE;
	m_ucr = m_umx = m_psr = m_baud = 0;
	m_scr = m_vcr = 0;
	m_tcp = 0;
	m_vint = 0x1f;
	m_home = m_begd = m_endd = m_curs = m_srow = m_crsr = 0;
	m_blink_count = 0;
	m_char_blink = false;
	m_state_acc = 0;
	m_ppc = m_pc = 0;
	m_psw = 0;

	save_item(NAME(m_ram));
	save_item(NAME(m_stack_ext));
	save_item(NAME(m_ppc));
	save_item(NAME(m_pc));
	save_item(NAME(m_a));
	save_item(NAME(m_hacc));
	save_item(NAME(m_psw));
	save_item(NAME(m_rext));
	save_item(NAME(m_f0));
	save_item(NAME(m_f1));
	save_item(NAME(m_port));
	save_item(NAME(m_timer));
	save_item(NAME(m_prescaler));
	save_item(NAME(m_timer_running));
	save_item(NAME(m_timer_flag));
	save_item(NAME(m_intr));
	save_item(NAME(m_mask));
	save_item(NAME(m_xi_enabled));
	save_item(NAME(m_ii_enabled));
	save_item(NAME(m_in_service));
	save_item(NAME(m_intr_line));
	save_item(NAME(m_ucr));
	save_item(NAME(m_umx));
	save_item(NAME(m_psr));
	save_item(NAME(m_baud));
	save_item(NAME(m_scr));
	save_item(NAME(m_vcr));
	save_item(NAME(m_tcp));
	save_item(NAME(m_tc));
	save_item(NAME(m_al));
	save_item(NAME(m_vint));
	save_item(NAME(m_home));
	save_item(NAME(m_begd));
	save_item(NAME(m_endd));
	save_item(NAME(m_curs));
	save_item(NAME(m_srow));
	save_item(NAME(m_crsr));
	save_item(NAME(m_scan));
	save_item(NAME(m_underline_on));
	save_item(NAME(m_cursor_on));
	save_item(NAME(m_blink_count));
	save_item(NAME(m_char_blink));

	state_add(STATE_GENPC, "GENPC", m_pc).mask(0x1fff).noshow();
	state_add(STATE_GENPCBASE, "CURPC", m_ppc).mask(0x1fff).noshow();
	state_add(STATE_GENFLAGS, "GENFLAGS", m_psw).formatstr("%11s").noshow();
	state_add(1, "PC", m_pc).mask(0x1fff);
	state_add(2, "PSW", m_psw);
	state_add(3, "HACC/A", m_state_acc).callimport().callexport().formatstr("%04X");
	state_add(4, "HACC", m_hacc);
	state_add(5, "A", m_a);
	state_add(6, "RA", m_rext[0]);
	state_add(7, "RB", m_rext[1]);
	for (int i = 0; i < 8; i++)
	{
		state_add(8 + i, util::string_format("R%d", i).c_str(), m_ram[i]);
		state_add(16 + i, util::string_format("R%d'", i).c_str(), m_ram[24 + i]);
	}
	state_add(24, "T", m_timer);
	state_add(25, "INTR", m_intr);
	state_add(26, "MASK", m_mask);
	state_add(27, "HOME", m_home);
	state_add(28, "CURS", m_curs);
	state_add(29, "BEGD", m_begd);
	state_add(30, "ENDD", m_endd);
	state_add(31, "SROW", m_srow);
	state_add(32, "SCR", m_scr);
	state_add(33, "VCR", m_vcr);
}

void ns405_device::device_reset()
{
	m_pc = m_ppc = 0;
	m_psw &= ~(PSW_SP | PSW_MB | PSW_RB);
	m_f0 = m_f1 = false;
	m_timer_running = false;
	m_timer_flag = false;

	m_intr = INT_TX_BUFFER | INT_TX_EMPTY;
	m_xi_enabled = m_ii_enabled = false;
	m_in_service = false;

	m_ucr &= 0xdf;

	m_scan = 0;
	m_underline_on = m_cursor_on = false;
	update_scr((m_scr & 0x7f) | 0x01);
	update_vcr(m_vcr & 0xdf);
}

void ns405_device::state_import(const device_state_entry &entry)
{
	if (entry.index() == 3)
		set_acc16(m_state_acc);
}

void ns405_device::state_string_export(const device_state_entry &entry, std::string &str) const
{
	if (entry.index() == STATE_GENFLAGS)
	{
		str = util::string_format("%c%c %c%c MB%d R%d",
				(m_psw & PSW_CY) ? 'C' : '.',
				(m_psw & PSW_AC) ? 'A' : '.',
				m_f0 ? '0' : '.',
				m_f1 ? '1' : '.',
				(m_psw & PSW_MB) >> 3,
				(m_psw & PSW_RB) ? 1 : 0);
	}
	else if (entry.index() == 3)
	{
		str = util::string_format("%04X", acc16());
	}
}


//**************************************************************************
//  CPU
//**************************************************************************

u8 ns405_device::fetch()
{
	// the bank bits are latches and do not take part in the increment
	const u8 data = m_program.read_byte(m_pc);
	m_pc = (m_pc & 0x1800) | ((m_pc + 1) & 0x7ff);
	return data;
}

void ns405_device::add(u8 data, unsigned carry)
{
	const unsigned sum = unsigned(m_a) + data + carry;
	if (((m_a & 0x0f) + (data & 0x0f) + carry) > 0x0f)
		m_psw |= PSW_AC;
	else
		m_psw &= ~PSW_AC;
	set_carry(sum > 0xff);
	if (sum > 0xff)
		m_hacc++;
	m_a = sum & 0xff;
}

void ns405_device::push()
{
	const unsigned sp = m_psw & PSW_SP;
	m_ram[8 + sp * 2] = m_pc & 0xff;
	m_ram[9 + sp * 2] = ((m_pc >> 8) & 0x1f) | (m_psw & 0x38) << 2;
	m_stack_ext[sp] = m_psw >> 6;
	m_psw = (m_psw & ~PSW_SP) | ((sp + 1) & PSW_SP);
}

void ns405_device::pop(u8 psw_mask)
{
	const unsigned sp = (m_psw - 1) & PSW_SP;
	const u8 high = m_ram[9 + sp * 2];
	const u8 psw = ((high >> 2) & 0x38) | (m_stack_ext[sp] << 6);
	m_pc = (u16(high & 0x1f) << 8) | m_ram[8 + sp * 2];
	m_psw = (m_psw & ~(psw_mask | PSW_SP)) | (psw & psw_mask) | sp;
}

void ns405_device::branch(bool taken)
{
	const u16 page = m_pc & 0x1f00;
	const u8 addr = fetch();
	if (taken)
		m_pc = page | addr;
}

void ns405_device::movx_w(u16 addr)
{
	m_display.write_word(addr, acc16(), BIT(m_scr, 4) ? 0xffff : 0x00ff);
}

void ns405_device::movx_r(u16 addr)
{
	const u16 data = m_display.read_word(addr, BIT(m_scr, 4) ? 0xffff : 0x00ff);
	m_a = data & 0xff;
	if (BIT(m_scr, 4))
		m_hacc = data >> 8;
}

bool ns405_device::take_interrupt()
{
	if (m_in_service)
		return false;

	u16 vector;
	if (m_xi_enabled && m_intr_line != CLEAR_LINE)
	{
		standard_irq_callback(INTR_LINE, m_pc);
		vector = 3;
	}
	else if (m_ii_enabled && (m_intr & m_mask))
	{
		vector = 7;
	}
	else
	{
		return false;
	}

	// known firmware has a copy of the vectors in each bank it selects
	m_in_service = true;
	push();
	jump(vector);
	burn_cycles(2);
	return true;
}

void ns405_device::burn_cycles(int count)
{
	m_icount -= count;
	if (m_timer_running)
	{
		m_prescaler += count;
		if (m_prescaler >= 32)
		{
			m_prescaler -= 32;
			if (++m_timer == 0)
			{
				m_timer_flag = true;
				if (m_ii_enabled)
					m_intr |= INT_TIMER;
			}
		}
	}
}

void ns405_device::execute_set_input(int inputnum, int state)
{
	if (inputnum == INTR_LINE)
		m_intr_line = state;
}

void ns405_device::execute_run()
{
	do
	{
		take_interrupt();
		m_ppc = m_pc;
		debugger_instruction_hook(m_pc);
		execute_one();
	}
	while (m_icount > 0);
}

void ns405_device::execute_one()
{
	const u8 op = fetch();
	const unsigned r = op & 7;
	int cycles = 1;

	// JMP and CALL
	if ((op & 0x0f) == 0x04)
	{
		const u16 addr = (u16(op & 0xe0) << 3) | fetch();
		if (BIT(op, 4))
			push();
		jump(addr);
		burn_cycles(2);
		return;
	}

	// JBb
	if ((op & 0x1f) == 0x12)
	{
		branch(BIT(m_a, op >> 5));
		burn_cycles(2);
		return;
	}

	switch (op)
	{
	case 0x00: // NOP
		break;

	// arithmetic and logic
	case 0x03: add(fetch(), 0); cycles = 2; break;
	case 0x13: add(fetch(), BIT(m_psw, 7)); cycles = 2; break;
	case 0x60: case 0x61: add(ind(op & 1), 0); break;
	case 0x70: case 0x71: add(ind(op & 1), BIT(m_psw, 7)); break;
	case 0x68: case 0x69: case 0x6a: case 0x6b: case 0x6c: case 0x6d: case 0x6e: case 0x6f: add(reg(r), 0); break;
	case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: add(reg(r), BIT(m_psw, 7)); break;

	case 0x43: m_a |= fetch(); cycles = 2; break;
	case 0x40: case 0x41: m_a |= ind(op & 1); break;
	case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: m_a |= reg(r); break;

	case 0x53: m_a &= fetch(); cycles = 2; break;
	case 0x50: case 0x51: m_a &= ind(op & 1); break;
	case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: m_a &= reg(r); break;

	case 0xd3: m_a ^= fetch(); cycles = 2; break;
	case 0xd0: case 0xd1: m_a ^= ind(op & 1); break;
	case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: m_a ^= reg(r); break;

	case 0x07: set_carry(m_a != 0x00); set_acc16(acc16() - 1); break; // DEC A
	case 0x17: set_carry(m_a == 0xff); set_acc16(acc16() + 1); break; // INC A
	case 0x27: m_a = 0; break;
	case 0x37: m_a = ~m_a; break;
	case 0x47: m_a = (m_a << 4) | (m_a >> 4); break;
	case 0x57: // DA A
		if ((m_a & 0x0f) > 0x09 || (m_psw & PSW_AC))
		{
			if (m_a > 0xf9)
				m_psw |= PSW_CY;
			m_a += 0x06;
		}
		if ((m_a & 0xf0) > 0x90 || (m_psw & PSW_CY))
		{
			m_a += 0x60;
			m_psw |= PSW_CY;
		}
		break;
	case 0x67: { const u8 c = m_psw & PSW_CY; set_carry(BIT(m_a, 0)); m_a = (m_a >> 1) | c; } break; // RRC A
	case 0x77: m_a = (m_a >> 1) | (m_a << 7); break;
	case 0xe7: m_a = (m_a << 1) | (m_a >> 7); break;
	case 0xf7: { const u8 c = BIT(m_psw, 7); set_carry(BIT(m_a, 7)); m_a = (m_a << 1) | c; } break; // RLC A

	case 0x10: case 0x11: inc_reg(ind(op & 1)); break;
	case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x1f: inc_reg(reg(r)); break;
	case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: dec_reg(reg(r)); break;
	case 0x08: case 0x09: set_ptr(op & 1, ptr(op & 1) - 1); break;
	case 0x38: case 0x39: set_ptr(op & 1, ptr(op & 1) + 1); break;

	// flags
	case 0x85: m_f0 = false; break;
	case 0x95: m_f0 = !m_f0; break;
	case 0xa5: m_f1 = false; break;
	case 0xb5: m_f1 = !m_f1; break;
	case 0x97: m_psw &= ~PSW_CY; break;
	case 0xa7: m_psw ^= PSW_CY; break;

	// data moves
	case 0x20: case 0x21: std::swap(m_a, ind(op & 1)); break;
	case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x2f: std::swap(m_a, reg(r)); break;
	case 0x30: case 0x31: // XCHD
		{
			u8 &data = ind(op & 1);
			const u8 low = data & 0x0f;
			data = (data & 0xf0) | (m_a & 0x0f);
			m_a = (m_a & 0xf0) | low;
		}
		break;
	case 0x23: m_a = fetch(); cycles = 2; break;
	case 0xf0: case 0xf1: m_a = ind(op & 1); break;
	case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: m_a = reg(r); break;
	case 0xa0: case 0xa1: ind(op & 1) = m_a; break;
	case 0xa8: case 0xa9: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: reg(r) = m_a; break;
	case 0xb0: case 0xb1: ind(op & 1) = fetch(); cycles = 2; break;
	case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf: reg(r) = fetch(); cycles = 2; break;
	case 0xc7: m_a = m_psw; break;
	case 0xd7: m_psw = m_a; break;
	case 0xe2: m_a = m_hacc; break;
	case 0xc2: m_hacc = m_a; break;
	case 0x98: case 0x99: set_acc16(ptr(op & 1)); break;
	case 0x88: case 0x89: set_ptr(op & 1, acc16()); break;
	case 0xb3: m_a = m_program.read_byte((m_pc & 0x1f00) | m_a); cycles = 2; break; // MOVP
	case 0xf3: m_a = m_program.read_byte((m_pc & 0x1800) | 0x300 | m_a); cycles = 2; break; // MOVP3

	// display memory
	case 0x80: case 0x81: movx_w(ptr(op & 1)); cycles = 2; break;
	case 0x90: case 0x91: movx_r(ptr(op & 1)); cycles = 2; break;
	case 0x8d: movx_w(m_curs); cycles = 2; break;
	case 0x9d: movx_r(m_curs); cycles = 2; break;

	// ports
	case 0x63: m_port |= fetch(); m_port_out_cb(m_port); cycles = 2; break;
	case 0x73: m_port &= fetch(); m_port_out_cb(m_port); cycles = 2; break;
	case 0xc1: m_port = m_a; m_port_out_cb(m_port); cycles = 2; break;
	case 0xe1: m_a = m_port_in_cb(); cycles = 2; break;

	// flow control
	case 0x06: { const bool taken = !m_timer_flag; m_timer_flag = false; branch(taken); cycles = 2; } break; // JNTF
	case 0x16: { const bool taken = m_timer_flag; m_timer_flag = false; branch(taken); cycles = 2; } break; // JTF
	case 0x66: branch(!m_f1); cycles = 2; break;
	case 0x76: branch(m_f1); cycles = 2; break;
	case 0x86: branch(!m_f0); cycles = 2; break;
	case 0x96: branch(m_f0); cycles = 2; break;
	case 0xa6: branch(m_intr_line != CLEAR_LINE); cycles = 2; break; // JNXI
	case 0xb6: branch(m_intr_line == CLEAR_LINE); cycles = 2; break; // JXI
	case 0xc6: branch(!m_a); cycles = 2; break;
	case 0xd6: branch(m_a); cycles = 2; break;
	case 0xe6: branch(!(m_psw & PSW_CY)); cycles = 2; break;
	case 0xf6: branch(m_psw & PSW_CY); cycles = 2; break;
	case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: // DJNZ
		{
			const bool taken = --reg(r) != 0;
			branch(taken);
			cycles = 2;
		}
		break;
	case 0xa3: m_pc = (m_pc & 0x1f00) | m_program.read_byte((m_pc & 0x1f00) | m_a); cycles = 2; break; // JMPP
	case 0x83: pop(PSW_MB); cycles = 2; break; // RET
	case 0x93: pop(PSW_MB | PSW_RB | PSW_AC | PSW_CY); m_in_service = false; cycles = 2; break; // RETR
	case 0xc3: m_psw &= ~PSW_RB; break;
	case 0xd5: case 0xc5: case 0xe5: case 0xf5: m_psw = (m_psw & ~PSW_MB) | (((op >> 4) & 3) << 3); break;
	case 0xe3: m_psw |= PSW_RB; break;

	// timer and interrupts
	case 0x42: m_a = m_timer; break;
	case 0x62: m_timer = m_a; break;
	case 0x65: m_timer_running = false; break;
	case 0x75: m_timer_running = true; m_prescaler = 0; break;
	case 0x05: m_xi_enabled = true; break;
	case 0x15: m_xi_enabled = false; break;
	case 0x25: m_ii_enabled = true; break;
	case 0x35: m_ii_enabled = false; break;
	case 0x82: m_mask = m_a; break;
	case 0x8c: // MOV A,INTR
		m_a = m_intr;
		m_intr &= ~(INT_VERTICAL | INT_LIGHT_PEN | INT_TIMER | INT_REAL_TIME);
		break;

	// UART
	case 0x01: m_ucr = m_a; break;
	case 0x02: m_baud = m_a; break;
	case 0x22: m_psr = m_a; break;
	case 0x33: m_umx = m_a; break;
	case 0x9c: m_a = 0xf0; break; // STAT, transmitter idle
	case 0xc0: LOG("%s: UART transmit %02x\n", machine().describe_context(), m_a); break;
	case 0xe0: m_a = 0; m_intr &= ~INT_RX_FULL; break;

	// video
	case 0x0a: m_curs--; break;
	case 0x3a: m_curs++; break;
	case 0x0c: m_endd = acc16(); break;
	case 0x0d: m_begd = acc16(); break;
	case 0x0e: m_srow = acc16(); break;
	case 0x8a: m_home = acc16(); m_intr &= ~INT_ROW; break;
	case 0x8b: m_curs = acc16(); break;
	case 0x9a: set_acc16(m_home); break;
	case 0x9b: set_acc16(m_curs); break;
	case 0x3c: m_al[0] = m_a; break;
	case 0x3d: m_al[1] = m_a; break;
	case 0x3e: m_a = 0; break; // VPEN
	case 0x3f: m_a = 0; break; // HPEN
	case 0x45: update_vcr(m_a); break;
	case 0x55: update_scr(m_a); break;
	case 0x87: m_tcp = m_a & 0x0f; break;
	case 0xb7: update_tc(m_a); break;
	case 0xa2: m_vint = m_a & 0x1f; break;

	default:
		logerror("%04x: illegal opcode %02x\n", m_ppc, op);
		break;
	}

	burn_cycles(cycles);
}


//**************************************************************************
//  VIDEO
//**************************************************************************

unsigned ns405_device::cell_width() const
{
	const unsigned code = (m_scr >> 1) & 7;
	return (code >= 1 && code <= 5) ? (code + 5) : 8;
}

void ns405_device::update_scr(u8 data)
{
	const u8 changed = m_scr ^ data;
	m_scr = data;

	// the CPU runs from the dot clock divided by 1 or 1.5
	set_clock_scale(BIT(data, 0) ? (2.0 / 3.0) : 1.0);
	if ((changed & 0x0e) && video_enabled())
		reconfigure_screen();
}

void ns405_device::update_vcr(u8 data)
{
	const bool was_enabled = video_enabled();
	m_vcr = data;

	if (video_enabled() && !was_enabled)
	{
		m_crsr = m_home;
		reconfigure_screen();
	}
	else if (!video_enabled())
	{
		m_scan_timer->adjust(attotime::never);
		if (m_bitmap.valid())
			m_bitmap.fill(rgb_t::black());
	}
}

void ns405_device::update_tc(u8 data)
{
	const u8 index = m_tcp;
	const u8 changed = m_tc[index] ^ data;
	m_tc[index] = data;
	m_tcp = (m_tcp + 1) & 0x0f;

	if (changed && index <= TC_VBR && video_enabled())
		reconfigure_screen();
}

void ns405_device::reconfigure_screen()
{
	const unsigned htotal = ((m_tc[TC_HLR] & 0x7f) + 1) * cell_width();
	const unsigned hvis = columns() * cell_width();
	const unsigned extra = m_tc[TC_CSHR_ESF] & 0x0f;
	const unsigned vtotal = ((m_tc[TC_VLR] & 0x1f) + 1) * row_height() + ((extra < row_height() - 1) ? (extra + 1) : 0);
	const unsigned vvis = rows() * row_height();

	if (hvis >= htotal || vvis >= vtotal)
	{
		LOG("invalid timing chain: %ux%u, visible %ux%u\n", htotal, vtotal, hvis, vvis);
		m_scan_timer->adjust(attotime::never);
		return;
	}

	LOG("screen %ux%u, visible %ux%u\n", htotal, vtotal, hvis, vvis);
	screen().configure(htotal, vtotal, rectangle(0, hvis - 1, 0, vvis - 1), attotime::from_ticks(htotal * vtotal, unscaled_clock()));
	m_bitmap.allocate(hvis, vvis);
	m_scan_timer->adjust(screen().time_until_pos(0));
}

TIMER_CALLBACK_MEMBER(ns405_device::scan_tick)
{
	const unsigned y = screen().vpos();
	const unsigned height = row_height();

	if (y == 0)
		m_scan = 0;

	if (y < rows() * height)
	{
		m_scan = y % height;
		draw_scan(y);

		// both flip-flops switch after the scan line that matches
		if (m_scan == (m_tc[TC_USR] >> 4))
			m_underline_on = true;
		else if (m_scan == (m_tc[TC_USR] & 0x0f))
			m_underline_on = false;
		if (m_scan == (m_tc[TC_CSR] >> 4))
			m_cursor_on = true;
		else if (m_scan == (m_tc[TC_CSR] & 0x0f))
			m_cursor_on = false;

		if (m_scan == height - 1)
			end_of_row(y / height);
	}

	if (y == rows() * height)
		end_of_frame();

	m_scan_timer->adjust(screen().time_until_pos((y + 1) % screen().height()));
}

void ns405_device::end_of_row(unsigned row)
{
	const bool status = row == (m_tc[TC_SRBR] & 0x1f);

	if (row == m_vint)
		m_intr |= INT_VERTICAL;

	if (status)
	{
		m_crsr = m_srow;
	}
	else if (BIT(m_scr, 5))
	{
		// table lookup, software supplies the address of each row
		m_crsr = m_home;
	}
	else
	{
		m_crsr += columns();
		if (m_crsr == m_endd)
			m_crsr = m_begd;
	}

	if (row < rows() - 1)
		m_intr |= INT_ROW;
}

void ns405_device::end_of_frame()
{
	m_crsr = m_home;

	// character blink and the real time interrupt run at half the cursor blink rate
	const unsigned period = (m_tc[TC_BLINK] >> 3) + 1;
	if (++m_blink_count >= period)
	{
		m_blink_count = 0;
		m_char_blink = !m_char_blink;
		if (m_char_blink)
			m_intr |= INT_REAL_TIME;
	}
}

u16 ns405_device::character_dots(u8 data, unsigned line) const
{
	// placeholder glyphs, the first line and the first column of the cell are always blank
	data &= 0x7f;
	if (data < 0x20 || line < 2 || line > 8)
		return 0;

	u16 dots = 0;
	for (unsigned x = 0; x < 5; x++)
	{
		if (BIT(f_font[data - 0x20][x], line - 2))
			dots |= 1 << (x + 2);
	}
	return dots;
}

u16 ns405_device::graphics_dots(u8 data) const
{
	// first bit of each group of three columns, bits 0 and 5 control two areas each
	static constexpr u8 AREAS[3][3] = { { 0, 1, 0 }, { 2, 3, 4 }, { 5, 6, 5 } };

	const unsigned area_row = (m_scan <= (m_tc[TC_GRR] >> 4)) ? 0 : (m_scan <= (m_tc[TC_GRR] & 0x0f)) ? 1 : 2;
	const u8 gcr = m_tc[TC_GCR];
	const unsigned width = cell_width();

	u16 dots = 0;
	for (unsigned x = 0; x < width; x++)
	{
		unsigned column = 1;
		if (x < 3)
			column = BIT(gcr, 7 - x) ? 1 : 0;
		else if (x > 3)
			column = BIT(gcr, 8 - std::min(x, 8U)) ? 1 : 2;
		if (BIT(data, AREAS[area_row][column]))
			dots |= 1 << x;
	}
	return dots;
}

void ns405_device::draw_scan(unsigned y)
{
	const unsigned width = cell_width();
	const unsigned count = columns();
	const u16 cell_mask = (1 << width) - 1;
	const u8 mode = m_vcr >> 6;
	const bool external_attr = BIT(m_vcr, 4) && BIT(m_scr, 4);
	const bool cursor_phase = BIT(m_vcr, 1) || (m_blink_count * 8 <= ((m_tc[TC_BLINK] >> 3) + 1) * (m_tc[TC_BLINK] & 7));

	u32 *dest = &m_bitmap.pix(y);
	u16 addr = m_crsr;
	u32 wide_dots = 0;
	bool wide_second = false;

	for (unsigned col = 0; col < count; col++, addr++)
	{
		const u16 word = m_display.read_word(addr);
		const u8 data = word & 0xff;

		// attributes are active low
		u8 attr = ~(external_attr ? (word >> 8) : m_al[BIT(data, 7)]);
		if (mode == 3)
			attr &= 0xfe;

		const bool double_height = BIT(attr, 3) && !BIT(mode, 1) && !BIT(attr, 7);
		u16 dots;
		if (BIT(mode, 1))
		{
			// pixels or external character generator, the bits that are missing repeat the last or the first one
			dots = data;
			if (mode == 3)
				dots |= (BIT(word, 8) ? 0x300 : 0);
			else
				dots |= (BIT(data, 0) ? 0x300 : 0);
		}
		else if (BIT(attr, 7))
		{
			dots = graphics_dots(data);
		}
		else
		{
			unsigned line = m_scan;
			if (double_height)
				line = (m_scan + (BIT(attr, 6) ? row_height() : 0)) / 2;
			dots = character_dots(data, line);
		}
		dots &= cell_mask;

		// double width takes over the next cell
		if (wide_second)
		{
			dots = (wide_dots >> width) & cell_mask;
			wide_second = false;
		}
		else if (BIT(attr, 4))
		{
			wide_dots = 0;
			for (unsigned x = 0; x < width; x++)
			{
				if (BIT(dots, x))
					wide_dots |= u32(3) << (x * 2);
			}
			dots = wide_dots & cell_mask;
			wide_second = true;
		}

		bool reverse = BIT(attr, 0);
		if (BIT(attr, 6) && !double_height)
			dots = 0;
		if (BIT(attr, 2) && m_char_blink)
		{
			if (BIT(m_vcr, 0) && reverse)
				reverse = false;
			else
				dots = 0;
		}
		if (BIT(attr, 5) && m_underline_on)
			dots = cell_mask;
		if (m_cursor_on && cursor_phase && addr == m_curs)
			dots = BIT(m_vcr, 2) ? (dots ^ cell_mask) : cell_mask;
		if (reverse != BIT(m_vcr, 3))
			dots ^= cell_mask;

		const rgb_t on = (BIT(attr, 1) && !BIT(m_scr, 6)) ? rgb_t(0x90, 0x90, 0x90) : rgb_t::white();
		for (unsigned x = 0; x < width; x++)
			*dest++ = BIT(dots, x) ? on : rgb_t::black();
	}
}

u32 ns405_device::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	if (video_enabled() && m_bitmap.valid())
		copybitmap(bitmap, m_bitmap, 0, 0, 0, 0, cliprect);
	else
		bitmap.fill(rgb_t::black(), cliprect);
	return 0;
}
