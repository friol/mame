// license: BSD-3-Clause
// copyright-holders: Dirk Best
/***************************************************************************

    CompuData Tulip System I

    Hardware:
    - I8086 CPU
    - I8087 FPU (optional)
    - I8089 I/O Processor (optional)
    - 8 kb ROM, 4 + 8 kb graphics ROM
    - 128 to 896 kb RAM
    - 2x TC5517AP VRAM
    - HD46505SP-2 CRT (+ 7220?)
    - MC68B50P ACIA (for the keyboard?)
    - 8256A-P MUART
    - WD2793PL-02 FDC

    TODO:
    - MUART emulation which handles interrupts, timers, serial and
      parallel interfaces.

    Notes:
    - If you hit the keyboard a few times it tries to load the OS first
      from floppy and then from the hard drive.

***************************************************************************/

#include "emu.h"
#include "cpu/i86/i86.h"
#include "machine/6850acia.h"
#include "machine/clock.h"
#include "machine/i8256.h"
#include "machine/keyboard.h"
#include "machine/ram.h"
#include "machine/wd_fdc.h"
#include "video/mc6845.h"
#include "imagedev/floppy.h"

#include "diserial.h"
#include "emupal.h"
#include "screen.h"


// Serial keyboard.  The BIOS sends it commands (bytes with bit 7 set) and waits
// for an answer: two bytes for commands C1-C9, one for the others.  The real
// reply codes are not known, so the command is echoed back.  C0-C9 appear to
// control the LEDs.
//
// Keys are sent as the unshifted character (upper case for letters); the system
// software builds the final character from its own tables.  Shift and Ctrl are
// sent separately: 80/81 and 86/87 for press/release.
class tulip1_keyboard_device : public device_t, public device_buffered_serial_interface<16U>
{
public:
	tulip1_keyboard_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	auto txd_handler() { return m_txd.bind(); }

	void rxd_w(int state) { device_buffered_serial_interface::rx_w(state); }

protected:
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void tra_callback() override { m_txd(transmit_register_get_data_bit()); }
	virtual void received_byte(u8 byte) override;

private:
	void put_key(u8 data);

	devcb_write_line m_txd;
};

DECLARE_DEVICE_TYPE(TULIP1_KEYBOARD, tulip1_keyboard_device)
DEFINE_DEVICE_TYPE(TULIP1_KEYBOARD, tulip1_keyboard_device, "tulip1_kbd", "Tulip System I keyboard")

tulip1_keyboard_device::tulip1_keyboard_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: device_t(mconfig, TULIP1_KEYBOARD, tag, owner, clock)
	, device_buffered_serial_interface(mconfig, *this)
	, m_txd(*this)
{
}

void tulip1_keyboard_device::received_byte(u8 byte)
{
	if (!BIT(byte, 7))
		return;

	transmit_byte(byte);
	if (byte >= 0xc1 && byte <= 0xc9)
		transmit_byte(byte);
}

void tulip1_keyboard_device::put_key(u8 data)
{
	static constexpr char shifted[] = "~!@#$%^&*()_+{}|:\"<>?";
	static constexpr char unshifted[] = "`1234567890-=[]\\;',./";

	u8 code = data;
	u8 modifier = 0;

	if (data >= 'a' && data <= 'z')
	{
		code = data - 0x20;
	}
	else if (data >= 'A' && data <= 'Z')
	{
		modifier = 0x80;
	}
	else if (data >= 0x20 && data < 0x7f)
	{
		for (int i = 0; shifted[i]; i++)
		{
			if (data == shifted[i])
			{
				code = unshifted[i];
				modifier = 0x80;
				break;
			}
		}
	}
	else if (data >= 0x01 && data <= 0x1a && data != '\b' && data != '\t' && data != '\n' && data != '\r')
	{
		code = data + 0x40;
		modifier = 0x86;
	}

	if (modifier)
		transmit_byte(modifier);
	transmit_byte(code);
	if (modifier)
		transmit_byte(modifier + 1);
}

void tulip1_keyboard_device::device_add_mconfig(machine_config &config)
{
	generic_keyboard_device &keyboard(GENERIC_KEYBOARD(config, "keyboard", 0));
	keyboard.set_keyboard_callback(FUNC(tulip1_keyboard_device::put_key));
}

void tulip1_keyboard_device::device_start()
{
}

void tulip1_keyboard_device::device_reset()
{
	// 2400 baud 8O1, as the BIOS programs the ACIA
	clear_fifo();
	set_data_frame(1, 8, PARITY_ODD, STOP_BITS_1);
	set_rate(2400);
	receive_register_reset();
	transmit_register_reset();
	m_txd(1);
}


