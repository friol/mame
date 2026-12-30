// license:BSD-3-Clause
// copyright-holders:Steve Ellenoff, Manuel Abadia, Couriersud

#include "emu.h"
#include "i80c52.h"
#include "mcs51dasm.h"

DEFINE_DEVICE_TYPE(I80C32, i80c32_device, "i80c32", "Intel 80C32")
DEFINE_DEVICE_TYPE(I80C52, i80c52_device, "i80c52", "Intel 80C52")
DEFINE_DEVICE_TYPE(I87C52, i87c52_device, "i87c52", "Intel 87C52")
DEFINE_DEVICE_TYPE(I87C51FA, i87c51fa_device, "i87c51fa", "Intel 87C51FA")
DEFINE_DEVICE_TYPE(I80C51GB, i80c51gb_device, "i80c51gb", "Intel 80C51GB")
DEFINE_DEVICE_TYPE(AT89C52, at89c52_device, "at89c52", "Atmel AT89C52")
DEFINE_DEVICE_TYPE(AT89S52, at89s52_device, "at89s52", "Atmel AT89S52")
DEFINE_DEVICE_TYPE(DS80C320, ds80c320_device, "ds80c320", "Dallas DS80C320 HSM")

i80c52_device::i80c52_device(const machine_config &mconfig, device_type type, const char *tag, device_t *owner, u32 clock, int program_width)
	: i8052_device(mconfig, type, tag, owner, clock, program_width)
{
	m_has_pd = true;
}

i80c52_device::i80c52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i80c52_device(mconfig, I80C52, tag, owner, clock, 13)
{
}

i80c32_device::i80c32_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i80c52_device(mconfig, I80C32, tag, owner, clock, 0)
{
}


i87c52_device::i87c52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i80c52_device(mconfig, I87C52, tag, owner, clock, 13)
{
}

i87c51fa_device::i87c51fa_device(const machine_config &mconfig, device_type type, const char *tag, device_t *owner, u32 clock, int program_width)
	: i80c52_device(mconfig, type, tag, owner, clock, program_width)
{
}

i87c51fa_device::i87c51fa_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i87c51fa_device(mconfig, I87C51FA, tag, owner, clock, 13)
{
}

i80c51gb_device::i80c51gb_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i87c51fa_device(mconfig, I80C51GB, tag, owner, clock, 0)
{
}

at89c52_device::at89c52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i80c52_device(mconfig, AT89C52, tag, owner, clock, 13)
{
}

at89s52_device::at89s52_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i80c52_device(mconfig, AT89S52, tag, owner, clock, 13)
{
}

ds80c320_device::ds80c320_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: i80c52_device(mconfig, DS80C320, tag, owner, clock, 0)
	, device_serial_interface(mconfig, *this)
{
	m_num_interrupts = 8;
}

void i80c52_device::device_start()
{
	i8052_device::device_start();
	save_item(NAME(m_saddr));
	save_item(NAME(m_saden));
}

void i80c52_device::device_reset()
{
	i8052_device::device_reset();
	m_saddr = 0;
	m_saden = 0;
}

void i80c52_device::sfr_map(address_map &map)
{
	i8052_device::sfr_map(map);
	map(0xa9, 0xa9).rw(FUNC(i80c52_device::saddr_r), FUNC(i80c52_device::saddr_w));
	map(0xb7, 0xb7).rw(FUNC(i80c52_device::iph_r  ), FUNC(i80c52_device::iph_w  ));
	map(0xb9, 0xb9).rw(FUNC(i80c52_device::saden_r), FUNC(i80c52_device::saden_w));

/* Philips 80C52 */
/* ============= */
/* Reduced EMI Mode
 * The AO bit (AUXR.0) in the AUXR register when set disables the
 * ALE output.
 */
	map(0x8e, 0x8e); // AUXR

/* The dual DPTR structure (see Figure 12) is a way by which the
 * 80C52/54/58 will specify the address of an external data memory
 * location. There are two 16-bit DPTR registers that address the
 * external memory, and a single bit called DPS = AUXR1/bit0 that
 * allows the program code to switch between them.
 */
	map(0xa2, 0xa2); // AUXR1
}

