// license:BSD-3-Clause
// copyright-holders:
/***************************************************************************

    Televideo TS802 / TS802H

    Z80A CP/M computer, sold standalone or as a satellite of a TS806/TS816.
    The keyboard and screen belong to a built-in terminal section, nearly
    identical to a TVI-950, which talks to the computer section through
    channel B of the first SIO and supplies its baud rate clock.

    The hardware description comes from the schematics in the maintenance
    manual (drawings B600019-001 and B600017-001), from the sources of the
    CBIOS V2.1 published by Televideo, and from the boot PROM.

    The PROM in the ts802 set doesn't match the board in these schematics:
    its self test checks a Z80 PIO at 1C-1F and shows its progress at 20
    instead of the LED latch at 80, and it needs RAM at 1000-3FFF while the
    PROM is enabled. It must belong to an earlier revision of the board.

    Status:
    - TS802:  passes the power-on self test, boots CP/M 2.2 from floppy
    - TS802H: hard disk controller not emulated

    TODO:
    - Terminal section (6502, 6545, 6522, 2x 6551; ROMs are only available in
      the ts802h set); a generic serial terminal is used instead
    - RS-422 network port (SIO 1 channel A, SDLC at 800 kbit/s, its ready
      output also drives the DMA), used to boot from a TS806/TS816
    - TS802H: WD1000 hard disk controller at 48-4F, using DMA and CTC channel 2

    Manuals:
    TS800A_TS802_TS802H_Maintenance_Manual_1982.pdf (also covers the WD1000)
    B300014-001C_TS-802_Installation_and_Users_Guide_May82.pdf
    B300015-001B_TS-802H_Installation_and_Users_Guide_Mar82.pdf
    http://bitsavers.org/pdf/televideo/

****************************************************************************/

#include "emu.h"

#include "bus/rs232/rs232.h"
#include "cpu/z80/z80.h"
#include "imagedev/floppy.h"
#include "machine/clock.h"
#include "machine/wd_fdc.h"
#include "machine/z80ctc.h"
#include "machine/z80daisy.h"
#include "machine/z80dma.h"
#include "machine/z80pio.h"
#include "machine/z80sio.h"


namespace {

class ts802_state : public driver_device
{
public:
	ts802_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_dma(*this, "dma")
		, m_fdc(*this, "fdc")
		, m_floppy(*this, "fdc:%u", 0U)
		, m_rom_view(*this, "rom_view")
	{ }

