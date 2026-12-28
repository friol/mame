// license:BSD-3-Clause
// copyright-holders:
/*
Namco System 1 bootleg hardware

While obviously based on the original, the hardware differs quite a bit. Thus the separate driver instead of a derived class.

2 x M6809
3 x OKI M6295
2 x ACTEL FPGA
Xtal below Amp 16.00 MHz
Xtal by the 2x M6809 48.00 MHz
1 x 8 dsw bank
No Namco custom chips

The FPGAs replicate the CUS117 MMU and the CUS116 / CUS123 video chips closely
enough that the game still programs them as on the original. The differences are:
- there's no MCU, inputs and DIP switches are read directly by the main CPU
- there's no sound CPU, YM2151 or CUS30. The main CPU directly drives the three
  OKI M6295 (one for effects, two for voices and streamed music)
- the key custom isn't there and its checks are patched out
- the sprite chip doesn't fetch its list from the CUS39 RAM. In the vblank IRQ the
  program copies it in a different format to a dedicated RAM
- the program ROM has A13/A14 and A15/A16 swapped

On first boot (empty NVRAM) the program stops at "INITIALIZE ERROR / GO TO TEST MODE". Turn the service
DIP switch on, press button 1, then turn it off again to save the default settings and start the game.

The TYPE option in the test mode is locked to B (4 players), and the FLIP option has no effect.

TODO:
- what clears 0x2fe838 when leaving the test mode (see the memory map)? It's forced to 0 for now;
- the second 128KB of the (descrambled) program ROM hold another version of the main
  program, with fewer patches and no sound. Is it really unused?
- verify clocks, OKI sample rates, video timing and sprite offsets on hardware;
- verify if the outputs (coin counters, lockout) are really not connected.
*/

#include "emu.h"

#include "c117.h"
#include "namco_c116.h"
#include "namco_c123tmap.h"

#include "cpu/m6809/m6809.h"
#include "machine/nvram.h"
#include "machine/watchdog.h"
#include "sound/okim6295.h"

#include "screen.h"
#include "speaker.h"

#include <algorithm>
#include <vector>


namespace {

class namcos1b_state : public driver_device
{
public:
	namcos1b_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_subcpu(*this, "subcpu"),
		m_c116(*this, "c116"),
		m_c117(*this, "c117"),
		m_c123tmap(*this, "c123tmap"),
		m_gfxdecode(*this, "gfxdecode"),
		m_watchdog(*this, "watchdog"),
		m_oki(*this, "oki%u", 1U),
		m_okibank(*this, "okibank%u", 1U),
		m_spriteram(*this, "spriteram"),
		m_prgrom(*this, "cpus")
	{ }

	void namcos1b(machine_config &config) ATTR_COLD;

	void init_tankfrceb() ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;
	virtual void video_start() override ATTR_COLD;

private:
	required_device<mc6809_device> m_maincpu;
	required_device<mc6809_device> m_subcpu;
	required_device<namco_c116_device> m_c116;
	required_device<namco_c117_device> m_c117;
	required_device<namco_c123tmap_device> m_c123tmap;
	required_device<gfxdecode_device> m_gfxdecode;
	required_device<watchdog_timer_device> m_watchdog;
	required_device_array<okim6295_device, 3> m_oki;
	required_memory_bank_array<2> m_okibank;

	required_shared_ptr<u8> m_spriteram;
	required_region_ptr<u8> m_prgrom;

	u8 m_drawmode_table[16]{};
	u8 m_watchdog_kicked = 0;

	void subres_w(int state);
	void watchdog_w(u8 data);
	void okibank_w(u8 data);

	void tile_cb(u16 code, int &tile, int &mask);
	void draw_sprites(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);
	u32 screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);
	void screen_vblank(int state);

	void main_map(address_map &map) ATTR_COLD;
	void sub_map(address_map &map) ATTR_COLD;
	void virtual_map(address_map &map) ATTR_COLD;
	template <unsigned Which> void oki_map(address_map &map) ATTR_COLD;
};


void namcos1b_state::machine_start()
{
	for (int i = 0; i < 2; i++)
		m_okibank[i]->configure_entries(0, 2, memregion(i ? "oki3" : "oki1")->base(), 0x40000);

	save_item(NAME(m_watchdog_kicked));
}

