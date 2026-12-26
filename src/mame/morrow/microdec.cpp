// license:BSD-3-Clause
// copyright-holders:Miodrag Milanovic, Robbbert
/**********************************************************************************************

Morrow Designs Micro Decision

2009-12-10 Skeleton driver.

Although it looks like an ordinary CP/M computer, the monitor and keyboard are actually a
dumb terminal plugged into the base unit. Therefore the roms and details of the terminal are
needed.

There are two different motherboards, both documented (with schematics) in the "Micro Decision
Service Guide", September 1983:

Rev 1.1 (1.x roms)
- F7 loads the VFO latch, F8 turns the motors on, a read of F8 pulses TC.
- The FDC does the drive select.
- Baud rates are set with DIP switches.
- Runs CP/M revisions up to 1.6.

Rev 2.0 (2.x and 3.x roms)
- F7 turns the motors on and does the drive select, a read of F7 pulses TC. F8 is unused.
- i8253 for the baud rates and the motor-off delay.
- Centronics port, and a jumper to enter the diagnostics menu.
- Runs CP/M revisions from 2.1 onwards.

On both boards the motors are turned off by a counter, which is restarted by each write to the
motor port. The roms keep writing to it while waiting for a seek to complete.

Status:
- md2, md2r2: boot CP/M; reading, writing and formatting disks all work.
- md3: not tested.

ToDo:
- If there is no disk in drive A, pressing RETURN at the prompt hangs instead of giving "Drive
  not ready". The roms drop the FDC's RDY line to end the command, which our FDC doesn't notice.
- Rev 1.1: baud rate switches, exact motor-off delay (it depends on jumper JP5)

***********************************************************************************************/

#include "emu.h"

#include "bus/centronics/ctronics.h"
#include "bus/rs232/rs232.h"
#include "cpu/z80/z80.h"
#include "imagedev/floppy.h"
#include "machine/clock.h"
#include "machine/i8251.h"
#include "machine/output_latch.h"
#include "machine/pit8253.h"
#include "machine/upd765.h"

#include "softlist_dev.h"


namespace {

class microdec_state : public driver_device
{
public:
	microdec_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_fdc(*this, "fdc")
		, m_floppy(*this, "fdc:%u", 0U)
		, m_uart(*this, "uart%u", 1U)
		, m_rom_view(*this, "rom")
	{ }

protected:
	virtual void machine_reset() override ATTR_COLD;
	virtual void machine_start() override ATTR_COLD;

	void microdec_base(machine_config &config) ATTR_COLD;

	void common_io(address_map &map) ATTR_COLD;

	uint8_t rom_disable_r();
	void rom_enable_w(uint8_t data);
	uint8_t fdc_tc_r();

	required_device<z80_device> m_maincpu;
	required_device<upd765a_device> m_fdc;
	required_device_array<floppy_connector, 4> m_floppy;
	required_device_array<i8251_device, 2> m_uart;
	memory_view m_rom_view;

	uint8_t m_motor = 0U;
};


// Rev 1.1 motherboard
class microdec_r1_state : public microdec_state
{
public:
	microdec_r1_state(const machine_config &mconfig, device_type type, const char *tag)
		: microdec_state(mconfig, type, tag)
	{ }

	void md2(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_reset() override ATTR_COLD;
	virtual void machine_start() override ATTR_COLD;

private:
	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	uint8_t motor_r();
	void vfo_w(uint8_t data);
	void motor_w(uint8_t data);
	void set_motors(uint8_t data);
	TIMER_CALLBACK_MEMBER(motor_off);

	emu_timer *m_motor_timer = nullptr;
	uint8_t m_vfo = 0U;
};


// Rev 2.0 motherboard
class microdec_r2_state : public microdec_state
{
public:
	microdec_r2_state(const machine_config &mconfig, device_type type, const char *tag)
		: microdec_state(mconfig, type, tag)
		, m_pit(*this, "pit")
		, m_centronics(*this, "centronics")
		, m_cent_data(*this, "cent_data")
		, m_diag(*this, "DIAG")
	{ }

