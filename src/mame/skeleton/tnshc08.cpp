// license:BSD-3-Clause
// copyright-holders:Miodrag Milanovic
/***************************************************************************

    TNS HC-08 (JZD AK Slušovice, Czechoslovakia, 1988)

    Schematics, ROM dumps and photos: http://www.sapi.cz/tns/hc08.php
    Boot ROM analysis: https://martin.hinner.info/iccmap/cz/cs/tns_hc_08.html

    Single board Z80 home computer/network terminal, built in a full travel
    keyboard. It normally loads TNS-DOS (a TurboDOS derivative) over the TNS-NET
    coaxial network; the HCF and HCFC variants also have a floppy controller.

    UA880D (Z80) at 3.072 MHz, 12.288 MHz crystal
    320K RAM (8 x 41256 as banks 0-3, 8 x 4164 as bank 4), 32K used by video
    2 x 2716 boot EPROM, 2732 character generator
    2 x 8255, 2 x UA857D (CTC), UA8560D (SIO), UA855D (PIO)
    ZIO: custom video address/timing chip, sometimes replaced by a TTL board
    HCFLP2 floppy board: WD2797, two 5.25" drives (TNS-DMF)

    I/O decoding (IC104, A7 and A6 must be low)

    00-03  CTC0 (IC88)
    04-07  CTC1 (IC87)
    08-0B  PIO (IC51)
    0C-0F  SIO (IC86)
    10-13  PPI1 (IC89): mouse port, keyboard, video and sound control
           (A8-A11 select the keyboard column, A8-A15 the sound frequency)
    14-17  floppy board control latch
    18-1B  WD2797
    1C-1F  boot EPROM off, after the next opcode fetch
    20-23  write mapping register (selected by A12-A15)
    24-27  toggle memory mapping
    28-2B  PPI2 (IC90): PFD banks, mapping register readback, mapping control
           (accessing port 28 also starts PFD)
    2C-2F  stop PFD
    34-3B  expansion slots

    Memory mapping replaces A13-A15 and generates A16-A18 using one of two
    sets of eight registers. PFD is meant for block copies between banks: of
    every four memory cycles two are done in the current space (the opcode of
    LDIR), then one in the source bank and one in the destination bank.

    The manual says that an interrupt acknowledge turns the mapping off when
    BLOKINTA is high, but the schematic shows the opposite, and TNS-DOS relies
    on the latter.

    TNS-DOS 2.23 takes about 30 seconds to load. G: and H: are the floppy
    drives, B: is a RAM disk. LOGUS;00P logs on as privileged user 0.

    TNS-DOS sometimes hangs when reading a floppy. It transfers data with an NMI
    handler (INI, RETN) that does not preserve the flags. If the NMI comes between
    RRA and RET NC in the loop polling the busy bit (96CB), the loop ends early and
    the handler is removed while the transfer is still in progress.

    TODO:
    - is the above also seen on the real machine?
    - TNS-NET, acoustic coupler, mouse

****************************************************************************/

#include "emu.h"

#include "bus/centronics/ctronics.h"
#include "bus/rs232/rs232.h"
#include "cpu/z80/z80.h"
#include "imagedev/floppy.h"
#include "machine/clock.h"
#include "machine/i8255.h"
#include "machine/output_latch.h"
#include "machine/wd_fdc.h"
#include "machine/z80ctc.h"
#include "machine/z80daisy.h"
#include "machine/z80pio.h"
#include "machine/z80sio.h"
#include "sound/spkrdev.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"

#include "formats/pc_dsk.h"

namespace {

class tnshc08_state : public driver_device
{
public:
	tnshc08_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_ppi1(*this, "ic89")
		, m_ppi2(*this, "ic90")
		, m_ctc0(*this, "ic88")
		, m_ctc1(*this, "ic87")
		, m_sio(*this, "ic86")
		, m_pio(*this, "ic51")
		, m_fdc(*this, "fdc")
		, m_floppy(*this, "fdc:%u", 0U)
		, m_palette(*this, "palette")
		, m_speaker(*this, "speaker")
		, m_rom(*this, "maincpu")
		, m_chargen(*this, "chargen")
		, m_keys(*this, "COL%X", 0U)
		, m_leds(*this, "led%u", 1U)
	{ }

	void tnshc08(machine_config &config);

	DECLARE_INPUT_CHANGED_MEMBER(reset_button);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	static constexpr u32 RAM_SIZE = 0x50000;

	void io_map(address_map &map) ATTR_COLD;
	void mem_map(address_map &map) ATTR_COLD;

