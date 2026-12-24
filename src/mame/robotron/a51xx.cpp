// license:BSD-3-Clause
// copyright-holders:Miodrag Milanovic
/***************************************************************************

    A51xx

    12/05/2009 Skeleton driver.

    http://www.robotrontechnik.de/index.htm?/html/computer/a5120.htm
    http://www.robotrontechnik.de/index.htm?/html/computer/a5130.htm

    Office computers, built from K1520 bus cards:
    - K2526 ZRE: two U880 CPUs, CTC, PIO, boot ROM
    - K3526 OPS: 64K RAM (or 4x K3525, 16K each)
    - K7024 ABS: video, 80x24 characters (early machines have K7023, 64x16)
    - K5122 AFS: floppy (early machines have K5120 AMF)
    - K8025 ASS: serial ports, keyboard

    References:
    - https://github.com/RetroNora/Robotron_A5120 (schematics)
    - https://hc-ddr.hucki.net/wiki/doku.php/cpm/cpa (CP/A sources)

    The second CPU of the K2526 is a programmable DMA channel.  It shares the
    bus with the main CPU and runs whenever a card (the floppy controller)
    pulls /BUSRQ.  It starts at address 0 and has no interrupts.

    The first machines have a parallel K7606 keyboard, connected to the K2526.
    Later ones have a serial K7637, connected to the K8025.  Operating systems
    are generated for a specific keyboard.  CP/A detects it.

    The boot ROM does not use the screen.  It looks for a bootable disk or
    tape, meanwhile the screen shows whatever was in video RAM at power on.

    TODO:
    - K7023 video card
    - K8025: only the keyboard port is connected
    - parallel keyboard, printer, tape
    - K2526 memory protection, NMI, single step
    - video: number of blank lines, and exact position where the attributes
      take effect, are educated guesses

****************************************************************************/

#include "emu.h"

#include "k5122.h"
#include "k7637.h"

#include "cpu/z80/z80.h"
#include "machine/z80ctc.h"
#include "machine/z80pio.h"
#include "machine/z80sio.h"

#include "emupal.h"
#include "screen.h"


namespace {

class a51xx_state : public driver_device
{
public:
	a51xx_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_dmacpu(*this, "dmacpu")
		, m_ctc(*this, "ctc")
		, m_pio(*this, "pio")
		, m_afs(*this, "afs")
		, m_ass_ctc(*this, "ass_ctc")
		, m_ass_sio(*this, "ass_sio%u", 1U)
		, m_screen(*this, "screen")
		, m_palette(*this, "palette")
		, m_rom(*this, "maincpu")
		, m_ram(*this, "mainram", 0x10000, ENDIANNESS_LITTLE)
		, m_chargen(*this, "chargen")
	{ }

	void a5130(machine_config &config);
	void a5120(machine_config &config);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	uint32_t screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);
	void palette_init(palette_device &palette) const;

	uint8_t mem_r(offs_t offset);
	void mem_w(offs_t offset, uint8_t data);
	void pio_pb_w(uint8_t data);
	void os_call_w(uint8_t data);
	void dmacpu_reset_w(uint8_t data);
	void busrq_w(int state);

	void a51xx_io(address_map &map) ATTR_COLD;
	void a51xx_mem(address_map &map) ATTR_COLD;

	required_device<z80_device> m_maincpu;
	required_device<z80_device> m_dmacpu;
	required_device<z80ctc_device> m_ctc;
	required_device<z80pio_device> m_pio;
	required_device<k5122_device> m_afs;
	required_device<z80ctc_device> m_ass_ctc;
	required_device_array<z80sio_device, 2> m_ass_sio;
	required_device<screen_device> m_screen;
	required_device<palette_device> m_palette;
	required_region_ptr<uint8_t> m_rom;
	memory_share_creator<uint8_t> m_ram;
	required_region_ptr<uint8_t> m_chargen;

	bool m_rom_enabled = true;
};


void a51xx_state::a51xx_mem(address_map &map)
{
	map(0x0000, 0xffff).rw(FUNC(a51xx_state::mem_r), FUNC(a51xx_state::mem_w));
}

