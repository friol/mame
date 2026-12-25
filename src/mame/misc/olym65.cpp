// license:BSD-3-Clause
// copyright-holders:
/*
  Olympic Video Gaming R6511-based encrypted system

  Wild Card (v2.0)
  Black Jack (v5.04)

  Both sets use the same GFX ROMs.

  Wild Card only uses the main board.
  Black Jack is an upgrade kit for Wild Card and also uses the I/O board.
  Black Jack has a hopper tied to the I/O board.

  The I/O board also controls hard meters, coin input, door switch/optic
  and button switches, BUT Black Jack is wired to the edge connector for
  buttons still and the I/O board section for switches is not used.


  Main Board:
  -----------

  CPU:         R6511AQ (U19)
  Video CRTC:  MC6845P (U2)
  Sound:       AY8910 (U1)

  PRG ROMs:    3x 27C128 (U34, U35, U36)
  GFX ROMs:    2x 2732 (but they used 27C64 and tied the not used pins to +5V)(U27 and U28)
               1x 27C64 (U29)

  RAM:         2x 6116 (U21, U22)
  NVRAM:       Dallas 48Z02 (U40)

  Bipolar PROMs:  1x 74S288 (U10)
                  1x 74S472 (U45)

  PLDs:        2x PAL16L8 (U4, U5)
               2x PAL10L8 (U7, U8)

  Xtal 10 MHz.


  IO Board:
  ---------

  CPU:         R6511AQ (U25)
  I/O ROM:     1x 27C512 (U26)

  NVRAM:       Dallas 48Z02 (U27)

  I/O devices: 2x PIAs 6821 (U23, U24)
  Sound:       AY8910 (U19)

  PLDs:        1x PAL16L8 (U5)

  Xtal 4.0 MHz.


  Notes:
  - Program ROM data lines are XORed with a value depending on A0-A5. Wild
    Card sums its program ROMs at power on and compares the result against
    the word at $BFF0, which matches with the ROM addresses used here.
  - U34 is split: the first half is at $2000, the second one at $A000.
  - PA5 of the CPU gates the vsync NMI.
  - There are no vectors at $FFFA-$FFFF in the ROMs (blank area). The ROM has
    a jump table at $2004 with NMI, reset and IRQ entries, in vector order.
    Presumably one of the PALs generates the vectors.

  TODO:
  - The color PROMs aren't dumped. The background may be another color.
  - AY8910 clock divider isn't verified.
  - Unknown inputs, port A bit 1 and lamps.
  - Black Jack needs the I/O board, whose ROM isn't dumped.
*/

#include "emu.h"

#include "cpu/m6502/r6511.h"
#include "machine/nvram.h"
#include "sound/ay8910.h"
#include "video/mc6845.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"

#include <algorithm>


