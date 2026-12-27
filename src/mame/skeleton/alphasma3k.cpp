// license:BSD-3-Clause
// copyright-holders:
/***************************************************************************************************

AlphaSmart 3000

TODO:
- Flash programming (the flash is currently read only, so applets have to be mounted before power on).
- USB (PDIUSBD11), RS-232, IR, power switch, real battery level.
- A good dump of a complete flash. In the only one available (BIOS option "dump") data line D0 reads as 0
  in every single byte: erased flash is $FE rather than $FF, "Valid Applet" reads as "V`lhd @ppldt",
  cmpa.l reads as cmpa.w, etc. The lost bit can't be recovered and the code derails right after reset.
  The default BIOS option uses the operating system update packages from AlphaSmart Manager 2.3 instead.

NOTES:
- On first boot (blank NVRAM) answer Y to the lithium battery question, then press Enter.
- The operating system does nothing useful without applets. Mount at least AlphaWord Plus, e.g.
  asma3k -rom1 AlphaWordPlus.OS3KApp
- The Applets key (mapped to Insert) opens the SmartApplets menu.

The position of each key in the keyboard matrix is based on the AlphaSmart 3000 work at
https://github.com/betawise/mame

====================================================================================================

PCB:
            ___________                                                                _____________
           /    ::    |_______________________________________________________________/             \
   _______/ ::  ::                              _________      _________              ________       \_____________
  ||RS232|      ::   28F008B3                  |________|     |________| PCB REV 2.8 |_______|  BATT        | USB |
  ||_____|      ::                 74HC574                                                    CR2032   XTAL |_____|
  |__                  HY62U8200                       HC30M                                          A120I0E     |
   __| SP3223ECA                                                                                                  |
 _|_                     DragonBall EZ                                                                 PDIUSBD11D |
|___|<-Power             MC68EZ328PU16V                                    :)                              _______|
  |                                                                   Rise and Shout                      |
  |                            XTAL                                   the AlphaSmart's                    |
  |__   __      _____                     SW        HC132A             Out!!!                             |
     | |__|    /     | HC132A     HC74A  on/off                                       ____________________|
     |________/      |_______________________________________________________________/

The later AlphaSmart models' firmware can be updated using the Manager application (Windows / Mac) and a USB cable.
Each update comprises two files, the "os" and the "smallos". Those files do not include the full Operating System image.
Two version updaters known:
- System 3 Neo Jul 11 2013, 09:44:53 + OS 3KNeo Small ROM, included with Manager 3.93
- System 3 Neo Jan 27 2010, 13:44:00 + OS 3KNeo Small ROM, included with Manager 3.60

***************************************************************************************************/

#include "emu.h"

#include "bus/generic/carts.h"
#include "bus/generic/slot.h"
#include "cpu/m68000/m68000.h"
#include "machine/mc68328.h"
#include "machine/nvram.h"
#include "video/hd44780.h"

#include "emupal.h"
#include "screen.h"
#include "softlist_dev.h"

#include "multibyte.h"


namespace {

class alphasmart3k_state : public driver_device
{
public:
	alphasmart3k_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_lcdc(*this, "ks0066_%u", 0U)
		, m_ram(*this, "nvram")
		, m_ipl(*this, "ipl")
		, m_keyboard(*this, "COL.%u", 0U)
		, m_kapps(*this, "kapp%u", 1U)
	{
	}

	void alphasmart3k(machine_config &config) ATTR_COLD;

	DECLARE_INPUT_CHANGED_MEMBER(key_changed);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	// Flash area available for SmartApplets
	static constexpr u32 KAPP_START = 0x08000;
	static constexpr u32 KAPP_END   = 0xc0000;

	static constexpr u32 KAPP_MAGIC_HEAD = 0xc0ffeead;
	static constexpr u32 KAPP_MAGIC_TAIL = 0xcafefeed;

	required_device<mc68ez328_device> m_maincpu;
	required_device_array<ks0066_device, 2> m_lcdc;
	required_shared_ptr<u16> m_ram;
	required_region_ptr<u16> m_ipl;
	required_ioport_array<15> m_keyboard;
	required_device_array<generic_slot_device, 8> m_kapps;

	bitmap_ind16 m_tmp_bitmap;