namespace {

class tulip1_state : public driver_device
{
public:
	tulip1_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag),
		m_cpu(*this, "maincpu"),
		m_crtc(*this, "crtc"),
		m_screen(*this, "screen"),
		m_acia(*this, "acia"),
		m_palette(*this, "palette"),
		m_gfxdecode(*this, "gfxdecode"),
		m_muart(*this, "muart"),
		m_fdc(*this, "fdc"),
		m_floppy(*this, "fdc:%u", 0U),
		m_ram(*this, RAM_TAG),
		m_vram(*this, "vram"),
		m_chargen(*this, "chargen")
		{}

	void tulip1(machine_config &config);

protected:
	void machine_start() override ATTR_COLD;

private:
	required_device<i8086_cpu_device> m_cpu;
	required_device<hd6845s_device> m_crtc;
	required_device<screen_device> m_screen;
	required_device<acia6850_device> m_acia;
	required_device<palette_device> m_palette;
	required_device<gfxdecode_device> m_gfxdecode;
	required_device<i8256_device> m_muart;
	required_device<wd2793_device> m_fdc;
	required_device_array<floppy_connector, 2> m_floppy;
	required_device<ram_device> m_ram;
	required_shared_ptr<uint16_t> m_vram;
	required_region_ptr<uint8_t> m_chargen;

	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	MC6845_UPDATE_ROW(crtc_update_row);
	void latch_w(offs_t offset, u8 data);

	u8 m_latch = 0;
	u8 m_vsync = 0;
};

void tulip1_state::mem_map(address_map &map)
{
	map(0x00000, 0xdffff).noprw(); // RAM installed in machine_start
	map(0xe0000, 0xe0fff).ram().share("vram");
	map(0xfe000, 0xfffff).rom().region("bios", 0);
}

void tulip1_state::io_map(address_map &map)
{
	map(0xfc00, 0xfc07).rw(m_fdc, FUNC(wd2793_device::read), FUNC(wd2793_device::write)).umask16(0x00ff);
	map(0xfca0, 0xfcaf).w(FUNC(tulip1_state::latch_w)).umask16(0x00ff);
//  map(0xfcb0) // ?
//  map(0xfc80) // ?
	// hard disk controller status: bit 3 set means no disk.  The disk operating
	// system also waits for a video sync signal on bit 4 before writing to VRAM.
	map(0xfc91, 0xfc91).lr8(NAME([this] () -> u8 { return 0x08 | (m_screen->hblank() ? 0x10 : 0x00); }));
	// the MUART is used in 8086 mode, where it takes the byte address
	map(0xfd00, 0xfd1f).lrw8(
			NAME([this] (offs_t offset) { return m_muart->read(offset << 1); }),
			NAME([this] (offs_t offset, u8 data) { m_muart->write(offset << 1, data); })).umask16(0x00ff);
	map(0xfd98, 0xfd98).rw(m_acia, FUNC(acia6850_device::status_r), FUNC(acia6850_device::control_w));
	map(0xfd9c, 0xfd9c).rw(m_acia, FUNC(acia6850_device::data_r), FUNC(acia6850_device::data_w));
	map(0xfe00, 0xfe00).w(m_crtc, FUNC(hd6845s_device::address_w));
	map(0xfe02, 0xfe02).rw(m_crtc, FUNC(hd6845s_device::register_r), FUNC(hd6845s_device::register_w));
//  map(0xfe82) // ?
//  map(0xff00, 0xff1f) // ?
//  map(0xff30) // ?
}

static INPUT_PORTS_START( tulip1 )
INPUT_PORTS_END

static const gfx_layout char_layout =
{
	8, 11,
	256*3,
	1,
	{ 0 },
	{ STEP8(0, 1) },
	{ 0*8, 1*8, 2*8, 3*8, 4*8, 5*8, 6*8, 7*8, 8*8, 9*8, 10*8 },
	8*16
};

static GFXDECODE_START(chars)
	GFXDECODE_ENTRY("chargen", 0, char_layout, 0, 1)
GFXDECODE_END

MC6845_UPDATE_ROW( tulip1_state::crtc_update_row )
{
	pen_t const *const pen = m_palette->pens();

	for (int i = 0; i < x_count; i++)
	{
		uint16_t code = m_vram[(ma + i) & 0x7ff] & 0xff;
		uint8_t data = m_chargen[(code << 4) | ra];

		if (i == cursor_x)
			data ^= 0xff;

		// draw 8 pixels of the character
		for (int x = 0; x < 8; x++)
			bitmap.pix(y, x + i*8) = pen[BIT(data, 7 - x)];
	}
}

static void tulip1_floppies(device_slot_interface &device)
{
	device.option_add("525qd", FLOPPY_525_QD);
}

