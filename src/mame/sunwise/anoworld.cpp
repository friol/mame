// license: BSD-3-Clause
// copyright-holders: Angelo Salese, AJR
/**************************************************************************************************

Another World (c) 1989 Sunwise

Tarot fortune telling machine: the player enters birth date and name, picks a subject and gets
a printed reading.

TODO:
- Verify text layer colours, they don't come from the palette RAM;
- Printer (data on PPI1 port B, strobe on port C bit 5), only the sheet sensor is simulated;
- Trackball clocks, BU and BD in Test Mode may be the CTC inputs;
- Verify screen timings, YM3812 clock and the DAC type;
- Coin lockouts and lamps on ports $50 and $60.

===================================================================================================

TOP BOARD (S-8808A)
=========
ROMs 1-12
main:
Z80 CTC-D
LH0083A Z80A-DMA
Z0840004PSC Z80 CPU
D8255AC-2
6116 RAM
Oki M6242
32.768 kHz osc

sound:
Z80 CTC-D
D8255AC-2
Z0840004PSC Z80 CPU
YM3812
5816 RAM
4 MHz osc

LOWER BOARD (S-8809A)
==========
ROMs A-E
3x 6148 RAM
video output
5x 5816 RAM
18 MHz osc

**************************************************************************************************/

#include "emu.h"

#include "cpu/z80/z80.h"
#include "machine/gen_latch.h"
#include "machine/i8255.h"
#include "machine/msm6242.h"
#include "machine/timer.h"
#include "machine/z80ctc.h"
#include "machine/z80dma.h"
#include "sound/dac.h"
#include "sound/ymopl.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"
#include "tilemap.h"


// configurable logging
#define LOG_PORTS     (1U << 1)
#define LOG_DMA       (1U << 2)

#define VERBOSE (0)

#include "logmacro.h"

#define LOGPORTS(...)     LOGMASKED(LOG_PORTS,     __VA_ARGS__)
#define LOGDMA(...)       LOGMASKED(LOG_DMA,       __VA_ARGS__)


namespace {

class anoworld_state : public driver_device
{
public:
	anoworld_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_audiocpu(*this, "audiocpu")
		, m_dma(*this, "dma")
		, m_ctc(*this, "ctc0")
		, m_soundlatch(*this, "soundlatch%u", 0U)
		, m_palette(*this, "palette")
		, m_gfxdecode(*this, "gfxdecode")
		, m_video_view(*this, "video_view")
		, m_databank(*this, "databank")
		, m_audiobank(*this, "audiobank%u", 0U)
		, m_videoram(*this, "videoram%u", 0U)
		, m_trackball(*this, "TRACK%u", 0U)
	{
	}

	void anoworld(machine_config &config) ATTR_COLD;

	template <unsigned Axis> ioport_value trackball_dir_r() { return BIT(m_track_dir, Axis); }
	int paper_r() { return machine().time() < m_paper_time; }

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;
	virtual void video_start() override ATTR_COLD;

private:
	required_device<z80_device> m_maincpu;
	required_device<z80_device> m_audiocpu;
	required_device<z80dma_device> m_dma;
	required_device<z80ctc_device> m_ctc;
	required_device_array<generic_latch_8_device, 2> m_soundlatch;
	required_device<palette_device> m_palette;
	required_device<gfxdecode_device> m_gfxdecode;

	memory_view m_video_view;
	required_memory_bank m_databank;
	required_memory_bank_array<2> m_audiobank;
	required_shared_ptr_array<uint8_t, 2> m_videoram;
	required_ioport_array<2> m_trackball;
	std::unique_ptr<uint8_t[]> m_paletteram;
	tilemap_t *m_tilemap[2]{};
	u8 m_palette_bank = 0;
	u8 m_track_pos[2]{};
	u8 m_track_dir = 0;
	attotime m_paper_time;

	void main_program_map(address_map &map) ATTR_COLD;
	void audio_program_map(address_map &map) ATTR_COLD;
	void main_io_map(address_map &map) ATTR_COLD;
	void audio_io_map(address_map &map) ATTR_COLD;

	void data_bank_w(offs_t offset, u8 data);
	void video_bank_w(offs_t offset, u8 data);

	u8 dma_memory_r(offs_t offset);
	void dma_memory_w(offs_t offset, u8 data);
	u8 dma_io_r(offs_t offset);
	void dma_io_w(offs_t offset, u8 data);

	template <unsigned Layer> void videoram_w(offs_t offset, u8 data);
	u8 paletteram_r(offs_t offset);
	void paletteram_w(offs_t offset, u8 data);