	u8 m_port_a = 0;
	u8 m_port_c = 0;
	u8 m_lcd_data = 0;
	u8 m_kb_latch = 0;

	DECLARE_DEVICE_IMAGE_LOAD_MEMBER(kapp_load);
	void install_kapps() ATTR_COLD;

	void main_map(address_map &map) ATTR_COLD;

	void palette(palette_device &palette) const ATTR_COLD;
	u32 screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);

	u8 kb_rows_r();
	void update_kb_irq();
	void kb_latch_w(u8 data);
	template <unsigned Bit> void port_a_w(int state);
	template <unsigned Bit> void port_c_w(int state);
	template <unsigned Bit> int port_c_r();
	template <unsigned Bit> int port_d_r();

	template <unsigned Bit> void configure_ports() ATTR_COLD;
};


void alphasmart3k_state::machine_start()
{
	m_tmp_bitmap.allocate(6 * 40, 9 * 2);
	install_kapps();

	save_item(NAME(m_port_a));
	save_item(NAME(m_port_c));
	save_item(NAME(m_lcd_data));
	save_item(NAME(m_kb_latch));
}

void alphasmart3k_state::machine_reset()
{
	// /CSA0 selects the flash for the whole address space until the chip selects are programmed,
	// so the initial stack pointer and program counter are fetched from there
	std::copy_n(&m_ipl[0], 4, &m_ram[0]);

	m_port_a = 0;
	m_port_c = 0;
	m_lcd_data = 0;
	m_kb_latch = 0;
}


//-------------------------------------------------
//  SmartApplets are stored back to back in flash
//-------------------------------------------------

DEVICE_IMAGE_LOAD_MEMBER(alphasmart3k_state::kapp_load)
{
	generic_slot_device &slot = downcast<generic_slot_device &>(image);
	u32 const size = slot.common_get_size("kapp");
	if (size < 0x40 || size > (KAPP_END - KAPP_START) || (size & 1))
		return std::make_pair(image_error::INVALIDLENGTH, "Invalid SmartApplet size");

	slot.rom_alloc(size, GENERIC_ROM8_WIDTH, ENDIANNESS_BIG);
	u8 *const data = slot.get_rom_base();
	slot.common_load_rom(data, size, "kapp");

	if (get_u32be(&data[0]) != KAPP_MAGIC_HEAD || get_u32be(&data[4]) != size || get_u32be(&data[size - 4]) != KAPP_MAGIC_TAIL)
		return std::make_pair(image_error::INVALIDIMAGE, "Not a SmartApplet file");

	return std::make_pair(std::error_condition(), std::string());
}

void alphasmart3k_state::install_kapps()
{
	u32 offset = KAPP_START;
	for (auto &kapp : m_kapps)
	{
		if (!kapp->exists())
			continue;

		u32 const size = kapp->get_rom_size();
		if (size > KAPP_END - offset)
		{
			osd_printf_warning("%s: not enough flash space left for this SmartApplet\n", kapp->tag());
			continue;
		}

		u8 const *const data = kapp->get_rom_base();
		for (u32 i = 0; i < size; i += 2)
			m_ipl[(offset + i) >> 1] = get_u16be(&data[i]);
		offset += size;
	}
}


//-------------------------------------------------
//  LCD: two controllers, each driving two of the
//  four lines, bit-banged in 4-bit mode on port C
//    PC0-PC3  D4-D7
//    PC4      R/W
//    PC5      RS
//    PC6      E (upper two lines)
//    PC7      E (lower two lines)
//-------------------------------------------------

template <unsigned Bit>
void alphasmart3k_state::port_c_w(int state)
{
	bool const rising = state && !BIT(m_port_c, Bit);
	m_port_c = (m_port_c & ~(1 << Bit)) | (state << Bit);

	// The firmware clears the whole port to drop E, so transfer on the rising edge while the data,
	// R/W and RS lines are valid. The CPU core updates the lines in ascending order.
	if constexpr (Bit >= 6)
	{
		if (rising)
		{
			ks0066_device &lcdc = *m_lcdc[Bit - 6];
			if (BIT(m_port_c, 4))
				m_lcd_data = lcdc.read(BIT(m_port_c, 5)) >> 4;
			else
				lcdc.write(BIT(m_port_c, 5), m_port_c << 4);
		}
	}
}