	void ts802(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_reset() override ATTR_COLD;

private:
	void memory_latch_w(offs_t offset, uint8_t data);
	void fdd_latch_w(uint8_t data);
	uint8_t memory_read_byte(offs_t offset);
	void memory_write_byte(offs_t offset, uint8_t data);
	uint8_t io_read_byte(offs_t offset);
	void io_write_byte(offs_t offset, uint8_t data);

	void ts802_io(address_map &map) ATTR_COLD;
	void ts802_mem(address_map &map) ATTR_COLD;

	required_device<z80_device> m_maincpu;
	required_device<z80dma_device> m_dma;
	required_device<fd1793_device> m_fdc;
	required_device_array<floppy_connector, 2> m_floppy;
	memory_view m_rom_view;
};

void ts802_state::ts802_mem(address_map &map)
{
	map(0x0000, 0xffff).ram();
	map(0x0000, 0x0fff).view(m_rom_view);
	m_rom_view[0](0x0000, 0x0fff).rom().region("maincpu", 0); // writes go to the RAM below
}

void ts802_state::ts802_io(address_map &map)
{
	map.global_mask(0xff);
	map(0x00, 0x00).mirror(0x03).portr("DSW");
	map(0x04, 0x07).w(FUNC(ts802_state::memory_latch_w));
	map(0x08, 0x0b).rw("ctc", FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x0c, 0x0f).rw("sio1", FUNC(z80sio_device::cd_ba_r), FUNC(z80sio_device::cd_ba_w));
	map(0x10, 0x10).mirror(0x03).rw(m_dma, FUNC(z80dma_device::read), FUNC(z80dma_device::write));
	map(0x14, 0x17).rw(m_fdc, FUNC(fd1793_device::read), FUNC(fd1793_device::write));
	map(0x18, 0x18).mirror(0x03).w(FUNC(ts802_state::fdd_latch_w));
	map(0x1c, 0x1f).rw("pio", FUNC(z80pio_device::read), FUNC(z80pio_device::write)); // early boards only
	map(0x20, 0x23).rw("sio2", FUNC(z80sio_device::cd_ba_r), FUNC(z80sio_device::cd_ba_w));
	// 48-4F: WD1000 hard disk controller (TS802H)
	map(0x80, 0x80).nopw(); // d0-d3 = LEDs, d1 also enables the RS-422 drivers
}


/* Input ports */
static INPUT_PORTS_START( ts802 )
	PORT_START("DSW")
	PORT_DIPNAME( 0x07, 0x01, "Printer Baud Rate" )       PORT_DIPLOCATION("S2:1,2,3")
	PORT_DIPSETTING(    0x00, "19200" )
	PORT_DIPSETTING(    0x01, "9600" )
	PORT_DIPSETTING(    0x02, "4800" )
	PORT_DIPSETTING(    0x03, "2400" )
	PORT_DIPSETTING(    0x04, "1200" )
	PORT_DIPSETTING(    0x05, "600" )
	PORT_DIPSETTING(    0x06, "300" )
	PORT_DIPSETTING(    0x07, "150" ) // the PROM miscalculates the divisor and sets 38400 before booting
	PORT_DIPNAME( 0x08, 0x08, "Model" )                   PORT_DIPLOCATION("S2:4")
	PORT_DIPSETTING(    0x08, "TS802" )
	PORT_DIPSETTING(    0x00, "TS800A" ) // no floppy, boots from the network
	PORT_DIPNAME( 0x10, 0x00, "Configuration" )           PORT_DIPLOCATION("S2:5")
	PORT_DIPSETTING(    0x00, "Stand Alone" )
	PORT_DIPSETTING(    0x10, "User Station" )
	PORT_DIPNAME( 0x20, 0x20, "TS802H Boot Device" )      PORT_DIPLOCATION("S2:6") // must be open on the TS802
	PORT_DIPSETTING(    0x20, "Hard Disk" )
	PORT_DIPSETTING(    0x00, "Floppy" )
	PORT_DIPNAME( 0x40, 0x00, "Operating Mode" )          PORT_DIPLOCATION("S2:7") // not checked by the ts802 PROM
	PORT_DIPSETTING(    0x00, "Computer" )
	PORT_DIPSETTING(    0x40, "TS806/816 Terminal" )
	PORT_DIPNAME( 0x80, 0x80, "Power-on Mode" )           PORT_DIPLOCATION("S2:8") // undocumented, jumper W1 can connect it to the RS-422 port instead
	PORT_DIPSETTING(    0x80, "Self Test and Boot" )
	PORT_DIPSETTING(    0x00, "Host Monitor" )
INPUT_PORTS_END

// the data is ignored: 04/05 select RAM, 06/07 (or a reset) select the boot PROM
void ts802_state::memory_latch_w(offs_t offset, uint8_t data)
{
	if (BIT(offset, 1))
		m_rom_view.select(0);
	else
		m_rom_view.disable();
}

void ts802_state::fdd_latch_w(uint8_t data)
{
	// d1 = motor on, d2 = side, d3 = single density, d4-d7 = drive select (only two drives are fitted)
	floppy_image_device *floppy = nullptr;
	for (int i = 0; i < 2; i++)
	{
		floppy_image_device *const drive = m_floppy[i]->get_device();
		if (drive)
		{
			drive->mon_w(!BIT(data, 1));
			if (BIT(data, 4 + i))
				floppy = drive;
		}
	}

	m_fdc->set_floppy(floppy);
	m_fdc->dden_w(BIT(data, 3));
	m_fdc->set_force_ready(BIT(data, 1)); // READY is wired to the motor on bit
	if (floppy)
		floppy->ss_w(BIT(data, 2));
}

uint8_t ts802_state::memory_read_byte(offs_t offset)
{
	return m_maincpu->space(AS_PROGRAM).read_byte(offset);
}

void ts802_state::memory_write_byte(offs_t offset, uint8_t data)
{
	m_maincpu->space(AS_PROGRAM).write_byte(offset, data);
}

uint8_t ts802_state::io_read_byte(offs_t offset)
{
	return m_maincpu->space(AS_IO).read_byte(offset);
}

void ts802_state::io_write_byte(offs_t offset, uint8_t data)
{
	m_maincpu->space(AS_IO).write_byte(offset, data);
}

void ts802_state::machine_reset()
{
	m_rom_view.select(0);
	fdd_latch_w(0);
}

static void ts802_floppies(device_slot_interface &device)
{
	device.option_add("525dd", FLOPPY_525_DD);
}

static DEVICE_INPUT_DEFAULTS_START( terminal )
	DEVICE_INPUT_DEFAULTS( "RS232_RXBAUD", 0xff, RS232_BAUD_19200 )
	DEVICE_INPUT_DEFAULTS( "RS232_TXBAUD", 0xff, RS232_BAUD_19200 )
	DEVICE_INPUT_DEFAULTS( "RS232_DATABITS", 0xff, RS232_DATABITS_8 )
	DEVICE_INPUT_DEFAULTS( "RS232_PARITY", 0xff, RS232_PARITY_NONE )
	DEVICE_INPUT_DEFAULTS( "RS232_STOPBITS", 0xff, RS232_STOPBITS_1 )
DEVICE_INPUT_DEFAULTS_END

static const z80_daisy_config daisy_chain[] =
{
	{ "dma" },
	{ "sio1" },
	{ "ctc" },
	{ "sio2" },
	{ "pio" }, // position unknown
	{ nullptr }
};

void ts802_state::ts802(machine_config &config)
{
	/* basic machine hardware */
	Z80(config, m_maincpu, 16_MHz_XTAL / 4);
	m_maincpu->set_addrmap(AS_PROGRAM, &ts802_state::ts802_mem);
	m_maincpu->set_addrmap(AS_IO, &ts802_state::ts802_io);
	m_maincpu->set_daisy_config(daisy_chain);
	m_maincpu->busack_cb().set(m_dma, FUNC(z80dma_device::bai_w));

	/* Devices */
	Z80DMA(config, m_dma, 16_MHz_XTAL / 4);
	m_dma->out_busreq_callback().set_inputline(m_maincpu, Z80_INPUT_LINE_BUSREQ);
	m_dma->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_dma->in_mreq_callback().set(FUNC(ts802_state::memory_read_byte));
	m_dma->out_mreq_callback().set(FUNC(ts802_state::memory_write_byte));
	m_dma->in_iorq_callback().set(FUNC(ts802_state::io_read_byte));
	m_dma->out_iorq_callback().set(FUNC(ts802_state::io_write_byte));

	clock_device &baud_clock(CLOCK(config, "baud_clock", 16_MHz_XTAL / 2 / 13)); // 74LS163 at A28
	baud_clock.signal_handler().set("ctc", FUNC(z80ctc_device::trg0));
	baud_clock.signal_handler().append("ctc", FUNC(z80ctc_device::trg1));

	z80ctc_device &ctc(Z80CTC(config, "ctc", 16_MHz_XTAL / 4));
	ctc.intr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	ctc.zc_callback<0>().set("sio2", FUNC(z80sio_device::rxca_w));
	ctc.zc_callback<0>().append("sio2", FUNC(z80sio_device::txca_w));
	ctc.zc_callback<1>().set("sio2", FUNC(z80sio_device::rxtxcb_w));

	// comes from the ACIA in the terminal section, 19200 baud is the factory setting
	clock_device &term_clock(CLOCK(config, "term_clock", 19200 * 16));
	term_clock.signal_handler().set("sio1", FUNC(z80sio_device::rxtxcb_w));

	z80sio_device &sio1(Z80SIO(config, "sio1", 16_MHz_XTAL / 4)); // A = RS-422 network, B = terminal
	sio1.out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	sio1.out_txdb_callback().set("term", FUNC(rs232_port_device::write_txd));
	sio1.out_rtsb_callback().set("term", FUNC(rs232_port_device::write_rts));
	sio1.out_dtrb_callback().set("term", FUNC(rs232_port_device::write_dtr));

	rs232_port_device &term(RS232_PORT(config, "term", default_rs232_devices, "terminal"));
	term.rxd_handler().set("sio1", FUNC(z80sio_device::rxb_w));
	term.cts_handler().set("sio1", FUNC(z80sio_device::ctsb_w));
	term.dcd_handler().set("sio1", FUNC(z80sio_device::dcdb_w));
	term.set_option_device_input_defaults("terminal", DEVICE_INPUT_DEFAULTS_NAME(terminal));

	z80sio_device &sio2(Z80SIO(config, "sio2", 16_MHz_XTAL / 4)); // A = modem, B = printer
	sio2.out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	sio2.out_txda_callback().set("modem", FUNC(rs232_port_device::write_txd));
	sio2.out_rtsa_callback().set("modem", FUNC(rs232_port_device::write_rts));
	sio2.out_dtra_callback().set("modem", FUNC(rs232_port_device::write_dtr));
	sio2.out_txdb_callback().set("printer", FUNC(rs232_port_device::write_txd));
	sio2.out_rtsb_callback().set("printer", FUNC(rs232_port_device::write_rts));
	sio2.out_dtrb_callback().set("printer", FUNC(rs232_port_device::write_dtr));

	rs232_port_device &modem(RS232_PORT(config, "modem", default_rs232_devices, nullptr));
	modem.rxd_handler().set("sio2", FUNC(z80sio_device::rxa_w));
	modem.cts_handler().set("sio2", FUNC(z80sio_device::ctsa_w));
	modem.dcd_handler().set("sio2", FUNC(z80sio_device::dcda_w));

	rs232_port_device &printer(RS232_PORT(config, "printer", default_rs232_devices, nullptr));
	printer.rxd_handler().set("sio2", FUNC(z80sio_device::rxb_w));
	printer.cts_handler().set("sio2", FUNC(z80sio_device::ctsb_w));
	printer.dcd_handler().set("sio2", FUNC(z80sio_device::dcdb_w));

	z80pio_device &pio(Z80PIO(config, "pio", 16_MHz_XTAL / 4));
	pio.out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);