bool i80c52_device::manage_idle_on_interrupt(u16 ints)
{
	// only the external interrupts (INT0 and INT1) terminate power-down mode
	if (BIT(m_pcon, PCON_PD))
	{
		if (!BIT(ints, 0) && !BIT(ints, 2))
			return true;
		set_pd(0);
	}

	// any interrupt terminates idle mode
	set_idl(0);
	return false;
}

u8 i80c52_device::iph_r()
{
	return m_iph;
}

void i80c52_device::iph_w(u8 data)
{
	m_iph = data;
	update_irq_prio();
}

u8 i80c52_device::saddr_r()
{
	return m_saddr;
}

void i80c52_device::saddr_w(u8 data)
{
	m_saddr = data;
}

u8 i80c52_device::saden_r()
{
	return m_saden;
}

void i80c52_device::saden_w(u8 data)
{
	m_saden = data;
}

std::unique_ptr<util::disasm_interface> i80c52_device::create_disassembler()
{
	return std::make_unique<i80c52_disassembler>();
}

std::unique_ptr<util::disasm_interface> i87c51fa_device::create_disassembler()
{
	return std::make_unique<i8xc51fx_disassembler>();
}

std::unique_ptr<util::disasm_interface> i80c51gb_device::create_disassembler()
{
	return std::make_unique<i8xc51gb_disassembler>();
}

std::unique_ptr<util::disasm_interface> ds80c320_device::create_disassembler()
{
	return std::make_unique<ds80c320_disassembler>();
}


/*
    Dallas DS80C320

    An 80C52 with four clocks per machine cycle and a second serial port.  The
    timers run at a twelfth of the clock by default, or at a quarter of it if
    selected in CKCON.

    TODO:
    - second serial port: only mode 1 reception is emulated, without RB8 and
      SM2, transmission completes at once without driving TXD1 and SMOD_1 is
      taken as 0
    - second serial port: the baud rate assumes that timer 1 is running in
      auto-reload mode, without checking TCON and TMOD
    - second data pointer, external interrupts 2-5, watchdog, power-fail
    - timed access (TA), T2MOD, STATUS, SADDR1 and SADEN1
    - framing error detection (SMOD0)
    - ring oscillator and band-gap selection (EXIF)
*/

void ds80c320_device::device_start()
{
	i80c52_device::device_start();

	m_ckcon = 0;
	m_scon1 = 0;
	m_sbuf1 = 0;
	m_timer_divider = 0;
	m_serial1_divider = 0;

	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_1);

	save_item(NAME(m_ckcon));
	save_item(NAME(m_scon1));
	save_item(NAME(m_sbuf1));
	save_item(NAME(m_timer_divider));
	save_item(NAME(m_serial1_divider));
}

void ds80c320_device::device_reset()
{
	i80c52_device::device_reset();

	m_ckcon = 0x01;
	m_scon1 = 0;
	m_timer_divider = 0;
	m_serial1_divider = 0;
	receive_register_reset();
	set_rcv_rate(attotime::never);
}

void ds80c320_device::sfr_map(address_map &map)
{
	i80c52_device::sfr_map(map);
	map(0x8d, 0x8d).w(FUNC(ds80c320_device::ds80c320_th1_w));
	map(0x8e, 0x8e).rw(FUNC(ds80c320_device::ckcon_r), FUNC(ds80c320_device::ckcon_w));
	map(0xb7, 0xb7).unmaprw(); // no IPH
	map(0xb8, 0xb8).w(FUNC(ds80c320_device::ds80c320_ip_w));
	map(0xc0, 0xc0).rw(FUNC(ds80c320_device::scon1_r), FUNC(ds80c320_device::scon1_w));
	map(0xc1, 0xc1).rw(FUNC(ds80c320_device::sbuf1_r), FUNC(ds80c320_device::sbuf1_w));
}

u8 ds80c320_device::ckcon_r()
{
	return m_ckcon;
}

void ds80c320_device::ckcon_w(u8 data)
{
	m_ckcon = data;
	update_serial1_rate();
}

void ds80c320_device::ds80c320_th1_w(u8 data)
{
	th1_w(data);
	update_serial1_rate();
}

