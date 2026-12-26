// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Smith Corona PWP 5500 personal word processor (CRT version, "ML6-CRT")

    Main board:
      Dallas DS80C320
      Intel P8052AH-1022 "788586" (printer mechanism and keyboard,
      internal mask ROM not dumped)
      Hitachi HD6845SP
      Hyundai HY6264ALP-70 (8Kx8 SRAM, video memory)
      Samsung KM658128ALG-10 (128Kx8 pseudo-SRAM)
      SMC FDC37C65CLJP with 16 MHz crystal
      M27C2001 788664 (program) and 788589 (data)
      27C512 788587 (character generator)

    DS80C320 port usage, as deduced from the firmware:
      P1.0   out  pseudo-SRAM A16
      P1.1   in   CRTC display enable (also T2EX)
      P1.3   out  FDC terminal count
      P1.4-6 out  program bank (upper 32K) / data ROM bank
      P3.0-1      serial link to the 8052 (mode 2, ninth bit is even parity)
      P3.3   in   FDC interrupt request
      P3.4   out  low: MOVX accesses the CRTC and video RAM
      P3.5   out  low: MOVX reads the data ROM

    The second serial port of the DS80C320 receives a Microsoft compatible
    mouse at 1200 baud.  The firmware loads timer 1 with 0xe6, which requires a
    12 MHz clock; timer 0 is then an exact 5 ms tick.

    The 8052 is simulated: it acknowledges every byte sent by the main CPU
    and reports all of its sensors as idle.  It also switches the mouse on.

    TODO:
    - a few keys are still unidentified
    - printer mechanism
    - move the DS80C320 additions to the CPU core, and complete them
    - attribute bits other than the character generator page
    - CRTC clock is unverified
    - beeper

***************************************************************************/

#include "emu.h"

#include "bus/rs232/hlemouse.h"
#include "bus/rs232/rs232.h"
#include "cpu/mcs51/i80c52.h"
#include "cpu/mcs51/mcs51dasm.h"
#include "imagedev/floppy.h"
#include "machine/upd765.h"
#include "video/mc6845.h"

#include "diserial.h"
#include "screen.h"

#define VERBOSE (0)
#include "logmacro.h"


namespace {

//**************************************************************************
//  DS80C320 WITH SECOND SERIAL PORT
//**************************************************************************

// The CPU core treats the DS80C320 as a plain 80C52.  This adds what the
// firmware relies on: the receiver of the second serial port (mode 1, clocked
// by timer 1) and four clocks per machine cycle, with the timers and the first
// serial port still running at a twelfth of the clock.  Instruction timings are
// those of the 8051, so they are only approximate.
class pwp5500_cpu_device : public i80c52_device, public device_serial_interface
{
public:
	pwp5500_cpu_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u64 execute_clocks_to_cycles(u64 clocks) const noexcept override { return (clocks + 4 - 1) / 4; }
	virtual u64 execute_cycles_to_clocks(u64 cycles) const noexcept override { return cycles * 4; }

	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override { return std::make_unique<ds80c320_disassembler>(); }

	virtual void rcv_complete() override;

	virtual void sfr_map(address_map &map) override ATTR_COLD;
	virtual void irqs_complete_and_mask(u16 &ints, u16 int_mask) override;
	virtual u16 interrupt_mask() override;
	virtual void update_peripherals() override;

private:
	u8 scon1_r() { return m_scon1; }
	void scon1_w(u8 data);
	u8 sbuf1_r() { return m_sbuf1; }
	void sbuf1_w(u8 data);

	u8 m_scon1 = 0;
	u8 m_sbuf1 = 0;
	u8 m_prescaler = 0;
	u32 m_baud_divider = 0;
};

} // anonymous namespace

DEFINE_DEVICE_TYPE_PRIVATE(PWP5500_CPU, pwp5500_cpu_device, pwp5500_cpu_device, "pwp5500_cpu", "Dallas DS80C320 HSM (PWP 5500)")

namespace {

pwp5500_cpu_device::pwp5500_cpu_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock) :
	i80c52_device(mconfig, PWP5500_CPU, tag, owner, clock, 0),
	device_serial_interface(mconfig, *this)
{
	m_num_interrupts = 8;
}