	// memory
	static constexpr u32 ram_offset(u8 bank, u16 addr) { return (BIT(bank, 2) ? 0x40000 : (u32(bank & 3) << 16)) | addr; }
	void translate(u16 addr, u8 &bank, u16 &phys) const;
	void memory_cycle();
	void mapff_clock();
	void mapff_set();
	u8 mem_r(offs_t offset);
	void mem_w(offs_t offset, u8 data);
	void refresh_w(offs_t offset, u8 data);
	void irqack_w(int state);

	// I/O
	u8 rom_off_r();
	void rom_off_w(u8 data);
	void mapreg_w(offs_t offset, u8 data);
	u8 map_toggle_r();
	void map_toggle_w(u8 data);
	u8 ppi2_r(offs_t offset);
	void ppi2_w(offs_t offset, u8 data);
	u8 pfd_off_r();
	void pfd_off_w(u8 data);
	void ppi2_pc_w(u8 data);

	u8 ppi1_r(offs_t offset);
	void ppi1_w(offs_t offset, u8 data);
	void ppi1_select(offs_t offset);
	u8 keyboard_r();
	void ppi1_pc_w(u8 data);
	TIMER_CALLBACK_MEMBER(tone_tick);

	void floppy_control_w(u8 data);
	void fdc_drq_w(int state);

	void palette_init(palette_device &palette) const ATTR_COLD;
	u32 screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);

	required_device<z80_device> m_maincpu;
	required_device<i8255_device> m_ppi1;
	required_device<i8255_device> m_ppi2;
	required_device<z80ctc_device> m_ctc0;
	required_device<z80ctc_device> m_ctc1;
	required_device<z80sio_device> m_sio;
	required_device<z80pio_device> m_pio;
	required_device<wd2797_device> m_fdc;
	required_device_array<floppy_connector, 2> m_floppy;
	required_device<palette_device> m_palette;
	required_device<speaker_sound_device> m_speaker;
	required_region_ptr<u8> m_rom;
	required_region_ptr<u8> m_chargen;
	required_ioport_array<16> m_keys;
	output_finder<2> m_leds;

	std::unique_ptr<u8[]> m_ram;
	emu_timer *m_tone_timer = nullptr;

	u8 m_mapreg[16]{};      // IC64, IC79
	u8 m_mapreg_sel = 0;    // A12-A15 of the current I/O cycle
	u8 m_map_shift = 0;     // IC66, bit 3 is MAPON
	bool m_map_change = false; // IC81A
	bool m_pfd = false;     // IC96C/IC91C
	u8 m_pfd_count = 0;     // IC61
	u8 m_pfd_banks = 0;
	u8 m_map_control = 0;
	bool m_rom_enabled = true;
	bool m_rom_off_pending = false;

	u8 m_kbd_column = 0;
	u8 m_video_control = 0;
	u8 m_tone_period = 1;
	bool m_tone_state = false;
	u8 m_printer_stat = 1;
};


//**************************************************************************
//  MEMORY
//**************************************************************************

void tnshc08_state::translate(u16 addr, u8 &bank, u16 &phys) const
{
	phys = addr;
	if (m_pfd && BIT(m_pfd_count, 1))
	{
		bank = (BIT(m_pfd_count, 0) ? (m_pfd_banks >> 4) : m_pfd_banks) & 7;
	}
	else if (BIT(m_map_shift, 3))
	{
		const u8 reg = m_mapreg[(BIT(addr, 13, 3) << 1) | BIT(m_map_control, 0)];
		bank = BIT(reg, 4, 3);
		phys = (addr & 0x1fff) | (BIT(reg, 1, 3) << 13);
	}
	else
	{
		bank = 0;
	}
}

void tnshc08_state::mapff_clock()
{
	const u8 previous = m_map_shift;
	m_map_shift = (m_map_shift << 1) | (BIT(~m_map_shift, 3));

	// mapping is now on
	if (BIT(~previous & m_map_shift, 3))
		m_map_change = false;

	// mapping is now off
	if (BIT(~previous & m_map_shift, 6))
	{
		m_map_shift = 0;
		m_map_change = false;
	}
}

void tnshc08_state::mapff_set()
{
	// enabling the clock gate counts as the first pulse. Turning on takes effect after three
	// more memory cycles (OUT, RET), turning off after two (the PC push of an interrupt)
	if (!m_map_change)
	{
		m_map_change = true;
		mapff_clock();
	}
}

void tnshc08_state::memory_cycle()
{
	// RAM is shared with the video circuits in fixed time slots, one for the CPU every two clock
	// cycles (PROM IC39). IC37D makes any memory cycle wait for it, even when reading the EPROMs
	if (BIT(m_maincpu->total_cycles(), 0))
		m_maincpu->adjust_icount(-1);

	if (m_map_change)
		mapff_clock();
	if (m_pfd)
		m_pfd_count = (m_pfd_count + 1) & 3;
}