	TILE_GET_INFO_MEMBER(get_bg_tile_info);
	TILE_GET_INFO_MEMBER(get_fg_tile_info);

	TIMER_DEVICE_CALLBACK_MEMBER(trackball_tick);

	uint32_t screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);
};

/*
 * Both layers are 32x32 with four bytes per cell:
 *
 * background: 0 = tile bits 0-7, 1 = tile bits 8-13, 2 = palette (bits 0-3) and 180 degrees rotation (bit 7)
 * foreground: 0 = tile bits 0-7, 1 = tile bits 8-11 and colour (bits 5-7)
 */

TILE_GET_INFO_MEMBER(anoworld_state::get_bg_tile_info)
{
	const u8 *const cell = &m_videoram[0][tile_index << 2];

	tileinfo.set(1,
			cell[0] | ((cell[1] & 0x3f) << 8),
			(cell[2] & 0x0f) | (m_palette_bank << 4),
			BIT(cell[2], 7) ? TILE_FLIPYX(3) : 0);
}

TILE_GET_INFO_MEMBER(anoworld_state::get_fg_tile_info)
{
	const u8 *const cell = &m_videoram[1][tile_index << 2];

	tileinfo.set(0, cell[0] | ((cell[1] & 0x0f) << 8), cell[1] >> 5, 0);
}

void anoworld_state::video_start()
{
	m_tilemap[0] = &machine().tilemap().create(*m_gfxdecode, tilemap_get_info_delegate(*this, FUNC(anoworld_state::get_bg_tile_info)), TILEMAP_SCAN_ROWS, 8, 8, 32, 32);
	m_tilemap[1] = &machine().tilemap().create(*m_gfxdecode, tilemap_get_info_delegate(*this, FUNC(anoworld_state::get_fg_tile_info)), TILEMAP_SCAN_ROWS, 8, 8, 32, 32);
	m_tilemap[1]->set_transparent_pen(0);

	// the text layer doesn't use the palette RAM, bit order is assumed to match it
	for (int i = 0; i < 8; i++)
	{
		m_palette->set_pen_color(0x400 + i * 2, rgb_t::black());
		m_palette->set_pen_color(0x401 + i * 2, pal1bit(BIT(i, 0)), pal1bit(BIT(i, 1)), pal1bit(BIT(i, 2)));
	}
}

template <unsigned Layer>
void anoworld_state::videoram_w(offs_t offset, u8 data)
{
	m_videoram[Layer][offset] = data;
	m_tilemap[Layer]->mark_tile_dirty(offset >> 2);
}

u8 anoworld_state::paletteram_r(offs_t offset)
{
	return m_paletteram[offset];
}

void anoworld_state::paletteram_w(offs_t offset, u8 data)
{
	m_paletteram[offset] = data;

	// one colour every four bytes, in the upper half
	if (BIT(offset, 1))
	{
		const u8 rg = m_paletteram[offset & ~1];
		const u8 b = m_paletteram[offset | 1];
		m_palette->set_pen_color(offset >> 2, pal4bit(rg), pal4bit(rg >> 4), pal4bit(b));
	}
}

uint32_t anoworld_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	m_tilemap[0]->draw(screen, bitmap, cliprect, 0, 0);
	m_tilemap[1]->draw(screen, bitmap, cliprect, 0, 0);
	return 0;
}

void anoworld_state::data_bank_w(offs_t offset, u8 data)
{
	// ROM sockets are decoded in the order u9, u8, u7, u6, u17, u16, u15, u14
	m_databank->set_entry((data ^ 0x18) & 0x3f);
}

void anoworld_state::video_bank_w(offs_t offset, u8 data)
{
	// bit 5: printer strobe, the printed sheet is assumed to be taken shortly after it's done
	if (BIT(data, 5))
		m_paper_time = machine().time() + attotime::from_seconds(3);

	m_video_view.select(BIT(data, 4));
	flip_screen_set(BIT(data, 2));

	// four copies of the palette, each darker than the previous one
	if (m_palette_bank != (data & 0x03))
	{
		m_palette_bank = data & 0x03;
		m_tilemap[0]->mark_all_dirty();
	}
}

u8 anoworld_state::dma_memory_r(offs_t offset)
{
	LOGDMA("dma_memory_r %04X\n", offset);
	return m_maincpu->space(AS_PROGRAM).read_byte(offset);
}