void pwp5500_cpu_device::device_start()
{
	i80c52_device::device_start();

	set_data_frame(1, 8, PARITY_NONE, STOP_BITS_1);

	save_item(NAME(m_scon1));
	save_item(NAME(m_sbuf1));
	save_item(NAME(m_prescaler));
	save_item(NAME(m_baud_divider));
}

void pwp5500_cpu_device::device_reset()
{
	i80c52_device::device_reset();

	m_scon1 = 0;
	m_prescaler = 0;
	m_baud_divider = 0;
	receive_register_reset();
	set_rcv_rate(attotime::never);
}

void pwp5500_cpu_device::sfr_map(address_map &map)
{
	i80c52_device::sfr_map(map);
	map(0xc0, 0xc0).rw(FUNC(pwp5500_cpu_device::scon1_r), FUNC(pwp5500_cpu_device::scon1_w));
	map(0xc1, 0xc1).rw(FUNC(pwp5500_cpu_device::sbuf1_r), FUNC(pwp5500_cpu_device::sbuf1_w));
}

void pwp5500_cpu_device::scon1_w(u8 data)
{
	m_scon1 = data;

	// REN enables the receiver; timer 1 is in auto-reload mode, SMOD_1 is 0
	u32 const divider = BIT(data, 4) ? (12 * 32 * (0x100 - th1_r())) : 0;
	if (divider != m_baud_divider)
	{
		m_baud_divider = divider;
		receive_register_reset();
		set_rcv_rate(clock(), divider);
	}
}

void pwp5500_cpu_device::sbuf1_w(u8 data)
{
	// the transmitter is not connected: just complete at once
	m_scon1 |= 0x02;
}

void pwp5500_cpu_device::rcv_complete()
{
	receive_register_extract();

	// a byte received while the previous one is still unread is lost
	if (!BIT(m_scon1, 0))
	{
		m_sbuf1 = get_received_char();
		m_scon1 |= 0x01;
	}
}

void pwp5500_cpu_device::irqs_complete_and_mask(u16 &ints, u16 int_mask)
{
	// vector 0x3b
	if (m_scon1 & 0x03)
		ints |= 1 << 7;
	i80c52_device::irqs_complete_and_mask(ints, int_mask);
}

u16 pwp5500_cpu_device::interrupt_mask()
{
	// bit 6 of IE is ES1, bit 7 is the global enable
	return BIT(m_ie, 7) ? ((m_ie & 0x3f) | (BIT(m_ie, 6) << 7)) : 0;
}

void pwp5500_cpu_device::update_peripherals()
{
	if (++m_prescaler >= 3)
	{
		m_prescaler = 0;
		i80c52_device::update_peripherals();
	}
}


//**************************************************************************
//  DRIVER STATE
//**************************************************************************

// quiet time on the serial link around the keys sent by the 8052
constexpr attotime LINK_GAP = attotime::from_msec(5);

// pause between bytes: the main CPU may have interrupts disabled when the first
// byte of a reply arrives, and must read it before the second one is complete
constexpr attotime BYTE_GAP = attotime::from_usec(500);

// start, 8 data bits, parity, stop and some idle time
constexpr int FRAME_BITS = 13;

class pwp5500_state : public driver_device
{
public:
	pwp5500_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_crtc(*this, "crtc"),
		m_fdc(*this, "fdc"),
		m_mouse(*this, "mouseport"), // "mouse" would clash with the MAME option
		m_keys(*this, "KEY%u", 0U),
		m_switch(*this, "SWITCH"),
		m_program(*this, "maincpu"),
		m_data(*this, "data"),
		m_chargen(*this, "chargen"),
		m_rombank(*this, "rombank"),
		m_ram(*this, "ram", 0x20000, ENDIANNESS_LITTLE),
		m_vram(*this, "vram", 0x2000, ENDIANNESS_LITTLE)
	{ }