namespace {

class olym65_state : public driver_device
{
public:
	olym65_state(machine_config const &mconfig, device_type type, char const *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_ay(*this, "ay"),
		m_gfxdecode(*this, "gfxdecode"),
		m_palette(*this, "palette"),
		m_videoram(*this, "videoram"),
		m_colorram(*this, "colorram"),
		m_nvram(*this, "nvram"),
		m_keys(*this, "KEY%u", 0U)
	{ }

	void olym65(machine_config &config) ATTR_COLD;

	void init_olym65() ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;

private:
	required_device<r6511_device> m_maincpu;
	required_device<ay8910_device> m_ay;
	required_device<gfxdecode_device> m_gfxdecode;
	required_device<palette_device> m_palette;
	required_shared_ptr<uint8_t> m_videoram;
	required_shared_ptr<uint8_t> m_colorram;
	required_shared_ptr<uint8_t> m_nvram;
	required_ioport_array<4> m_keys;

	bool m_nmi_enable = false;
	bool m_vsync = false;
	uint8_t m_key_select = 0xff;
	uint8_t m_meters = 0;

	void nvram_init(nvram_device &nvram, void *base, size_t size);
	void palette_init(palette_device &palette) const ATTR_COLD;
	MC6845_UPDATE_ROW(update_row);

	uint8_t vectors_r(offs_t offset);
	void update_nmi();
	void vsync_w(int state);
	void porta_w(uint8_t data);
	uint8_t keys_r();
	void portb_w(uint8_t data);
	void portd_w(uint8_t data);
	void meters_w(uint8_t data);
	uint8_t meters_r();

	void program_map(address_map &map) ATTR_COLD;
};


void olym65_state::machine_start()
{
	save_item(NAME(m_nmi_enable));
	save_item(NAME(m_vsync));
	save_item(NAME(m_key_select));
	save_item(NAME(m_meters));
}


void olym65_state::nvram_init(nvram_device &nvram, void *base, size_t size)
{
	uint8_t *const data = static_cast<uint8_t *>(base);
	std::fill_n(data, size, 0x00);

	// Signature checked at power on. The program writes it if it's missing, but can't clear the resulting
	// error by itself: this was probably done with a separate memory clear program.
	std::copy_n(memregion("maincpu")->base() + 0x4286, 8, &data[0x7f8]);
	std::fill_n(&data[0x7f4], 4, ' '); // "cleared by" text
}


void olym65_state::palette_init(palette_device &palette) const
{
	// The PROM is borrowed from Golden Poker (0000IBGR). Its first half agrees with the color names shown
	// by the color bar test, except for black, which uses the second half: that part is a guess.
	uint8_t const *const color_prom = memregion("proms")->base();

	for (int i = 0; i < 0x80; i++)
	{
		int const level = BIT(color_prom[i], 3) ? 0xff : 0xd0;
		rgb_t const color(
				BIT(color_prom[i], 0) * level,
				BIT(color_prom[i], 1) * level,
				BIT(color_prom[i], 2) * level);
		palette.set_pen_color(i, color);
		palette.set_pen_color(i | 0x80, (i & 7) ? rgb_t::black() : color);
	}
}

MC6845_UPDATE_ROW(olym65_state::update_row)
{
	/*
	    attribute bits
	    7654 3210
	    x--- ----   not seen in use
	    -xxx xx--   color
	    ---- --x-   tile code bit 8 (also enables U27 and U28)
	    ---- ---x   tile code bit 9
	*/
	gfx_element *const gfx = m_gfxdecode->gfx(0);

	for (int column = 0; column < x_count; column++)
	{
		uint16_t const offset = (ma + column) & 0x7ff;
		uint8_t const attr = m_colorram[offset];
		uint16_t const code = (BIT(attr, 0) << 9) | (BIT(attr, 1) << 8) | m_videoram[offset];
		uint8_t const *const src = gfx->get_data(code) + (ra & 7) * gfx->rowbytes();
		pen_t const *const pens = &m_palette->pen(BIT(attr, 2, 5) * gfx->granularity());

		for (int x = 0; x < 8; x++)
			bitmap.pix(y, column * 8 + x) = pens[src[x]];
	}
}


uint8_t olym65_state::vectors_r(offs_t offset)
{
	static constexpr uint8_t vectors[6] = { 0x04, 0x20, 0x07, 0x20, 0x0a, 0x20 };
	return vectors[offset];
}

void olym65_state::update_nmi()
{
	m_maincpu->set_input_line(INPUT_LINE_NMI, (m_nmi_enable && m_vsync) ? ASSERT_LINE : CLEAR_LINE);
}

void olym65_state::vsync_w(int state)
{
	m_vsync = state;
	update_nmi();
}

void olym65_state::porta_w(uint8_t data)
{
	// bit 5 enables the vsync NMI, it's low while servicing interrupts
	m_nmi_enable = BIT(data, 5);
	update_nmi();

	// other bits: 0 = watchdog?, 1 = unknown (always high), 3 = high while the door is open
}

uint8_t olym65_state::keys_r()
{
	// the program locks up if bit 5 is low
	uint8_t data = 0xff;
	for (int i = 0; i < 4; i++)
		if (!BIT(m_key_select, i))
			data &= m_keys[i]->read();
	return data;
}

void olym65_state::portb_w(uint8_t data)
{
	m_key_select = data;
}

void olym65_state::portd_w(uint8_t data)
{
	// bits 0-4 = hold lamps, 5 = take score lamp?, 6-7 = red and black lamps?
	logerror("%s: lamps %02x\n", machine().describe_context(), data);
}

void olym65_state::meters_w(uint8_t data)
{
	m_meters = data;
}

uint8_t olym65_state::meters_r()
{
	// the program checks that the meter drivers follow the outputs
	return ~m_meters;
}


void olym65_state::program_map(address_map &map)
{
	map(0x0300, 0x0300).w("crtc", FUNC(mc6845_device::address_w));
	map(0x0301, 0x0301).w("crtc", FUNC(mc6845_device::register_w));
	map(0x0400, 0x0400).rw(m_ay, FUNC(ay8910_device::data_r), FUNC(ay8910_device::data_w));
	map(0x0401, 0x0401).w(m_ay, FUNC(ay8910_device::address_w));
	map(0x0800, 0x0fff).ram().share(m_nvram);
	map(0x1000, 0x17ff).ram().share(m_videoram);
	map(0x1800, 0x1fff).ram().share(m_colorram);
	map(0x2000, 0x7fff).rom().region("maincpu", 0x2000);
	map(0xa000, 0xffff).rom().region("maincpu", 0xa000);
	map(0xfffa, 0xffff).r(FUNC(olym65_state::vectors_r));
}


static INPUT_PORTS_START( olym65wc )
	PORT_START("KEY0")
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_GAMBLE_DEAL )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_UNKNOWN ) // half stake? No effect seen
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_GAMBLE_D_UP )
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_OTHER ) PORT_NAME("Reserve") PORT_CODE(KEYCODE_R)
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("KEY1")
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_GAMBLE_TAKE )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_GAMBLE_HIGH ) PORT_NAME("Red / Next Option")
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_GAMBLE_LOW ) PORT_NAME("Black / Last Option")
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("KEY2")
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_POKER_HOLD1 ) PORT_NAME("Hold 1 / Bet 1")
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_POKER_HOLD2 ) PORT_NAME("Hold 2 / Bet 2")
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_POKER_HOLD3 ) PORT_NAME("Hold 3 / Bet 3")
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_POKER_HOLD4 ) PORT_NAME("Hold 4 / Bet 4")
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_POKER_HOLD5 ) PORT_NAME("Hold 5 / Bet 5")
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("KEY3")
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_OTHER ) PORT_NAME("Door") PORT_CODE(KEYCODE_O) PORT_TOGGLE
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_GAMBLE_BOOK ) PORT_NAME("Attendant Key")
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_GAMBLE_KEYOUT ) PORT_NAME("Payout Key")
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_COIN1 ) PORT_IMPULSE(4)
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )
INPUT_PORTS_END


