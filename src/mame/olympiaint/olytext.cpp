// license:BSD-3-Clause
// copyright-holders:Robbbert, friol
/***************************************************************************

    Olympia Olytext 20 Screen-Typing System
    Made in Germany

    Major Chips: Z80A, Z80PIO x2, Z80SCC, WD1772, National Semiconductor NS405-B18N
    Crystals: 16.000, 18.000
    Piezo-Beeper
    RAM: 128k dynamic (16x 4164), 8k static (4x MB8128-10)
    Keyboard: 3870 with 4.000 crystal, 3 dipswitches

    The software is CP/M 2.2 and the Olytext word processor. There are no
    schematics, everything here comes from the monitor ROM, the NS405 ROM,
    the CP/M BIOS, CHX.COM (character set) and the NS405 data sheet.

    The NS405 is a CPU with a video controller. It receives characters
    and escape sequences through port A of the first PIO, which works in
    bidirectional mode, and answers in the same way. Its memory consists
    of 2K words, characters in the low byte and attributes in the high
    byte. If display addresses have A13 set, the low byte is not the
    character code but its pattern for the current scan line, taken from
    the character set RAM that is loaded by the Z80.

    Holding down a key at power on enters the monitor. It expects ASCII,
    not the codes sent by the keyboard of the word processor.

    TODO:
    - PIO port B bits 1 to 6 and the centronics status bits 0 and 3 to 7
    - verify how the interrupt sources are prioritised
    - what happens with the 16K of RAM that are hidden by the common area
    - keyboard CPU is not dumped, it is simulated
    - half intensity is made by circuits outside of the NS405, its level is a guess
    - NS405 internal character generator is not dumped (not used by the software)

***************************************************************************/

#include "emu.h"

#include "olytext_kbd.h"

#include "bus/centronics/ctronics.h"
#include "bus/rs232/rs232.h"
#include "cpu/ns405/ns405.h"
#include "cpu/z80/z80.h"
#include "imagedev/floppy.h"
#include "machine/input_merger.h"
#include "machine/ram.h"
#include "machine/wd_fdc.h"
#include "machine/z80daisy.h"
#include "machine/z80pio.h"
#include "machine/z80scc.h"
#include "sound/spkrdev.h"

#include "screen.h"
#include "speaker.h"


namespace {

class olytext_state : public driver_device
{
public:
	olytext_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_tmp(*this, "tmp"),
		m_screen(*this, "screen"),
		m_pio(*this, "pio%u", 0U),
		m_scc(*this, "scc"),
		m_fdc(*this, "fdc"),
		m_floppy(*this, "fdc:%u", 0U),
		m_speaker(*this, "speaker"),
		m_ram(*this, RAM_TAG),
		m_rom(*this, "maincpu"),
		m_vram(*this, "vram"),
		m_font(*this, "font", 0x1000, ENDIANNESS_LITTLE)
	{ }

	void olytext(machine_config &config) ATTR_COLD;

	DECLARE_INPUT_CHANGED_MEMBER(reset_button);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;
	void tmp_program_map(address_map &map) ATTR_COLD;
	void tmp_display_map(address_map &map) ATTR_COLD;

	u8 low_r(offs_t offset);
	void low_w(offs_t offset, u8 data);
	u8 common_r(offs_t offset);
	void common_w(offs_t offset, u8 data);
	void bank_w(u8 data);

	void font_code_w(u8 data);
	void font_data_w(offs_t offset, u8 data);
	void drive_w(u8 data);
	u8 drive_r();

	u8 pio_pb_r();
	void pio_pb_w(u8 data);

	u8 tmp_port_r();
	u16 tmp_status_r();
	u16 tmp_strobe_r();
	u16 tmp_font_r(offs_t offset);
	void tmp_font_w(offs_t offset, u16 data, u16 mem_mask);

	required_device<z80_device> m_maincpu;
	required_device<ns405_device> m_tmp;
	required_device<screen_device> m_screen;
	required_device_array<z80pio_device, 2> m_pio;
	required_device<scc8530_device> m_scc;
	required_device<wd1772_device> m_fdc;
	required_device_array<floppy_connector, 2> m_floppy;
	required_device<speaker_sound_device> m_speaker;
	required_device<ram_device> m_ram;
	required_region_ptr<u8> m_rom;
	required_shared_ptr<u16> m_vram;
	memory_share_creator<u8> m_font;