u8 tnshc08_state::mem_r(offs_t offset)
{
	u8 bank;
	u16 phys;
	translate(offset, bank, phys);

	u8 data;
	if (m_rom_enabled && !bank && (offset < 0x2000))
		data = m_rom[offset & 0x17ff]; // 2716s in 2732 sockets
	else
		data = m_ram[ram_offset(bank, phys)];

	if (!machine().side_effects_disabled())
		memory_cycle();

	return data;
}

void tnshc08_state::mem_w(offs_t offset, u8 data)
{
	u8 bank;
	u16 phys;
	translate(offset, bank, phys);

	// always writes to RAM, even below the EPROM
	m_ram[ram_offset(bank, phys)] = data;

	if (!machine().side_effects_disabled())
		memory_cycle();
}

void tnshc08_state::refresh_w(offs_t offset, u8 data)
{
	// IC77B is clocked at the end of M1
	if (m_rom_off_pending)
	{
		m_rom_off_pending = false;
		m_rom_enabled = false;
	}
}

void tnshc08_state::irqack_w(int state)
{
	if (state && BIT(m_map_shift, 3) && !BIT(m_map_control, 1))
		mapff_set();
}

void tnshc08_state::mem_map(address_map &map)
{
	map(0x0000, 0xffff).rw(FUNC(tnshc08_state::mem_r), FUNC(tnshc08_state::mem_w));
}


//**************************************************************************
//  I/O
//**************************************************************************

u8 tnshc08_state::rom_off_r()
{
	if (!machine().side_effects_disabled())
		m_rom_off_pending = true;
	return 0xff;
}

void tnshc08_state::rom_off_w(u8 data)
{
	m_rom_off_pending = true;
}

void tnshc08_state::mapreg_w(offs_t offset, u8 data)
{
	m_mapreg[BIT(offset, 12, 4)] = data & 0x7e;
}

u8 tnshc08_state::map_toggle_r()
{
	if (!machine().side_effects_disabled())
		mapff_set();
	return 0xff;
}

void tnshc08_state::map_toggle_w(u8 data)
{
	mapff_set();
}

u8 tnshc08_state::ppi2_r(offs_t offset)
{
	m_mapreg_sel = BIT(offset, 12, 4);
	if (!(offset & 3) && !machine().side_effects_disabled())
		m_pfd = true;
	return m_ppi2->read(offset & 3);
}

void tnshc08_state::ppi2_w(offs_t offset, u8 data)
{
	m_mapreg_sel = BIT(offset, 12, 4);
	m_ppi2->write(offset & 3, data);
	if (!(offset & 3))
		m_pfd = true;
}

u8 tnshc08_state::pfd_off_r()
{
	if (!machine().side_effects_disabled())
		pfd_off_w(0);
	return 0xff;
}

void tnshc08_state::pfd_off_w(u8 data)
{
	m_pfd = false;
	m_pfd_count = 0;
}

void tnshc08_state::ppi2_pc_w(u8 data)
{
	// 0  mapping register set
	// 1  BLOKINTA
	// 2  LED2 (Caps Lock)
	// 3  LED1
	m_map_control = data;
	m_leds[0] = BIT(data, 3);
	m_leds[1] = BIT(data, 2);
}

void tnshc08_state::ppi1_select(offs_t offset)
{
	m_kbd_column = BIT(offset, 8, 4);

	// port C access also latches the sound divider
	if ((offset & 3) == 2)
		m_tone_period = std::max<u8>(0xff - BIT(offset, 8, 8), 1);
}

u8 tnshc08_state::ppi1_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
		ppi1_select(offset);
	return m_ppi1->read(offset & 3);
}

void tnshc08_state::ppi1_w(offs_t offset, u8 data)
{
	ppi1_select(offset);
	m_ppi1->write(offset & 3, data);
}

u8 tnshc08_state::keyboard_r()
{
	return m_keys[m_kbd_column]->read();
}

void tnshc08_state::ppi1_pc_w(u8 data)
{
	// 0    sound enable
	// 1    graphics mode 2
	// 2    text mode
	// 3-6  video page (A15-A18, inverted)
	m_video_control = data;
	m_speaker->level_w(BIT(data, 0) && m_tone_state);
}

TIMER_CALLBACK_MEMBER(tnshc08_state::tone_tick)
{
	// the divider is clocked by the horizontal counter of ZIO, at 96 kHz
	m_tone_state = !m_tone_state;
	m_speaker->level_w(BIT(m_video_control, 0) && m_tone_state);
	m_tone_timer->adjust(attotime::from_ticks(m_tone_period, 12.288_MHz_XTAL / 128));
}

