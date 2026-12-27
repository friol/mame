// license:BSD-3-Clause
// copyright-holders:Carl, friol
/***************************************************************************

    Philips :YES (1985)

    80186 based computer, compatible with the IBM PC only through its BIOS.
    DOS Plus and a boot menu are in ROM. A disk is bootable without them if
    the OEM label of its boot sector is ":YES".

    The BIOS is version 1.00, for the "release 1" machines. The later release 2
    has a gate array, and some of the programs supplied with MS-DOS need it.

    YESTALK needs the VT100 emulation of the BIOS, which is off by default
    (INT 5D with AX=1030, CL=1). Character output in the graphics modes needs a
    font to be loaded (GRAPHCHS).

    More information: https://www.seasip.info/VintagePC/yes.html

    I/O ports (peripheral chip selects of the 80186 start at 0400):
      0400-041E  8256 MUART
                   P1.0 printer selected       P1.4 printer busy
                   P1.1 printer strobe (out)   P1.5 disk change
                   P1.3 vertical sync          P1.6 RTS? (out)
                   P1.7 keyboard strobe        P2   printer data (out)
      0480-0486  WD2793 (*)
      0500-0502  6845
      0580       bits 0-3: drive select, bit 4: side, bit 5: ? (set with a
                 drive unless the disk parameters say otherwise),
                 bit 6: keyboard reset, bit 7: ? (pulsed before a disk reset)
      05A0       keyboard data
      05C0-05DE  palette, inverted
      05E0       read: bits 6-7: monitor type, bit 0: 0 if the Professional
                 Expansion Board is present
                 write: bits 0-3: video mode, bit 4: display enable,
                 bit 5: speaker, bit 6: blink phase, bit 7: FM/MFM
      066E       expansion board: RTC data, mouse status
      0676       expansion board: mouse data
      067A-067C  expansion board: SASI, RTC control

    (*) the BIOS sets bit 3 of the read and write commands to the side number,
        so the FDC cannot be a WD2797 as reported elsewhere.

    The last 64K of the RAM are the video memory. Every line takes 160 bytes,
    text is at E760 and the four lines of a graphics row are 16K apart.

    TODO:
    - Professional Expansion Board (SASI, RTC, mouse)
    - serial port (not emulated by the 8256 device)
    - the video clock is guessed from the CRTC parameters
    - the effect of the text attributes on the palette is guessed
    - the keyboard is simulated

***************************************************************************/

#include "emu.h"

#include "yes_kbd.h"

#include "bus/centronics/ctronics.h"
#include "cpu/i86/i186.h"
#include "imagedev/floppy.h"
#include "machine/i8256.h"
#include "machine/output_latch.h"
#include "machine/ram.h"
#include "machine/wd_fdc.h"
#include "sound/spkrdev.h"
#include "video/mc6845.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"


namespace {

class yes_state : public driver_device
{
public:
	yes_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_ram(*this, RAM_TAG),
		m_fdc(*this, "fdc"),
		m_floppy(*this, "fdc:%u", 0U),
		m_crtc(*this, "crtc"),
		m_palette(*this, "palette"),
		m_uart(*this, "muart"),
		m_keyboard(*this, "keyboard"),
		m_centronics(*this, "centronics"),
		m_speaker(*this, "speaker"),
		m_chargen(*this, "chargen"),
		m_monitor(*this, "MONITOR"),
		m_phosphor(*this, "PHOSPHOR")
	{ }

