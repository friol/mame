// license:BSD-3-Clause
// copyright-holders:Robbbert
/***************************************************************************

    Intel iPDS (Personal Development System)

    17/12/2009 Skeleton driver.

    Hardware (from the base processor board schematic, 164572):
    - 8085A-2 main CPU at 5 MHz, 64K RAM, boot ROM that can be switched off
    - 8085A-2 keyboard/CRT controller at 5 MHz, with 4K RAM and an 8275.
      There is no DMA controller: the 8275 data request interrupts the CPU,
      which then reads a whole row from RAM through a mirror (A15 set) that
      also acknowledges the 8275.
    - The two CPUs talk through the 8255A of the main CPU, in mode 2.
    - 8272 floppy disk controller, 8253, 8259A, 8251A, 8255A (printer)
    - Four iSBX sockets, and a socket for a second processor board

    Notes:
    - The 1982 keyboard/CRT controller ROM (164196) is a bad dump. It fails
      the checksum made by its own code, many bytes have bit 3 low (RET read
      as POP B, CPI as ORI and so on) and its lower half is not code: it is
      most likely a 2K 2716 that was read as a 4K 2732. The 1981 version
      (163775) is good, and is used with both boot ROMs.
    - Disks are 640K: 80 tracks, two sides, 16 MFM sectors of 256 bytes, but
      16 FM sectors of 128 bytes on track 0 side 0. ISIS-PDS and CP/M 2.2 run.
    - External drives can be added with -fdc:1 525qd (also :2 and :3).
    - A write to B0 pulses the ready input of the 8272. This is how a command
      is ended when there is no disk, as the 8272 waits for index pulses.
    - FUNCT-T switches between caps lock and typewriter mode.

    TODO:
    - 8259A, 8251A, printer port, iSBX sockets
    - Optional second processor

****************************************************************************/

#include "emu.h"

#include "cpu/i8085/i8085.h"
#include "imagedev/floppy.h"
#include "machine/i8255.h"
#include "machine/pit8253.h"
#include "machine/timer.h"
#include "machine/upd765.h"
#include "sound/beep.h"
#include "video/i8275.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"


namespace {

class ipds_state : public driver_device
{
public:
	ipds_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_crtcpu(*this, "crtcpu"),
		m_ppi(*this, "ppi"),
		m_pit(*this, "pit"),
		m_fdc(*this, "fdc"),
		m_floppy(*this, "fdc:%u", 0U),
		m_motor_timer(*this, "motor_timer"),
		m_crtc(*this, "crtc"),
		m_screen(*this, "screen"),
		m_palette(*this, "palette"),
		m_beeper(*this, "beeper"),
		m_boot(*this, "boot"),
		m_crt_ram(*this, "crt_ram"),
		m_chargen(*this, "chargen"),
		m_keys(*this, "COL%u", 0U)
	{
	}

	void ipds(machine_config &config);

	DECLARE_INPUT_CHANGED_MEMBER(reset_key);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	required_device<i8085a_cpu_device> m_maincpu;
	required_device<i8085a_cpu_device> m_crtcpu;
	required_device<i8255_device> m_ppi;
	required_device<pit8253_device> m_pit;
	required_device<i8272a_device> m_fdc;
	required_device_array<floppy_connector, 4> m_floppy;
	required_device<timer_device> m_motor_timer;
	required_device<i8275_device> m_crtc;
	required_device<screen_device> m_screen;
	required_device<palette_device> m_palette;
	required_device<beep_device> m_beeper;
	memory_view m_boot;
	required_shared_ptr<uint8_t> m_crt_ram;
	required_region_ptr<uint8_t> m_chargen;
	required_ioport_array<8> m_keys;

	bool m_fdc_request;
	int m_motor;
	uint8_t m_to_crt;
	uint8_t m_from_crt;
	uint8_t m_key_scan;
	uint8_t m_line_pixels[80];
	bool m_hrtc;
	bool m_vrtc;

	void fdc_tc_w(uint8_t data);
	void motor_w(int state);
	TIMER_DEVICE_CALLBACK_MEMBER(motor_retrigger);
	uint8_t ppi_pb_r();
	void ppi_pc_w(uint8_t data);

	uint8_t crt_dma_r(offs_t offset);
	uint8_t crt_from_main_r();
	void crt_to_main_w(uint8_t data);
	uint8_t crt_pb_r();
	uint8_t crt_pc_r();
	void crt_pc_w(uint8_t data);
	I8275_DRAW_CHARACTER_MEMBER(draw_character);