	void md2r2(machine_config &config) ATTR_COLD;
	void md3(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_reset() override ATTR_COLD;
	virtual void machine_start() override ATTR_COLD;
	virtual void device_post_load() override ATTR_COLD;

private:
	void microdec_r2(machine_config &config) ATTR_COLD;

	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	uint8_t status_r();
	void strobe_w(uint8_t data);
	void control_w(uint8_t data);
	void set_control(uint8_t data);
	void motor_clock_w(int state);
	void cent_ack_w(int state);
	void cent_busy_w(int state);

	required_device<pit8253_device> m_pit;
	required_device<centronics_device> m_centronics;
	required_device<output_latch_device> m_cent_data;
	required_ioport m_diag;

	floppy_image_device *m_selected = nullptr;
	uint8_t m_control = 0U;
	uint8_t m_motor_count = 0U;
	bool m_motor_clock = false;
	bool m_strobe = false;
	bool m_ack = true;
	bool m_ack_wait = false;
	bool m_busy = false;
};


/*
    Common to both boards
*/

uint8_t microdec_state::rom_disable_r()
{
	if (!machine().side_effects_disabled())
		m_rom_view.disable();
	return 0xff;
}

void microdec_state::rom_enable_w(uint8_t data)
{
	m_rom_view.select(0);
}

uint8_t microdec_state::fdc_tc_r()
{
	if (!machine().side_effects_disabled())
	{
		m_fdc->tc_w(1);
		m_fdc->tc_w(0);
	}
	return 0xff;
}

void microdec_state::common_io(address_map &map)
{
	map.unmap_value_high();
	map.global_mask(0xff);
	map(0xf6, 0xf6).rw(FUNC(microdec_state::rom_disable_r), FUNC(microdec_state::rom_enable_w));
	map(0xfa, 0xfb).m(m_fdc, FUNC(upd765a_device::map));
	map(0xfc, 0xfd).rw(m_uart[0], FUNC(i8251_device::read), FUNC(i8251_device::write)); // terminal
	map(0xfe, 0xff).rw(m_uart[1], FUNC(i8251_device::read), FUNC(i8251_device::write)); // printer/modem
}

void microdec_state::machine_start()
{
	save_item(NAME(m_motor));
}

void microdec_state::machine_reset()
{
	m_rom_view.select(0);
}


/*
    Rev 1.1
*/

/*
d0-2 : motors running
The FDC's RDY pin is driven from the VFO latch while this port is being read. */
uint8_t microdec_r1_state::motor_r()
{
	if (!machine().side_effects_disabled())
		m_fdc->ready_w(!BIT(m_vfo, 2)); // active low in our FDC

	return m_motor | 0xf8;
}

/*
d0-3 : preset of the counter used as data separator
d2   : also FDC ready, see above */
void microdec_r1_state::vfo_w(uint8_t data)
{
	m_vfo = data & 0x0f;
}

/*
d0-2 : motor on for drive A, drive B, external drives
d3   : enable write precompensation */
void microdec_r1_state::motor_w(uint8_t data)
{
	set_motors(data & 7);
	m_motor_timer->adjust(attotime::from_ticks(0x8000, 4800));
}

void microdec_r1_state::set_motors(uint8_t data)
{
	m_motor = data;
	for (int i = 0; i < 4; i++)
	{
		floppy_image_device *const floppy = m_floppy[i]->get_device();
		if (floppy)
			floppy->mon_w(!BIT(m_motor, std::min(i, 2)));
	}
}

TIMER_CALLBACK_MEMBER(microdec_r1_state::motor_off)
{
	set_motors(0);
}

void microdec_r1_state::mem_map(address_map &map)
{
	map.unmap_value_high();
	map(0x0000, 0xffff).ram();
	map(0x0000, 0x0fff).view(m_rom_view);
	m_rom_view[0](0x0000, 0x0fff).rom().region("maincpu", 0);
}

void microdec_r1_state::io_map(address_map &map)
{
	common_io(map);
	map(0xf5, 0xf5).r(FUNC(microdec_r1_state::motor_r));
	map(0xf7, 0xf7).w(FUNC(microdec_r1_state::vfo_w));
	map(0xf8, 0xf8).rw(FUNC(microdec_r1_state::fdc_tc_r), FUNC(microdec_r1_state::motor_w));
}

void microdec_r1_state::machine_start()
{
	microdec_state::machine_start();

	m_motor_timer = timer_alloc(FUNC(microdec_r1_state::motor_off), this);

	save_item(NAME(m_vfo));
}

void microdec_r1_state::machine_reset()
{
	microdec_state::machine_reset();

	m_motor_timer->adjust(attotime::never);
	set_motors(0);
}


/*
    Rev 2.0
*/

/*
d0-1 : motors running
d2   : index pulse
d3   : waiting for centronics ack
d4   : centronics busy
d5   : diagnostics jumper */
uint8_t microdec_r2_state::status_r()
{
	uint8_t data = 0xc0 | m_diag->read() | m_motor;

	if (m_selected && m_selected->idx_r())
		data |= 0x04;
	if (m_ack_wait)
		data |= 0x08;
	if (m_busy)
		data |= 0x10;

	return data;
}

// d7 : centronics strobe
void microdec_r2_state::strobe_w(uint8_t data)
{
	m_strobe = BIT(data, 7);
	if (m_strobe)
		m_ack_wait = true;
	m_centronics->write_strobe(!m_strobe);
}

void microdec_r2_state::cent_ack_w(int state)
{
	if (m_ack && !state && !m_strobe)
		m_ack_wait = false;
	m_ack = state;
}

void microdec_r2_state::cent_busy_w(int state)
{
	m_busy = state;
}

void microdec_r2_state::control_w(uint8_t data)
{
	// each write restarts the motor-off delay
	m_motor_count = 0;
	m_pit->write_gate0(0);
	m_pit->write_gate0(1);

	set_control(data);
}

/*
d0   : motor on for drive A
d1   : motor on for the other drives
d2   : enable write precompensation
d3   : FDC not ready
d4-7 : drive select */
void microdec_r2_state::set_control(uint8_t data)
{
	m_control = data;
	m_motor = data & 3;

	m_selected = nullptr;
	for (int i = 0; i < 4; i++)
	{
		floppy_image_device *const floppy = m_floppy[i]->get_device();
		if (floppy)
		{
			floppy->mon_w(!BIT(m_motor, i ? 1 : 0));
			if (BIT(data, 4 + i))
				m_selected = floppy;
		}
	}
	m_fdc->set_floppy(m_selected);
	m_fdc->ready_w(BIT(data, 3)); // active low in our FDC
}

// timer 0 and half of a 74LS393 make the motor-off delay, about 8 seconds
void microdec_r2_state::motor_clock_w(int state)
{
	if (m_motor_clock && !state && (m_motor_count < 8))
	{
		m_motor_count++;
		if (m_motor_count == 8)
			set_control(0);
	}
	m_motor_clock = state;
}

void microdec_r2_state::mem_map(address_map &map)
{
	map.unmap_value_high();
	map(0x0000, 0xffff).ram();
	map(0x0000, 0x1fff).view(m_rom_view);
	m_rom_view[0](0x0000, 0x0fff).mirror(0x1000).rom().region("maincpu", 0);
}

void microdec_r2_state::io_map(address_map &map)
{
	common_io(map);
	map(0xf0, 0xf3).rw(m_pit, FUNC(pit8253_device::read), FUNC(pit8253_device::write));
	map(0xf4, 0xf4).w(m_cent_data, FUNC(output_latch_device::write));
	map(0xf5, 0xf5).rw(FUNC(microdec_r2_state::status_r), FUNC(microdec_r2_state::strobe_w));
	map(0xf7, 0xf7).rw(FUNC(microdec_r2_state::fdc_tc_r), FUNC(microdec_r2_state::control_w));
}

void microdec_r2_state::machine_start()
{
	microdec_state::machine_start();

	save_item(NAME(m_control));
	save_item(NAME(m_motor_count));
	save_item(NAME(m_motor_clock));
	save_item(NAME(m_strobe));
	save_item(NAME(m_ack));
	save_item(NAME(m_ack_wait));
	save_item(NAME(m_busy));
}

void microdec_r2_state::device_post_load()
{
	microdec_state::device_post_load();

	set_control(m_control);
}

void microdec_r2_state::machine_reset()
{
	microdec_state::machine_reset();

	m_strobe = false;
	m_ack_wait = false;
	m_centronics->write_strobe(1);
	m_motor_count = 0;
	set_control(0);
}


/* Input ports */
static INPUT_PORTS_START( microdec_r1 )
INPUT_PORTS_END

static INPUT_PORTS_START( microdec_r2 )
	PORT_START("DIAG")
	PORT_DIPNAME( 0x20, 0x20, "Diagnostics" )
	PORT_DIPSETTING(    0x20, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
INPUT_PORTS_END


static void microdec_ss_floppies(device_slot_interface &device)
{
	device.option_add("525ssdd", FLOPPY_525_SSDD);
	device.option_add("525dd", FLOPPY_525_DD);
}

void microdec_state::microdec_base(machine_config &config)
{
	Z80(config, m_maincpu, 16_MHz_XTAL / 4);
	m_maincpu->set_irq_acknowledge_callback(NAME([](device_t &, int) -> int { return 0x7f; })); // 7407 drives D7 low

	/* serial ports */
	I8251(config, m_uart[0], 16_MHz_XTAL / 8);
	m_uart[0]->txd_handler().set("rs232a", FUNC(rs232_port_device::write_txd));
	m_uart[0]->dtr_handler().set("rs232a", FUNC(rs232_port_device::write_dtr));
	m_uart[0]->rts_handler().set("rs232a", FUNC(rs232_port_device::write_rts));

	rs232_port_device &rs232a(RS232_PORT(config, "rs232a", default_rs232_devices, "terminal"));
	rs232a.rxd_handler().set(m_uart[0], FUNC(i8251_device::write_rxd));
	rs232a.dsr_handler().set(m_uart[0], FUNC(i8251_device::write_dsr));
	rs232a.cts_handler().set(m_uart[0], FUNC(i8251_device::write_cts));

	I8251(config, m_uart[1], 16_MHz_XTAL / 8);
	m_uart[1]->txd_handler().set("rs232b", FUNC(rs232_port_device::write_txd));
	m_uart[1]->dtr_handler().set("rs232b", FUNC(rs232_port_device::write_dtr));
	m_uart[1]->rts_handler().set("rs232b", FUNC(rs232_port_device::write_rts));

	rs232_port_device &rs232b(RS232_PORT(config, "rs232b", default_rs232_devices, nullptr));
	rs232b.rxd_handler().set(m_uart[1], FUNC(i8251_device::write_rxd));
	rs232b.dsr_handler().set(m_uart[1], FUNC(i8251_device::write_dsr));
	rs232b.cts_handler().set(m_uart[1], FUNC(i8251_device::write_cts));

	/* floppy */
	UPD765A(config, m_fdc, 16_MHz_XTAL / 4, false, true);
	m_fdc->intrq_wr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	for (int i = 0; i < 4; i++)
		FLOPPY_CONNECTOR(config, m_floppy[i], microdec_ss_floppies, (i < 2) ? "525ssdd" : nullptr, floppy_image_device::default_mfm_floppy_formats).enable_sound(true);

	// software lists
	SOFTWARE_LIST(config, "flop_list").set_original("md2_flop");
}

void microdec_r1_state::md2(machine_config &config)
{
	microdec_base(config);
	m_maincpu->set_addrmap(AS_PROGRAM, &microdec_r1_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &microdec_r1_state::io_map);

	clock_device &uart_clock(CLOCK(config, "uart_clock", 16_MHz_XTAL / 8 / 13)); // TODO: rate configured by SW1/SW2
	uart_clock.signal_handler().set(m_uart[0], FUNC(i8251_device::write_txc));
	uart_clock.signal_handler().append(m_uart[0], FUNC(i8251_device::write_rxc));
	uart_clock.signal_handler().append(m_uart[1], FUNC(i8251_device::write_txc));
	uart_clock.signal_handler().append(m_uart[1], FUNC(i8251_device::write_rxc));
}

void microdec_r2_state::microdec_r2(machine_config &config)
{
	microdec_base(config);
	m_maincpu->set_addrmap(AS_PROGRAM, &microdec_r2_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &microdec_r2_state::io_map);

	m_fdc->set_select_lines_connected(false);

	PIT8253(config, m_pit);
	m_pit->set_clk<0>(16_MHz_XTAL / 256);
	m_pit->set_clk<1>(16_MHz_XTAL / 8);
	m_pit->set_clk<2>(16_MHz_XTAL / 8);
	m_pit->out_handler<0>().set(FUNC(microdec_r2_state::motor_clock_w));
	m_pit->out_handler<1>().set(m_uart[0], FUNC(i8251_device::write_txc));
	m_pit->out_handler<1>().append(m_uart[0], FUNC(i8251_device::write_rxc));
	m_pit->out_handler<2>().set(m_uart[1], FUNC(i8251_device::write_txc));
	m_pit->out_handler<2>().append(m_uart[1], FUNC(i8251_device::write_rxc));

	CENTRONICS(config, m_centronics, centronics_devices, nullptr);
	m_centronics->ack_handler().set(FUNC(microdec_r2_state::cent_ack_w));
	m_centronics->busy_handler().set(FUNC(microdec_r2_state::cent_busy_w));

	OUTPUT_LATCH(config, m_cent_data);
	m_centronics->set_output_latch(*m_cent_data);
}

void microdec_r2_state::md2r2(machine_config &config)
{
	microdec_r2(config);
}

void microdec_r2_state::md3(machine_config &config)
{
	microdec_r2(config);
	m_floppy[0]->set_default_option("525dd");
	m_floppy[1]->set_default_option("525dd");
}

/* ROM definition */
ROM_START( md2 )
	ROM_REGION( 0x2000, "maincpu", ROMREGION_ERASEFF )
	ROM_SYSTEM_BIOS( 0, "v13", "v1.3" )
	ROMX_LOAD("md2-13.bin",  0x0000, 0x0800, CRC(43f4c9ab) SHA1(48a35cbee4f341310e9cba5178c3fd6e74ef9748), ROM_BIOS(0))
	ROM_SYSTEM_BIOS( 1, "v13a", "v1.3a" )
	ROMX_LOAD("md2-13a.bin", 0x0000, 0x0800, CRC(d7fcddfd) SHA1(cae29232b737ebb36a27b8ad17bc69e9968f1309), ROM_BIOS(1))
	ROM_SYSTEM_BIOS( 2, "v13b", "v1.3b" )
	ROMX_LOAD("md2-13b.bin", 0x0000, 0x1000, CRC(a8b96835) SHA1(c6b111939aa7e725da507da1915604656540b24e), ROM_BIOS(2))
ROM_END

ROM_START( md2r2 )
	ROM_REGION( 0x2000, "maincpu", ROMREGION_ERASEFF )
	ROM_SYSTEM_BIOS( 0, "v20", "v2.0" )
	ROMX_LOAD("md2-20.bin",  0x0000, 0x1000, CRC(a604735c) SHA1(db6e6e82a803f5cbf4f628f5778a93ae3e211fe1), ROM_BIOS(0))
	ROM_SYSTEM_BIOS( 1, "v23", "v2.3" )
	ROMX_LOAD("md2-23.bin",  0x0000, 0x1000, CRC(49bae273) SHA1(00381a226fe250aa3636b0b740df0af63efb0d18), ROM_BIOS(1))
ROM_END

ROM_START( md3 )
	ROM_REGION( 0x2000, "maincpu", ROMREGION_ERASEFF )
	ROM_SYSTEM_BIOS( 0, "v23a", "v2.3a" )
	ROMX_LOAD("md3-23a.bin", 0x0000, 0x1000, CRC(95d59980) SHA1(ae65a8e8e2823cf4cf6b1d74c0996248e290e9f1), ROM_BIOS(0))
	ROM_SYSTEM_BIOS( 1, "v25", "v2.5" )
	ROMX_LOAD("md3-25.bin",  0x0000, 0x1000, CRC(14f86bc5) SHA1(82fe022c85f678744bb0340ca3f88b18901fdfcb), ROM_BIOS(1))
	ROM_SYSTEM_BIOS( 2, "v31", "v3.1" )
	ROMX_LOAD("md3-31.bin",  0x0000, 0x1000, CRC(bd4014f6) SHA1(5b33220af34c64676756177db4915f97840b2996), ROM_BIOS(2))
ROM_END

} // anonymous namespace


/* Driver */

//    YEAR  NAME   PARENT  COMPAT  MACHINE  INPUT        CLASS              INIT        COMPANY           FULLNAME                               FLAGS
COMP( 1982, md2,   0,      0,      md2,     microdec_r1, microdec_r1_state, empty_init, "Morrow Designs", "Micro Decision MD-2 (Rev 1.1 board)", MACHINE_NO_SOUND_HW | MACHINE_SUPPORTS_SAVE )
COMP( 1983, md2r2, md2,    0,      md2r2,   microdec_r2, microdec_r2_state, empty_init, "Morrow Designs", "Micro Decision MD-2 (Rev 2.0 board)", MACHINE_NO_SOUND_HW | MACHINE_SUPPORTS_SAVE )
COMP( 1983, md3,   md2,    0,      md3,     microdec_r2, microdec_r2_state, empty_init, "Morrow Designs", "Micro Decision MD-3",                 MACHINE_NOT_WORKING | MACHINE_NO_SOUND_HW | MACHINE_SUPPORTS_SAVE )