	void yes(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	required_device<i80186_cpu_device> m_maincpu;
	required_device<ram_device> m_ram;
	required_device<wd2793_device> m_fdc;
	required_device_array<floppy_connector, 4> m_floppy;
	required_device<hd6845s_device> m_crtc;
	required_device<palette_device> m_palette;
	required_device<i8256_device> m_uart;
	required_device<yes_keyboard_device> m_keyboard;
	required_device<centronics_device> m_centronics;
	required_device<speaker_sound_device> m_speaker;
	required_region_ptr<u8> m_chargen;
	required_ioport m_monitor;
	required_ioport m_phosphor;

	emu_timer *m_motor_timer = nullptr;
	u16 *m_vram = nullptr;
	u8 m_drive = 0;
	u8 m_video_mode = 0;
	u8 m_palette_data[16]{};
	int m_printer_busy = 0;
	int m_printer_select = 0;

	void io_map(address_map &map) ATTR_COLD;
	void program_map(address_map &map) ATTR_COLD;

	TIMER_CALLBACK_MEMBER(motor_off);

	floppy_image_device *selected_floppy();
	void drive_w(u8 data);
	void palette_w(offs_t offset, u8 data);
	u8 system_r();
	void system_w(u8 data);
	u8 port1_r();
	void port1_w(u8 data);

	MC6845_UPDATE_ROW(crtc_update_row);
};


void yes_state::program_map(address_map &map)
{
	map.unmap_value_high();
	// RAM is installed at 00000 by machine_start
	// expansion ROMs are searched at D0000 and E0000
	map(0xf0000, 0xfffff).rom().region("bios", 0);
}

void yes_state::io_map(address_map &map)
{
	map.unmap_value_high();
	map(0x0400, 0x041f).rw(m_uart, FUNC(i8256_device::read), FUNC(i8256_device::write));
	map(0x0480, 0x0487).rw(m_fdc, FUNC(wd2793_device::read), FUNC(wd2793_device::write)).umask16(0x00ff);
	map(0x0500, 0x0500).w(m_crtc, FUNC(hd6845s_device::address_w));
	map(0x0502, 0x0502).rw(m_crtc, FUNC(hd6845s_device::register_r), FUNC(hd6845s_device::register_w));
	map(0x0580, 0x0580).w(FUNC(yes_state::drive_w));
	map(0x05a0, 0x05a0).r(m_keyboard, FUNC(yes_keyboard_device::read));
	map(0x05c0, 0x05df).w(FUNC(yes_state::palette_w)).umask16(0x00ff);
	map(0x05e0, 0x05e0).rw(FUNC(yes_state::system_r), FUNC(yes_state::system_w));
}


static INPUT_PORTS_START(yes)
	PORT_START("MONITOR")
	PORT_CONFNAME(0xc0, 0x40, "Monitor")
	PORT_CONFSETTING(0x00, "Colour (TTL)")
	PORT_CONFSETTING(0x40, "Monochrome (TTL)")
	PORT_CONFSETTING(0x80, "Colour (composite)")
	PORT_CONFSETTING(0xc0, "Colour (SCART)")