	void main_mem(address_map &map) ATTR_COLD;
	void main_io(address_map &map) ATTR_COLD;
	void crt_mem(address_map &map) ATTR_COLD;
};


/***************************************************************************
    Main CPU
***************************************************************************/

void ipds_state::main_mem(address_map &map)
{
	map(0x0000, 0xffff).ram();
	map(0x0000, 0x7fff).view(m_boot);
	m_boot[0](0x0000, 0x07ff).mirror(0x7800).rom().region("maincpu", 0).nopw();
}

void ipds_state::main_io(address_map &map)
{
	map.global_mask(0xff);
	map.unmap_value_high();
	map(0x80, 0x83).rw(m_pit, FUNC(pit8253_device::read), FUNC(pit8253_device::write));
	map(0xb0, 0xb1).m(m_fdc, FUNC(i8272a_device::map));
	map(0xb0, 0xb0).lw8(NAME([this] (uint8_t data) { m_fdc->ready_pulse_w(); }));
	map(0xc0, 0xc3).rw(m_ppi, FUNC(i8255_device::read), FUNC(i8255_device::write));
	map(0xd0, 0xd0).w(FUNC(ipds_state::fdc_tc_w));
	map(0xf0, 0xf0).lw8(NAME([this] (uint8_t data) { m_boot.disable(); }));
}

void ipds_state::fdc_tc_w(uint8_t data)
{
	m_fdc->tc_w(1);
	m_fdc->tc_w(0);
}

TIMER_DEVICE_CALLBACK_MEMBER(ipds_state::motor_retrigger)
{
	m_pit->write_gate1(0);
	m_pit->write_gate1(1);
}

void ipds_state::motor_w(int state)
{
	m_motor = state;

	for (auto &connector : m_floppy)
	{
		if (floppy_image_device *floppy = connector->get_device())
			floppy->mon_w(state);
	}
}

uint8_t ipds_state::ppi_pb_r()
{
	// no second processor, no iSBX modules
	return 0xf7 | (m_motor << 3);
}

void ipds_state::ppi_pc_w(uint8_t data)
{
	// PC0 requests the disk drives. The 8253 one-shot that keeps the motors
	// on is triggered on every clock during the request, and runs out about
	// two seconds after it.
	bool const request = !BIT(data, 0);
	if (request != m_fdc_request)
	{
		m_fdc_request = request;
		motor_retrigger(*m_motor_timer, 0);
		m_motor_timer->adjust(request ? attotime::from_msec(100) : attotime::never, 0, attotime::from_msec(100));
	}

	// PC1 and PC2 are the iSBX requests to the second processor

	m_maincpu->set_input_line(I8085_RST55_LINE, BIT(data, 3) ? ASSERT_LINE : CLEAR_LINE);

	// polled by the keyboard/CRT controller, which keeps this interrupt masked
	m_crtcpu->set_input_line(I8085_RST55_LINE, BIT(data, 7) ? ASSERT_LINE : CLEAR_LINE);
}


/***************************************************************************
    Keyboard/CRT controller
***************************************************************************/

void ipds_state::crt_mem(address_map &map)
{
	// IO/M is not decoded
	map.unmap_value_high();
	map(0x0000, 0x07ff).mirror(0x0800).rom().region("crtcpu", 0);
	map(0x1000, 0x1fff).ram().share(m_crt_ram);
	map(0x2000, 0x2001).mirror(0x0ffe).rw(m_crtc, FUNC(i8275_device::read), FUNC(i8275_device::write));
	map(0x3000, 0x3003).mirror(0x0ffc).rw("crtppi", FUNC(i8255_device::read), FUNC(i8255_device::write));
	map(0x4000, 0x4000).mirror(0x0fff).w(FUNC(ipds_state::crt_to_main_w));
	map(0x5000, 0x5fff).nopw(); // second processor
	map(0x6000, 0x6000).mirror(0x0fff).r(FUNC(ipds_state::crt_from_main_r));
	map(0x7000, 0x7fff).lr8(NAME([] () -> uint8_t { return 0xff; })); // second processor
	map(0x9000, 0x9fff).r(FUNC(ipds_state::crt_dma_r));
}

uint8_t ipds_state::crt_dma_r(offs_t offset)
{
	uint8_t const data = m_crt_ram[offset];

	if (!machine().side_effects_disabled())
		m_crtc->dack_w(data);

	return data;
}

uint8_t ipds_state::crt_from_main_r()
{
	if (!machine().side_effects_disabled())
	{
		m_ppi->pc6_w(0);
		m_ppi->pc6_w(1);
	}

	return m_to_crt;
}

void ipds_state::crt_to_main_w(uint8_t data)
{
	m_from_crt = data;
	m_ppi->pc4_w(0);
	m_ppi->pc4_w(1);
}

uint8_t ipds_state::crt_pb_r()
{
	uint8_t data = 0;

	for (int i = 0; i < 8; i++)
	{
		if (BIT(m_key_scan, i))
			data |= m_keys[i]->read();
	}

	return data;
}

uint8_t ipds_state::crt_pc_r()
{
	uint8_t data = 0x8f;

	// video output, sampled by the power-on test
	int const x = m_screen->hpos();
	if (!m_vrtc && x < 80 * 7)
		data |= BIT(m_line_pixels[x / 7], 6 - (x % 7)) << 4;

	data |= m_hrtc ? 0x20 : 0x00;
	data |= m_vrtc ? 0x00 : 0x40;

	return data;
}

void ipds_state::crt_pc_w(uint8_t data)
{
	// PC1 interrupts the second processor, PC3 is the diagnostic LED
	m_maincpu->set_input_line(I8085_RST75_LINE, BIT(data, 0) ? ASSERT_LINE : CLEAR_LINE);
	m_beeper->set_state(BIT(~data, 2));
}

I8275_DRAW_CHARACTER_MEMBER(ipds_state::draw_character)
{
	using namespace i8275_attributes;

	uint8_t pixels = m_chargen[(charcode << 4) | linecount] >> 1;

	if (BIT(attrcode, VSP))
		pixels = 0;
	if (BIT(attrcode, LTEN))
		pixels = 0x7f;

	m_line_pixels[x / 7] = pixels;

	if (BIT(attrcode, RVV))
		pixels ^= 0x7f;

	rgb_t const fg = m_palette->pen(BIT(attrcode, HLGT) ? 2 : 1);
	rgb_t const bg = m_palette->pen(0);

	for (int i = 0; i < 7; i++)
		bitmap.pix(y, x + i) = BIT(pixels, 6 - i) ? fg : bg;
}


/***************************************************************************
    Input ports
***************************************************************************/

INPUT_CHANGED_MEMBER(ipds_state::reset_key)
{
	if (newval)
		machine().schedule_soft_reset();
}

static INPUT_PORTS_START( ipds )
	PORT_START("COL0")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_ESC)        PORT_CHAR(UCHAR_MAMEKEY(ESC)) PORT_NAME("Esc")
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_4)          PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_2)          PORT_CHAR('2') PORT_CHAR('"')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_8)          PORT_CHAR('8') PORT_CHAR('(')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_6)          PORT_CHAR('6') PORT_CHAR('&')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_0)          PORT_CHAR('0') PORT_CHAR('~')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_OPENBRACE)  PORT_CHAR('[') PORT_CHAR('{')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSLASH)  PORT_CHAR('\\') PORT_CHAR('|')

	PORT_START("COL1")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_3)          PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_1)          PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_7)          PORT_CHAR('7') PORT_CHAR('\'')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_5)          PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_9)          PORT_CHAR('9') PORT_CHAR(')')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS)      PORT_CHAR('-') PORT_CHAR('=')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']') PORT_CHAR('}')

	PORT_START("COL2")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_TAB)        PORT_CHAR(9) PORT_NAME("Tab")
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_R)          PORT_CHAR('r') PORT_CHAR('R')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_W)          PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_I)          PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Y)          PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_P)          PORT_CHAR('p') PORT_CHAR('P')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_EQUALS)     PORT_CHAR('_') PORT_CHAR('^')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_UP)         PORT_CHAR(UCHAR_MAMEKEY(UP)) PORT_NAME("Up")

	PORT_START("COL3")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LALT)       PORT_CHAR(UCHAR_MAMEKEY(LALT)) PORT_NAME("Funct")
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_E)          PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Q)          PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_U)          PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_T)          PORT_CHAR('t') PORT_CHAR('T')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_O)          PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_TILDE)      PORT_CHAR('@') PORT_CHAR('`')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSPACE)  PORT_CHAR(8) PORT_NAME("Rubout")

	PORT_START("COL4")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LCONTROL) PORT_CODE(KEYCODE_RCONTROL) PORT_CHAR(UCHAR_SHIFT_2) PORT_NAME("Ctrl")
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F)          PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_S)          PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_K)          PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_H)          PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_COLON)      PORT_CHAR(';') PORT_CHAR('+')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_ENTER)      PORT_CHAR(13) PORT_NAME("Return")
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_HOME)       PORT_CHAR(UCHAR_MAMEKEY(HOME)) PORT_NAME("Home")

	PORT_START("COL5")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_D)          PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_A)          PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_J)          PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_G)          PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_L)          PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_QUOTE)      PORT_CHAR(':') PORT_CHAR('*')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LEFT)       PORT_CHAR(UCHAR_MAMEKEY(LEFT)) PORT_NAME("Left")

	PORT_START("COL6")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LSHIFT) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1) PORT_NAME("Shift")
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_V)          PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_X)          PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_COMMA)      PORT_CHAR(',') PORT_CHAR('<')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_N)          PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH)      PORT_CHAR('/') PORT_CHAR('?')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_SPACE)      PORT_CHAR(' ')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_RIGHT)      PORT_CHAR(UCHAR_MAMEKEY(RIGHT)) PORT_NAME("Right")

	PORT_START("COL7")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_C)          PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Z)          PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_M)          PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_B)          PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_STOP)       PORT_CHAR('.') PORT_CHAR('>')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_DOWN)       PORT_CHAR(UCHAR_MAMEKEY(DOWN)) PORT_NAME("Down")
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("RESET")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_END) PORT_CHAR(UCHAR_MAMEKEY(END)) PORT_NAME("Reset") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ipds_state::reset_key), 0)
INPUT_PORTS_END