void tnshc08_state::floppy_control_w(u8 data)
{
	// 0  /MR
	// 1  drive 0
	// 2  drive 1
	// 3  /DDEN
	floppy_image_device *floppy = nullptr;
	if (BIT(data, 1))
		floppy = m_floppy[0]->get_device();
	else if (BIT(data, 2))
		floppy = m_floppy[1]->get_device();

	for (auto &connector : m_floppy)
		if (connector->get_device())
			connector->get_device()->mon_w((data & 0x06) ? 0 : 1);

	m_fdc->set_floppy(floppy);
	m_fdc->dden_w(BIT(data, 3));
	m_fdc->mr_w(BIT(data, 0));
}

void tnshc08_state::fdc_drq_w(int state)
{
	if (state)
		m_maincpu->pulse_input_line(INPUT_LINE_NMI, attotime::zero);
}

void tnshc08_state::io_map(address_map &map)
{
	map.global_mask(0xffff);
	map(0x00, 0x03).mirror(0xff00).rw(m_ctc0, FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x04, 0x07).mirror(0xff00).rw(m_ctc1, FUNC(z80ctc_device::read), FUNC(z80ctc_device::write));
	map(0x08, 0x0b).mirror(0xff00).rw(m_pio, FUNC(z80pio_device::read), FUNC(z80pio_device::write));
	map(0x0c, 0x0f).mirror(0xff00).rw(m_sio, FUNC(z80sio_device::cd_ba_r), FUNC(z80sio_device::cd_ba_w));
	map(0x10, 0x13).select(0xff00).rw(FUNC(tnshc08_state::ppi1_r), FUNC(tnshc08_state::ppi1_w));
	map(0x14, 0x14).mirror(0xff03).w(FUNC(tnshc08_state::floppy_control_w));
	map(0x18, 0x1b).mirror(0xff00).rw(m_fdc, FUNC(wd2797_device::read), FUNC(wd2797_device::write));
	map(0x1c, 0x1c).mirror(0xff03).rw(FUNC(tnshc08_state::rom_off_r), FUNC(tnshc08_state::rom_off_w));
	map(0x20, 0x20).mirror(0x0f03).select(0xf000).w(FUNC(tnshc08_state::mapreg_w));
	map(0x24, 0x24).mirror(0xff03).rw(FUNC(tnshc08_state::map_toggle_r), FUNC(tnshc08_state::map_toggle_w));
	map(0x28, 0x2b).mirror(0x0f00).select(0xf000).rw(FUNC(tnshc08_state::ppi2_r), FUNC(tnshc08_state::ppi2_w));
	map(0x2c, 0x2c).mirror(0xff03).rw(FUNC(tnshc08_state::pfd_off_r), FUNC(tnshc08_state::pfd_off_w));
}


//**************************************************************************
//  VIDEO
//**************************************************************************

u32 tnshc08_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	const bool text = BIT(m_video_control, 2);
	const bool mode2 = BIT(m_video_control, 1);
	const u8 bank = BIT(~m_video_control, 4, 3);
	const u16 page = BIT(m_video_control, 3) ? 0x0000 : 0x8000;

	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
	{
		u16 *const line = &bitmap.pix(y);
		if (text && (y >= 21 * 12))
		{
			std::fill_n(line, 512, 0);
			continue;
		}

		const u16 base = page | (text ? (0x7580 + (y / 12) * 128) : (y * 128));
		for (int x = 0; x < 64; x++)
		{
			const u8 attr = m_ram[ram_offset(bank, base + x * 2)];
			u8 data = m_ram[ram_offset(bank, base + x * 2 + 1)];

			// in graphics modes the data goes through lines 12-15 of the character
			// generator, which are programmed to return the character code
			if (text)
				data = m_chargen[(data << 4) | (11 - (y % 12))];

			u16 *const pix = &line[x * 8];
			if (mode2)
			{
				std::fill_n(&pix[0], 2, attr & 0x0f);
				std::fill_n(&pix[2], 2, attr >> 4);
				std::fill_n(&pix[4], 2, data & 0x0f);
				std::fill_n(&pix[6], 2, data >> 4);
			}
			else
			{
				for (int i = 0; i < 8; i++)
					pix[i] = BIT(data, 7 - i) ? (attr >> 4) : (attr & 0x0f);
			}
		}
	}

	return 0;
}

static const gfx_layout charlayout =
{
	8, 12,
	RGN_FRAC(1, 1),
	1,
	{ 0 },
	{ STEP8(0, 1) },
	{ STEP8(11 * 8, -8), STEP4(3 * 8, -8) },
	16 * 8
};

static GFXDECODE_START(gfx_tnshc08)
	GFXDECODE_ENTRY("chargen", 0, charlayout, 0, 1)
GFXDECODE_END