static const gfx_layout tilelayout =
{
	8, 8,
	RGN_FRAC(1,3),
	3,
	{ 0, RGN_FRAC(1,3), RGN_FRAC(2,3) },
	{ STEP8(0, 1) },
	{ STEP8(0, 8) },
	8*8
};

static GFXDECODE_START( gfx_olym65 )
	GFXDECODE_ENTRY( "tiles", 0, tilelayout, 0, 32 )
GFXDECODE_END


void olym65_state::olym65(machine_config &config)
{
	// 1.25 MHz internal clock: gives a 1 kHz timer interrupt and 9600 baud (approx.) on the serial link
	R6511(config, m_maincpu, 10_MHz_XTAL / 4);
	m_maincpu->set_addrmap(AS_PROGRAM, &olym65_state::program_map);
	m_maincpu->pa_out_cb().set(FUNC(olym65_state::porta_w));
	m_maincpu->pb_out_cb().set(FUNC(olym65_state::portb_w));
	m_maincpu->pc_in_cb().set(FUNC(olym65_state::keys_r));
	m_maincpu->pd_out_cb().set(FUNC(olym65_state::portd_w));

	NVRAM(config, "nvram").set_custom_handler(FUNC(olym65_state::nvram_init)); // Dallas 48Z02

	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(10_MHz_XTAL / 2, 40*8, 0, 32*8, 39*8, 0, 32*8);
	screen.set_screen_update("crtc", FUNC(mc6845_device::screen_update));

	mc6845_device &crtc(MC6845(config, "crtc", 10_MHz_XTAL / 16)); // gives 15.625 kHz / 50.08 Hz
	crtc.set_screen("screen");
	crtc.set_show_border_area(false);
	crtc.set_char_width(8);
	crtc.set_update_row_callback(FUNC(olym65_state::update_row));
	crtc.out_vsync_callback().set(FUNC(olym65_state::vsync_w));

	GFXDECODE(config, m_gfxdecode, m_palette, gfx_olym65);
	PALETTE(config, m_palette, FUNC(olym65_state::palette_init), 256);

	SPEAKER(config, "mono").front_center();
	AY8910(config, m_ay, 10_MHz_XTAL / 8); // divider not verified
	m_ay->port_a_write_callback().set(FUNC(olym65_state::meters_w));
	m_ay->port_b_read_callback().set(FUNC(olym65_state::meters_r));
	m_ay->add_route(ALL_OUTPUTS, "mono", 0.75);
}