template <unsigned Bit>
int alphasmart3k_state::port_c_r()
{
	return BIT(m_lcd_data, Bit);
}

void alphasmart3k_state::palette(palette_device &palette) const
{
	palette.set_pen_color(0, rgb_t(138, 146, 148));
	palette.set_pen_color(1, rgb_t(92, 83, 88));
}

u32 alphasmart3k_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	for (int i = 0; i < 2; i++)
	{
		m_lcdc[i]->screen_update(screen, m_tmp_bitmap, m_tmp_bitmap.cliprect());
		copybitmap(bitmap, m_tmp_bitmap, 0, 0, 0, i * 9 * 2, cliprect);
	}
	return 0;
}


//-------------------------------------------------
//  Keyboard: active low column selects on PA0-PA6
//  and an external latch, rows read on port D
//-------------------------------------------------

u8 alphasmart3k_state::kb_rows_r()
{
	u16 const select = (u16(m_kb_latch) << 7) | (m_port_a & 0x7f);
	u8 data = 0xff;
	for (int i = 0; i < 15; i++)
	{
		if (!BIT(select, i))
			data &= m_keyboard[i]->read();
	}
	return data;
}

void alphasmart3k_state::update_kb_irq()
{
	m_maincpu->port_d_kbd_w(kb_rows_r());
}

INPUT_CHANGED_MEMBER(alphasmart3k_state::key_changed)
{
	update_kb_irq();
}

void alphasmart3k_state::kb_latch_w(u8 data)
{
	m_kb_latch = data;
	update_kb_irq();
}

template <unsigned Bit>
void alphasmart3k_state::port_a_w(int state)
{
	m_port_a = (m_port_a & ~(1 << Bit)) | (state << Bit);
	update_kb_irq();
}

template <unsigned Bit>
int alphasmart3k_state::port_d_r()
{
	return BIT(kb_rows_r(), Bit);
}


void alphasmart3k_state::main_map(address_map &map)
{
	map(0x0000'0000, 0x0003'ffff).ram().share("nvram");
	map(0x0040'0000, 0x004f'ffff).rom().region("ipl", 0);
	map(0x0060'0000, 0x0060'0000).lr8(NAME([] () -> u8 { return 0xff; })).w(FUNC(alphasmart3k_state::kb_latch_w)); // write only, dummy reads from CLR
}