void tnshc08_state::palette_init(palette_device &palette) const
{
	// bit 0 intensity, bit 1 blue, bit 2 red, bit 3 green
	for (int i = 0; i < 16; i++)
	{
		const u8 intensity = BIT(i, 0) ? 0x55 : 0x00;
		palette.set_pen_color(i,
				(BIT(i, 2) ? 0xaa : 0x00) + intensity,
				(BIT(i, 3) ? 0xaa : 0x00) + intensity,
				(BIT(i, 1) ? 0xaa : 0x00) + intensity);
	}
}


//**************************************************************************
//  INPUT PORTS
//**************************************************************************

INPUT_CHANGED_MEMBER(tnshc08_state::reset_button)
{
	if (newval)
		machine().schedule_soft_reset();
}

static INPUT_PORTS_START( tnshc08 )
	PORT_START("COL0")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS_PAD)                             PORT_CHAR(UCHAR_MAMEKEY(MINUS_PAD))
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ASTERISK)                              PORT_CHAR(UCHAR_MAMEKEY(ASTERISK))
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"Prt Sc  ĺ") PORT_CODE(KEYCODE_PRTSCR)       PORT_CHAR(UCHAR_MAMEKEY(PRTSCR))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_4_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(4_PAD))
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_PLUS_PAD)                              PORT_CHAR(UCHAR_MAMEKEY(PLUS_PAD))
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_1_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(1_PAD))
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ENTER_PAD)                             PORT_CHAR(UCHAR_MAMEKEY(ENTER_PAD))

	PORT_START("COL1")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_7_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(7_PAD))
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH_PAD)                             PORT_CHAR(UCHAR_MAMEKEY(SLASH_PAD))
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"Scroll Lock  ŕ") PORT_CODE(KEYCODE_SCRLOCK) PORT_CHAR(UCHAR_MAMEKEY(SCRLOCK))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_9_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(9_PAD))
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_6_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(6_PAD))
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_3_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(3_PAD))
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_DEL_PAD)                               PORT_CHAR(UCHAR_MAMEKEY(DEL_PAD))

	PORT_START("COL2")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Keypad )")
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Keypad (")
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"Pause  ó") PORT_CODE(KEYCODE_PAUSE)         PORT_CHAR(UCHAR_MAMEKEY(PAUSE))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"Sys Rq  ľ")
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_8_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(8_PAD))
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_5_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(5_PAD))
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_2_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(2_PAD))
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_0_PAD)                                 PORT_CHAR(UCHAR_MAMEKEY(0_PAD))

	PORT_START("COL3")
	PORT_DIPNAME(0x01, 0x01, "Network Address Bit 0") PORT_DIPLOCATION("S1:7")
	PORT_DIPSETTING(   0x01, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_DIPNAME(0x02, 0x02, "Network Address Bit 1") PORT_DIPLOCATION("S1:6")
	PORT_DIPSETTING(   0x02, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_DIPNAME(0x04, 0x04, "Network Address Bit 2") PORT_DIPLOCATION("S1:5")
	PORT_DIPSETTING(   0x04, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_DIPNAME(0x08, 0x08, "Network Address Bit 3") PORT_DIPLOCATION("S1:4")
	PORT_DIPSETTING(   0x08, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_DIPNAME(0x20, 0x20, "Network Address Bit 4") PORT_DIPLOCATION("S1:3")
	PORT_DIPSETTING(   0x20, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_DIPNAME(0x40, 0x40, "Network Address Bit 5") PORT_DIPLOCATION("S1:2")
	PORT_DIPSETTING(   0x40, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_DIPNAME(0x80, 0x80, "Network Address Bit 6") PORT_DIPLOCATION("S1:1")
	PORT_DIPSETTING(   0x80, "0")
	PORT_DIPSETTING(   0x00, "1")
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Ctrl Spec") PORT_CODE(KEYCODE_LCONTROL)       PORT_CHAR(UCHAR_SHIFT_2)

	PORT_START("COL4")
	PORT_BIT(0x0f, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"↗")
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_RIGHT)                                 PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"↘")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LALT)                                  PORT_CHAR(UCHAR_MAMEKEY(LALT))

	PORT_START("COL5")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_TAB)                                   PORT_CHAR(9)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ESC)                                   PORT_CHAR(UCHAR_MAMEKEY(ESC))
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F1  ě") PORT_CODE(KEYCODE_F1)               PORT_CHAR(UCHAR_MAMEKEY(F1))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F2  š") PORT_CODE(KEYCODE_F2)               PORT_CHAR(UCHAR_MAMEKEY(F2))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_CAPSLOCK)                              PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK))
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Shift (left)") PORT_CODE(KEYCODE_LSHIFT)      PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("COL6")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_E)                                     PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_4)                                     PORT_CHAR('$') PORT_CHAR('4')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_3)                                     PORT_CHAR('#') PORT_CHAR('3')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F5  ž") PORT_CODE(KEYCODE_F5)               PORT_CHAR(UCHAR_MAMEKEY(F5))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_W)                                     PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_D)                                     PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_S)                                     PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_X)                                     PORT_CHAR('x') PORT_CHAR('X')

	PORT_START("COL7")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_PGDN)                                  PORT_CHAR(UCHAR_MAMEKEY(PGDN))
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Insert  Ano") PORT_CODE(KEYCODE_INSERT)       PORT_CHAR(UCHAR_MAMEKEY(INSERT))
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_PGUP)                                  PORT_CHAR(UCHAR_MAMEKEY(PGUP))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F16 Help  ň") PORT_CODE(KEYCODE_F16)        PORT_CHAR(UCHAR_MAMEKEY(F16))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Delete  Ne") PORT_CODE(KEYCODE_DEL)           PORT_CHAR(UCHAR_MAMEKEY(DEL))
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_UP)                                    PORT_CHAR(UCHAR_MAMEKEY(UP))
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"◎")
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_DOWN)                                  PORT_CHAR(UCHAR_MAMEKEY(DOWN))

	PORT_START("COL8")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_P)                                     PORT_CHAR('p') PORT_CHAR('P')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_9)                                     PORT_CHAR('(') PORT_CHAR('9')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_0)                                     PORT_CHAR(')') PORT_CHAR('0')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F10  ú") PORT_CODE(KEYCODE_F10)             PORT_CHAR(UCHAR_MAMEKEY(F10))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_L)                                     PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_COMMA)                                 PORT_CHAR(',') PORT_CHAR('<')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_STOP)                                  PORT_CHAR('.') PORT_CHAR('>')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SPACE)                                 PORT_CHAR(' ')

	PORT_START("COL9")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Home  Start") PORT_CODE(KEYCODE_HOME)         PORT_CHAR(UCHAR_MAMEKEY(HOME))
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F15  ť") PORT_CODE(KEYCODE_F15)             PORT_CHAR(UCHAR_MAMEKEY(F15))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("End  Stop") PORT_CODE(KEYCODE_END)            PORT_CHAR(UCHAR_MAMEKEY(END))
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"↖")
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LEFT)                                  PORT_CHAR(UCHAR_MAMEKEY(LEFT))
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"↙")

	PORT_START("COLA")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_CLOSEBRACE)                            PORT_CHAR(']') PORT_CHAR('}')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSPACE)                             PORT_CHAR(8)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F13  ô") PORT_CODE(KEYCODE_F13)             PORT_CHAR(UCHAR_MAMEKEY(F13))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F14  ď") PORT_CODE(KEYCODE_F14)             PORT_CHAR(UCHAR_MAMEKEY(F14))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Vezmi") PORT_CODE(KEYCODE_ENTER)              PORT_CHAR(13)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Shift (right)") PORT_CODE(KEYCODE_RSHIFT)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_TILDE)                                 PORT_CHAR('`') PORT_CHAR('~')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME("Oprava") PORT_CODE(KEYCODE_RALT)

	PORT_START("COLB")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS)                                 PORT_CHAR('_') PORT_CHAR('-')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_EQUALS)                                PORT_CHAR('=') PORT_CHAR('+')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F12  ä") PORT_CODE(KEYCODE_F12)             PORT_CHAR(UCHAR_MAMEKEY(F12))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F11  ů") PORT_CODE(KEYCODE_F11)             PORT_CHAR(UCHAR_MAMEKEY(F11))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_OPENBRACE)                             PORT_CHAR('[') PORT_CHAR('{')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_QUOTE)                                 PORT_CHAR(':') PORT_CHAR('"')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_COLON)                                 PORT_CHAR(';') PORT_CHAR('\'')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH)                                 PORT_CHAR('/') PORT_CHAR('?')

	PORT_START("COLC")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_O)                                     PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_I)                                     PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_8)                                     PORT_CHAR('*') PORT_CHAR('8')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F9  é") PORT_CODE(KEYCODE_F9)               PORT_CHAR(UCHAR_MAMEKEY(F9))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_K)                                     PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_J)                                     PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_M)                                     PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_N)                                     PORT_CHAR('n') PORT_CHAR('N')

	PORT_START("COLD")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Y)                                     PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_U)                                     PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_7)                                     PORT_CHAR('&') PORT_CHAR('7')
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F8  í") PORT_CODE(KEYCODE_F8)               PORT_CHAR(UCHAR_MAMEKEY(F8))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_H)                                     PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_G)                                     PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_B)                                     PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_V)                                     PORT_CHAR('v') PORT_CHAR('V')

	PORT_START("COLE")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_5)                                     PORT_CHAR('%') PORT_CHAR('5')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_6)                                     PORT_CHAR('^') PORT_CHAR('6')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F7  á") PORT_CODE(KEYCODE_F7)               PORT_CHAR(UCHAR_MAMEKEY(F7))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F6  ý") PORT_CODE(KEYCODE_F6)               PORT_CHAR(UCHAR_MAMEKEY(F6))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_T)                                     PORT_CHAR('t') PORT_CHAR('T')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_R)                                     PORT_CHAR('r') PORT_CHAR('R') // restarts from RAM if held during reset
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F)                                     PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_C)                                     PORT_CHAR('c') PORT_CHAR('C')

	PORT_START("COLF")
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_1)                                     PORT_CHAR('!') PORT_CHAR('1')
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_2)                                     PORT_CHAR('@') PORT_CHAR('2')
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F4  ř") PORT_CODE(KEYCODE_F4)               PORT_CHAR(UCHAR_MAMEKEY(F4))
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_NAME(u8"F3  č") PORT_CODE(KEYCODE_F3)               PORT_CHAR(UCHAR_MAMEKEY(F3))
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Q)                                     PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_A)                                     PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Z)                                     PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSLASH)                             PORT_CHAR('\\') PORT_CHAR('|')

	PORT_START("RESET")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("RST") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(tnshc08_state::reset_button), 0)