	floppy_image_device *m_selected = nullptr;
	u8 m_bank = 0;
	u8 m_font_code = 0;
	bool m_font_enable = false;
	u8 m_to_tmp = 0;
	u8 m_from_tmp = 0;
	int m_ardy = 0;
	int m_brdy = 0;
	int m_busy = 0;
	int m_perror = 0;
};


//**************************************************************************
//  Z80 SIDE
//**************************************************************************

void olytext_state::machine_start()
{
	save_item(NAME(m_bank));
	save_item(NAME(m_font_code));
	save_item(NAME(m_font_enable));
	save_item(NAME(m_to_tmp));
	save_item(NAME(m_from_tmp));
	save_item(NAME(m_ardy));
	save_item(NAME(m_brdy));
	save_item(NAME(m_busy));
	save_item(NAME(m_perror));
}

void olytext_state::machine_reset()
{
	m_scc->ctsb_w(0); // keyboard is connected

	m_bank = 0;
	drive_w(0x38);
}

INPUT_CHANGED_MEMBER(olytext_state::reset_button)
{
	if (newval)
		machine().schedule_soft_reset();
}

u8 olytext_state::low_r(offs_t offset)
{
	// 0 = ROM, 1 = first bank, 2 = second bank
	if (!(m_bank & 3) && offset < 0x1000)
		return m_rom[offset];
	return m_ram->pointer()[(BIT(m_bank, 1) << 16) | offset];
}

void olytext_state::low_w(offs_t offset, u8 data)
{
	m_ram->pointer()[(BIT(m_bank, 1) << 16) | offset] = data;
}

u8 olytext_state::common_r(offs_t offset)
{
	return m_ram->pointer()[0xc000 | offset];
}

void olytext_state::common_w(offs_t offset, u8 data)
{
	m_ram->pointer()[0xc000 | offset] = data;
}

void olytext_state::bank_w(u8 data)
{
	m_bank = data;
}

void olytext_state::font_code_w(u8 data)
{
	m_font_code = data;
}

void olytext_state::font_data_w(offs_t offset, u8 data)
{
	if (m_font_enable)
		m_font[(m_font_code << 4) | offset] = data;
}

void olytext_state::drive_w(u8 data)
{
	// bit 0    beeper
	// bit 3-5  drive select, also controls the motor, 7 = none
	// bit 6    side
	m_speaker->level_w(BIT(data, 0));

	const unsigned drive = (data >> 3) & 7;
	floppy_image_device *floppy = (drive < 2) ? m_floppy[drive]->get_device() : nullptr;
	if (floppy != m_selected)
	{
		if (m_selected)
			m_selected->mon_w(1);
		m_selected = floppy;
		m_fdc->set_floppy(floppy);
		if (floppy)
			floppy->mon_w(0);
	}
	if (floppy)
		floppy->ss_w(BIT(data, 6));
}

u8 olytext_state::drive_r()
{
	// bit 0  drive not ready
	return 0xfe | ((!m_selected || m_selected->ready_r()) ? 1 : 0);
}

u8 olytext_state::pio_pb_r()
{
	// bit 0  NS405 has not yet read the last character
	return 0xfe | m_ardy;
}

void olytext_state::pio_pb_w(u8 data)
{
	// bit 7  character set RAM accessible to the Z80
	m_font_enable = BIT(data, 7);
}

void olytext_state::mem_map(address_map &map)
{
	map(0x0000, 0xbfff).rw(FUNC(olytext_state::low_r), FUNC(olytext_state::low_w));
	map(0xc000, 0xffff).rw(FUNC(olytext_state::common_r), FUNC(olytext_state::common_w));
}

void olytext_state::io_map(address_map &map)
{
	map.global_mask(0xff);
	map.unmap_value_high();
	map(0x00, 0x00).w(FUNC(olytext_state::font_code_w));
	map(0x10, 0x1f).w(FUNC(olytext_state::font_data_w));
	map(0x20, 0x23).rw(m_pio[0], FUNC(z80pio_device::read_alt), FUNC(z80pio_device::write_alt));
	map(0x30, 0x30).rw(m_scc, FUNC(scc8530_device::cb_r), FUNC(scc8530_device::cb_w));
	map(0x31, 0x31).rw(m_scc, FUNC(scc8530_device::db_r), FUNC(scc8530_device::db_w));
	map(0x32, 0x32).rw(m_scc, FUNC(scc8530_device::ca_r), FUNC(scc8530_device::ca_w));
	map(0x33, 0x33).rw(m_scc, FUNC(scc8530_device::da_r), FUNC(scc8530_device::da_w));
	map(0x40, 0x40).w(FUNC(olytext_state::bank_w));
	map(0x50, 0x53).rw(m_fdc, FUNC(wd1772_device::read), FUNC(wd1772_device::write));
	map(0x60, 0x60).w(FUNC(olytext_state::drive_w));
	map(0x64, 0x64).r(FUNC(olytext_state::drive_r));
	map(0x70, 0x73).rw(m_pio[1], FUNC(z80pio_device::read_alt), FUNC(z80pio_device::write_alt));
}


//**************************************************************************
//  NS405 SIDE
//**************************************************************************

u8 olytext_state::tmp_port_r()
{
	// the read strobe enables the output of the PIO and acknowledges the character
	m_pio[0]->strobe_a(0);
	const u8 data = m_to_tmp;
	if (!machine().side_effects_disabled())
		m_pio[0]->strobe_a(1);
	return data;
}

u16 olytext_state::tmp_status_r()
{
	// bit 0  Z80 has read the last answer
	return 0xfffe | m_brdy;
}

u16 olytext_state::tmp_strobe_r()
{
	if (!machine().side_effects_disabled())
	{
		m_pio[0]->strobe_b(0);
		m_pio[0]->strobe_b(1);
	}
	return 0xffff;
}

u16 olytext_state::tmp_font_r(offs_t offset)
{
	const u16 data = m_vram[offset];
	return (data & 0xff00) | m_font[((data & 0xff) << 4) | (m_tmp->scan_count() & 0x0f)];
}

void olytext_state::tmp_font_w(offs_t offset, u16 data, u16 mem_mask)
{
	COMBINE_DATA(&m_vram[offset]);
}

void olytext_state::tmp_program_map(address_map &map)
{
	map(0x0000, 0x0fff).mirror(0x1000).rom().region("tmp", 0);
}

void olytext_state::tmp_display_map(address_map &map)
{
	map(0x0000, 0x07ff).mirror(0x1800).ram().share(m_vram);
	map(0x2000, 0x27ff).mirror(0x1800).rw(FUNC(olytext_state::tmp_font_r), FUNC(olytext_state::tmp_font_w));
	map(0x4000, 0x7fff).r(FUNC(olytext_state::tmp_status_r));
	map(0x8000, 0xffff).r(FUNC(olytext_state::tmp_strobe_r));
}


//**************************************************************************
//  MACHINE CONFIGURATION
//**************************************************************************

static INPUT_PORTS_START( olytext )
	PORT_START("RESET")
	PORT_BIT(1, IP_ACTIVE_HIGH, IPT_OTHER) PORT_NAME("Reset") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(olytext_state::reset_button), 0)