/***************************************************************************
    Machine
***************************************************************************/

void ipds_state::machine_start()
{
	m_fdc_request = false;
	m_motor = 1;
	m_to_crt = 0;
	m_from_crt = 0;
	m_key_scan = 0;
	m_hrtc = false;
	m_vrtc = false;
	std::fill(std::begin(m_line_pixels), std::end(m_line_pixels), 0);

	save_item(NAME(m_fdc_request));
	save_item(NAME(m_motor));
	save_item(NAME(m_to_crt));
	save_item(NAME(m_from_crt));
	save_item(NAME(m_key_scan));
	save_item(NAME(m_line_pixels));
	save_item(NAME(m_hrtc));
	save_item(NAME(m_vrtc));
}

void ipds_state::machine_reset()
{
	m_boot.select(0);
	m_fdc->ready_w(false); // active low
}

static void ipds_floppies(device_slot_interface &device)
{
	device.option_add("525qd", FLOPPY_525_QD); // 640K
}

void ipds_state::ipds(machine_config &config)
{
	// main CPU
	I8085A(config, m_maincpu, 20_MHz_XTAL / 2);
	m_maincpu->set_addrmap(AS_PROGRAM, &ipds_state::main_mem);
	m_maincpu->set_addrmap(AS_IO, &ipds_state::main_io);
	m_maincpu->in_sid_func().set_constant(0); // 1 on the second processor

	I8255A(config, m_ppi);
	m_ppi->in_pa_callback().set([this] () { return m_from_crt; });
	m_ppi->out_pa_callback().set([this] (uint8_t data) { m_to_crt = data; });
	m_ppi->in_pb_callback().set(FUNC(ipds_state::ppi_pb_r));
	m_ppi->out_pc_callback().set(FUNC(ipds_state::ppi_pc_w));
	m_ppi->tri_pc_callback().set_constant(0xf7);

	PIT8253(config, m_pit);
	m_pit->set_clk<0>(20_MHz_XTAL / 13); // baud rate
	m_pit->set_clk<1>(20_MHz_XTAL / 13 / 64);
	m_pit->out_handler<1>().set(FUNC(ipds_state::motor_w));
	m_pit->set_clk<2>(20_MHz_XTAL / 13 / 256);

	TIMER(config, m_motor_timer).configure_generic(FUNC(ipds_state::motor_retrigger));

	// the ready line does not come from the drives
	I8272A(config, m_fdc, 20_MHz_XTAL / 5, false);
	m_fdc->intrq_wr_callback().set_inputline(m_maincpu, I8085_RST65_LINE);
	FLOPPY_CONNECTOR(config, m_floppy[0], ipds_floppies, "525qd", floppy_image_device::default_mfm_floppy_formats).enable_sound(true);
	for (int i = 1; i < 4; i++) // external drives
		FLOPPY_CONNECTOR(config, m_floppy[i], ipds_floppies, nullptr, floppy_image_device::default_mfm_floppy_formats).enable_sound(true);

	// keyboard/CRT controller
	I8085A(config, m_crtcpu, 20_MHz_XTAL / 2);
	m_crtcpu->set_addrmap(AS_PROGRAM, &ipds_state::crt_mem);
	m_crtcpu->in_sid_func().set_constant(1); // no second processor

	i8255_device &crtppi(I8255A(config, "crtppi"));
	crtppi.out_pa_callback().set([this] (uint8_t data) { m_key_scan = data; });
	crtppi.in_pb_callback().set(FUNC(ipds_state::crt_pb_r));
	crtppi.in_pc_callback().set(FUNC(ipds_state::crt_pc_r));
	crtppi.out_pc_callback().set(FUNC(ipds_state::crt_pc_w));
	crtppi.tri_pc_callback().set_constant(0xfc);

	config.set_maximum_quantum(attotime::from_hz(50'000));

	// video hardware
	SCREEN(config, m_screen).set_color(rgb_t::green());
	m_screen->set_raw(10.7016_MHz_XTAL, 98 * 7, 0, 80 * 7, 26 * 10, 0, 24 * 10);
	m_screen->set_screen_update(m_crtc, FUNC(i8275_device::screen_update));

	PALETTE(config, m_palette, palette_device::MONOCHROME_HIGHLIGHT);

	I8275(config, m_crtc, 10.7016_MHz_XTAL / 7);
	m_crtc->set_screen(m_screen);
	m_crtc->set_character_width(7);
	m_crtc->set_display_callback(FUNC(ipds_state::draw_character));
	m_crtc->drq_wr_callback().set_inputline(m_crtcpu, I8085_RST65_LINE);
	m_crtc->hrtc_wr_callback().set([this] (int state) { m_hrtc = state; });
	m_crtc->vrtc_wr_callback().set(
			[this] (int state)
			{
				m_vrtc = state;
				m_crtcpu->set_input_line(I8085_RST75_LINE, state ? ASSERT_LINE : CLEAR_LINE);
			});

	// sound hardware
	SPEAKER(config, "mono").front_center();
	BEEP(config, m_beeper, 20_MHz_XTAL / 13 / 256 / 2).add_route(ALL_OUTPUTS, "mono", 0.25);
}


/***************************************************************************
    ROM definition
***************************************************************************/

ROM_START( ipds )
	ROM_DEFAULT_BIOS("v12")
	ROM_SYSTEM_BIOS( 0, "v10", "V1.0" )
	ROM_SYSTEM_BIOS( 1, "v12", "V1.2" )

	ROM_REGION( 0x0800, "maincpu", 0 )
	ROMX_LOAD( "162806-001.u24", 0x0000, 0x0800, CRC(e6ba41ca) SHA1(a2d3438b728670b75c359ff49146ef57c08bf0f1), ROM_BIOS(0) )
	ROMX_LOAD( "164180.bin",     0x0000, 0x0800, CRC(10ba23ce) SHA1(67a9d03a08cdd7c70a867fb7e069703c7a0b9094), ROM_BIOS(1) )

	ROM_REGION( 0x0800, "crtcpu", 0 )
	ROM_LOAD( "163775-001.u8", 0x0000, 0x0800, CRC(0442163e) SHA1(737732adcfe22823db37112e28758464f5d9af7b) )

	ROM_REGION( 0x1000, "crtcpu_new", 0 ) // newer version, not usable (see above)
	ROM_LOAD( "164196.bin", 0x0000, 0x1000, BAD_DUMP CRC(d3e18bc6) SHA1(01bc233be154bdfea9e8015839c5885cdaa08f11) )

	ROM_REGION( 0x0800, "chargen", 0 )
	ROM_LOAD( "163642.bin", 0x0000, 0x0800, CRC(3d81b2d1) SHA1(262a42920f15f1156ad0717c876cc0b2ed947ec5) )
ROM_END

} // anonymous namespace


/*    YEAR  NAME  PARENT  COMPAT  MACHINE  INPUT  CLASS       INIT        COMPANY  FULLNAME  FLAGS */
COMP( 1982, ipds, 0,      0,      ipds,    ipds,  ipds_state, empty_init, "Intel", "iPDS",   MACHINE_SUPPORTS_SAVE )