INPUT_PORTS_END


//**************************************************************************
//  MACHINE
//**************************************************************************

void tnshc08_state::machine_start()
{
	m_ram = make_unique_clear<u8[]>(RAM_SIZE);
	m_tone_timer = timer_alloc(FUNC(tnshc08_state::tone_tick), this);
	m_tone_timer->adjust(attotime::zero);

	save_pointer(NAME(m_ram), RAM_SIZE);
	save_item(NAME(m_mapreg));
	save_item(NAME(m_mapreg_sel));
	save_item(NAME(m_map_shift));
	save_item(NAME(m_map_change));
	save_item(NAME(m_pfd));
	save_item(NAME(m_pfd_count));
	save_item(NAME(m_pfd_banks));
	save_item(NAME(m_map_control));
	save_item(NAME(m_rom_enabled));
	save_item(NAME(m_rom_off_pending));
	save_item(NAME(m_kbd_column));
	save_item(NAME(m_video_control));
	save_item(NAME(m_tone_period));
	save_item(NAME(m_tone_state));
	save_item(NAME(m_printer_stat));
}

void tnshc08_state::machine_reset()
{
	m_map_shift = 0;
	m_map_change = false;
	m_pfd = false;
	m_pfd_count = 0;
	m_rom_enabled = true;
	m_rom_off_pending = false;

	floppy_control_w(0);
}