	PORT_START("PHOSPHOR")
	PORT_CONFNAME(0x03, 0x00, "Monochrome Monitor Phosphor") PORT_CONDITION("MONITOR", 0xc0, EQUALS, 0x40)
	PORT_CONFSETTING(0x00, "Amber")
	PORT_CONFSETTING(0x01, "Green")
	PORT_CONFSETTING(0x02, "White")
INPUT_PORTS_END


void yes_state::machine_start()
{
	m_maincpu->space(AS_PROGRAM).install_ram(0x00000, m_ram->size() - 1, m_ram->pointer());
	m_vram = m_ram->pointer<u16>() + (m_ram->size() - 0x10000) / 2;

	m_motor_timer = timer_alloc(FUNC(yes_state::motor_off), this);

	save_item(NAME(m_drive));
	save_item(NAME(m_video_mode));
	save_item(NAME(m_palette_data));
	save_item(NAME(m_printer_busy));
	save_item(NAME(m_printer_select));
}

void yes_state::machine_reset()
{
	drive_w(0);
	system_w(0);
}


//  floppy disks

floppy_image_device *yes_state::selected_floppy()
{
	for (int i = 0; i < 4; i++)
		if (BIT(m_drive, i))
			return m_floppy[i]->get_device();

	return nullptr;
}

TIMER_CALLBACK_MEMBER(yes_state::motor_off)
{
	for (auto &connector : m_floppy)
		if (floppy_image_device *const floppy = connector->get_device())
			floppy->mon_w(1);
}

void yes_state::drive_w(u8 data)
{
	m_drive = data;

	floppy_image_device *const floppy = selected_floppy();
	m_fdc->set_floppy(floppy);
	if (floppy)
		floppy->ss_w(BIT(data, 4));

	// there is no separate motor bit, assume that a monostable keeps the drives spinning
	if (data & 0x0f)
	{
		for (auto &connector : m_floppy)
			if (floppy_image_device *const dev = connector->get_device())
				dev->mon_w(0);
		m_motor_timer->adjust(attotime::never);
	}
	else if (m_motor_timer->expire().is_never())
		m_motor_timer->adjust(attotime::from_seconds(2));

	m_keyboard->reset_w(BIT(data, 6));
}


//  system control

u8 yes_state::system_r()
{
	// the machine has 128K without the expansion board
	return m_monitor->read() | 0x3e | (m_ram->size() == 0x20000 ? 1 : 0);
}

void yes_state::system_w(u8 data)
{
	m_video_mode = data;
	m_speaker->level_w(BIT(data, 5));
	m_fdc->dden_w(BIT(data, 7));
}

u8 yes_state::port1_r()
{
	floppy_image_device *const floppy = selected_floppy();

	return 0xce |
			(m_printer_select ? 0x01 : 0) |
			(m_printer_busy ? 0x10 : 0) |
			((!floppy || floppy->dskchg_r()) ? 0x20 : 0);
}

void yes_state::port1_w(u8 data)
{
	m_centronics->write_strobe(BIT(data, 1));
}


//  video

void yes_state::palette_w(offs_t offset, u8 data)
{
	// intensity, blue, green, red
	const u8 color = ~data & 0x0f;
	m_palette_data[offset] = color;

	const u8 level = BIT(color, 3) ? 0x55 : 0;
	const auto gun = [color, level] (int bit) { return u8((BIT(color, bit) ? 0xaa : 0) + level); };
	m_palette->set_pen_color(offset, gun(0), gun(1), gun(2));

	// monochrome monitors only have video and intensity
	static constexpr rgb_t phosphors[3] = { rgb_t::amber(), rgb_t::green(), rgb_t::white() };
	const u8 luma = ((color & 7) ? 0xaa : 0) + level;
	for (int i = 0; i < 3; i++)
	{
		const rgb_t tint = phosphors[i];
		m_palette->set_pen_color(16 * (i + 1) + offset, tint.r() * luma / 255, tint.g() * luma / 255, tint.b() * luma / 255);
	}
}

MC6845_UPDATE_ROW(yes_state::crtc_update_row)
{
	u32 *dest = &bitmap.pix(y);

	if (!BIT(m_video_mode, 4))
	{
		std::fill_n(dest, x_count * 16, rgb_t::black());
		return;
	}

	const pen_t *const pens = m_palette->pens() + ((m_monitor->read() == 0x40) ? (16 * (m_phosphor->read() + 1)) : 0);

	// a CRTC character is two words, or 16 dots
	for (int column = 0; column < x_count * 2; column++)
	{
		if (BIT(m_video_mode, 1)) // text
		{
			const bool wide = BIT(m_video_mode, 0);
			if (wide && BIT(column, 0))
				continue; // only even words are used

			const u16 data = m_vram[(ma * 2 + column) & 0x7fff];
			const u8 attr = data >> 8;
			u8 fg = (attr & 3) | (BIT(attr, 3) << 2);
			const u8 bg = (attr >> 4) & 3;
			u8 dots = m_chargen[(BIT(attr, 6) << 12) | ((data & 0xff) << 4) | (ra & 0x0f)];

			if (BIT(attr, 2) && ra == 9) // underline, position guessed
				dots = 0xff;
			if (BIT(attr, 7) && BIT(m_video_mode, 6))
				fg = bg;

			for (int i = 7; i >= 0; i--)
			{
				*dest++ = pens[BIT(dots, i) ? fg : bg];
				if (wide)
					*dest++ = pens[BIT(dots, i) ? fg : bg];
			}
		}
		else // graphics
		{
			const u16 data = m_vram[((ma * 2 + column) & 0x1fff) | ((ra & 3) << 13)];
			const u8 lo = data & 0xff;
			const u8 hi = data >> 8;

			if (BIT(m_video_mode, 3)) // 320 pixels, 16 colours
			{
				for (int i = 6; i >= 0; i -= 2)
				{
					const u8 color = BIT(lo, i, 2) | (BIT(hi, i, 2) << 2);
					*dest++ = pens[color];
					*dest++ = pens[color];
				}
			}
			else if (BIT(m_video_mode, 2)) // 640 pixels, 4 colours
			{
				for (int i = 7; i >= 0; i--)
					*dest++ = pens[BIT(lo, i) | (BIT(hi, i) << 1)];
			}
			else // 160 pixels, 16 colours, upper byte unused
			{
				for (int i = 4; i >= 0; i -= 4)
				{
					std::fill_n(dest, 4, pens[BIT(lo, i, 4)]);
					dest += 4;
				}
			}
		}
	}
}


static void floppy_formats(format_registration &fr)
{
	fr.add_mfm_containers();
	fr.add_pc_formats();
}

static void yes_floppies(device_slot_interface &device)
{
	device.option_add("35dd", FLOPPY_35_DD);
}

void yes_state::yes(machine_config &config)
{
	/* basic machine hardware */
	I80186(config, m_maincpu, 16_MHz_XTAL);
	m_maincpu->set_addrmap(AS_PROGRAM, &yes_state::program_map);
	m_maincpu->set_addrmap(AS_IO, &yes_state::io_map);
	m_maincpu->read_slave_ack_callback().set(m_uart, FUNC(i8256_device::inta_r));

	RAM(config, m_ram).set_bits(16).set_default_size("256K").set_extra_options("128K,640K");

	I8256(config, m_uart, 16_MHz_XTAL / 8);
	m_uart->int_callback().set(m_maincpu, FUNC(i80186_cpu_device::int1_w));
	m_uart->in_p1_callback().set(FUNC(yes_state::port1_r));
	m_uart->out_p1_callback().set(FUNC(yes_state::port1_w));
	m_uart->out_p2_callback().set("cent_data_out", FUNC(output_latch_device::write));

	YES_KEYBOARD(config, m_keyboard);
	m_keyboard->strobe_handler().set(m_uart, FUNC(i8256_device::write_p17));

	WD2793(config, m_fdc, 16_MHz_XTAL / 16);
	m_fdc->intrq_wr_callback().set(m_maincpu, FUNC(i80186_cpu_device::int2_w));
	m_fdc->drq_wr_callback().set(m_maincpu, FUNC(i80186_cpu_device::drq1_w));

	FLOPPY_CONNECTOR(config, m_floppy[0], yes_floppies, "35dd", floppy_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_floppy[1], yes_floppies, "35dd", floppy_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_floppy[2], yes_floppies, nullptr, floppy_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_floppy[3], yes_floppies, nullptr, floppy_formats).enable_sound(true);

	/* video hardware */
	constexpr XTAL VIDEO_CLOCK = 14.318181_MHz_XTAL; // guessed, gives plausible line rates in all the modes

	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(VIDEO_CLOCK, 55 * 16, 0, 640, 283, 0, 250);
	screen.set_screen_update("crtc", FUNC(hd6845s_device::screen_update));

	PALETTE(config, m_palette).set_entries(16 * 4); // colour, amber, green and white monitors

	HD6845S(config, m_crtc, VIDEO_CLOCK / 16);
	m_crtc->set_screen("screen");
	m_crtc->set_show_border_area(false);
	m_crtc->set_char_width(16);
	m_crtc->set_update_row_callback(FUNC(yes_state::crtc_update_row));
	m_crtc->out_vsync_callback().set(m_uart, FUNC(i8256_device::write_p13));

	/* sound hardware */
	SPEAKER(config, "mono").front_center();
	SPEAKER_SOUND(config, m_speaker).add_route(ALL_OUTPUTS, "mono", 0.50);

	/* printer */
	CENTRONICS(config, m_centronics, centronics_devices, nullptr);
	m_centronics->busy_handler().set([this] (int state) { m_printer_busy = state; });
	m_centronics->select_handler().set([this] (int state) { m_printer_select = state; });

	output_latch_device &latch(OUTPUT_LATCH(config, "cent_data_out"));
	m_centronics->set_output_latch(latch);
}


ROM_START(yes)
	ROM_REGION16_LE(0x10000,"bios", 0)
	ROMX_LOAD("yes_23484.bin", 0x0001, 0x8000, CRC(3530cce3) SHA1(f888f3c291c405f6cb873b5f8ba00eb638947cbb), ROM_SKIP(1))
	ROMX_LOAD("yes_23494.bin", 0x0000, 0x8000, CRC(6d58b50f) SHA1(63af83c4055395a086c014f66dabbac1a728fb14), ROM_SKIP(1))

	ROM_REGION(0x2000, "chargen", 0)
	ROM_LOAD( "yes_23502.bin", 0x0000, 0x2000, CRC(e3324683) SHA1(87c3a6cb7fbe982f88abb85426785228c2b33bb7))
ROM_END

} // anonymous namespace


COMP( 1985, yes, 0, 0, yes, yes, yes_state, empty_init, "Philips", ":YES", 0 )
