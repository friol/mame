// license:BSD-3-Clause
// copyright-holders:

/*
Jin Sanse (Sealy)

PCB is marked 1998 SEALY

Main components:
P8031AH CPU
12.0000 MHz XTAL (near CPU)
HM6116LP-4 RAM
MC68B21P PIA
MC6821P PIA
UM6845EA CRTC
KC89C502 (probably a clone of one the YM sound chips)
U6295 sample player (Oki M6295 compatible)
XLS28C16AP-150 parallel EEPROM
VCA625971 HONG KONG 9523 A N (84-pin PLCC)
unmarked chip with NCA64523 on the bottom side (84-pin PLCC)
10.240 MHz XTAL
unmarked chip at C6 (RAM?)
3 banks of 8 DIP switches

The program ROM holds encrypted 6502 code, not 8031 code: the reset, NMI and IRQ vectors
are at the top of the ROM and the decrypted program is plain 6502. The 6502 core is probably
inside one of the 84-pin PLCC customs; what the P8031AH does is unknown.

ROM decryption (see init_jinsanse()):
- A2, A5, A8 and A11 are scrambled as a function of themselves (4-bit lookup table);
- each byte is decrypted with one of five XOR + bitswap pairs, selected by
  bitswap<5>(dumped offset, 12, 9, 6, 4, 1);
- opcode fetches and ordinary reads (operands, data) use different transforms.
The decryption was worked out statistically from the dump: the five transforms of each kind
were related to each other by comparing byte histograms, the common bit order of the opcodes
by matching 6502 instruction patterns, and that of the data by branch targets and by JSR
targets landing on instruction starts.
The tile ROMs are scrambled too: address lines A4 and A5 are swapped on all three, and each has
its own data line order.

CPU address space: the ROM's first half appears at 0x4000-0x7fff and its second half at
0xc000-0xffff (CPU A15 drives ROM A14).
*/

#include "emu.h"

#include "cpu/m6502/m6502.h"
#include "machine/6821pia.h"
#include "machine/at28c16.h"
#include "sound/okim6295.h"
// #include "sound/ymop?.h"
#include "video/mc6845.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"


namespace {

class sealy_8031_state : public driver_device
{
public:
	sealy_8031_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_gfxdecode(*this, "gfxdecode"),
		m_palette(*this, "palette"),
		m_videoram(*this, "videoram"),
		m_colorram(*this, "colorram"),
		m_keys(*this, "KEYS%u", 0U)
	{}

	void jinsanse(machine_config &config) ATTR_COLD;

	void init_jinsanse() ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;

private:
	required_device<m6502_device> m_maincpu;
	required_device<gfxdecode_device> m_gfxdecode;
	required_device<palette_device> m_palette;
	required_shared_ptr<uint8_t> m_videoram;
	required_shared_ptr<uint8_t> m_colorram;
	required_ioport_array<4> m_keys;

	std::unique_ptr<uint8_t[]> m_decrypted_opcodes;
	uint8_t m_keys_select = 0xff;

	void palette_init(palette_device &palette) const ATTR_COLD;
	uint8_t keys_r();
	void keys_select_w(uint8_t data);

	MC6845_UPDATE_ROW(update_row);