void namcos1b_state::machine_reset()
{
	m_watchdog_kicked = 0;
	okibank_w(0);
}

void namcos1b_state::video_start()
{
	// sprite color 0x7f is a shadow
	std::fill_n(&m_drawmode_table[0], 15, DRAWMODE_SHADOW);
	m_drawmode_table[15] = DRAWMODE_NONE;

	// only the tilemap colors are affected by shadows
	for (int i = 0; i < 0x2000; i++)
		m_c116->shadow_table()[i] = (i >= 0x0800 && i < 0x1000) ? (i + 0x0800) : i;
}


void namcos1b_state::subres_w(int state)
{
	m_subcpu->set_input_line(INPUT_LINE_RESET, state);
}

void namcos1b_state::watchdog_w(u8 data)
{
	// as on the original, both CPUs have to write to it
	m_watchdog_kicked |= 1 << data;

	if (m_watchdog_kicked == 3)
	{
		m_watchdog_kicked = 0;
		m_watchdog->watchdog_reset();
	}
}

void namcos1b_state::okibank_w(u8 data)
{
	// the voices are present in both halves of both ROMs, only the music tracks differ
	for (auto &bank : m_okibank)
		bank->set_entry(data & 1);
}


void namcos1b_state::tile_cb(u16 code, int &tile, int &mask)
{
	tile = mask = code & 0x3fff;
}

/*
sprite format (8 bytes per sprite, first one has the highest priority):

0    x-------  end of list
1    not written
2    xx------  X size (16, 8, 32, 4)
2    --x-----  X flip
2    ---xx---  X offset inside 32x32 tile
2    -----xxx  tile bank
3    xxxxxxxx  tile number
4    xxxxxxx-  color
4    -------x  X position MSB
5    xxxxxxxx  X position
6    xxx-----  priority
6    ---xx---  Y offset inside 32x32 tile
6    -----xx-  Y size (16, 8, 32, 4)
6    -------x  Y flip
7    xxxxxxxx  Y position

Bytes 2 to 7 are the same as on the original.
*/

void namcos1b_state::draw_sprites(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	static constexpr int SPRITE_SIZE[4] = { 16, 8, 32, 4 };
	static constexpr int XOFFS = 0x49; // the program still writes this to the CUS39 registers
	static constexpr int YOFFS = 0xd1; // "

	gfx_element *const gfx = m_gfxdecode->gfx(0);

	int count = 0;
	while (count < (m_spriteram.bytes() / 8) && !BIT(m_spriteram[count * 8], 7))
		count++;

	for (int i = count - 1; i >= 0; i--)
	{
		u8 const *const source = &m_spriteram[i * 8];
		u8 const attr1 = source[2];
		u8 const attr2 = source[6];
		int const sizex = SPRITE_SIZE[BIT(attr1, 6, 2)];
		int const sizey = SPRITE_SIZE[BIT(attr2, 1, 2)];
		int const tx = (attr1 & 0x18) & ~(sizex - 1);
		int const ty = (attr2 & 0x18) & ~(sizey - 1);
		u32 const code = (BIT(attr1, 0, 3) << 8) | source[3];
		u32 const color = source[4] >> 1;
		bool flipx = BIT(attr1, 5);
		bool flipy = BIT(attr2, 0);
		int sx = ((source[4] & 1) << 8) + source[5] + XOFFS;
		int sy = -source[7] - sizey - YOFFS;
		u32 const pri_mask = (0xff << (BIT(attr2, 5, 3) + 1)) & 0xff;

		sx &= 0x1ff;
		sy = ((sy + 1 + 16) & 0xff) - 16;

		gfx->set_source_clip(tx, sizex, ty, sizey);
		if (color == 0x7f)
			gfx->prio_transtable(bitmap, cliprect, code, color, flipx, flipy, sx, sy, screen.priority(), pri_mask, m_drawmode_table);
		else
			gfx->prio_transpen(bitmap, cliprect, code, color, flipx, flipy, sx, sy, screen.priority(), pri_mask, 0xf);
	}
}