void anoworld_state::dma_memory_w(offs_t offset, u8 data)
{
	LOGDMA("dma_memory_w %04X <- %02X\n", offset, data);
	m_maincpu->space(AS_PROGRAM).write_byte(offset, data);
}

u8 anoworld_state::dma_io_r(offs_t offset)
{
	LOGDMA("dma_io_r %04X\n", offset);
	return m_maincpu->space(AS_IO).read_byte(offset);
}

void anoworld_state::dma_io_w(offs_t offset, u8 data)
{
	LOGDMA("dma_io_w %04X <- %02X\n", offset, data);
	m_maincpu->space(AS_IO).write_byte(offset, data);
}

void anoworld_state::main_program_map(address_map &map)
{
	map(0x0000, 0x7fff).rom();
	map(0x8000, 0x9fff).ram();
	map(0xa000, 0xafff).ram().w(FUNC(anoworld_state::videoram_w<0>)).share(m_videoram[0]);
	map(0xb000, 0xbfff).view(m_video_view);
	m_video_view[0](0xb000, 0xbfff).rw(FUNC(anoworld_state::paletteram_r), FUNC(anoworld_state::paletteram_w));
	m_video_view[1](0xb000, 0xbfff).ram().w(FUNC(anoworld_state::videoram_w<1>)).share(m_videoram[1]);

	map(0xc000, 0xffff).bankr(m_databank);
}

void anoworld_state::main_io_map(address_map &map)
{
	map.global_mask(0xff);
	map.unmap_value_high();

	map(0x00, 0x00).rw(m_dma, FUNC(z80dma_device::read), FUNC(z80dma_device::write));
	map(0x10, 0x13).rw("ctc0", FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x20, 0x2f).rw("rtc", FUNC(msm6242_device::read), FUNC(msm6242_device::write));
	map(0x30, 0x33).rw("ppi0", FUNC(i8255_device::read), FUNC(i8255_device::write));
	map(0x40, 0x43).rw("ppi1", FUNC(i8255_device::read), FUNC(i8255_device::write));
	// writes goes to outputs, cfr. second item in Test Mode
	map(0x50, 0x50).portr("IN0").nopw();
	map(0x60, 0x60).portr("IN1").nopw();
}

static const z80_daisy_config main_daisy_chain[] =
{
	{ "dma" },
	{ "ctc0" },
	{ nullptr }
};

void anoworld_state::audio_program_map(address_map &map)
{
	map(0x0000, 0x1fff).rom();
	map(0x4000, 0x47ff).ram();
	map(0x8000, 0xbfff).bankr(m_audiobank[0]); // samples
	map(0xc000, 0xffff).bankr(m_audiobank[1]); // music data
}

void anoworld_state::audio_io_map(address_map &map)
{
	map.global_mask(0xff);

	map(0x00, 0x03).rw("ctc1", FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x04, 0x04).lw8(NAME([this] (u8 data) { m_audiobank[0]->set_entry(data & 0x1f); }));
	map(0x05, 0x05).lw8(NAME([this] (u8 data) { m_audiobank[1]->set_entry(data & 0x1f); }));
	map(0x06, 0x06).w("dac", FUNC(dac_byte_interface::data_w));
	map(0x07, 0x07).w(m_soundlatch[1], FUNC(generic_latch_8_device::write));
	map(0x08, 0x09).rw("ym", FUNC(ym3812_device::read), FUNC(ym3812_device::write));
	map(0x0c, 0x0c).r(m_soundlatch[0], FUNC(generic_latch_8_device::read));
}

static const z80_daisy_config audio_daisy_chain[] =
{
	{ "ctc1" },
	{ nullptr }
};