	void program_map(address_map &map) ATTR_COLD;
	void opcodes_map(address_map &map) ATTR_COLD;
};


void sealy_8031_state::machine_start()
{
	address_space &opcodes = m_maincpu->space(AS_OPCODES);
	opcodes.install_rom(0x4000, 0x7fff, &m_decrypted_opcodes[0x0000]);
	opcodes.install_rom(0xc000, 0xffff, &m_decrypted_opcodes[0x4000]);

	save_item(NAME(m_keys_select));
}


uint8_t sealy_8031_state::keys_r()
{
	uint8_t data = 0xff;

	for (int row = 0; row < 4; row++)
		if (!BIT(m_keys_select, 4 + row))
			data &= m_keys[row]->read();

	return data;
}


void sealy_8031_state::keys_select_w(uint8_t data)
{
	m_keys_select = data;
}


// The program never writes a palette, so the colours must be fixed, in an undumped PROM or inside a custom.
// Everything here is GUESSED from how the program uses the 32 groups of 8 pens:
// - groups 0-7 are only used for 1bpp graphics (text, frames), in distinct but unknown colours;
// - groups 8 and 9 are the black and red suits in the middle of the cards, on the card's own background.
//   With mahjong tiles, groups 8, 9, 10 and 31 are the four suits, on the tile's own background;
// - group 15 is for the cards and the title. Pen 0 is the screen background, 1 the card, 2 the red suits,
//   3 the black suits and the card border (both appear next to pen 0, so it may not be black);
// - group 14 is as 15, but pen 2 (the card's rank) has to match the black suits;
// - group 30 is the body of the mahjong tiles. Pen 0 is the front, 1 the back, 2 the screen background, 4 the outline.
void sealy_8031_state::palette_init(palette_device &palette) const
{
	static constexpr rgb_t CARD_COLORS[8] =
	{
		rgb_t(0x00, 0x00, 0x00), rgb_t(0xff, 0xff, 0xff), rgb_t(0xff, 0x00, 0x00), rgb_t(0x00, 0x00, 0xc0),
		rgb_t(0x00, 0xc0, 0x00), rgb_t(0xff, 0xff, 0x00), rgb_t(0x00, 0xff, 0xff), rgb_t(0xff, 0x00, 0xff)
	};

	for (int group = 0; group < 32; group++)
		for (int pen = 0; pen < 8; pen++)
			palette.set_pen_color((group << 3) | pen, CARD_COLORS[pen]);

	// placeholder colours, only meant to tell the groups apart
	for (int group = 0; group < 8; group++)
		palette.set_pen_color((group << 3) | 1, pal1bit(BIT(~group, 2)), pal1bit(BIT(~group, 1)), pal1bit(BIT(~group, 0)));

	palette.set_pen_color((8 << 3) | 0, CARD_COLORS[1]);
	palette.set_pen_color((8 << 3) | 1, CARD_COLORS[3]);
	palette.set_pen_color((9 << 3) | 0, CARD_COLORS[1]);
	palette.set_pen_color((9 << 3) | 1, CARD_COLORS[2]);
	palette.set_pen_color((14 << 3) | 2, CARD_COLORS[3]);

	palette.set_pen_color((10 << 3) | 0, CARD_COLORS[1]);
	palette.set_pen_color((10 << 3) | 1, CARD_COLORS[4]);
	palette.set_pen_color((31 << 3) | 0, CARD_COLORS[1]);
	palette.set_pen_color((31 << 3) | 1, CARD_COLORS[0]);
	for (int group : { 8, 9, 10, 31 })
		palette.set_pen_color((group << 3) | 2, CARD_COLORS[4]);

	palette.set_pen_color((30 << 3) | 0, CARD_COLORS[1]);
	palette.set_pen_color((30 << 3) | 1, CARD_COLORS[4]);
	palette.set_pen_color((30 << 3) | 2, CARD_COLORS[0]);
	palette.set_pen_color((30 << 3) | 4, rgb_t(0x60, 0x60, 0x60));
}


// colorram: bits 7, 6 and 1 select the tile bank, bits 0 and 5-2 the colour (bit 0 is only set for mahjong tiles)
MC6845_UPDATE_ROW(sealy_8031_state::update_row)
{
	gfx_element *const gfx = m_gfxdecode->gfx(0);
	rgb_t const *const palette = m_palette->palette()->entry_list_raw();
	uint32_t *const dest = &bitmap.pix(y);

	for (int column = 0; column < x_count; column++)
	{
		const uint16_t offs = (ma + column) & 0x3ff;
		const uint8_t attr = m_colorram[offs];
		const uint16_t code = m_videoram[offs] | (bitswap<3>(attr, 7, 6, 1) << 8);
		rgb_t const *const pens = &palette[bitswap<5>(attr, 0, 5, 4, 3, 2) << 3];
		const uint8_t *const pixels = gfx->get_data(code % gfx->elements()) + (ra & 7) * gfx->rowbytes();

		for (int x = 0; x < 8; x++)
			dest[column * 8 + x] = pens[pixels[x]];
	}
}


void sealy_8031_state::program_map(address_map &map)
{
	map(0x0000, 0x07ff).ram();
	map(0x0800, 0x0800).w("crtc", FUNC(mc6845_device::address_w));
	map(0x0801, 0x0801).rw("crtc", FUNC(mc6845_device::register_r), FUNC(mc6845_device::register_w));
	map(0x0844, 0x0847).rw("pia0", FUNC(pia6821_device::read), FUNC(pia6821_device::write));
	map(0x0848, 0x084b).rw("pia1", FUNC(pia6821_device::read), FUNC(pia6821_device::write));
	map(0x1000, 0x13ff).ram().share(m_videoram);
	map(0x1800, 0x1bff).ram().share(m_colorram);
	map(0x2000, 0x2000).portr("DSW1");
	map(0x2001, 0x2001).portr("DSW2");
	map(0x2002, 0x2002).portr("DSW3");
	map(0x2800, 0x2800).rw("oki", FUNC(okim6295_device::read), FUNC(okim6295_device::write));
	map(0x3800, 0x3fff).rw("at28c16", FUNC(at28c16_device::read), FUNC(at28c16_device::write));
	map(0x4000, 0x7fff).rom().region("maincpu", 0x0000);
	map(0xc000, 0xffff).rom().region("maincpu", 0x4000);
}

void sealy_8031_state::opcodes_map(address_map &map)
{
	// ROM is installed in machine_start, once it has been decrypted
}


static INPUT_PORTS_START( jinsanse )
	// To raise, bet more than the minimum and press call. Show cards is refused until the game allows
	// it ($04b0 not 0). The program validates and latches the coin pulses at $52, but nothing was found
	// that reads the result: credits only come from key in.
	PORT_START("KEYS0") // selected by pia1 PB4
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_GAMBLE_DEAL ) PORT_NAME("Deal / Call / Raise")
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_GAMBLE_BOOK )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_GAMBLE_D_UP )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_BUTTON4 ) PORT_NAME("Show Cards")
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_BUTTON5 ) PORT_NAME("Fold")
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("KEYS1") // selected by pia1 PB5
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_COIN2 ) PORT_IMPULSE(4) // pulse of 1 to 59 frames
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_GAMBLE_KEYOUT )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_GAMBLE_TAKE )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_GAMBLE_HIGH )
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_GAMBLE_LOW )
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("KEYS2") // selected by pia1 PB6
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_NAME("Bet x1 / Double Stake")
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_NAME("Bet x5")
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_BUTTON3 ) PORT_NAME("Bet x10 / Halve Stake")
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_GAMBLE_STAND ) PORT_NAME("Clear Bet / Exit Test")
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("KEYS3") // selected by pia1 PB7
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_SERVICE1 ) PORT_NAME("DIP Switch Test")
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_GAMBLE_KEYIN )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_COIN1 ) PORT_IMPULSE(4) // pulse of 2 to 6 frames
	PORT_BIT( 0x10, IP_ACTIVE_LOW, IPT_UNKNOWN ) // if active at boot, clears pia1 PB2
	PORT_BIT( 0xe0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("DSW1")
	PORT_DIPNAME( 0x03, 0x03, "Main Game House Percentage" ) PORT_DIPLOCATION("SW1:1,2")
	PORT_DIPSETTING(    0x03, "5%" )
	PORT_DIPSETTING(    0x02, "10%" )
	PORT_DIPSETTING(    0x01, "15%" )
	PORT_DIPSETTING(    0x00, "20%" )
	PORT_DIPNAME( 0x04, 0x04, "Key In" ) PORT_DIPLOCATION("SW1:3")
	PORT_DIPSETTING(    0x00, "10" )
	PORT_DIPSETTING(    0x04, "100" )
	PORT_DIPNAME( 0x08, 0x08, "Graphics" ) PORT_DIPLOCATION("SW1:4")
	PORT_DIPSETTING(    0x08, "Cards" )
	PORT_DIPSETTING(    0x00, "Mahjong Tiles" )
	PORT_DIPNAME( 0x30, 0x30, "Base Bet" ) PORT_DIPLOCATION("SW1:5,6")
	PORT_DIPSETTING(    0x30, "10" )
	PORT_DIPSETTING(    0x20, "20" )
	PORT_DIPSETTING(    0x10, "50" )
	PORT_DIPSETTING(    0x00, "80" )
	PORT_DIPUNUSED_DIPLOC( 0xc0, 0xc0, "SW1:7,8" ) // stored at $0482 (2, 5, 10 or 20), but never read back

	PORT_START("DSW2")
	PORT_DIPUNUSED_DIPLOC( 0x01, 0x01, "SW2:1" ) // stored at $0483, but never read back
	PORT_DIPUNUSED_DIPLOC( 0x02, 0x02, "SW2:2" ) // stored at $0486, but never read back
	PORT_DIPUNUSED_DIPLOC( 0x0c, 0x0c, "SW2:3,4" ) // stored at $0487, but never read back
	PORT_DIPNAME( 0x30, 0x30, "Double Up House Percentage" ) PORT_DIPLOCATION("SW2:5,6")
	PORT_DIPSETTING(    0x30, "5%" )
	PORT_DIPSETTING(    0x20, "10%" )
	PORT_DIPSETTING(    0x10, "15%" )
	PORT_DIPSETTING(    0x00, "20%" )
	PORT_DIPUNUSED_DIPLOC( 0xc0, 0xc0, "SW2:7,8" ) // bet limit, but all four settings are 10 times the base bet

	PORT_START("DSW3")
	PORT_DIPUNUSED_DIPLOC( 0x03, 0x03, "SW3:1,2" ) // stored at $048c (1, 2, 5 or 10), but never read back
	PORT_DIPUNUSED_DIPLOC( 0x0c, 0x0c, "SW3:3,4" ) // stored at $048b (5, 6, 7 or 8), but never read back
	PORT_DIPUNUSED_DIPLOC( 0xf0, 0xf0, "SW3:5,6,7,8" ) // only shown by the DIP switch test
INPUT_PORTS_END


static GFXDECODE_START( gfx )
	GFXDECODE_ENTRY( "tiles", 0, gfx_8x8x3_planar, 0, 32 )
GFXDECODE_END


void sealy_8031_state::jinsanse(machine_config &config)
{
	M6502(config, m_maincpu, 12_MHz_XTAL / 8); // inside one of the customs? Clock unknown
	m_maincpu->set_addrmap(AS_PROGRAM, &sealy_8031_state::program_map);
	m_maincpu->set_addrmap(AS_OPCODES, &sealy_8031_state::opcodes_map);

	AT28C16(config, "at28c16");

	pia6821_device &pia0(PIA6821(config, "pia0"));
	pia0.readpa_handler().set(FUNC(sealy_8031_state::keys_r));

	pia6821_device &pia1(PIA6821(config, "pia1"));
	pia1.writepb_handler().set(FUNC(sealy_8031_state::keys_select_w));

	// CRTC programmed for 32x32 characters out of 40x39, 8 scanlines each
	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(10.240_MHz_XTAL / 2, 40 * 8, 0, 32 * 8, 39 * 8, 0, 32 * 8); // clock not verified
	screen.set_screen_update("crtc", FUNC(mc6845_device::screen_update));

	PALETTE(config, m_palette, FUNC(sealy_8031_state::palette_init), 32 * 8);

	GFXDECODE(config, m_gfxdecode, m_palette, gfx);

	mc6845_device &crtc(MC6845(config, "crtc", 10.240_MHz_XTAL / 16)); // UM6845EA, clock not verified
	crtc.set_screen("screen");
	crtc.set_show_border_area(false);
	crtc.set_char_width(8);
	crtc.set_update_row_callback(FUNC(sealy_8031_state::update_row));
	crtc.out_vsync_callback().set_inputline(m_maincpu, INPUT_LINE_NMI);

	SPEAKER(config, "mono").front_center();

	// KC89C502 not emulated: no code that accesses it was found, all sounds come from the U6295

	OKIM6295(config, "oki", 12_MHz_XTAL / 12, okim6295_device::PIN7_HIGH).add_route(ALL_OUTPUTS, "mono", 1.0); // divider and pin 7 not verified
}


ROM_START( jinsanse )
	ROM_REGION( 0x8000, "maincpu", 0 )
	ROM_LOAD( "mbm27c256.c1", 0x0000, 0x8000, CRC(3ba2f257) SHA1(c435b43febc2d883d982bcad1b480e1678d67155) ) // encrypted 6502 code

	ROM_REGION( 0x800, "at28c16", 0 )
	ROM_LOAD( "xls28c16ap.c2", 0x000, 0x800, CRC(63604df6) SHA1(f9a0a540641d9e997189991b9df7baa59e8627b9) ) // TODO: verify if it contains important data or just settings

	ROM_REGION( 0xc000, "tiles", 0 )
	ROM_LOAD( "am27128a.c7", 0x0000, 0x4000, CRC(4aa26f0f) SHA1(d281118cea871776301173a25178f213b1c0da40) )
	ROM_LOAD( "d27128d.c8",  0x4000, 0x4000, CRC(7c4e9821) SHA1(612a3380d21767305abe793250fdca689c0222cf) )
	ROM_LOAD( "am27c128.c9", 0x8000, 0x4000, CRC(bd300ac6) SHA1(0bbd8860b8b1507558590d5bb13d9a8fae424d04) )

	ROM_REGION( 0x40000, "oki", 0 )
	ROM_LOAD( "nm27c0100.c1", 0x00000, 0x20000, CRC(d82067d3) SHA1(396c61584d1b56260d18e09c3a8c795a05f763c5) )
ROM_END

// opcode fetches
uint8_t jinsanse_decrypt_opcode(uint8_t data, uint8_t key)
{
	switch (key)
	{
		default:
		case 0: return bitswap<8>(data ^ 0x2a, 0, 3, 7, 1, 2, 6, 5, 4);
		case 1: return bitswap<8>(data ^ 0x8d, 2, 5, 6, 3, 4, 0, 7, 1);
		case 2: return bitswap<8>(data ^ 0xdc, 3, 0, 2, 1, 7, 4, 5, 6);
		case 3: return bitswap<8>(data ^ 0x58, 4, 7, 1, 0, 6, 3, 2, 5);
		case 4: return bitswap<8>(data ^ 0xa8, 0, 2, 7, 6, 4, 1, 3, 5);
	}
}

// ordinary reads (operands and data)
uint8_t jinsanse_decrypt_data(uint8_t data, uint8_t key)
{
	switch (key)
	{
		default:
		case 0: return bitswap<8>(data ^ 0x31, 4, 2, 3, 5, 7, 0, 6, 1);
		case 1: return bitswap<8>(data ^ 0x68, 0, 1, 3, 7, 6, 4, 2, 5);
		case 2: return bitswap<8>(data ^ 0x50, 5, 0, 7, 6, 1, 3, 4, 2);
		case 3: return bitswap<8>(data ^ 0x28, 1, 3, 5, 2, 4, 6, 0, 7);
		case 4: return bitswap<8>(data ^ 0x01, 3, 7, 4, 0, 5, 2, 1, 6);
	}
}

void sealy_8031_state::init_jinsanse()
{
	// transform pair used for each value of bitswap<5>(dumped offset, 12, 9, 6, 4, 1)
	static constexpr uint8_t SELECTORS[32] =
	{
		0, 1, 2, 0, 3, 1, 2, 4,
		1, 3, 0, 3, 4, 2, 3, 1,
		0, 3, 0, 4, 2, 1, 3, 1,
		4, 2, 3, 4, 0, 4, 1, 2,
	};

	// A2, A5, A8 and A11 of the dumped offset, indexed by the same bits of the CPU-side offset
	static constexpr uint8_t ADDRESS_NIBBLE[16] =
	{
		5, 10, 3, 7, 0, 11, 15, 1, 14, 2, 13, 6, 9, 4, 12, 8,
	};

	uint8_t *const rom = memregion("maincpu")->base();
	const std::vector<uint8_t> buffer(rom, rom + 0x8000);
	m_decrypted_opcodes = std::make_unique<uint8_t[]>(0x8000);

	for (uint32_t a = 0; a < 0x8000; a++)
	{
		const uint8_t n = ADDRESS_NIBBLE[bitswap<4>(a, 11, 8, 5, 2)];
		const uint32_t src = (a & ~0x0924) | (BIT(n, 0) << 2) | (BIT(n, 1) << 5) | (BIT(n, 2) << 8) | (BIT(n, 3) << 11);
		const uint8_t key = SELECTORS[bitswap<5>(src, 12, 9, 6, 4, 1)];

		m_decrypted_opcodes[a] = jinsanse_decrypt_opcode(buffer[src], key);
		rom[a] = jinsanse_decrypt_data(buffer[src], key);
	}

	// tile ROMs: address lines A4 and A5 are swapped, and each ROM has its own data line order
	uint8_t *const gfx = memregion("tiles")->base();
	const std::vector<uint8_t> gfxbuf(gfx, gfx + 0xc000);

	for (uint32_t a = 0; a < 0x4000; a++)
	{
		const uint32_t src = bitswap<14>(a, 13, 12, 11, 10, 9, 8, 7, 6, 4, 5, 3, 2, 1, 0);

		gfx[a | 0x0000] = bitswap<8>(gfxbuf[src | 0x0000], 7, 6, 4, 5, 3, 1, 2, 0);
		gfx[a | 0x4000] = bitswap<8>(gfxbuf[src | 0x4000], 1, 6, 0, 3, 4, 2, 7, 5);
		gfx[a | 0x8000] = bitswap<8>(gfxbuf[src | 0x8000], 7, 6, 0, 3, 4, 2, 1, 5);
	}
}

} // anonymous namespace


GAME( 1998?, jinsanse, 0, jinsanse, jinsanse, sealy_8031_state, init_jinsanse, ROT0, "Sealy", "Jin Sanse", MACHINE_IMPERFECT_SOUND | MACHINE_WRONG_COLORS | MACHINE_NOT_WORKING )