void tulip1_state::latch_w(offs_t offset, u8 data)
{
	if (offset > 4)
		return;

	// bits 0-3: select drive A-D, bit 4: side
	m_latch = (m_latch & ~(1 << offset)) | (BIT(data, 0) << offset);

	floppy_image_device *floppy = nullptr;
	for (int i = 0; i < 2; i++)
	{
		floppy_image_device *const drive = m_floppy[i]->get_device();
		if (drive)
		{
			drive->mon_w(BIT(m_latch, i) ? 0 : 1);
			if (BIT(m_latch, i) && !floppy)
				floppy = drive;
		}
	}

	m_fdc->set_floppy(floppy);
	if (floppy)
		floppy->ss_w(BIT(m_latch, 4));
}

void tulip1_state::machine_start()
{
	m_cpu->space(AS_PROGRAM).install_ram(0, m_ram->size() - 1, m_ram->pointer());

	save_item(NAME(m_latch));
	save_item(NAME(m_vsync));
}

void tulip1_state::tulip1(machine_config &config)
{
	// main cpu
	I8086(config, m_cpu, 8000000);
	m_cpu->set_addrmap(AS_PROGRAM, &tulip1_state::mem_map);
	m_cpu->set_addrmap(AS_IO, &tulip1_state::io_map);

	// video hardware
	screen_device &screen(SCREEN(config, m_screen));
	screen.set_raw(16000000, 912, 0, 640, 312, 0, 275); // unknown clock
	screen.set_screen_update(m_crtc, FUNC(mc6845_device::screen_update));

	PALETTE(config, m_palette, palette_device::MONOCHROME);

	GFXDECODE(config, m_gfxdecode, m_palette, chars);

	HD6845S(config, m_crtc, 2000000); // unknown clock
	m_crtc->set_screen("screen");
	m_crtc->set_show_border_area(false);
	m_crtc->set_char_width(8);
	m_crtc->out_vsync_callback().set([this] (int state) { m_vsync = state; });
	m_crtc->set_update_row_callback(FUNC(tulip1_state::crtc_update_row));

	ACIA6850(config, m_acia);
	m_acia->txd_handler().set("kbd", FUNC(tulip1_keyboard_device::rxd_w));

	tulip1_keyboard_device &kbd(TULIP1_KEYBOARD(config, "kbd"));
	kbd.txd_handler().set(m_acia, FUNC(acia6850_device::write_rxd));

	clock_device &uart_clock(CLOCK(config, "uart_clock", 153600));
	uart_clock.signal_handler().set(m_acia, FUNC(acia6850_device::write_txc));
	uart_clock.signal_handler().append(m_acia, FUNC(acia6850_device::write_rxc));

	RAM(config, m_ram).set_default_size("128K").set_extra_options("256K,512K,896K");

	// timers are used by the BIOS to identify the floppy drive type
	I8256(config, m_muart, 1024000);
	m_muart->in_p1_callback().set([this] () -> u8 { return m_vsync << 7; });

	// floppy disk controller
	WD2793(config, m_fdc, 1000000); // unknown clock

	// floppy drives
	FLOPPY_CONNECTOR(config, "fdc:0", tulip1_floppies, "525qd", floppy_image_device::default_mfm_floppy_formats);
	FLOPPY_CONNECTOR(config, "fdc:1", tulip1_floppies, "525qd", floppy_image_device::default_mfm_floppy_formats);
}

ROM_START( tulip1 )
	ROM_REGION16_LE(0x2000, "bios", 0)
	ROM_LOAD16_BYTE("tulip1_15d.bin", 0x0000, 0x1000, CRC(78793e46) SHA1(9850d82062ef617497a3eb49ab07848650ee9b8c))
	ROM_LOAD16_BYTE("tulip1_16d.bin", 0x0001, 0x1000, CRC(8c9e4475) SHA1(e7446334e5284512a8103d1b5e4612a2922b1bdc))

	ROM_REGION(0x3000, "chargen", ROMREGION_INVERT)
	ROM_LOAD("tulip1_h106.bin", 0x0000, 0x1000, CRC(fdde779d) SHA1(01df551853f117ad91b47e389edf10e0f0d0d4c2))
	ROM_LOAD("tulip1_h305.bin", 0x1000, 0x2000, CRC(f17f03f1) SHA1(060cca61fadd82fe9917430340bb880478ceeec6))
ROM_END

} // anonymous namespace


//    YEAR  NAME    PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY    FULLNAME            FLAGS
COMP( 1983, tulip1, 0,      0,      tulip1,  tulip1, tulip1_state, empty_init, "CompuData", "Tulip System I", MACHINE_NOT_WORKING | MACHINE_NO_SOUND )