u32 namcos1b_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	bitmap.fill(m_c116->black_pen(), cliprect);

	// The CUS116 visibility window isn't applied: the game sets it to the whole screen, but the test mode
	// leaves the registers at 0, which would blank the display.

	m_c123tmap->init_scroll(0);
	screen.priority().fill(0, cliprect);

	for (int priority = 0; priority < 8; priority++)
		m_c123tmap->draw(screen, bitmap, cliprect, priority, priority, 0);

	draw_sprites(screen, bitmap, cliprect);
	return 0;
}

void namcos1b_state::screen_vblank(int state)
{
	if (state)
	{
		m_maincpu->set_input_line(M6809_IRQ_LINE, ASSERT_LINE);
		m_subcpu->set_input_line(M6809_IRQ_LINE, ASSERT_LINE);
	}
}


void namcos1b_state::main_map(address_map &map)
{
	map(0x0000, 0xffff).rw(m_c117, FUNC(namco_c117_device::main_r), FUNC(namco_c117_device::main_w));
}

void namcos1b_state::sub_map(address_map &map)
{
	map(0x0000, 0xffff).rw(m_c117, FUNC(namco_c117_device::sub_r), FUNC(namco_c117_device::sub_w));
}

void namcos1b_state::virtual_map(address_map &map)
{
	map(0x2e0000, 0x2e7fff).rw(m_c116, FUNC(namco_c116_device::read), FUNC(namco_c116_device::write));
	map(0x2f0000, 0x2f7fff).rw(m_c123tmap, FUNC(namco_c123tmap_device::videoram8_r), FUNC(namco_c123tmap_device::videoram8_w));
	map(0x2fc000, 0x2fcfff).ram();
	map(0x2fd000, 0x2fd01f).mirror(0xfe0).rw(m_c123tmap, FUNC(namco_c123tmap_device::control8_r), FUNC(namco_c123tmap_device::control8_w));
	map(0x2fe000, 0x2fe7ff).ram();
	map(0x2fe00c, 0x2fe00c).rw(m_oki[2], FUNC(okim6295_device::read), FUNC(okim6295_device::write));
	map(0x2fe00d, 0x2fe00d).rw(m_oki[1], FUNC(okim6295_device::read), FUNC(okim6295_device::write));
	map(0x2fe00e, 0x2fe00e).rw(m_oki[0], FUNC(okim6295_device::read), FUNC(okim6295_device::write));
	map(0x2fe00f, 0x2fe00f).w(FUNC(namcos1b_state::okibank_w));
	map(0x2fe800, 0x2fefff).ram().share("nvram");
	map(0x2fe838, 0x2fe838).lr8(NAME([] () -> u8 { return 0; })).nopw(); // HACK: on leaving the test mode the program writes 8 here and waits for 0
	map(0x2ff000, 0x2ff7ff).ram();
	map(0x2ff026, 0x2ff026).portr("P1");
	map(0x2ff027, 0x2ff027).portr("P2");
	map(0x2ff028, 0x2ff028).portr("P3");
	map(0x2ff029, 0x2ff029).portr("P4");
	map(0x2ff02a, 0x2ff02a).portr("COIN");
	map(0x2ff02b, 0x2ff02b).portr("DSW");
	map(0x2ff800, 0x2fffff).ram().share(m_spriteram);
	map(0x300000, 0x307fff).ram();
	map(0x400000, 0x41ffff).mirror(0x060000).rom().region("cpus", 0x00000);
	map(0x480000, 0x49ffff).mirror(0x060000).rom().region("cpus", 0x40000);
	map(0x780000, 0x79ffff).mirror(0x060000).rom().region("cpus", 0x60000);
}

template <unsigned Which>
void namcos1b_state::oki_map(address_map &map)
{
	map(0x00000, 0x3ffff).bankr(m_okibank[Which]);
}