	FD1793(config, m_fdc, 16_MHz_XTAL / 16);
	m_fdc->drq_wr_callback().set(m_dma, FUNC(z80dma_device::rdy_w));
	m_fdc->intrq_wr_callback().set("ctc", FUNC(z80ctc_device::trg3)).invert();
	for (auto &floppy : m_floppy)
		FLOPPY_CONNECTOR(config, floppy, ts802_floppies, "525dd", floppy_image_device::default_mfm_floppy_formats).enable_sound(true);
}

/* ROM definition */
ROM_START( ts802 )
	ROM_REGION(0x1000, "maincpu", 0)
	ROM_LOAD( "ts802.rom", 0x0000, 0x1000, CRC(60bd086a) SHA1(82c5b60223e0d895683d3592a56684ef2dabfba6) )
ROM_END

ROM_START( ts802h )
	ROM_REGION(0x1000, "maincpu", 0)
	ROM_LOAD( "8000050 050 2732", 0x0000, 0x1000, CRC(7054f384) SHA1(cf0a01a32283272532ed4890c3a3c2082f1618bf) )

	ROM_REGION(0x2000, "roms", 0) // not Z80 code
	ROM_LOAD( "i800000 047d.a53", 0x0000, 0x1000, CRC(94bfcbc1) SHA1(87c5f8898b0041d012e142ee7f559cb8a90f4dc1) )
	ROM_LOAD( "a64",              0x1000, 0x1000, CRC(41b5feda) SHA1(c9435a97c032ffe457bdb84d5dde8ecf3677b56c) )

	ROM_REGION(0x1000, "chargen", 0)
	ROM_LOAD( "800000-003a.a68",  0x0000, 0x0800, CRC(24eeb74d) SHA1(77900937f1492b4c5a70ba3aac55da322d403fbd) )
	ROM_LOAD( "800000-002a.a67",  0x0800, 0x0800, CRC(4b6c6e29) SHA1(c236e4625bc16062154cbebc4dbc8d62183ef9ab) )
ROM_END

} // anonymous namespace


/* Driver */

//    YEAR  NAME    PARENT  COMPAT  MACHINE  INPUT  STATE        INIT        COMPANY      FULLNAME  FLAGS
COMP( 1982, ts802,  0,      0,      ts802,   ts802, ts802_state, empty_init, "Televideo", "TS802",  MACHINE_NO_SOUND )
COMP( 1982, ts802h, ts802,  0,      ts802,   ts802, ts802_state, empty_init, "Televideo", "TS802H", MACHINE_NO_SOUND | MACHINE_NOT_WORKING )