void ds80c320_device::ds80c320_ip_w(u8 data)
{
	ip_w(data);

	// PS1 is bit 6, but the interrupt uses vector 0x3b
	m_irq_prio[7] = BIT(data, 6);
}

u8 ds80c320_device::scon1_r()
{
	return m_scon1;
}

void ds80c320_device::scon1_w(u8 data)
{
	m_scon1 = data;
	update_serial1_rate();
}

u8 ds80c320_device::sbuf1_r()
{
	return m_sbuf1;
}

void ds80c320_device::sbuf1_w(u8 data)
{
	// transmission is not emulated: just complete at once
	set_bit<SCON_TI>(m_scon1, 1);
}

void ds80c320_device::update_serial1_rate()
{
	// assumes that timer 1 is in auto-reload mode and running from the clock
	u32 const divider = BIT(m_scon1, SCON_REN) ? ((BIT(m_ckcon, CKCON_T1M) ? 4 : 12) * 32 * (0x100 - m_th1)) : 0;
	if (divider != m_serial1_divider)
	{
		m_serial1_divider = divider;
		receive_register_reset();
		set_rcv_rate(clock(), divider);
	}
}

void ds80c320_device::rcv_complete()
{
	receive_register_extract();

	// a byte received while the previous one is still unread is lost
	if (!BIT(m_scon1, SCON_RI))
	{
		m_sbuf1 = get_received_char();
		set_bit<SCON_RI>(m_scon1, 1);
	}
}

void ds80c320_device::irqs_complete_and_mask(u16 &ints, u16 int_mask)
{
	// second serial port, vector 0x3b
	if (BIT(m_scon1, SCON_RI) || BIT(m_scon1, SCON_TI))
		ints |= 1 << 7;
	i80c52_device::irqs_complete_and_mask(ints, int_mask);
}

u16 ds80c320_device::interrupt_mask()
{
	// bit 6 of IE is ES1, bit 7 is the global enable
	return BIT(m_ie, IE_A) ? ((m_ie & 0x3f) | (BIT(m_ie, 6) << 7)) : 0;
}

void ds80c320_device::interrupt_taken()
{
	// same as LCALL
	m_inst_cycles += 4;
}

void ds80c320_device::prepare_instruction(u8 op)
{
	// MOVX is listed without the stretch cycles
	static constexpr u8 INSTRUCTION_CYCLES[256] =
	{
		1, 3, 4, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		4, 3, 4, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		4, 3, 4, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		4, 3, 4, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		3, 3, 2, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		3, 3, 2, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		3, 3, 2, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		3, 3, 2, 3, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
		3, 3, 2, 3, 5, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
		3, 3, 2, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		2, 3, 2, 3, 5, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
		2, 3, 2, 1, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
		2, 3, 2, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		2, 3, 2, 1, 1, 4, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3,
		2, 3, 2, 2, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		2, 3, 2, 2, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
	};

	m_inst_cycles += INSTRUCTION_CYCLES[op];

	// MOVX A,@DPTR; MOVX A,@Ri; MOVX @DPTR,A; MOVX @Ri,A
	if ((op & 0xef) == 0xe0 || (op & 0xee) == 0xe2)
		m_inst_cycles += BIT(m_ckcon, CKCON_MD, 3);
}

void ds80c320_device::update_peripherals()
{
	if (++m_timer_divider >= 3)
		m_timer_divider = 0;
	int const div12 = m_timer_divider ? 0 : 1;

	// inputs are counted regardless of the selected clock
	update_timer_t0(BIT(m_ckcon, CKCON_T0M) ? 1 : div12);
	update_timer_t1(BIT(m_ckcon, CKCON_T1M) ? 1 : div12);

	// as a baud rate generator timer 2 always runs at half the clock
	bool const baud = BIT(m_t2con, T2CON_RCLK) || BIT(m_t2con, T2CON_TCLK);
	update_timer_t2(baud ? 2 : BIT(m_ckcon, CKCON_T2M) ? 1 : div12);

	if (div12)
		transmit_receive(0);
}

void ds80c320_device::update_timer_t2(int cycles)
{
	if (BIT(m_t2con, T2CON_TR2) && !BIT(m_t2con, T2CON_CT2))
		increment_timer_t2(cycles);
}