ROM_START( olym65wc )
	ROM_REGION( 0x10000, "maincpu", 0 )
	ROM_LOAD( "wild_card_u34_v2.0__27c128.u34", 0x2000, 0x2000, CRC(24e422a6) SHA1(d8e84af682a773cd913c88c0cf86d501e7d49290) )
	ROM_CONTINUE(0xa000, 0x2000)
	ROM_LOAD( "wild_card_u35_v2.0__27c128.u35", 0x4000, 0x4000, CRC(1a155c3c) SHA1(ec89848d7e8c60bcbb63c31b319a146131d7e678) )
	ROM_LOAD( "wild_card_u36_v2.0__27c128.u36", 0xc000, 0x4000, CRC(4e4a8bbc) SHA1(05219847b92f54af0b6e098e048265a8dbec7800) )

	ROM_REGION( 0x6000, "tiles", ROMREGION_ERASE00 ) // U27 and U28 are only used for the cards
	ROM_LOAD( "wild_card_v2.0_u28_gfx__2732.u28", 0x0800, 0x0800, CRC(cbf49e79) SHA1(227c2628e9d70008e3f116638e05b57184463cf3) )
	ROM_CONTINUE(0x1800, 0x0800)
	ROM_LOAD( "wild_card_v2.0_u27_gfx__2732.u27", 0x2800, 0x0800, CRC(5469dcf4) SHA1(e5f8573eb6963eb63bc4d7022b8fc0d6b83a5d92) )
	ROM_CONTINUE(0x3800, 0x0800)
	ROM_LOAD( "wild_card_u29_v2.0_text__27c64.u29", 0x4000, 0x2000, CRC(382a2a19) SHA1(99e9d1b7b1a7b6d8d17e677b12e2bd1a4fcd51d9) ) // text, title and 3rd bitplane for the cards
	ROM_IGNORE(0x2000) // identical halves

	ROM_REGION( 0x0100, "proms", 0 )
	ROM_LOAD( "bprom.bin",     0x0000, 0x0100, BAD_DUMP CRC(7f31066b) SHA1(15420780ec6b2870fc4539ec3afe4f0c58eedf12) )  // borrowed from Golden Poker, seems to match
ROM_END

