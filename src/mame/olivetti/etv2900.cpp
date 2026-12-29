// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Olivetti ETV 2900

    Word processing system unit from 1988.  It has no keyboard or printer of
    its own: an Olivetti ET 2000 series electronic typewriter fitted with the
    "ETV kit" plugs into the keyboard connector and serves as both.  It uses the
    serial port of the V40, which ETV2_DD.SYS routes to interrupt 1 in place of
    the keyboard interface.  A plain PC/XT keyboard is reported to work as well;
    here both are connected, and the software selects the one it wants.

    The unit is an MS-DOS compatible built around the NEC V40, said by owners
    to be the same as the upper half of the Olivetti M200 personal computer.

    CPU:      NEC V40 (uPD70208), 8 MHz (from the BIOS timer constants)
    RAM:      256K, expandable to 768K (640K usable by MS-DOS)
    ROM:      32K
    Video:    M24 style CGA superset, 16 line text, 640x400 graphics,
              64K of memory, character generator loaded by the BIOS
    Storage:  one or two 3.5" 720K floppy disk drives

    No board pictures or technical documentation were available: everything
    below was worked out by disassembling the BIOS.

    The peripherals inside the V40 (DMA at C0, serial at D0) are not register
    compatible with the PC, so the chipset traps the accesses made to some
    legacy ports, latches them and raises an NMI.  The BIOS then carries out
    the equivalent operation.  The latches are overlaid on the ROM:

    FFFE0     R/W  trap cause: bit 0 DMA controller or page registers,
                   bit 1 CRTC data, bit 2 parallel port, bit 3 memory error,
                   bit 4 set for a write
    FFFE1     R    CRTC index
    FFFE2     R    data written
    FFFE4     R    low byte of the port address
    FFFE5     R/W  trap enable, bits 0-2 as above
    FFFE6-B   R/W  used as RAM by the BIOS
    FFFEC-F   R/W  NMI vector, used in place of the one at 00008

    The CRTC trap lets software written for a 200 line CGA work unchanged. The
    parallel port trap ends up in INT F7, through which ETV2_DD.SYS sends the
    characters to the typewriter.

    3D8       R/W  CGA mode control
    3DA       W    bit 6 selects the 32K bank seen at B8000, bit 4 which of the
                   two character sets in the upper bank is displayed (the BIOS
                   uses the second, ETV2_DD.SYS loads its own in the first),
                   bit 3 is set for 16 line characters and clear for 8
    3DE       R/W  M24 style extended mode, bit 0 is 400 line graphics,
                   bit 3 selects the second graphics page
    4000      W    diagnostic code
    A0        W    bit 7 enables the memory error NMI

    TODO:
    - The typewriter is only simulated, and does not print yet
    - TCLK of the V40, dot clock, FDC type and monitor shades are guesses
    - Meaning of the other bits of 3DA and 3DE
    - The VM 2000 is the same machine with a BIOS that refuses to boot standard
      disks (not dumped)

***************************************************************************/

#include "emu.h"

#include "et2200.h"

#include "cpu/nec/v5x.h"
#include "imagedev/floppy.h"
#include "machine/pckeybrd.h"
#include "machine/ram.h"
#include "machine/upd765.h"
#include "sound/spkrdev.h"
#include "video/mc6845.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"

#include "formats/pc_dsk.h"

#define LOG_TRAP    (1U << 1)
#define LOG_POST    (1U << 2)
#define LOG_VIDEO   (1U << 3)

#define VERBOSE (0)
#include "logmacro.h"


namespace {

class etv2900_state : public driver_device
{
public:
	etv2900_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_ram(*this, RAM_TAG),
		m_fdc(*this, "fdc"),
		m_floppy(*this, "fdc:%u", 0U),
		m_keyboard(*this, "keyboard"),
		m_typewriter(*this, "typewriter"),
		m_speaker(*this, "speaker"),
		m_crtc(*this, "crtc"),
		m_screen(*this, "screen"),
		m_palette(*this, "palette"),
		m_vram(*this, "vram", 0x10000, ENDIANNESS_LITTLE),
		m_vram_bank(*this, "vram_bank")
	{ }