static INPUT_PORTS_START( alphasmart3k )
	PORT_START("COL.0") // PA0
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LALT) PORT_NAME("Left Alt/Option") PORT_CHAR(UCHAR_MAMEKEY(LALT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_RCONTROL) PORT_NAME("Right Alt/Option") PORT_CHAR(UCHAR_MAMEKEY(RALT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("COL.1") // PA1
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F7) PORT_CHAR(UCHAR_MAMEKEY(F7)) PORT_NAME("F7 (File 7)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_L) PORT_CHAR('l') PORT_CHAR('L') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_O) PORT_CHAR('o') PORT_CHAR('O') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F8) PORT_CHAR(UCHAR_MAMEKEY(F8)) PORT_NAME("F8 (File 8)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR('(') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_STOP) PORT_CHAR('.') PORT_CHAR('>') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("COL.2") // PA2
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR('[') PORT_CHAR('{') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_QUOTE) PORT_CHAR('\'') PORT_CHAR('\"') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_COLON) PORT_CHAR(';') PORT_CHAR(':') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_P) PORT_CHAR('p') PORT_CHAR('P') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('_') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_0) PORT_CHAR('0') PORT_CHAR(')') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH) PORT_CHAR('/') PORT_CHAR('?') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.3") // PA3
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LWIN) PORT_CODE(KEYCODE_PGUP) PORT_NAME("Command") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_HOME) PORT_CHAR(UCHAR_MAMEKEY(HOME)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F12) PORT_CHAR(UCHAR_MAMEKEY(F12)) PORT_NAME("Clear File") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.4") // PA4
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_DOWN) PORT_CHAR(UCHAR_MAMEKEY(DOWN)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_END) PORT_CHAR(UCHAR_MAMEKEY(END)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LEFT) PORT_CHAR(UCHAR_MAMEKEY(LEFT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.5") // PA5
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_INSERT) PORT_CHAR(UCHAR_MAMEKEY(INSERT)) PORT_NAME("Applets") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_RIGHT) PORT_CHAR(UCHAR_MAMEKEY(RIGHT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.6") // PA6
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F11) PORT_CHAR(UCHAR_MAMEKEY(F11)) PORT_NAME("Find") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_UP) PORT_CHAR(UCHAR_MAMEKEY(UP)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.7") // latch bit 0
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSPACE) PORT_NAME("Delete") PORT_CHAR(UCHAR_MAMEKEY(BACKSPACE)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F5) PORT_CHAR(UCHAR_MAMEKEY(F5)) PORT_NAME("F5 (File 5)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSLASH) PORT_CHAR('\\') PORT_CHAR('|') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F9) PORT_CHAR(UCHAR_MAMEKEY(F9)) PORT_NAME("Print") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F10) PORT_CHAR(UCHAR_MAMEKEY(F10)) PORT_NAME("Spell Check") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_ENTER) PORT_NAME("Return") PORT_CHAR(13) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.8") // latch bit 1
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F3) PORT_CHAR(UCHAR_MAMEKEY(F3)) PORT_NAME("F3 (File 3)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F4) PORT_CHAR(UCHAR_MAMEKEY(F4)) PORT_NAME("F4 (File 4)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_D) PORT_CHAR('d') PORT_CHAR('D') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_E) PORT_CHAR('e') PORT_CHAR('E') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F2) PORT_CHAR(UCHAR_MAMEKEY(F2)) PORT_NAME("F2 (File 2)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_C) PORT_CHAR('c') PORT_CHAR('C') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("COL.9") // latch bit 2
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_CAPSLOCK) PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_S) PORT_CHAR('s') PORT_CHAR('S') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_W) PORT_CHAR('w') PORT_CHAR('W') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F1) PORT_CHAR(UCHAR_MAMEKEY(F1)) PORT_NAME("F1 (File 1)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('@') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_X) PORT_CHAR('x') PORT_CHAR('X') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("COL.10") // latch bit 3
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_TAB) PORT_CHAR('\t') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_A) PORT_CHAR('a') PORT_CHAR('A') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Q) PORT_CHAR('q') PORT_CHAR('Q') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_TILDE) PORT_CHAR('`') PORT_CHAR('~') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Z) PORT_CHAR('z') PORT_CHAR('Z') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LCONTROL) PORT_CHAR(UCHAR_MAMEKEY(LCONTROL)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.11") // latch bit 4
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_T) PORT_CHAR('t') PORT_CHAR('T') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_G) PORT_CHAR('g') PORT_CHAR('G') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F) PORT_CHAR('f') PORT_CHAR('F') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_R) PORT_CHAR('r') PORT_CHAR('R') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_V) PORT_CHAR('v') PORT_CHAR('V') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_B) PORT_CHAR('b') PORT_CHAR('B') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.12") // latch bit 5
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_LSHIFT) PORT_CHAR(UCHAR_SHIFT_1) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_UNUSED)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_MAMEKEY(RSHIFT)) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)

	PORT_START("COL.13") // latch bit 6
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_Y) PORT_CHAR('y') PORT_CHAR('Y') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_H) PORT_CHAR('h') PORT_CHAR('H') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_J) PORT_CHAR('j') PORT_CHAR('J') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_U) PORT_CHAR('u') PORT_CHAR('U') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR('^') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('&') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_M) PORT_CHAR('m') PORT_CHAR('M') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_N) PORT_CHAR('n') PORT_CHAR('N') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)

	PORT_START("COL.14") // latch bit 7
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']') PORT_CHAR('}') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_F6) PORT_CHAR(UCHAR_MAMEKEY(F6)) PORT_NAME("F6 (File 6)") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_K) PORT_CHAR('k') PORT_CHAR('K') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x08, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_I) PORT_CHAR('i') PORT_CHAR('I') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x10, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_EQUALS) PORT_CHAR('=') PORT_CHAR('+') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x20, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('*') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x40, IP_ACTIVE_LOW, IPT_KEYBOARD) PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',') PORT_CHAR('<') PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(alphasmart3k_state::key_changed), 0)
	PORT_BIT(0x80, IP_ACTIVE_LOW, IPT_UNUSED)
INPUT_PORTS_END