	void pwp5500(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	required_device<pwp5500_cpu_device> m_maincpu;
	required_device<hd6845s_device> m_crtc;
	required_device<wd37c65c_device> m_fdc;
	required_device<rs232_port_device> m_mouse;
	required_ioport_array<4> m_keys;
	required_ioport m_switch;
	required_region_ptr<u8> m_program;
	required_region_ptr<u8> m_data;
	required_region_ptr<u8> m_chargen;
	required_memory_bank m_rombank;
	memory_share_creator<u8> m_ram;
	memory_share_creator<u8> m_vram;

	u8 m_p1 = 0xff;
	u8 m_p3 = 0xff;
	int m_de = 0;
	int m_fdc_irq = 0; // interrupt held until the result is read

	// serial link with the 8052
	emu_timer *m_rx_timer = nullptr; // main CPU -> 8052
	emu_timer *m_tx_timer = nullptr; // 8052 -> main CPU
	emu_timer *m_ready_timer = nullptr;
	int m_txd = 1;                   // main CPU transmit line
	u16 m_rx_shift = 0;
	u8 m_rx_bits = 0;
	u8 m_tx_queue[16]{};
	u8 m_tx_head = 0;
	u8 m_tx_tail = 0;
	u16 m_tx_frame = 0;       // frame on the main CPU receive line, 0 if idle
	attotime m_tx_start;      // when the CPU noticed the start bit
	u8 m_history[3]{}; // last bytes received, oldest first
	emu_timer *m_key_timer = nullptr;
	u16 m_key_state[4]{};
	u16 m_key_ignored[4]{};
	bool m_mcu_ready = false;
	u8 m_key_queue[32]{};
	u8 m_key_head = 0;
	u8 m_key_tail = 0;
	attotime m_link_time; // last command byte received or key sent
	attotime m_key_time;  // last key sent

	void program_map(address_map &map) ATTR_COLD;
	void data_map(address_map &map) ATTR_COLD;

	u8 xdata_r(offs_t offset);
	void xdata_w(offs_t offset, u8 data);
	u8 p1_r();
	void p1_w(u8 data);
	u8 p3_r();
	void p3_w(u8 data);
	void de_w(int state);
	void fdc_irq_w(int state);

	attotime bit_time() const;
	int rxd();
	TIMER_CALLBACK_MEMBER(rx_bit);
	TIMER_CALLBACK_MEMBER(tx_byte);
	TIMER_CALLBACK_MEMBER(mcu_ready);
	TIMER_CALLBACK_MEMBER(scan_keys);
	void mcu_receive(u8 data);
	void mcu_send(u8 data);

	MC6845_UPDATE_ROW(update_row);
};


//**************************************************************************
//  ADDRESS MAPS
//**************************************************************************

void pwp5500_state::program_map(address_map &map)
{
	map(0x0000, 0x7fff).rom().region("maincpu", 0);
	map(0x8000, 0xffff).bankr(m_rombank);
}

void pwp5500_state::data_map(address_map &map)
{
	map(0x0000, 0xffff).rw(FUNC(pwp5500_state::xdata_r), FUNC(pwp5500_state::xdata_w));
}

u8 pwp5500_state::xdata_r(offs_t offset)
{
	if (!BIT(m_p3, 5))
		return m_data[(BIT(m_p1, 4, 3) << 15) | (offset & 0x7fff)];

	if (!BIT(m_p3, 4))
	{
		if (offset & 0x8000)
			return m_vram[offset & 0x1fff];
		return BIT(offset, 0) ? m_crtc->register_r() : 0xff;
	}

	switch (offset)
	{
	case 0xfc07: return m_fdc->dir_r();
	case 0xfc0c: return m_fdc->msr_r();
	case 0xfc0d:
		if (!machine().side_effects_disabled())
			m_fdc_irq = 0;
		return m_fdc->fifo_r();
	}

	return m_ram[(BIT(m_p1, 0) << 16) | offset];
}

void pwp5500_state::xdata_w(offs_t offset, u8 data)
{
	if (!BIT(m_p3, 4))
	{
		if (offset & 0x8000)
			m_vram[offset & 0x1fff] = data;
		else if (BIT(offset, 0))
			m_crtc->register_w(data);
		else
			m_crtc->address_w(data);
		return;
	}

	switch (offset)
	{
	case 0xfc07: m_fdc->ccr_w(data); break;
	case 0xfc0a:
		if (!BIT(data, 2))
			m_fdc_irq = 0;
		m_fdc->dor_w(data);
		break;
	case 0xfc0d: m_fdc->fifo_w(data); break;
	default:     m_ram[(BIT(m_p1, 0) << 16) | offset] = data; break;
	}
}


//**************************************************************************
//  PORTS
//**************************************************************************

u8 pwp5500_state::p1_r()
{
	return 0xfd | (m_de << 1);
}

void pwp5500_state::p1_w(u8 data)
{
	m_p1 = data;
	m_rombank->set_entry(BIT(data, 4, 3));
	m_fdc->tc_w(BIT(data, 3));
}

u8 pwp5500_state::p3_r()
{
	return 0xf6 | ((m_fdc->get_irq() || m_fdc_irq) << 3) | rxd();
}

void pwp5500_state::p3_w(u8 data)
{
	m_p3 = data;

	int const txd = BIT(data, 1);
	if (m_txd && !txd && m_rx_timer->expire().is_never())
	{
		// start bit: sample in the middle of the following bits
		m_rx_bits = 0;
		m_rx_shift = 0;
		m_rx_timer->adjust(bit_time() * 3 / 2);
	}
	m_txd = txd;
}

void pwp5500_state::de_w(int state)
{
	m_de = state;
	m_maincpu->set_input_line(MCS51_T2EX_LINE, state ? CLEAR_LINE : ASSERT_LINE);
}


void pwp5500_state::fdc_irq_w(int state)
{
	// the uPD765 core drops the interrupt on any FIFO write, but the firmware
	// sends a Specify command before waiting for the one that follows a reset
	if (state)
		m_fdc_irq = 1;
}


//**************************************************************************
//  8052 SIMULATION
//**************************************************************************

attotime pwp5500_state::bit_time() const
{
	// mode 2 with SMOD = 0
	return attotime::from_ticks(64, m_maincpu->unscaled_clock());
}

TIMER_CALLBACK_MEMBER(pwp5500_state::rx_bit)
{
	if (m_rx_bits < 9)
	{
		m_rx_shift |= m_txd << m_rx_bits++;
		m_rx_timer->adjust(bit_time());
	}
	else
	{
		mcu_receive(m_rx_shift & 0xff);
	}
}

int pwp5500_state::rxd()
{
	if (!m_tx_frame)
		return 1;

	// The CPU core only samples the line about five times per bit at this rate
	// and can notice a start bit late enough to misread the frame, which hangs
	// the firmware.  Time the frame from the first sample that sees it.
	if (m_tx_start.is_never())
	{
		if (machine().side_effects_disabled())
			return 1;
		m_tx_start = machine().time();
		m_tx_timer->adjust(bit_time() * FRAME_BITS + BYTE_GAP);
	}

	int const bit = (machine().time() - m_tx_start).as_ticks(m_maincpu->unscaled_clock()) / 64;
	return (bit < FRAME_BITS) ? BIT(m_tx_frame, bit) : 1;
}

TIMER_CALLBACK_MEMBER(pwp5500_state::tx_byte)
{
	m_tx_frame = 0;
	if (m_tx_head == m_tx_tail)
		return;

	u8 const data = m_tx_queue[m_tx_tail++ & 0x0f];
	u8 parity = data ^ (data >> 4);
	parity ^= parity >> 2;
	parity ^= parity >> 1;

	m_tx_frame = 0x1c00 | (BIT(parity, 0) << 9) | (u16(data) << 1);
	m_tx_start = attotime::never;
}

TIMER_CALLBACK_MEMBER(pwp5500_state::mcu_ready)
{
	// the main CPU waits for an unsolicited byte after power on
	mcu_send(0x01);
	m_mcu_ready = true;
}

TIMER_CALLBACK_MEMBER(pwp5500_state::scan_keys)
{
	// make codes are 0x80 | key, break codes have bit 6 set as well
	for (int row = 0; row < 4; row++)
	{
		u16 const held = m_keys[row]->read();

		// keys already down before the 8052 is ready, such as the one that
		// dismissed a warning screen, are not reported until pressed again
		if (!m_mcu_ready)
			m_key_ignored[row] = held;
		else
			m_key_ignored[row] &= held;

		u16 const state = held & ~m_key_ignored[row];
		u16 const changed = state ^ m_key_state[row];
		m_key_state[row] = state;

		for (int bit = 0; bit < 16; bit++)
			if (BIT(changed, bit))
				m_key_queue[m_key_head++ & 0x1f] = (BIT(state, bit) ? 0x80 : 0xc0) | (row << 4) | bit;
	}

	// The main CPU handles one unsolicited byte at a time, with interrupts
	// disabled: if a key arrives just before a two byte reply, the second
	// byte is lost and the firmware waits for it forever.  Keys are only sent
	// when the link has been quiet for a while.
	attotime const now = machine().time();
	// no keys in the middle of a query, but do not wait for ever for its end
	bool const mid_query = (m_history[2] == 0x3e || m_history[2] == 0x08 || (m_history[1] == 0x08 && m_history[2] == 0x33))
			&& (now - m_link_time) < attotime::from_msec(50);
	if (m_key_head != m_key_tail && !mid_query && !m_tx_frame && m_tx_timer->expire().is_never()
			&& m_rx_timer->expire().is_never() && (now - m_link_time) >= LINK_GAP)
	{
		mcu_send(m_key_queue[m_key_tail++ & 0x1f]);
		m_link_time = m_key_time = now;
	}
}

void pwp5500_state::mcu_send(u8 data)
{
	m_tx_queue[m_tx_head++ & 0x0f] = data;
	if (!m_tx_frame && m_tx_timer->expire().is_never())
	{
		// leave the main CPU time to process a key before replying
		attotime const now = machine().time();
		attotime delay = bit_time() * 8;
		if (!(data & 0x80) && (m_key_time + LINK_GAP) > now)
			delay = std::max(delay, m_key_time + LINK_GAP - now);
		m_tx_timer->adjust(delay);
	}
}

void pwp5500_state::mcu_receive(u8 data)
{
	LOG("command byte %02x\n", data);
	m_link_time = machine().time();

	// Replies: bit 6 = send again, bit 1 = a data byte follows.
	// "08 33 xx" reads the power on status, "3E 40" and "3E 44" the sensors.
	// Commands have no framing, so queries are recognised from the last bytes
	// received: counting bytes would lose step on a parameter such as 08.
	m_history[0] = m_history[1];
	m_history[1] = m_history[2];
	m_history[2] = data;

	// AE and EE clear and set bits of an output port, bit 7 powers the mouse
	if (m_history[1] == 0xae && data == 0x7f)
		m_mouse->write_rts(1);
	else if (m_history[1] == 0xee && data == 0x80)
		m_mouse->write_rts(0);

	int reply = -1;
	if (m_history[0] == 0x08 && m_history[1] == 0x33)
		reply = 0x00;
	else if (m_history[1] == 0x3e && m_history[2] == 0x40)
		reply = 0x01;
	else if (m_history[1] == 0x3e && m_history[2] == 0x44)
		reply = 0x40 | m_switch->read();

	if (reply >= 0)
	{
		mcu_send(0x02);
		mcu_send(reply);
		std::fill(std::begin(m_history), std::end(m_history), 0);
	}
	else
	{
		mcu_send(0x01);
	}
}


//**************************************************************************
//  INPUT PORTS
//**************************************************************************

static INPUT_PORTS_START( pwp5500 )
	PORT_START("KEY0")
	PORT_BIT( 0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Menu") PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC))
	PORT_BIT( 0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT( 0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('@')
	PORT_BIT( 0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT( 0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR(0x00a2)
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Tab") PORT_CODE(KEYCODE_TAB) PORT_CHAR(9)
	PORT_BIT( 0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_Q) PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT( 0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_W) PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT( 0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_E) PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_R) PORT_CHAR('r') PORT_CHAR('R')
	PORT_BIT( 0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_T) PORT_CHAR('t') PORT_CHAR('T')
	PORT_BIT( 0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_Y) PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("KEY1")
	PORT_BIT( 0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Shift Lock") PORT_CODE(KEYCODE_CAPSLOCK) PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK))
	PORT_BIT( 0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_A) PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT( 0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_S) PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT( 0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_D) PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_F) PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_G) PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT( 0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_H) PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Left Shift") PORT_CODE(KEYCODE_LSHIFT) PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT( 0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_Z) PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT( 0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_X) PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT( 0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_C) PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_V) PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT( 0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_B) PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT( 0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_N) PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("KEY2")
	PORT_BIT( 0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('&')
	PORT_BIT( 0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('*')
	PORT_BIT( 0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR('(')
	PORT_BIT( 0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_0) PORT_CHAR('0') PORT_CHAR(')')
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('_')
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_EQUALS) PORT_CHAR('=') PORT_CHAR('+')
	PORT_BIT( 0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Backspace") PORT_CODE(KEYCODE_BACKSPACE) PORT_CHAR(8)
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_RIGHT) PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT( 0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_U) PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT( 0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_I) PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT( 0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_O) PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT( 0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_P) PORT_CHAR('p') PORT_CHAR('P')
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR(0x00bd) PORT_CHAR(0x00bc)
	PORT_BIT( 0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Return") PORT_CODE(KEYCODE_ENTER) PORT_CHAR(13)
	PORT_BIT( 0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_J) PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_LEFT) PORT_CHAR(UCHAR_MAMEKEY(LEFT))

	PORT_START("KEY3")
	PORT_BIT( 0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_K) PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT( 0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_L) PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT( 0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_COLON) PORT_CHAR(';') PORT_CHAR(':')
	PORT_BIT( 0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_QUOTE) PORT_CHAR('\'') PORT_CHAR('"')
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_M) PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',')
	PORT_BIT( 0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_STOP) PORT_CHAR('.')
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_UP) PORT_CHAR(UCHAR_MAMEKEY(UP))
	PORT_BIT( 0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Right Shift") PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT( 0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_SLASH) PORT_CHAR('/') PORT_CHAR('?')
	PORT_BIT( 0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Code") PORT_CODE(KEYCODE_LCONTROL) PORT_CHAR(UCHAR_MAMEKEY(LCONTROL))
	PORT_BIT( 0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Margin (?)") PORT_CODE(KEYCODE_F1) PORT_CHAR(UCHAR_MAMEKEY(F1))
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Space") PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ')
	PORT_BIT( 0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Key 3D") PORT_CODE(KEYCODE_F2) PORT_CHAR(UCHAR_MAMEKEY(F2))
	PORT_BIT( 0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_NAME("Key 3E") PORT_CODE(KEYCODE_DEL) PORT_CHAR(UCHAR_MAMEKEY(DEL))
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD ) PORT_CODE(KEYCODE_DOWN) PORT_CHAR(UCHAR_MAMEKEY(DOWN))

	PORT_START("SWITCH")
	PORT_CONFNAME( 0x04, 0x04, "Type switch" )
	PORT_CONFSETTING(    0x00, "On (typewriter)" )
	PORT_CONFSETTING(    0x04, "Off (word processor)" )
INPUT_PORTS_END


//**************************************************************************
//  VIDEO
//**************************************************************************

MC6845_UPDATE_ROW(pwp5500_state::update_row)
{
	u32 *p = &bitmap.pix(y);

	for (int x = 0; x < x_count; x++)
	{
		u16 const address = (ma + x) & 0x7ff;
		u8 const code = m_vram[address];
		u8 const attr = m_vram[0x800 | address];
		u8 gfx = m_chargen[((attr & 0x0f) << 12) | (code << 4) | (ra & 0x0f)];

		if (x == cursor_x)
			gfx ^= 0xff;

		for (int i = 7; i >= 0; i--)
			*p++ = BIT(gfx, i) ? rgb_t::black() : rgb_t::white();
	}
}


//**************************************************************************
//  MACHINE
//**************************************************************************

void pwp5500_state::machine_start()
{
	m_rombank->configure_entries(0, 8, &m_program[0], 0x8000);

	m_rx_timer = timer_alloc(FUNC(pwp5500_state::rx_bit), this);
	m_tx_timer = timer_alloc(FUNC(pwp5500_state::tx_byte), this);
	m_ready_timer = timer_alloc(FUNC(pwp5500_state::mcu_ready), this);

	save_item(NAME(m_p1));
	save_item(NAME(m_p3));
	save_item(NAME(m_de));
	save_item(NAME(m_fdc_irq));
	save_item(NAME(m_txd));
	save_item(NAME(m_rx_shift));
	save_item(NAME(m_rx_bits));
	save_item(NAME(m_tx_queue));
	save_item(NAME(m_tx_head));
	save_item(NAME(m_tx_tail));
	save_item(NAME(m_tx_frame));
	save_item(NAME(m_tx_start));
	save_item(NAME(m_history));
	save_item(NAME(m_key_state));
	save_item(NAME(m_key_ignored));
	save_item(NAME(m_mcu_ready));
	save_item(NAME(m_key_queue));
	save_item(NAME(m_key_head));
	save_item(NAME(m_key_tail));
	save_item(NAME(m_link_time));
	save_item(NAME(m_key_time));

	m_key_timer = timer_alloc(FUNC(pwp5500_state::scan_keys), this);
	m_key_timer->adjust(attotime::from_hz(200), 0, attotime::from_hz(200));
}

void pwp5500_state::machine_reset()
{
	m_p1 = 0xff;
	m_p3 = 0xff;
	m_fdc_irq = 0;
	m_txd = 1;
	m_tx_head = m_tx_tail = 0;
	m_tx_frame = 0;
	std::fill(std::begin(m_history), std::end(m_history), 0);
	m_mcu_ready = false;
	m_key_head = m_key_tail = 0;
	m_link_time = m_key_time = attotime::zero;
	std::fill(std::begin(m_key_state), std::end(m_key_state), 0);
	m_rx_timer->adjust(attotime::never);
	m_tx_timer->adjust(attotime::never);
	m_ready_timer->adjust(attotime::from_seconds(1));
	m_rombank->set_entry(7);
	m_mouse->write_dtr(0);
	m_mouse->write_rts(1);
}

static void mouse_devices(device_slot_interface &device)
{
	device.option_add("msmouse", MSFT_HLE_SERIAL_MOUSE);
}

void pwp5500_state::pwp5500(machine_config &config)
{
	PWP5500_CPU(config, m_maincpu, XTAL(12'000'000)); // DS80C320, clock deduced from the baud rate
	m_maincpu->set_addrmap(AS_PROGRAM, &pwp5500_state::program_map);
	m_maincpu->set_addrmap(AS_DATA, &pwp5500_state::data_map);
	m_maincpu->port_in_cb<1>().set(FUNC(pwp5500_state::p1_r));
	m_maincpu->port_out_cb<1>().set(FUNC(pwp5500_state::p1_w));
	m_maincpu->port_in_cb<3>().set(FUNC(pwp5500_state::p3_r));
	m_maincpu->port_out_cb<3>().set(FUNC(pwp5500_state::p3_w));

	RS232_PORT(config, m_mouse, mouse_devices, "msmouse");
	m_mouse->rxd_handler().set(m_maincpu, FUNC(pwp5500_cpu_device::rx_w));

	screen_device &screen(SCREEN(config, "screen")); // paper white monitor
	screen.set_raw(XTAL(18'000'000), 103 * 8, 0, 80 * 8, 365, 0, 24 * 14); // unverified
	screen.set_screen_update("crtc", FUNC(hd6845s_device::screen_update));

	HD6845S(config, m_crtc, XTAL(18'000'000) / 8); // unverified
	m_crtc->set_screen("screen");
	m_crtc->set_show_border_area(false);
	m_crtc->set_char_width(8);
	m_crtc->set_update_row_callback(FUNC(pwp5500_state::update_row));
	m_crtc->out_de_callback().set(FUNC(pwp5500_state::de_w));

	WD37C65C(config, m_fdc, XTAL(16'000'000));
	m_fdc->intrq_wr_callback().set(FUNC(pwp5500_state::fdc_irq_w));
	FLOPPY_CONNECTOR(config, "fdc:0", "35hd", FLOPPY_35_HD, true, floppy_image_device::default_pc_floppy_formats);
}


//**************************************************************************
//  ROM DEFINITIONS
//**************************************************************************

ROM_START( pwp5500 )
	ROM_REGION(0x40000, "maincpu", 0)
	ROM_LOAD("788664_u12.bin", 0x00000, 0x40000, CRC(025f480b) SHA1(dee0d93397cc3371e6551bdc9f22a3c955d78bdf))

	ROM_REGION(0x40000, "data", 0)
	ROM_LOAD("788589_u13.bin", 0x00000, 0x40000, CRC(37f0cdc0) SHA1(6cf8ca33ee59d25112b7745c14cbc844f98da8b4))

	ROM_REGION(0x10000, "chargen", 0)
	ROM_LOAD("788587_u33.bin", 0x00000, 0x10000, CRC(3b4887ad) SHA1(69adca8418738730473170bc4f36f668f6c652d6))

	ROM_REGION(0x2000, "mcu", 0)
	ROM_LOAD("788586.u3", 0x0000, 0x2000, NO_DUMP)
ROM_END

} // anonymous namespace


//    YEAR  NAME     PARENT  COMPAT  MACHINE  INPUT  CLASS          INIT        COMPANY         FULLNAME    FLAGS
COMP( 1995, pwp5500, 0,      0,      pwp5500, pwp5500, pwp5500_state, empty_init, "Smith Corona", "PWP 5500", MACHINE_NOT_WORKING | MACHINE_NO_SOUND )