	void etv2900(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	enum : u8
	{
		TRAP_DMA   = 0x01,
		TRAP_CRTC  = 0x02,
		TRAP_LPT   = 0x04,
		TRAP_WRITE = 0x10
	};

	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	// chipset
	bool trap(u8 cause, u8 port, bool write, u8 data = 0);
	u8 latch_r(offs_t offset);
	void latch_w(offs_t offset, u8 data);
	u8 nmi_vector_r(offs_t offset);
	void nmi_vector_w(offs_t offset, u8 data);
	template <u8 Base> u8 dma_trap_r(offs_t offset);
	template <u8 Base> void dma_trap_w(offs_t offset, u8 data);
	u8 lpt_trap_r(offs_t offset);
	void lpt_trap_w(offs_t offset, u8 data);

	u8 portb_r();
	void portb_w(u8 data);
	u8 portc_r();
	void post_w(u8 data);
	void tout2_w(int state);
	void keyboard_w(int state);

	// video
	void crtc_address_w(u8 data);
	void crtc_data_w(u8 data);
	void mode_w(u8 data);
	u8 status_r();
	void bank_w(u8 data);
	void extmode_w(u8 data);
	void palette_init(palette_device &palette) const ATTR_COLD;
	MC6845_UPDATE_ROW(update_row);

	required_device<v40_device> m_maincpu;
	required_device<ram_device> m_ram;
	required_device<wd37c65b_device> m_fdc;
	required_device_array<floppy_connector, 2> m_floppy;
	required_device<pc_keyboard_device> m_keyboard;
	required_device<et2200_device> m_typewriter;
	required_device<speaker_sound_device> m_speaker;
	required_device<mc6845_device> m_crtc;
	required_device<screen_device> m_screen;
	required_device<palette_device> m_palette;
	memory_share_creator<u8> m_vram;
	memory_bank_creator m_vram_bank;

	u8 m_latch[16];
	bool m_nmi_fetch;
	u8 m_portb;
	bool m_tout2;
	u8 m_kbd_data;
	bool m_kbd_full;
	u8 m_mode;
	u8 m_extmode;
	u8 m_vidbank;
	u8 m_color;
};


void etv2900_state::machine_start()
{
	// the vector table is handled separately because of the NMI vector
	m_maincpu->space(AS_PROGRAM).install_ram(0x00010, m_ram->size() - 1, m_ram->pointer() + 0x10);

	m_vram_bank->configure_entries(0, 2, &m_vram[0], 0x8000);

	m_tout2 = false;
	m_portb = 0;
	m_color = 0;

	save_item(NAME(m_latch));
	save_item(NAME(m_nmi_fetch));
	save_item(NAME(m_portb));
	save_item(NAME(m_tout2));
	save_item(NAME(m_kbd_data));
	save_item(NAME(m_kbd_full));
	save_item(NAME(m_mode));
	save_item(NAME(m_extmode));
	save_item(NAME(m_vidbank));
	save_item(NAME(m_color));
}

void etv2900_state::machine_reset()
{
	std::fill(std::begin(m_latch), std::end(m_latch), 0);
	m_nmi_fetch = false;
	m_kbd_data = 0;
	m_kbd_full = false;
	m_extmode = 0;

	portb_w(0);
	mode_w(0);
	bank_w(0);
}


//**************************************************************************
//  CHIPSET
//**************************************************************************

bool etv2900_state::trap(u8 cause, u8 port, bool write, u8 data)
{
	if (machine().side_effects_disabled() || !(m_latch[5] & cause))
		return false;

	LOGMASKED(LOG_TRAP, "%s: trap %02x port %02x %s %02x\n", machine().describe_context(), cause, port, write ? "write" : "read", data);

	m_latch[0] = (m_latch[0] & ~TRAP_WRITE) | cause | (write ? TRAP_WRITE : 0);
	m_latch[4] = port;
	if (write)
		m_latch[2] = data;

	m_nmi_fetch = true;
	m_maincpu->pulse_input_line(INPUT_LINE_NMI, attotime::zero);
	return true;
}

u8 etv2900_state::latch_r(offs_t offset)
{
	return m_latch[offset];
}

void etv2900_state::latch_w(offs_t offset, u8 data)
{
	m_latch[offset] = data;
}

u8 etv2900_state::nmi_vector_r(offs_t offset)
{
	if (offset >= 0x8 && offset <= 0xb && m_nmi_fetch)
	{
		if (offset == 0xb && !machine().side_effects_disabled())
			m_nmi_fetch = false;
		return m_latch[offset + 4];
	}
	return m_ram->pointer()[offset];
}

void etv2900_state::nmi_vector_w(offs_t offset, u8 data)
{
	m_ram->pointer()[offset] = data;
}

template <u8 Base> u8 etv2900_state::dma_trap_r(offs_t offset)
{
	trap(TRAP_DMA, Base | offset, false);
	return 0xff;
}

template <u8 Base> void etv2900_state::dma_trap_w(offs_t offset, u8 data)
{
	trap(TRAP_DMA, Base | offset, true, data);
}

u8 etv2900_state::lpt_trap_r(offs_t offset)
{
	trap(TRAP_LPT, 0x78 | offset, false);
	return 0xff;
}

void etv2900_state::lpt_trap_w(offs_t offset, u8 data)
{
	trap(TRAP_LPT, 0x78 | offset, true, data);
}


//**************************************************************************
//  SYSTEM PORTS
//**************************************************************************

u8 etv2900_state::portb_r()
{
	return m_portb;
}

void etv2900_state::portb_w(u8 data)
{
	m_portb = data;

	m_maincpu->tctl2_w(BIT(data, 0));
	m_speaker->level_w(BIT(data, 1) && m_tout2);

	// bit 6 low holds the keyboard clock, bit 7 high clears the received byte
	m_keyboard->enable(BIT(data, 6));
	if (BIT(data, 7))
	{
		m_kbd_full = false;
		m_kbd_data = 0;
		m_maincpu->set_input_line(INPUT_LINE_IRQ1, CLEAR_LINE);
	}
}

u8 etv2900_state::portc_r()
{
	u8 data = m_tout2 ? 0x20 : 0x00;

	// configuration: bits 0-1 initial video mode (80 column CGA), bits 2-3 number of drives - 1
	// with port B bit 3 low this is the failing memory bank instead
	if (BIT(m_portb, 3))
	{
		data |= 0x02;
		if (m_floppy[1]->get_device())
			data |= 0x04;
	}

	return data;
}

void etv2900_state::post_w(u8 data)
{
	LOGMASKED(LOG_POST, "%s: diagnostic code %02x\n", machine().describe_context(), data);
}

void etv2900_state::tout2_w(int state)
{
	m_tout2 = state;
	m_speaker->level_w(BIT(m_portb, 1) && m_tout2);
}

void etv2900_state::keyboard_w(int state)
{
	if (state && !m_kbd_full && !BIT(m_portb, 7))
	{
		m_kbd_data = m_keyboard->read();
		m_kbd_full = true;
		m_maincpu->set_input_line(INPUT_LINE_IRQ1, ASSERT_LINE);
	}
}


//**************************************************************************
//  VIDEO
//**************************************************************************

void etv2900_state::palette_init(palette_device &palette) const
{
	// monochrome monitor; the actual shades are unknown, the software uses
	// colour 4 for normal text and expects it to be readable
	for (int i = 0; i < 16; i++)
	{
		int const level = i ? (75 + (i * 12)) : 0;
		palette.set_pen_color(i, rgb_t(level, level, level));
	}
}

void etv2900_state::crtc_address_w(u8 data)
{
	m_latch[1] = data;
	m_crtc->address_w(data);
}

void etv2900_state::crtc_data_w(u8 data)
{
	if (!trap(TRAP_CRTC, 0xd5, true, data))
		m_crtc->register_w(data);
}

void etv2900_state::mode_w(u8 data)
{
	LOGMASKED(LOG_VIDEO, "%s: mode %02x\n", machine().describe_context(), data);

	m_mode = data;

	int const width = BIT(data, 0) ? 8 : 16;
	m_crtc->set_hpixels_per_column(width);
	m_crtc->set_unscaled_clock(24_MHz_XTAL / width);
}

u8 etv2900_state::status_r()
{
	return 0xc0 | (m_crtc->vsync_r() ? 0x08 : 0x00) | (m_crtc->de_r() ? 0x00 : 0x01);
}

void etv2900_state::bank_w(u8 data)
{
	LOGMASKED(LOG_VIDEO, "%s: video bank %02x\n", machine().describe_context(), data);
	m_vidbank = data;
	m_vram_bank->set_entry(BIT(data, 6));
}

void etv2900_state::extmode_w(u8 data)
{
	LOGMASKED(LOG_VIDEO, "%s: extended mode %02x\n", machine().describe_context(), data);
	m_extmode = data;
}

MC6845_UPDATE_ROW(etv2900_state::update_row)
{
	pen_t const *const pens = m_palette->pens();
	u32 *p = &bitmap.pix(y);

	if (!BIT(m_mode, 3))
	{
		std::fill_n(p, x_count * (BIT(m_mode, 0) ? 8 : 16), pens[0]);
		return;
	}

	if (!BIT(m_mode, 1))
	{
		// text; the character generator holds two copies of each byte
		u8 const *const font = &m_vram[0x8000 | BIT(m_vidbank, 4) << 14 | (ra & (BIT(m_vidbank, 3) ? 0x0f : 0x07)) << 9];
		bool const blink_on = BIT(m_screen->frame_number(), 5);
		int const repeat = BIT(m_mode, 0) ? 1 : 2;

		for (int i = 0; i < x_count; i++)
		{
			offs_t const addr = ((ma + i) << 1) & 0x3fff;
			u8 const attr = m_vram[addr | 1];
			u8 data = font[m_vram[addr] << 1];
			u8 fg = attr & 0x0f;
			u8 bg = attr >> 4;

			if (BIT(m_mode, 5))
			{
				if (BIT(bg, 3) && blink_on)
					data = 0x00;
				bg &= 0x07;
			}
			if (i == cursor_x)
				data = 0xff;

			for (int b = 7; b >= 0; b--)
				for (int r = 0; r < repeat; r++)
					*p++ = pens[BIT(data, b) ? fg : bg];
		}
	}
	else
	{
		// graphics; each CRTC character is two bytes, each CGA line is drawn twice
		bool const hires = BIT(m_extmode, 0);
		offs_t base = hires ? (ra & 3) << 13 : BIT(ra, 1) << 13;
		if (!hires && BIT(m_extmode, 3))
			base |= 0x4000;

		u8 pen[4] = { u8(m_color & 0x0f), 0, 0, 0 };
		for (int i = 1; i < 4; i++)
		{
			pen[i] = (i << 1) | BIT(m_color, 5) | (BIT(m_color, 4) << 3);
			if (BIT(m_mode, 2) && i > 1) // third palette
				pen[i] = ((i == 2) ? 4 : 7) | (BIT(m_color, 4) << 3);
		}

		for (int i = 0; i < x_count * 2; i++)
		{
			u8 const data = m_vram[base | (((ma << 1) + i) & 0x1fff)];
			if (hires || BIT(m_mode, 4))
			{
				for (int b = 7; b >= 0; b--)
					*p++ = pens[BIT(data, b) ? (m_color & 0x0f) : 0];
			}
			else
			{
				for (int b = 6; b >= 0; b -= 2)
				{
					pen_t const c = pens[pen[BIT(data, b, 2)]];
					*p++ = c;
					*p++ = c;
				}
			}
		}
	}
}


//**************************************************************************
//  ADDRESS MAPS
//**************************************************************************

void etv2900_state::mem_map(address_map &map)
{
	map.unmap_value_high();
	map(0x00000, 0x0000f).rw(FUNC(etv2900_state::nmi_vector_r), FUNC(etv2900_state::nmi_vector_w));
	map(0xb8000, 0xbffff).bankrw(m_vram_bank);
	map(0xf8000, 0xfffff).rom().region("bios", 0);
	map(0xfffe0, 0xfffef).rw(FUNC(etv2900_state::latch_r), FUNC(etv2900_state::latch_w));
}

void etv2900_state::io_map(address_map &map)
{
	map.unmap_value_high();
	map(0x0000, 0x000f).rw(FUNC(etv2900_state::dma_trap_r<0x00>), FUNC(etv2900_state::dma_trap_w<0x00>));
	map(0x0060, 0x0060).lr8(NAME([this]() { return m_kbd_data; }));
	map(0x0061, 0x0061).rw(FUNC(etv2900_state::portb_r), FUNC(etv2900_state::portb_w));
	map(0x0062, 0x0062).r(FUNC(etv2900_state::portc_r));
	map(0x0063, 0x0063).nopw();
	map(0x0080, 0x008f).rw(FUNC(etv2900_state::dma_trap_r<0x80>), FUNC(etv2900_state::dma_trap_w<0x80>));
	map(0x00a0, 0x00a0).nopw(); // memory error NMI enable
	map(0x0378, 0x037a).rw(FUNC(etv2900_state::lpt_trap_r), FUNC(etv2900_state::lpt_trap_w));
	map(0x03d0, 0x03d0).mirror(0x0006).w(FUNC(etv2900_state::crtc_address_w));
	map(0x03d1, 0x03d1).mirror(0x0006).r(m_crtc, FUNC(mc6845_device::register_r)).w(FUNC(etv2900_state::crtc_data_w));
	map(0x03d8, 0x03d8).lr8(NAME([this]() { return m_mode; })).w(FUNC(etv2900_state::mode_w));
	map(0x03d9, 0x03d9).lw8(NAME([this](u8 data) { m_color = data; }));
	map(0x03da, 0x03da).rw(FUNC(etv2900_state::status_r), FUNC(etv2900_state::bank_w));
	map(0x03de, 0x03de).lr8(NAME([this]() { return m_extmode; })).w(FUNC(etv2900_state::extmode_w));
	map(0x03f2, 0x03f2).w(m_fdc, FUNC(wd37c65b_device::dor_w));
	map(0x03f4, 0x03f5).m(m_fdc, FUNC(wd37c65b_device::map));
	map(0x4000, 0x4000).w(FUNC(etv2900_state::post_w));
}


static INPUT_PORTS_START(etv2900)
INPUT_PORTS_END


static void etv2900_floppies(device_slot_interface &device)
{
	device.option_add("35dd", FLOPPY_35_DD);
}

static void etv2900_floppy_formats(format_registration &fr)
{
	fr.add_mfm_containers();
	fr.add(FLOPPY_PC_FORMAT);
}


void etv2900_state::etv2900(machine_config &config)
{
	V40(config, m_maincpu, 16_MHz_XTAL);
	m_maincpu->set_addrmap(AS_PROGRAM, &etv2900_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &etv2900_state::io_map);
	m_maincpu->set_tclk(16_MHz_XTAL / 8); // guess, gives 9600 baud for the typewriter
	m_maincpu->tout2_cb().set(FUNC(etv2900_state::tout2_w));
	m_maincpu->out_hreq_cb().set_inputline(m_maincpu, INPUT_LINE_HALT);
	m_maincpu->out_hreq_cb().append(m_maincpu, FUNC(v40_device::hack_w));
	m_maincpu->out_eop_cb().set(m_fdc, FUNC(wd37c65b_device::tc_line_w));
	m_maincpu->in_memr_cb().set([this](offs_t offset) { return m_maincpu->space(AS_PROGRAM).read_byte(offset); });
	m_maincpu->out_memw_cb().set([this](offs_t offset, u8 data) { m_maincpu->space(AS_PROGRAM).write_byte(offset, data); });
	m_maincpu->in_ior_cb<1>().set(m_fdc, FUNC(wd37c65b_device::dma_r));
	m_maincpu->out_iow_cb<1>().set(m_fdc, FUNC(wd37c65b_device::dma_w));

	RAM(config, m_ram).set_default_size("256K").set_extra_options("512K,640K");

	WD37C65B(config, m_fdc, 16_MHz_XTAL);
	m_fdc->intrq_wr_callback().set_inputline(m_maincpu, INPUT_LINE_IRQ6);
	m_fdc->drq_wr_callback().set(m_maincpu, FUNC(v40_device::dreq_w<1>));
	FLOPPY_CONNECTOR(config, m_floppy[0], etv2900_floppies, "35dd", etv2900_floppy_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_floppy[1], etv2900_floppies, "35dd", etv2900_floppy_formats).enable_sound(true);

	PC_KEYB(config, m_keyboard);
	m_keyboard->keypress().set(FUNC(etv2900_state::keyboard_w));

	ET2200(config, m_typewriter);
	m_typewriter->txd_callback().set(m_maincpu, FUNC(v40_device::rxd_w));
	m_maincpu->txd_handler_cb().set(m_typewriter, FUNC(et2200_device::rxd_w));

	SCREEN(config, m_screen);
	m_screen->set_raw(24_MHz_XTAL, 864, 0, 640, 432, 0, 400);
	m_screen->set_screen_update(m_crtc, FUNC(mc6845_device::screen_update));
	PALETTE(config, m_palette, FUNC(etv2900_state::palette_init), 16);

	MC6845(config, m_crtc, 24_MHz_XTAL / 8);
	m_crtc->set_screen(m_screen);
	m_crtc->set_show_border_area(false);
	m_crtc->set_char_width(8);
	m_crtc->set_update_row_callback(FUNC(etv2900_state::update_row));

	SPEAKER(config, "mono").front_center();
	SPEAKER_SOUND(config, m_speaker).add_route(ALL_OUTPUTS, "mono", 0.50);
}


ROM_START(etv2900)
	ROM_REGION(0x8000, "bios", 0)
	ROM_DEFAULT_BIOS("v103")
	ROM_SYSTEM_BIOS(0, "v101", "Rev. 1.01 (06/27/88)")
	ROMX_LOAD("m27256@dip28 v101.bin", 0x0000, 0x8000, CRC(0bb1b564) SHA1(192231ecab37104abd831df61d4fcc5eeb82147b), ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "v103", "Rev. 1.03 (05/16/89)")
	ROMX_LOAD("m27c256b@dip28 v103.bin", 0x0000, 0x8000, CRC(673489df) SHA1(30b5646690a4e4a7f70fb51d69b38d68b19ca585), ROM_BIOS(1))
ROM_END

} // anonymous namespace


//    YEAR  NAME     PARENT   COMPAT  MACHINE  INPUT    CLASS          INIT        COMPANY     FULLNAME    FLAGS
COMP( 1988, etv2900, 0,       0,      etv2900, etv2900, etv2900_state, empty_init, "Olivetti", "ETV 2900", MACHINE_NOT_WORKING | MACHINE_SUPPORTS_SAVE )