// names in comments are the ones shown in Test Mode
static INPUT_PORTS_START( anoworld )
	PORT_START("IN0")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_COIN1 ) // C0, 1 unit
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_COIN2 ) // C1, 5 units
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_UNKNOWN ) // BU, only read by Test Mode, trackball clocks?
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_UNKNOWN ) // BD
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_CUSTOM_MEMBER(FUNC(anoworld_state::trackball_dir_r<0>)) // BL
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_CUSTOM_MEMBER(FUNC(anoworld_state::trackball_dir_r<1>)) // BR
	PORT_BIT( 0x40, IP_ACTIVE_LOW, IPT_CUSTOM ) // PE, printer paper empty
	PORT_BIT( 0x80, IP_ACTIVE_LOW, IPT_CUSTOM ) // PB, printer busy

	PORT_START("IN1")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_NAME("Set") // SS
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_NAME("Up") // SU
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_NAME("Down") // SD
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_MEMBER(FUNC(anoworld_state::paper_r)) // PS, printed sheet sensor
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_SERVICE1 ) // starts without coins
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_SERVICE3 ) PORT_NAME("Coin Return") // clears the inserted coins
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_SERVICE2 ) PORT_NAME("Print Test")
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	PORT_START("TRACK0")
	PORT_BIT( 0xff, 0x00, IPT_TRACKBALL_X ) PORT_SENSITIVITY(50) PORT_KEYDELTA(8)

	PORT_START("TRACK1")
	PORT_BIT( 0xff, 0x00, IPT_TRACKBALL_Y ) PORT_SENSITIVITY(50) PORT_KEYDELTA(8)

	PORT_START("DSW")
	PORT_DIPNAME( 0x01, 0x01, "Price" ) PORT_DIPLOCATION("SW1:1") // presumably 100 and 500 Yen coins
	PORT_DIPSETTING(    0x01, "3 Units" )
	PORT_DIPSETTING(    0x00, "5 Units" )
	PORT_DIPUNKNOWN_DIPLOC( 0x02, IP_ACTIVE_LOW, "SW1:2" )
	PORT_DIPUNKNOWN_DIPLOC( 0x04, IP_ACTIVE_LOW, "SW1:3" )
	PORT_DIPUNKNOWN_DIPLOC( 0x08, IP_ACTIVE_LOW, "SW1:4" )
	PORT_DIPNAME( 0x10, 0x10, DEF_STR( Demo_Sounds ) ) PORT_DIPLOCATION("SW1:5")
	PORT_DIPSETTING(    0x00, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x10, DEF_STR( On ) )
	PORT_DIPNAME( 0x20, 0x20, DEF_STR( Flip_Screen ) ) PORT_DIPLOCATION("SW1:6")
	PORT_DIPSETTING(    0x20, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
	PORT_DIPNAME( 0x40, 0x40, "Freeze" ) PORT_DIPLOCATION("SW1:7") // hold Set to run
	PORT_DIPSETTING(    0x40, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
	PORT_SERVICE_DIPLOC( 0x80, IP_ACTIVE_LOW, "SW1:8" )
INPUT_PORTS_END


const gfx_layout gfx_8x8x1 =
{
	8,8,
	RGN_FRAC(1,1),
	1,
	{ RGN_FRAC(0,1) },
	{ STEP8(7,-1) },
	{ STEP8(0,8) },
	8*8
};

const gfx_layout gfx_8x8x4 =
{
	8,8,
	RGN_FRAC(1,4),
	4,
	{ RGN_FRAC(3,4), RGN_FRAC(2,4), RGN_FRAC(1,4), RGN_FRAC(0,4) },
	{ STEP8(7,-1) },
	{ STEP8(0,8) },
	8*8
};

static GFXDECODE_START( gfx_anoworld )
	GFXDECODE_ENTRY( "chars", 0, gfx_8x8x1, 0x400, 8 )
	GFXDECODE_ENTRY( "tiles", 0, gfx_8x8x4, 0x000, 64 )
GFXDECODE_END

void anoworld_state::machine_start()
{
	m_paletteram = make_unique_clear<uint8_t[]>(0x1000);

	m_databank->configure_entries(0, 0x40, memregion("data")->base(), 0x4000);
	m_databank->set_entry(0);
	for (auto &bank : m_audiobank)
	{
		bank->configure_entries(0, 32, memregion("audiocpu")->base(), 0x4000);
		bank->set_entry(0);
	}

	save_pointer(NAME(m_paletteram), 0x1000);
	save_item(NAME(m_palette_bank));
	save_item(NAME(m_track_pos));
	save_item(NAME(m_track_dir));
	save_item(NAME(m_paper_time));
}

TIMER_DEVICE_CALLBACK_MEMBER(anoworld_state::trackball_tick)
{
	for (int axis = 0; axis < 2; axis++)
	{
		const s8 delta = m_trackball[axis]->read() - m_track_pos[axis];
		if (delta)
		{
			// one CTC count for each step, with the direction readable on IN0
			m_track_pos[axis] += (delta > 0) ? 1 : -1;
			const bool dir = delta < 0;
			m_track_dir = (m_track_dir & ~(1 << axis)) | (dir ? (1 << axis) : 0);
			if (axis)
			{
				m_ctc->trg1(1);
				m_ctc->trg1(0);
			}
			else
			{
				m_ctc->trg0(1);
				m_ctc->trg0(0);
			}
		}
	}
}

void anoworld_state::machine_reset()
{
	m_video_view.select(0);

	// WR5 selects active high ready, and memory to memory transfers never wait for it
	m_dma->rdy_w(1);

	for (int axis = 0; axis < 2; axis++)
		m_track_pos[axis] = m_trackball[axis]->read();
}

/*
 * main IRQ table:
 * $+10 (DMA) writes to $9e61
 * $+20 (CTC ch0, counter mode) increments or decrements $9e88
 * $+22 (CTC ch1, counter mode) increments or decrements $9e8a
 * $+24 (CTC ch2, timer mode) writes to $86a9
 * $+26 (CTC ch3, counter mode) writes to $9e65
 */


void anoworld_state::anoworld(machine_config &config)
{
	Z80(config, m_maincpu, 4_MHz_XTAL);
	m_maincpu->set_addrmap(AS_PROGRAM, &anoworld_state::main_program_map);
	m_maincpu->set_addrmap(AS_IO, &anoworld_state::main_io_map);
	m_maincpu->set_daisy_config(main_daisy_chain);
	m_maincpu->busack_cb().set(m_dma, FUNC(z80dma_device::bai_w));

	Z80(config, m_audiocpu, 4_MHz_XTAL);
	m_audiocpu->set_addrmap(AS_PROGRAM, &anoworld_state::audio_program_map);
	m_audiocpu->set_addrmap(AS_IO, &anoworld_state::audio_io_map);
	m_audiocpu->set_daisy_config(audio_daisy_chain);

	Z80CTC(config, m_ctc, 4_MHz_XTAL);
	m_ctc->intr_callback().set_inputline("maincpu", 0);

	Z80DMA(config, m_dma, 4_MHz_XTAL);
	m_dma->out_busreq_callback().set_inputline(m_maincpu, Z80_INPUT_LINE_BUSREQ);
	m_dma->out_int_callback().set_inputline("maincpu", 0);
	m_dma->in_mreq_callback().set(FUNC(anoworld_state::dma_memory_r));
	m_dma->out_mreq_callback().set(FUNC(anoworld_state::dma_memory_w));
	m_dma->in_iorq_callback().set(FUNC(anoworld_state::dma_io_r));
	m_dma->out_iorq_callback().set(FUNC(anoworld_state::dma_io_w));

	GENERIC_LATCH_8(config, m_soundlatch[0]);
	GENERIC_LATCH_8(config, m_soundlatch[1]);

	z80ctc_device &ctc1(Z80CTC(config, "ctc1", 4_MHz_XTAL));
	ctc1.intr_callback().set_inputline("audiocpu", 0);
	// ch0: sample playback, ch1 clocks ch2 for the music tempo
	ctc1.zc_callback<1>().set("ctc1", FUNC(z80ctc_device::trg2));

	i8255_device &ppi0(I8255A(config, "ppi0")); // NEC D8255AC-2
	// PA (input) / PB (output): sound latches
	ppi0.in_pa_callback().set(m_soundlatch[1], FUNC(generic_latch_8_device::read));
	ppi0.in_pc_callback().set_ioport("DSW");
	// voice = 0x40, sound = 0x81
	ppi0.out_pb_callback().set(m_soundlatch[0], FUNC(generic_latch_8_device::write));
	ppi0.out_pc_callback().set([this] (uint8_t data) { LOGPORTS("%s: PPI0 port C out %02x\n", machine().describe_context(), data); });

	i8255_device &ppi1(I8255A(config, "ppi1")); // NEC D8255AC-2
	ppi1.out_pa_callback().set(FUNC(anoworld_state::data_bank_w));
	ppi1.out_pb_callback().set([this] (uint8_t data) { LOGPORTS("%s: PPI1 port B out %02x\n", machine().describe_context(), data); });
	ppi1.out_pc_callback().set(FUNC(anoworld_state::video_bank_w));

	MSM6242(config, "rtc", 32.768_kHz_XTAL);

	screen_device &screen(SCREEN(config, "screen"));
	screen.set_refresh_hz(60);
	screen.set_vblank_time(ATTOSECONDS_IN_USEC(0));
	screen.set_size(32*8, 32*8);
	screen.set_visarea(0*8, 32*8-1, 0*8, 32*8-1);
	screen.set_screen_update(FUNC(anoworld_state::screen_update));
	screen.screen_vblank().set(m_ctc, FUNC(z80ctc_device::trg3));

	TIMER(config, "trackball").configure_periodic(FUNC(anoworld_state::trackball_tick), attotime::from_hz(2000));

	GFXDECODE(config, m_gfxdecode, m_palette, gfx_anoworld);

	PALETTE(config, m_palette).set_entries(0x400 + 8 * 2);

	SPEAKER(config, "mono").front_center();

	ym3812_device &ym(YM3812(config, "ym", 4_MHz_XTAL));
	ym.add_route(ALL_OUTPUTS, "mono", 0.80);

	DAC_8BIT_R2R(config, "dac").add_route(ALL_OUTPUTS, "mono", 0.50); // unknown DAC
}


ROM_START( anoworld )
	ROM_REGION( 0x08000, "maincpu", 0 )
	ROM_LOAD( "1.u5", 0x00000, 0x08000, CRC(eaf339d1) SHA1(8325046d2059ad890204e0373bcfbe1221e12bdf) )

	// these ROMs are located under the main CPU one
	ROM_REGION( 0x100000, "data", 0 )
	ROM_LOAD( "2.u6",  0x00000, 0x20000, CRC(42564c5b) SHA1(c991a09c29283a50e6e1638cc80eb9dd490fda3f) )
	ROM_LOAD( "3.u7",  0x20000, 0x20000, CRC(5692e175) SHA1(a0a3d01a7d7ff5400cef8e497897786c653155f3) )
	ROM_LOAD( "4.u8",  0x40000, 0x20000, CRC(e368af7c) SHA1(9cbd32b4398bfa5b8c5a8f0e81705dcfd8919553) )
	ROM_LOAD( "5.u9",  0x60000, 0x20000, CRC(179989dd) SHA1(d07b8b980b67327ed3bbfa1da737c0261bef9e17) )
	ROM_LOAD( "6.u14", 0x80000, 0x20000, CRC(91d821d1) SHA1(ce9829fd24f45ed18ea6180104426562eee118d2) )
	ROM_LOAD( "7.u15", 0xa0000, 0x20000, CRC(d94904db) SHA1(2cb7a13f56aefed5e70f50f3c3439a2d5049b581) )
	ROM_LOAD( "8.u16", 0xc0000, 0x20000, CRC(a4d8e251) SHA1(ed0df6b525d833e5c2e9c0aeaa2e34b210f958aa) )
	ROM_LOAD( "9.u17", 0xe0000, 0x20000, CRC(5c00d059) SHA1(17fae821c17eebe675feab1c97099c6a2241b0d1) )

	ROM_REGION( 0x80000, "audiocpu", ROMREGION_ERASE00 )
	ROM_LOAD( "10.u28", 0x00000, 0x20000, CRC(4bedeb7a) SHA1(d9ce1bc9efc26f8c90b98736ee41a3cb45fc3b68) )
	// empty u29
	ROM_LOAD( "11.u41", 0x20000, 0x20000, CRC(b0ffb442) SHA1(9524de6120adc8ec77b94e9a89992271ce12704b) )
	ROM_LOAD( "12.u42", 0x40000, 0x20000, CRC(83ae6756) SHA1(289d2ed72dbf5c1a941da67cb1f7fe9a0e3aaab2) )

	ROM_REGION( 0x8000, "chars", 0 )
	ROM_LOAD( "e.u60", 0x0000, 0x8000, CRC(f80ba6fe) SHA1(573d49cf52b47f112f2cfd0e259b8dc5852a3102) )

	ROM_REGION( 0x80000, "tiles", 0 )
	ROM_LOAD( "a.u56", 0x00000, 0x20000, CRC(698250cf) SHA1(aa2acb4a643d6fcff6fa406a6fe9c1ff3457ad51) )
	ROM_LOAD( "b.u57", 0x20000, 0x20000, CRC(ebcfa6fc) SHA1(00f2603c38e0e4ee86e14954afe282fafe8c1a8b) )
	ROM_LOAD( "c.u58", 0x40000, 0x20000, CRC(c6b572e8) SHA1(2fad7841a981bc98f2187237116dd61e272128d5) )
	ROM_LOAD( "d.u59", 0x60000, 0x20000, CRC(cbe4da16) SHA1(e673b3b7e95cda27f1a77e8ef44e13a58ba3d3dc) )
	// empty u66 to u69
ROM_END

} // anonymous namespace


GAME( 1989, anoworld, 0, anoworld, anoworld, anoworld_state, empty_init, ROT0, "Sunwise", "Another World (Japan, V1.8)", MACHINE_NODEVICE_PRINTER | MACHINE_IMPERFECT_SOUND | MACHINE_SUPPORTS_SAVE )