static INPUT_PORTS_START( tankfrceb )
	PORT_START("P1")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT )
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT )
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN )
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP )
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON1 )
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_BUTTON2 )
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_BUTTON3 )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_START1 )

	PORT_START("P2")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_PLAYER(2)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT )  PORT_PLAYER(2)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN )  PORT_PLAYER(2)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP )    PORT_PLAYER(2)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON1 )        PORT_PLAYER(2)
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_BUTTON2 )        PORT_PLAYER(2)
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_BUTTON3 )        PORT_PLAYER(2)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_START2 )

	PORT_START("P3") // handled by the program, not verified if the inputs are present on the PCB
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_PLAYER(3)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT ) PORT_PLAYER(3)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN ) PORT_PLAYER(3)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP ) PORT_PLAYER(3)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(3)
	PORT_BIT( 0xe0, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	PORT_START("P4") // handled by the program, not verified if the inputs are present on the PCB
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_PLAYER(4)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT ) PORT_PLAYER(4)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN ) PORT_PLAYER(4)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP ) PORT_PLAYER(4)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(4)
	PORT_BIT( 0xe0, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	PORT_START("COIN")
	PORT_BIT( 0x07, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_COIN2 )
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_COIN1 )
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_SERVICE2 )
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_SERVICE1 )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	PORT_START("DSW")
	PORT_DIPUNKNOWN_DIPLOC(0x01, 0x00, "SW1:1")
	PORT_DIPUNKNOWN_DIPLOC(0x02, 0x00, "SW1:2") // also checked at boot, if on the program never leaves the boot sequence
	PORT_DIPUNKNOWN_DIPLOC(0x04, 0x00, "SW1:3")
	PORT_DIPUNKNOWN_DIPLOC(0x08, 0x00, "SW1:4")
	PORT_DIPUNKNOWN_DIPLOC(0x10, 0x00, "SW1:5")
	PORT_DIPUNKNOWN_DIPLOC(0x20, 0x00, "SW1:6")
	PORT_DIPUNKNOWN_DIPLOC(0x40, 0x00, "SW1:7")
	PORT_SERVICE_DIPLOC(0x80, IP_ACTIVE_HIGH, "SW1:8")
INPUT_PORTS_END


static const gfx_layout spritelayout =
{
	32,32,
	RGN_FRAC(1,1),
	4,
	{ STEP4(0,1) },
	{ STEP16(0,4), STEP16(4*16*16,4) },
	{ STEP16(0,4*16), STEP16(4*16*16*2,4*16) },
	32*32*4
};

static GFXDECODE_START( gfx_namcos1b )
	GFXDECODE_ENTRY( "sprite", 0, spritelayout, 0x0000, 128 )
GFXDECODE_END


void namcos1b_state::namcos1b(machine_config &config)
{
	// basic machine hardware
	MC6809(config, m_maincpu, XTAL(48'000'000) / 8); // divider guessed (/4 internally)
	m_maincpu->set_addrmap(AS_PROGRAM, &namcos1b_state::main_map);

	MC6809(config, m_subcpu, XTAL(48'000'000) / 8); // divider guessed (/4 internally)
	m_subcpu->set_addrmap(AS_PROGRAM, &namcos1b_state::sub_map);

	NAMCO_C117(config, m_c117); // replicated by one of the FPGAs
	m_c117->set_addrmap(AS_PROGRAM, &namcos1b_state::virtual_map);
	m_c117->set_cpu_tags(m_maincpu, m_subcpu);
	m_c117->subres_cb().set(FUNC(namcos1b_state::subres_w));
	m_c117->watchdog_cb().set(FUNC(namcos1b_state::watchdog_w));

	WATCHDOG_TIMER(config, m_watchdog);

	NVRAM(config, "nvram", nvram_device::DEFAULT_ALL_0);

	// heavy sync required, same as the original
	config.set_maximum_quantum(attotime::from_hz(38400));

	// video hardware
	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(XTAL(48'000'000) / 8, 384, 9+8*8, 9+44*8, 264, 2*8, 30*8); // same as the original, not verified
	screen.set_screen_update(FUNC(namcos1b_state::screen_update));
	screen.screen_vblank().set(FUNC(namcos1b_state::screen_vblank));
	screen.set_palette(m_c116);

	NAMCO_C116(config, m_c116);
	m_c116->enable_shadows();

	GFXDECODE(config, m_gfxdecode, m_c116, gfx_namcos1b);

	NAMCO_C123TMAP(config, m_c123tmap);
	m_c123tmap->set_palette(m_c116);
	m_c123tmap->set_tile_callback(FUNC(namcos1b_state::tile_cb));
	m_c123tmap->set_color_base(0x0800);
	m_c123tmap->set_offset(73, 16);
	m_c123tmap->set_tmap3_half_height();

	// sound hardware
	SPEAKER(config, "mono").front_center();

	OKIM6295(config, m_oki[0], XTAL(16'000'000) / 16, okim6295_device::PIN7_HIGH); // divider & pin 7 not verified
	m_oki[0]->set_addrmap(0, &namcos1b_state::oki_map<0>);
	m_oki[0]->add_route(ALL_OUTPUTS, "mono", 0.50);

	OKIM6295(config, m_oki[1], XTAL(16'000'000) / 16, okim6295_device::PIN7_HIGH); // divider & pin 7 not verified
	m_oki[1]->add_route(ALL_OUTPUTS, "mono", 0.50);

	OKIM6295(config, m_oki[2], XTAL(16'000'000) / 16, okim6295_device::PIN7_HIGH); // divider & pin 7 not verified
	m_oki[2]->set_addrmap(0, &namcos1b_state::oki_map<1>);
	m_oki[2]->add_route(ALL_OUTPUTS, "mono", 0.50);
}