static void tnshc08_floppies(device_slot_interface &device)
{
	device.option_add("525dd", FLOPPY_525_DD);
	device.option_add("525qd", FLOPPY_525_QD);
}

static void tnshc08_floppy_formats(format_registration &fr)
{
	fr.add_mfm_containers();
	fr.add(FLOPPY_PC_FORMAT);
}

static const z80_daisy_config daisy_chain[] =
{
	{ "ic88" },
	{ "ic87" },
	{ "ic51" },
	{ "ic86" },
	{ nullptr }
};

void tnshc08_state::tnshc08(machine_config &config)
{
	// basic machine hardware
	Z80(config, m_maincpu, 12.288_MHz_XTAL / 4);
	m_maincpu->set_addrmap(AS_PROGRAM, &tnshc08_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &tnshc08_state::io_map);
	m_maincpu->set_daisy_config(daisy_chain);
	m_maincpu->refresh_cb().set(FUNC(tnshc08_state::refresh_w));
	m_maincpu->irqack_cb().set(FUNC(tnshc08_state::irqack_w));

	// video hardware
	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(12.288_MHz_XTAL, 768, 0, 512, 312, 0, 256);
	screen.set_screen_update(FUNC(tnshc08_state::screen_update));
	screen.set_palette(m_palette);

	PALETTE(config, m_palette, FUNC(tnshc08_state::palette_init), 16);
	GFXDECODE(config, "gfxdecode", m_palette, gfx_tnshc08);

	// sound hardware
	SPEAKER(config, "mono").front_center();
	SPEAKER_SOUND(config, m_speaker).add_route(ALL_OUTPUTS, "mono", 0.25);

	I8255(config, m_ppi1);
	m_ppi1->in_pa_callback().set_constant(0xff); // mouse
	m_ppi1->in_pb_callback().set(FUNC(tnshc08_state::keyboard_r));
	m_ppi1->out_pc_callback().set(FUNC(tnshc08_state::ppi1_pc_w));

	I8255(config, m_ppi2);
	m_ppi2->out_pa_callback().set([this] (u8 data) { m_pfd_banks = data; });
	m_ppi2->in_pb_callback().set([this] () -> u8 { return ~m_mapreg[m_mapreg_sel]; });
	m_ppi2->in_pc_callback().set([this] () -> u8 { return BIT(m_map_shift, 3) << 7; });
	m_ppi2->out_pc_callback().set(FUNC(tnshc08_state::ppi2_pc_w));

	// jumpers S19, S21, S22 and S23 closed
	Z80CTC(config, m_ctc0, 12.288_MHz_XTAL / 4);
	m_ctc0->intr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_ctc0->set_clk<1>(12.288_MHz_XTAL / 8);
	m_ctc0->zc_callback<1>().set(m_ctc0, FUNC(z80ctc_device::trg2));
	m_ctc0->zc_callback<1>().append(m_sio, FUNC(z80sio_device::rxtxcb_w));

	Z80CTC(config, m_ctc1, 12.288_MHz_XTAL / 4);
	m_ctc1->intr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_ctc1->set_clk<0>(12.288_MHz_XTAL / 8);
	m_ctc1->zc_callback<0>().set(m_ctc1, FUNC(z80ctc_device::trg1));
	m_ctc1->zc_callback<1>().set(m_ctc1, FUNC(z80ctc_device::trg2));
	m_ctc1->zc_callback<2>().set(m_ctc1, FUNC(z80ctc_device::trg3));

	Z80SIO(config, m_sio, 12.288_MHz_XTAL / 4);
	m_sio->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_sio->out_txdb_callback().set("linka2", FUNC(rs232_port_device::write_txd));

	// channel A is connected to TNS-NET, only the transmit clock is available without other stations
	clock_device &netclock(CLOCK(config, "netclock", 12.288_MHz_XTAL / 120));
	netclock.signal_handler().set(m_sio, FUNC(z80sio_device::txca_w));

	// actually a 20 mA current loop
	rs232_port_device &linka2(RS232_PORT(config, "linka2", default_rs232_devices, nullptr));
	linka2.rxd_handler().set(m_sio, FUNC(z80sio_device::rxb_w));

	Z80PIO(config, m_pio, 12.288_MHz_XTAL / 4);
	m_pio->out_int_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_pio->in_pa_callback().set([this] () -> u8 { return 0xfe | m_printer_stat; });
	m_pio->out_pb_callback().set("cent_data_out", FUNC(output_latch_device::write)).invert();
	m_pio->out_brdy_callback().set("centronics", FUNC(centronics_device::write_strobe)).invert();

	centronics_device &centronics(CENTRONICS(config, "centronics", centronics_devices, nullptr));
	centronics.busy_handler().set([this] (int state) { m_printer_stat = state; });
	centronics.ack_handler().set(m_pio, FUNC(z80pio_device::strobe_b));
	output_latch_device &cent_data_out(OUTPUT_LATCH(config, "cent_data_out"));
	centronics.set_output_latch(cent_data_out);

	// HCFLP2 board
	WD2797(config, m_fdc, 12.288_MHz_XTAL / 12);
	m_fdc->intrq_wr_callback().set(m_ctc0, FUNC(z80ctc_device::trg0));
	m_fdc->drq_wr_callback().set(FUNC(tnshc08_state::fdc_drq_w));
	FLOPPY_CONNECTOR(config, m_floppy[0], tnshc08_floppies, "525dd", tnshc08_floppy_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_floppy[1], tnshc08_floppies, "525dd", tnshc08_floppy_formats).enable_sound(true);
}


//**************************************************************************
//  ROM DEFINITIONS
//**************************************************************************

ROM_START( tnshc08 )
	ROM_REGION( 0x2000, "maincpu", 0 )
	ROM_LOAD( "fl1_29.ic53",  0x0000, 0x0800, CRC(e6581b55) SHA1(fb5ce8b30518f06b144a7c204a3b72fde9cab17c) )
	ROM_LOAD( "fl2_29.ic54",  0x1000, 0x0800, CRC(c44d65e7) SHA1(395968b16398dbd89f3fc4b18b4f2f173496eeda) )

	ROM_REGION( 0x1000, "chargen", 0 )
	ROM_LOAD( "chargen.ic42", 0x0000, 0x1000, CRC(e607ff0f) SHA1(0c787593e26398d856c3d7c44250e462b138b424) )
ROM_END

} // anonymous namespace


//    YEAR  NAME     PARENT  COMPAT  MACHINE  INPUT    CLASS          INIT        COMPANY            FULLNAME     FLAGS
COMP( 1988, tnshc08, 0,      0,      tnshc08, tnshc08, tnshc08_state, empty_init, u8"JZD Slušovice", "TNS HC-08", MACHINE_NODEVICE_LAN | MACHINE_SUPPORTS_SAVE )