void a51xx_state::a51xx_io(address_map &map)
{
	map.unmap_value_high();
	map.global_mask(0xff);
	map(0x00, 0x00).w(FUNC(a51xx_state::os_call_w));
	map(0x02, 0x02).nopw(); // reset memory protection violation
	map(0x03, 0x03).nopw(); // parallel keyboard lamps
	map(0x04, 0x04).w(FUNC(a51xx_state::dmacpu_reset_w));
	map(0x05, 0x05).nopw(); // parallel keyboard lamps
	map(0x08, 0x0b).rw(m_pio, FUNC(z80pio_device::read_alt), FUNC(z80pio_device::write_alt));
	map(0x0c, 0x0f).rw(m_ctc, FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x10, 0x18).m(m_afs, FUNC(k5122_device::map));
	map(0x50, 0x53).rw(m_ass_sio[0], FUNC(z80sio_device::ba_cd_r), FUNC(z80sio_device::ba_cd_w));
	map(0x58, 0x5b).rw(m_ass_ctc, FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x5c, 0x5f).rw(m_ass_sio[1], FUNC(z80sio_device::ba_cd_r), FUNC(z80sio_device::ba_cd_w));
}

/* Input ports */
static INPUT_PORTS_START( a5120 )
INPUT_PORTS_END

static INPUT_PORTS_START( a5130 )
INPUT_PORTS_END


void a51xx_state::machine_start()
{
	// nothing clears the screen before an operating system is loaded
	for (int i = 0xf800; i < 0x10000; i++)
		m_ram[i] = machine().rand();

	save_item(NAME(m_rom_enabled));
}

void a51xx_state::machine_reset()
{
	m_rom_enabled = true;

	// no bus request
	m_dmacpu->set_input_line(INPUT_LINE_RESET, ASSERT_LINE);
	busrq_w(0);
}

uint8_t a51xx_state::mem_r(offs_t offset)
{
	return (m_rom_enabled && (offset < m_rom.length())) ? m_rom[offset] : m_ram[offset];
}

void a51xx_state::mem_w(offs_t offset, uint8_t data)
{
	m_ram[offset] = data;

	// The boot ROM detects memory by looking at /WR and /RDY with the PIO.
	// All memory locations are present.
	if (m_rom_enabled && !machine().side_effects_disabled())
	{
		m_pio->port_a_write(0x9f);
		m_pio->port_a_write(0xff);
	}
}

/*
    K2526 PIO
    PA0 in  /M1
    PA1 in  /SUE (battery low)
    PA2 in  /NMI
    PA3 in  memory protection violation
    PA4 in  single step
    PA5 in  /WR
    PA6 in  /RDY
    PA7 out memory bank
    PB0 out boot ROM enable
    PB1 in  operating system call
    PB2 out memory protection
    PB3 out wait states for the second CPU
    PB4 out power off
    PB5-PB7 jumpers, video card: PB5 low = K7023, PB6 low = K7024
*/
void a51xx_state::pio_pb_w(uint8_t data)
{
	m_rom_enabled = BIT(data, 0);
}

// software interrupt, used by SIOS
void a51xx_state::os_call_w(uint8_t data)
{
	m_pio->port_b_write(0xbd);
	m_pio->port_b_write(0xbf);
}

void a51xx_state::dmacpu_reset_w(uint8_t data)
{
	m_dmacpu->set_input_line(INPUT_LINE_RESET, ASSERT_LINE);
}

void a51xx_state::busrq_w(int state)
{
	if (state)
		m_dmacpu->set_input_line(INPUT_LINE_RESET, CLEAR_LINE);
	m_maincpu->set_input_line(Z80_INPUT_LINE_BUSREQ, state ? ASSERT_LINE : CLEAR_LINE);
	m_dmacpu->set_input_line(Z80_INPUT_LINE_BUSREQ, state ? CLEAR_LINE : ASSERT_LINE);
}

void a51xx_state::palette_init(palette_device &palette) const
{
	palette.set_pen_color(0, rgb_t::black());
	palette.set_pen_color(1, rgb_t(0x00, 0xb0, 0x00));
	palette.set_pen_color(2, rgb_t(0x00, 0xff, 0x00));
}