/* Tank Force (bootleg) */
ROM_START( tankfrceb ) // ROMs dumped from 2 different PCBs, marked KMW-2801/03/13
	ROM_REGION( 0x80000, "cpus", 0 ) // shared by both CPUs
	ROM_LOAD( "tk_r4-ug25.ug25",  0x00000, 0x80000, CRC(132cbf9a) SHA1(dda8f2e157616f21898a6cc08f19b223088abc28) )

	ROM_REGION( 0x80000, "oki1", 0 )
	ROM_LOAD( "tk_r1-su4.su4",    0x00000, 0x80000, CRC(76ec5342) SHA1(d633e9987955c3b927455a115460379c45c4777c) )

	ROM_REGION( 0x80000, "oki2", 0 )
	ROM_LOAD( "tk_r2-su5.su5",    0x00000, 0x80000, CRC(9ce0de3d) SHA1(9f98eb15801a6f57ce83bbceac95e0bc05ed07dc) ) // 1ST AND 2ND HALF IDENTICAL

	ROM_REGION( 0x80000, "oki3", 0 )
	ROM_LOAD( "tk_r3-su6.su6",    0x00000, 0x80000, CRC(d4977dce) SHA1(9eea5be150d9ff016638af727b0f52ea94cb353c) )

	ROM_REGION( 0x20000, "c123tmap:mask", 0 )
	ROM_LOAD( "tk_r6-rom4.010",   0x00000, 0x20000, CRC(7d53b31e) SHA1(7e4b5fc92f7956477392f1e14c6edfc0cada2be0) ) // identical to chr8

	ROM_REGION( 0x100000, "c123tmap", 0 )
	ROM_LOAD( "tk_r7-rom5.040",   0x00000, 0x80000, CRC(993291bf) SHA1(11ef01f613a64644bd69385464d5ed8f6d69f3a8) ) // chr0 (99.999237% match) + chr1 (identical) + chr2 (identical)  + chr3 (identical)
	ROM_LOAD( "tk_r8-rom6.020",   0x80000, 0x40000, CRC(8574efa6) SHA1(f37c6e94fe9673303f7f969ff4d579f44f90d8a3) ) // identical to chr4 + chr5

	ROM_REGION( 0x100000, "sprite", 0 )
	ROM_LOAD( "tk_r5-uj24.uj24",  0x00000, 0x40000, CRC(7e8e7852) SHA1(7a85d8b0bb3cb0366455b7f105b8f97bca045094) ) // identical to obj0 + obj1
ROM_END


void namcos1b_state::init_tankfrceb()
{
	// address lines A13/A14 and A15/A16 are swapped
	std::vector<u8> const buffer(&m_prgrom[0], &m_prgrom[0] + m_prgrom.bytes());
	for (offs_t i = 0; i < m_prgrom.bytes(); i++)
		m_prgrom[i] = buffer[bitswap<19>(i, 18, 17, 15, 16, 13, 14, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0)];
}

} // anonymous namespace


GAME( 199?, tankfrceb, tankfrce, namcos1b, tankfrceb, namcos1b_state, init_tankfrceb, ROT0, "bootleg", "Tank Force (bootleg)", MACHINE_SUPPORTS_SAVE )