INPUT_PORTS_END

static void olytext_floppies(device_slot_interface &device)
{
	device.option_add("35dd", FLOPPY_35_DD);
}

static const z80_daisy_config daisy_chain[] =
{
	{ "scc" },
	{ "pio0" },
	{ "pio1" },
	{ nullptr }
};

void olytext_state::olytext(machine_config &config)
{
	Z80(config, m_maincpu, 16_MHz_XTAL / 4);
	m_maincpu->set_addrmap(AS_PROGRAM, &olytext_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &olytext_state::io_map);
	m_maincpu->set_daisy_config(daisy_chain);

	NS405(config, m_tmp, 18_MHz_XTAL);
	m_tmp->set_addrmap(AS_PROGRAM, &olytext_state::tmp_program_map);
	m_tmp->set_addrmap(ns405_device::AS_DISPLAY, &olytext_state::tmp_display_map);
	m_tmp->set_screen(m_screen);
	m_tmp->port_in_cb().set(FUNC(olytext_state::tmp_port_r));
	m_tmp->port_out_cb().set([this] (u8 data) { m_from_tmp = data; });

	config.set_maximum_quantum(attotime::from_hz(6000));

	RAM(config, m_ram).set_default_size("128K");

	SCREEN(config, m_screen);
	m_screen->set_color(rgb_t::amber());
	m_screen->set_raw(18_MHz_XTAL, 101 * 9, 0, 80 * 9, 330, 0, 300); // reprogrammed by the NS405
	m_screen->set_screen_update(m_tmp, FUNC(ns405_device::screen_update));

	SPEAKER(config, "mono").front_center();
	SPEAKER_SOUND(config, m_speaker).add_route(ALL_OUTPUTS, "mono", 0.25);

	// NS405 and miscellaneous signals
	Z80PIO(config, m_pio[0], 16_MHz_XTAL / 4);
	m_pio[0]->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_pio[0]->in_pa_callback().set([this] () { return m_from_tmp; });
	m_pio[0]->out_pa_callback().set([this] (u8 data) { m_to_tmp = data; });
	m_pio[0]->out_ardy_callback().set([this] (int state) { m_ardy = state; });
	m_pio[0]->out_ardy_callback().append_inputline(m_tmp, ns405_device::INTR_LINE);
	m_pio[0]->out_brdy_callback().set([this] (int state) { m_brdy = state; });
	m_pio[0]->in_pb_callback().set(FUNC(olytext_state::pio_pb_r));
	m_pio[0]->out_pb_callback().set(FUNC(olytext_state::pio_pb_w));

	// printer
	Z80PIO(config, m_pio[1], 16_MHz_XTAL / 4); // must start before the connector
	centronics_device &centronics(CENTRONICS(config, "centronics", centronics_devices, nullptr));
	output_latch_device &latch(OUTPUT_LATCH(config, "cent_data_out"));
	centronics.set_output_latch(latch);
	m_pio[1]->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_pio[1]->out_pa_callback().set(latch, FUNC(output_latch_device::write));
	m_pio[1]->out_ardy_callback().set("centronics", FUNC(centronics_device::write_strobe)).invert();
	m_pio[1]->in_pb_callback().set([this] () { return u8(0xf9 | (m_busy << 1) | (m_perror << 2)); });
	centronics.ack_handler().set(m_pio[1], FUNC(z80pio_device::strobe_a));
	centronics.busy_handler().set([this] (int state) { m_busy = state; });
	centronics.perror_handler().set([this] (int state) { m_perror = state; });

	// keyboard and V24
	SCC8530(config, m_scc, 16_MHz_XTAL / 4);
	m_scc->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_scc->out_txda_callback().set("v24", FUNC(rs232_port_device::write_txd));
	m_scc->out_dtra_callback().set("v24", FUNC(rs232_port_device::write_dtr));
	m_scc->out_rtsa_callback().set("v24", FUNC(rs232_port_device::write_rts));

	olytext_keyboard_device &keyboard(OLYTEXT_KEYBOARD(config, "keyboard"));
	keyboard.txd_cb().set(m_scc, FUNC(scc8530_device::rxb_w));

	rs232_port_device &v24(RS232_PORT(config, "v24", default_rs232_devices, nullptr));
	v24.rxd_handler().set(m_scc, FUNC(scc8530_device::rxa_w));
	v24.cts_handler().set(m_scc, FUNC(scc8530_device::ctsa_w));
	v24.dcd_handler().set(m_scc, FUNC(scc8530_device::dcda_w));

	// floppy, the Z80 waits for each byte with HALT, and NMI is only possible in this state (there is no handler otherwise)
	INPUT_MERGER_ANY_HIGH(config, "fdcint").output_handler().set("mainnmi", FUNC(input_merger_device::in_w<0>));
	INPUT_MERGER_ALL_HIGH(config, "mainnmi").output_handler().set_inputline(m_maincpu, INPUT_LINE_NMI);
	m_maincpu->halt_cb().set("mainnmi", FUNC(input_merger_device::in_w<1>));
	WD1772(config, m_fdc, 16_MHz_XTAL / 2);
	m_fdc->intrq_wr_callback().set("fdcint", FUNC(input_merger_device::in_w<0>));
	m_fdc->drq_wr_callback().set("fdcint", FUNC(input_merger_device::in_w<1>));
	FLOPPY_CONNECTOR(config, m_floppy[0], olytext_floppies, "35dd", floppy_image_device::default_mfm_floppy_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_floppy[1], olytext_floppies, "35dd", floppy_image_device::default_mfm_floppy_formats).enable_sound(true);
}


//**************************************************************************
//  ROM DEFINITIONS
//**************************************************************************

ROM_START( olytext )
	ROM_REGION( 0x1000, "maincpu", 0 )
	ROM_LOAD( "1220-040_700.bin",   0x0000, 0x1000, CRC(1df4b31f) SHA1(af3a275d9853d8d23ef091549d7c659cbdb257f3) )

	ROM_REGION( 0x1000, "tmp", 0 ) // firmware for the NS405
	ROM_LOAD( "1220-041_33702.bin", 0x0000, 0x1000, CRC(a6d39c2a) SHA1(b7a4c65edc7d46d1ab8b0b3aa52141c61c66bf32) )
ROM_END

} // anonymous namespace


//**************************************************************************
//  SYSTEM DRIVERS
//**************************************************************************

//   YEAR  NAME     PARENT COMPAT MACHINE  INPUT    CLASS          INIT        COMPANY                  FULLNAME               FLAGS
COMP(1985, olytext, 0,     0,     olytext, olytext, olytext_state, empty_init, "Olympia International", "Olympia Olytext 20", MACHINE_IMPERFECT_GRAPHICS | MACHINE_SUPPORTS_SAVE )