/*
    K7024 video card

    Characters are 8x12 pixels.  Bit 7 displays the cursor, which is a blinking
    line at the bottom of the character.  (It can be made steady by a jumper.)

    Codes 0x04-0x0f occupy a character position and set attributes for the
    characters that follow:
    bit 0 = inverse
    bit 1 = high intensity
*/
uint32_t a51xx_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	bool const blink = BIT(screen.frame_number(), 3);
	bool inverse = false;
	bool intense = false;

	for (unsigned row = 0; row < 24; row++)
	{
		for (unsigned col = 0; col < 80; col++)
		{
			uint8_t const data = m_ram[0xf800 + row * 80 + col];
			uint8_t const code = data & 0x7f;
			uint16_t const pen = intense ? 2 : 1;

			for (unsigned line = 0; line < 12; line++)
			{
				// lines 0-7 are in the first ROM, 8-11 in the second one
				uint8_t gfx = m_chargen[(BIT(line, 3) << 10) | (code << 3) | (line & 7)];
				if (BIT(data, 7) && blink && (line == 11))
					gfx = 0xff;
				if (inverse)
					gfx = ~gfx;

				uint16_t *const p = &bitmap.pix(row * 12 + line, col * 8);
				for (unsigned x = 0; x < 8; x++)
					p[x] = BIT(gfx, 7 - x) ? pen : 0;
			}

			if ((code >= 0x04) && (code <= 0x0f))
			{
				inverse = BIT(code, 0);
				intense = BIT(code, 1);
			}
		}
	}
	return 0;
}

/* F4 Character Displayer */
static const gfx_layout a51xx_charlayout =
{
	8, 16,                  /* 8 x 16 characters */
	128,                    /* 128 characters */
	1,                  /* 1 bits per pixel */
	{ 0 },                  /* no bitplanes */
	/* x offsets */
	{ 0, 1, 2, 3, 4, 5, 6, 7 },
	/* y offsets */
	{ 0*8, 1*8, 2*8, 3*8, 4*8, 5*8, 6*8, 7*8, 1024*8, 1025*8, 1026*8, 1027*8, 1028*8, 1029*8, 1030*8, 1031*8 },
	8*8                 /* every char takes 2 x 8 bytes */
};

static GFXDECODE_START( gfx_a51xx )
	GFXDECODE_ENTRY( "chargen", 0x0000, a51xx_charlayout, 0, 1 )
GFXDECODE_END

static const z80_daisy_config a51xx_daisy_chain[] =
{
	{ "afs:pio_control" },
	{ "afs:pio_data" },
	{ "ass_sio1" },
	{ "ass_sio2" },
	{ "ass_ctc" },
	{ "ctc" },
	{ "pio" },
	{ nullptr }
};

void a51xx_state::a5120(machine_config &config)
{
	/* basic machine hardware */
	Z80(config, m_maincpu, XTAL(9'832'000) / 4);
	m_maincpu->set_addrmap(AS_PROGRAM, &a51xx_state::a51xx_mem);
	m_maincpu->set_addrmap(AS_IO, &a51xx_state::a51xx_io);
	m_maincpu->set_daisy_config(a51xx_daisy_chain);

	Z80(config, m_dmacpu, XTAL(9'832'000) / 4);
	m_dmacpu->set_addrmap(AS_PROGRAM, &a51xx_state::a51xx_mem);
	m_dmacpu->set_addrmap(AS_IO, &a51xx_state::a51xx_io);

	// only one of the CPUs is running at any time
	config.set_perfect_quantum(m_maincpu);

	Z80CTC(config, m_ctc, XTAL(9'832'000) / 4);
	m_ctc->intr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_ctc->zc_callback<2>().set(m_ctc, FUNC(z80ctc_device::trg3));

	Z80PIO(config, m_pio, XTAL(9'832'000) / 4);
	m_pio->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_pio->in_pa_callback().set_constant(0xff);
	m_pio->in_pb_callback().set_constant(0xbf);
	m_pio->out_pb_callback().set(FUNC(a51xx_state::pio_pb_w));

	K5122(config, m_afs, XTAL(9'832'000) / 4);
	m_afs->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_afs->out_busrq_callback().set(FUNC(a51xx_state::busrq_w));

	// K8025
	Z80CTC(config, m_ass_ctc, XTAL(9'832'000) / 4);
	m_ass_ctc->intr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_ass_ctc->zc_callback<0>().set(m_ass_sio[1], FUNC(z80sio_device::rxca_w));
	m_ass_ctc->zc_callback<0>().append(m_ass_sio[1], FUNC(z80sio_device::txca_w));

	Z80SIO(config, m_ass_sio[0], XTAL(9'832'000) / 4);
	m_ass_sio[0]->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);

	Z80SIO(config, m_ass_sio[1], XTAL(9'832'000) / 4);
	m_ass_sio[1]->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_ass_sio[1]->out_txda_callback().set("keyboard", FUNC(k7637_device::rxd_w));

	K7637(config, "keyboard").txd_handler().set(m_ass_sio[1], FUNC(z80sio_device::rxa_w));

	/* video hardware */
	SCREEN(config, m_screen);
	m_screen->set_raw(XTAL(13'824'000), 108 * 8, 0, 80 * 8, 320, 0, 24 * 12); // 16 kHz, 50 Hz
	m_screen->set_screen_update(FUNC(a51xx_state::screen_update));
	m_screen->set_palette(m_palette);
	GFXDECODE(config, "gfxdecode", m_palette, gfx_a51xx);
	PALETTE(config, m_palette, FUNC(a51xx_state::palette_init), 3);
}