template <unsigned Bit>
void alphasmart3k_state::configure_ports()
{
	if constexpr (Bit < 7)
		m_maincpu->out_port_a<Bit>().set(FUNC(alphasmart3k_state::port_a_w<Bit>));
	if constexpr (Bit < 4)
		m_maincpu->in_port_c<Bit>().set(FUNC(alphasmart3k_state::port_c_r<Bit>));
	m_maincpu->out_port_c<Bit>().set(FUNC(alphasmart3k_state::port_c_w<Bit>));
	m_maincpu->in_port_d<Bit>().set(FUNC(alphasmart3k_state::port_d_r<Bit>));

	if constexpr (Bit < 7)
		configure_ports<Bit + 1>();
}

void alphasmart3k_state::alphasmart3k(machine_config &config)
{
	// Basic machine hardware
	MC68EZ328(config, m_maincpu, 16'000'000); // MC68EZ328PU16V, clock unverified
	m_maincpu->set_addrmap(AS_PROGRAM, &alphasmart3k_state::main_map);
	configure_ports<0>();
	m_maincpu->in_port_g<4>().set_constant(1); // battery voltage comparator, 0 = low

	NVRAM(config, "nvram", nvram_device::DEFAULT_ALL_0); // HY62U8200 + CR2032

	// Video hardware
	screen_device &screen(SCREEN(config, "screen"));
	screen.set_lcd();
	screen.set_refresh_hz(50);
	screen.set_vblank_time(ATTOSECONDS_IN_USEC(2500)); // not accurate
	screen.set_screen_update(FUNC(alphasmart3k_state::screen_update));
	screen.set_size(6 * 40, 9 * 4);
	screen.set_visarea_full();
	screen.set_palette("palette");

	PALETTE(config, "palette", FUNC(alphasmart3k_state::palette), 2);

	// Data Image CM4040 LCD, 40x4
	for (auto &lcdc : m_lcdc)
	{
		KS0066(config, lcdc, 270'000); // TODO: Possibly wrong device type, needs confirmation; clock not measured, datasheet typical clock used
		lcdc->set_default_bios_tag("f05"); // from AlphaSmart 2000, not confirmed for AlphaSmart 3000
		lcdc->set_lcd_size(2, 40);
	}

	for (auto &kapp : m_kapps)
	{
		GENERIC_SOCKET(config, kapp, generic_plain_slot, "alphasmart_kapp", "os3kapp");
		kapp->set_device_load(FUNC(alphasmart3k_state::kapp_load));
	}
	SOFTWARE_LIST(config, "kapps_list").set_original("alphasmart_kapps");
}


// ROM definitions

ROM_START( asma3k )
	ROM_REGION16_BE( 0x100000, "ipl", ROMREGION_ERASEFF )
	ROM_DEFAULT_BIOS("system3")

	// Update packages from AlphaSmart Manager 2.3, laid out as programmed into the flash. No SmartApplets included.
	ROM_SYSTEM_BIOS( 0, "system3", "System 3 (Nov 09 2005)" )
	ROMX_LOAD( "smallos3krom.os3kos", 0x000000, 0x003a96, CRC(dbf15afb) SHA1(8c3e631e877b85f453f05905036735c89404a308), ROM_GROUPWORD | ROM_BIOS(0) )
	ROMX_LOAD( "os3krom.os3kos",      0x0c0000, 0x040000, CRC(66de6a17) SHA1(7d800836ca69479b9bb05612d138f9c10428a262), ROM_GROUPWORD | ROM_BIOS(0) )
	ROM_CONTINUE(                     0x004000, 0x003bf0 )

	// Older firmware read from an actual unit, D0 stuck low
	ROM_SYSTEM_BIOS( 1, "dump", "Flash dump (bad)" )
	ROMX_LOAD( "28f008b3.u1", 0x000000, 0x100000, BAD_DUMP CRC(73a24834) SHA1(a47e6a6d286feaba4e671a6373632222113f9276), ROM_GROUPWORD | ROM_BIOS(1) )
ROM_END

} // anonymous namespace

//    YEAR  NAME    PARENT COMPAT MACHINE       INPUT         CLASS               INIT        COMPANY             FULLNAME           FLAGS
COMP( 2000, asma3k, 0,     0,     alphasmart3k, alphasmart3k, alphasmart3k_state, empty_init, "AlphaSmart, Inc.", "AlphaSmart 3000", MACHINE_NO_SOUND | MACHINE_NOT_WORKING )