ROM_START( olym65bj )
	ROM_REGION( 0x10000, "maincpu", 0 )
	ROM_LOAD( "black_jack_v5.04_hx1.u34", 0x2000, 0x2000, CRC(b1ce68da) SHA1(4ed10b7d77cd45a3233b55f852147e19313c5d22) )
	ROM_CONTINUE(0xa000, 0x2000)
	ROM_LOAD( "black_jack_v5.04_hx2.u35", 0x4000, 0x4000, CRC(d6da3199) SHA1(062595ba775b1548d9acdeeb5c44057a220a5aa0) )
	ROM_LOAD( "black_jack_v5.04_hx3.u36", 0xc000, 0x4000, CRC(f8b1d506) SHA1(5e4b2c20601526e3e8e76e981e1c37d535a046cb) )

	ROM_REGION( 0x6000, "tiles", ROMREGION_ERASE00 ) // U27 and U28 are only used for the cards
	ROM_LOAD( "gfx__2732.u28", 0x0800, 0x0800, CRC(cbf49e79) SHA1(227c2628e9d70008e3f116638e05b57184463cf3) )
	ROM_CONTINUE(0x1800, 0x0800)
	ROM_LOAD( "gfx__2732.u27", 0x2800, 0x0800, CRC(5469dcf4) SHA1(e5f8573eb6963eb63bc4d7022b8fc0d6b83a5d92) )
	ROM_CONTINUE(0x3800, 0x0800)
	ROM_LOAD( "v2.0_text__27c64.u29", 0x4000, 0x2000, CRC(382a2a19) SHA1(99e9d1b7b1a7b6d8d17e677b12e2bd1a4fcd51d9) ) // text, title and 3rd bitplane for the cards
	ROM_IGNORE(0x2000) // identical halves

	ROM_REGION( 0x0800, "dallas", 0 )    // original Dallas NVRAM, for reverse-engineering purposes.
	ROM_LOAD( "black_jack_v5.04__dallas.u40", 0x0000, 0x0800, CRC(64f6b4ed) SHA1(baa3451ac3b275bf4d771bc3dd14a032fe77cd1c) )

	ROM_REGION( 0x0100, "proms", 0 )
	ROM_LOAD( "bprom.bin",     0x0000, 0x0100, BAD_DUMP CRC(7f31066b) SHA1(15420780ec6b2870fc4539ec3afe4f0c58eedf12) )  // borrowed from Golden Poker, seems to match
ROM_END


void olym65_state::init_olym65()
{
	uint8_t *const rom = memregion("maincpu")->base();

	for (int i = 0x2000; i < 0x10000; i++)
	{
		if (BIT(i, 0)) rom[i] ^= 0x02;
		if (BIT(i, 1)) rom[i] ^= 0x04;
		if (BIT(i, 2)) rom[i] ^= 0x09;
		if (BIT(i, 3)) rom[i] ^= 0x20;
		if (BIT(i, 4)) rom[i] ^= 0x40;
		if (BIT(i, 5)) rom[i] ^= 0x90;
	}
}

} // anonymous namespace


//    YEAR  NAME      PARENT  MACHINE  INPUT     CLASS         INIT         ROT   COMPANY                         FULLNAME                                                        FLAGS
GAME( 1989, olym65wc, 0,      olym65,  olym65wc, olym65_state, init_olym65, ROT0, "Olympic Video Gaming PTY LTD", "Wild Card (Olympic Games, v2.0)",                              MACHINE_IMPERFECT_COLORS | MACHINE_SUPPORTS_SAVE )
GAME( 1989, olym65bj, 0,      olym65,  olym65wc, olym65_state, init_olym65, ROT0, "Olympic Video Gaming PTY LTD", "Black Jack (Olympic Games, v5.04, upgrade kit for Wild Card)", MACHINE_NOT_WORKING | MACHINE_IMPERFECT_COLORS | MACHINE_SUPPORTS_SAVE )