void a51xx_state::a5130(machine_config &config)
{
	a5120(config);
}

/* ROM definition */
ROM_START( a5120 )
	ROM_REGION( 0x0400, "maincpu", 0 )
	ROM_SYSTEM_BIOS( 0, "v1", "v1" )
	ROMX_LOAD( "a5120_v1.rom", 0x0000, 0x0400, CRC(b2b3fee0) SHA1(6198513b263d8a7a867f1dda368b415bb37fcdae), ROM_BIOS(0))
	ROM_SYSTEM_BIOS( 1, "v2", "v2" )
	ROMX_LOAD( "a5120_v2.rom", 0x0000, 0x0400, CRC(052386c2) SHA1(e545d30a0882cb7ee7acdbea842b57440552e4a6), ROM_BIOS(1))

	ROM_REGION(0x0800, "chargen",0)
	ROM_LOAD( "bab47_1_lat.bin", 0x0000, 0x0400, CRC(93220886) SHA1(a5a1ab4e2e06eabc58c84991caa6a1cf55f1462d))
	ROM_LOAD( "bab46_2_lat.bin", 0x0400, 0x0400, CRC(7a578ec8) SHA1(d17d3f1c182c23e9e9fd4dd56f3ac3de4c18fb1a))
ROM_END

/* ROM definition */
ROM_START( a5130 )
	ROM_REGION( 0x1000, "maincpu", 0 )
	ROM_LOAD( "dzr5130.rom", 0x0000, 0x1000, CRC(4719beb7) SHA1(09295a658b8c5b75b20faea57ad925f69f07a9b5))

	ROM_REGION(0x0800, "chargen",0)
	ROM_LOAD( "bab47_1_lat.bin", 0x0000, 0x0400, CRC(93220886) SHA1(a5a1ab4e2e06eabc58c84991caa6a1cf55f1462d))
	ROM_LOAD( "bab46_2_lat.bin", 0x0400, 0x0400, CRC(7a578ec8) SHA1(d17d3f1c182c23e9e9fd4dd56f3ac3de4c18fb1a))
ROM_END

} // anonymous namespace


/* Driver */

//    YEAR  NAME   PARENT  COMPAT  MACHINE  INPUT  CLASS        INIT        COMPANY         FULLNAME  FLAGS
COMP( 1982, a5120, 0,      0,      a5120,   a5120, a51xx_state, empty_init, "VEB Robotron", "A5120",  MACHINE_NOT_WORKING | MACHINE_NO_SOUND | MACHINE_SUPPORTS_SAVE )
COMP( 1983, a5130, a5120,  0,      a5130,   a5130, a51xx_state, empty_init, "VEB Robotron", "A5130",  MACHINE_NOT_WORKING | MACHINE_NO_SOUND | MACHINE_SUPPORTS_SAVE )
