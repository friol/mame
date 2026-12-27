// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Smith Corona PWP 250 personal word processor (1989)

    A portable word processor with a built-in CRT, a daisy wheel printer and
    a drive for 2.8" "DataDisks", i.e. Mitsumi Quick Disks: each side holds a
    single spiral track that is always read or written from its beginning.

	Reference: https://commons.wikimedia.org/wiki/File:Smith_corona_2.8_inch_3_inch_diskette.jpg

	The same type of disk is used by the Akai X7000 sampler, Sharp MZ-800 and Nintendo Famicom Disk System.

    Main board (partial):
      Z80
      U1   keyboard controller, "910180-02 AR31412" (40 pins, not dumped)
      U2   motor controller, AMD D8753H "750832 AR31215" (not dumped)
      U4   27C010 "786240" (program)
      U8   27256 "786228" (character generator)
      U37  "786049" (dictionary, 512K, not dumped)
      6845 compatible CRTC, 8Kx8 static RAM (video memory)

    I/O ports, as deduced from the firmware:
      00       bits 0-2: program ROM bank, bit 6: RAM bank,
               bit 7: 4000-BFFF is RAM (1) or dictionary ROM (0)
      01       bits 0-3: dictionary ROM bank
      02       serial link with the controllers, bit 0: data, bit 1: clock
      03       disk data
      04       disk serial control/status
      05       disk drive and CRC control/status
      06       CRC generator (CRC-16, LSB first)
      08-09    CRTC
      20       bit 0: enable NMI on horizontal sync

    The program ROM contains the checksums of the ROMs: U4 is a good dump, and
    a dump of U37 must have a CRC-16 of E747.

    The two controllers are simulated: they acknowledge every message, and
    report the state changes of the keys.

    TODO:
    - printer mechanism (all commands to the motor controller are ignored)
    - dump dictionary ROM, needed by the spelling and grammar functions
    - the clocks are unverified. The delays used to skip disk blocks only work
      if a byte from the disk takes between 404 and 448 CPU cycles.
    - the encoding of the disks (MFM, LSB first) is unverified
    - unknown output bits: port 20 bit 5, ports 02 (bits 6-7) and 07
    - unknown input: port 05 bit 7

***************************************************************************/

#include "emu.h"

#include "cpu/z80/z80.h"
#include "imagedev/quickdisk.h"
#include "machine/fdc_pll.h"
#include "video/mc6845.h"

#include "screen.h"

#define VERBOSE (0)
#include "logmacro.h"


namespace {

//**************************************************************************
//  DRIVER STATE
//**************************************************************************

class pwp250_state : public driver_device
{
public:
	pwp250_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_crtc(*this, "crtc"),
		m_screen(*this, "screen"),
		m_drive(*this, "quickdisk"),
		m_program(*this, "maincpu"),
		m_dictionary(*this, "dictionary"),
		m_chargen(*this, "chargen"),
		m_ram(*this, "ram", 0x10000, ENDIANNESS_LITTLE),
		m_vram(*this, "vram", 0x2000, ENDIANNESS_LITTLE),
		m_rombank(*this, "rombank"),
		m_keys(*this, "ROW%u", 0U),
		m_modifiers(*this, "MODIFIERS")
	{ }

	void pwp250(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;
	virtual void device_post_load() override;

private:
	// 6.5 MHz / 64 = 101.6 kbit/s, two MFM cells per bit
	static inline const attotime DISK_CELL = attotime::from_ticks(32, 6'500'000);

	required_device<z80_device> m_maincpu;
	required_device<mc6845_device> m_crtc;
	required_device<screen_device> m_screen;
	required_device<quickdisk_image_device> m_drive;
	required_region_ptr<u8> m_program;
	required_region_ptr<u8> m_dictionary;
	required_region_ptr<u8> m_chargen;
	memory_share_creator<u8> m_ram;
	memory_share_creator<u8> m_vram;
	required_memory_bank m_rombank;
	required_ioport_array<8> m_keys;
	required_ioport m_modifiers;

	u8 m_bank = 0;
	u8 m_dictionary_bank = 0;
	u8 m_nmi_control = 0;
	u8 m_crtc_address = 0;
	bool m_interlace = false;

	// disk interface
	u8 m_disk_mode = 0;    // port 04
	u8 m_disk_control = 0; // port 05
	u8 m_disk_rx = 0;
	u8 m_disk_tx = 0;
	bool m_disk_rx_full = false;
	bool m_disk_tx_full = false;
	bool m_disk_hunt = false;
	emu_timer *m_disk_timer = nullptr;
	fdc_pll_t m_disk_pll;
	bool m_disk_active = false;    // receiver running
	bool m_disk_writing = false;
	bool m_disk_synced = false;
	bool m_disk_clock_cell = false;
	bool m_disk_last_bit = false;
	u8 m_disk_shift = 0;
	u8 m_disk_bits = 0;
	u32 m_disk_cells = 0;
	u16 m_crc = 0;

	// serial link with the controllers, seen from their side
	enum : u8
	{
		LINK_IDLE,
		LINK_RX_START,   // ready for a message, waiting for the clock to go low
		LINK_RX,
		LINK_TX_REQUEST, // waiting for data low
		LINK_TX_START,   // waiting for data high
		LINK_TX
	};

	emu_timer *m_link_timer = nullptr;
	u8 m_link = LINK_IDLE;
	u8 m_link_in = 0x03;   // from the main CPU, bit 0: data, bit 1: clock
	u8 m_link_out = 0x01;  // to the main CPU, same bits
	u16 m_link_shift = 0;
	u8 m_link_count = 0;
	u8 m_link_length = 0;
	u16 m_queue[64]{};
	u8 m_queue_head = 0;
	u8 m_queue_tail = 0;
	u8 m_key_state[8]{};
	u8 m_modifier_state = 0;

	void mem_map(address_map &map) ATTR_COLD;
	void io_map(address_map &map) ATTR_COLD;

	u8 window_r(offs_t offset);
	void window_w(offs_t offset, u8 data);
	u8 bank_r() { return m_bank; }
	void bank_w(u8 data);
	u8 dictionary_bank_r() { return m_dictionary_bank; }
	void dictionary_bank_w(u8 data) { m_dictionary_bank = data; }
	void nmi_control_w(u8 data);
	void crtc_address_w(u8 data);
	void crtc_register_w(u8 data);
	void hsync_w(int state);
	void vsync_w(int state);

	u8 disk_data_r();
	void disk_data_w(u8 data);
	u8 disk_status_r();
	void disk_mode_w(u8 data);
	u8 drive_status_r();
	void disk_control_w(u8 data);
	u8 crc_r();
	void crc_w(u8 data);
	TIMER_CALLBACK_MEMBER(disk_bit);

	u8 link_r() { return m_link_out; }
	void link_w(u8 data);
	void link_send(u16 message);
	void link_received(bool command, u16 data);
	TIMER_CALLBACK_MEMBER(link_poll);

	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);
	MC6845_RECONFIGURE(reconfigure);
	MC6845_UPDATE_ROW(update_row);
};


//**************************************************************************
//  MEMORY
//**************************************************************************

void pwp250_state::mem_map(address_map &map)
{
	map(0x0000, 0x3fff).bankr(m_rombank);
	map(0x0000, 0x1fff).writeonly().share("vram"); // characters, then attributes
	map(0x4000, 0xbfff).rw(FUNC(pwp250_state::window_r), FUNC(pwp250_state::window_w));
	map(0xc000, 0xffff).lrw8(
			NAME([this] (offs_t offset) { return m_ram[0xc000 | offset]; }),
			NAME([this] (offs_t offset, u8 data) { m_ram[0xc000 | offset] = data; }));
}

void pwp250_state::io_map(address_map &map)
{
	map.global_mask(0xff);
	map(0x00, 0x00).rw(FUNC(pwp250_state::bank_r), FUNC(pwp250_state::bank_w));
	map(0x01, 0x01).rw(FUNC(pwp250_state::dictionary_bank_r), FUNC(pwp250_state::dictionary_bank_w));
	map(0x02, 0x02).rw(FUNC(pwp250_state::link_r), FUNC(pwp250_state::link_w));
	map(0x03, 0x03).rw(FUNC(pwp250_state::disk_data_r), FUNC(pwp250_state::disk_data_w));
	map(0x04, 0x04).rw(FUNC(pwp250_state::disk_status_r), FUNC(pwp250_state::disk_mode_w));
	map(0x05, 0x05).rw(FUNC(pwp250_state::drive_status_r), FUNC(pwp250_state::disk_control_w));
	map(0x06, 0x06).rw(FUNC(pwp250_state::crc_r), FUNC(pwp250_state::crc_w));
	map(0x07, 0x07).nopw(); // 0x89 at power on
	map(0x08, 0x08).w(FUNC(pwp250_state::crtc_address_w));
	map(0x09, 0x09).w(FUNC(pwp250_state::crtc_register_w));
	map(0x20, 0x20).w(FUNC(pwp250_state::nmi_control_w));
}

// The window shows either half of the 64K of RAM. The upper quarter is also always visible at C000.
u8 pwp250_state::window_r(offs_t offset)
{
	if (BIT(m_bank, 7))
		return m_ram[(BIT(m_bank, 6) << 15) | offset];
	else
		return m_dictionary[((m_dictionary_bank & 0x0f) << 15) | offset];
}

void pwp250_state::window_w(offs_t offset, u8 data)
{
	if (BIT(m_bank, 7))
		m_ram[(BIT(m_bank, 6) << 15) | offset] = data;
}

void pwp250_state::bank_w(u8 data)
{
	m_bank = data;
	m_rombank->set_entry(data & 0x07);
}


//**************************************************************************
//  VIDEO
//**************************************************************************

// Video memory is only accessed during horizontal blanking: the CPU halts until the NMI
void pwp250_state::nmi_control_w(u8 data)
{
	if ((data ^ m_nmi_control) & 0xfe)
		LOG("port 20 = %02x\n", data);
	m_nmi_control = data;
}

void pwp250_state::hsync_w(int state)
{
	if (state && BIT(m_nmi_control, 0))
		m_maincpu->pulse_input_line(INPUT_LINE_NMI, attotime::zero);
}

void pwp250_state::vsync_w(int state)
{
	if (state)
		m_maincpu->set_input_line(INPUT_LINE_IRQ0, HOLD_LINE);
}

void pwp250_state::crtc_address_w(u8 data)
{
	m_crtc_address = data & 0x1f;
	m_crtc->address_w(data);
}

void pwp250_state::crtc_register_w(u8 data)
{
	if (m_crtc_address == 8)
		m_interlace = (data & 0x03) == 0x03;
	m_crtc->register_w(data);
}

// The page preview (Code + View) switches to the "interlace sync and video" mode without changing the vertical
// registers.  The two fields then show even and odd rasters, for 48 rows instead of 24.  Always use a screen
// with the lines of both fields, and draw them twice when not interlaced.
MC6845_RECONFIGURE(pwp250_state::reconfigure)
{
	rectangle const area(visarea.left(), visarea.right(), visarea.top() * 2, visarea.bottom() * 2 + 1);
	m_screen->configure(width, height * 2, area, frame_period);
}

u32 pwp250_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	if (m_interlace)
		return m_crtc->screen_update(screen, bitmap, cliprect);

	rectangle const clip(cliprect.left(), cliprect.right(), cliprect.top() / 2, cliprect.bottom() / 2);
	return m_crtc->screen_update(screen, bitmap, clip);
}

MC6845_UPDATE_ROW(pwp250_state::update_row)
{
	int const line = m_interlace ? y : (y * 2);
	u32 *const start = &bitmap.pix(line);
	u32 *p = start;

	for (int x = 0; x < x_count; x++)
	{
		u16 const address = (ma + x) & 0xfff;

		// bit 0: reverse, bit 1: line drawing and logo, bit 2: bold
		u8 const attr = m_vram[0x1000 | address];
		u8 gfx = m_chargen[((attr & 0x07) << 11) | (m_vram[address] << 3) | (ra & 0x07)];

		if (x == cursor_x)
			gfx ^= 0xff;

		// paper white: black characters on a white background, LSB first
		for (int i = 0; i < 8; i++)
			*p++ = BIT(gfx, i) ? rgb_t::black() : rgb_t::white();
	}

	if (!m_interlace)
		std::copy(start, p, &bitmap.pix(line + 1));
}


//**************************************************************************
//  DISK INTERFACE
//**************************************************************************

// 04 write: bit 0: receiver enable, bit 1: transmitter enable, bit 2: set when reading,
//           bit 3: set when writing, bit 4: look for synchronization
void pwp250_state::disk_mode_w(u8 data)
{
	if (BIT(data & ~m_disk_mode, 4))
	{
		m_disk_hunt = true;
		m_disk_synced = false;
	}
	if (!BIT(data, 0) || BIT(data & ~m_disk_mode, 4))
		m_disk_rx_full = false;
	if (!BIT(data, 1))
		m_disk_tx_full = false;
	if (!BIT(data, 4))
		m_disk_hunt = false;
	if ((data & 0x0a) == 0x0a && (m_disk_mode & 0x0a) != 0x0a)
	{
		m_disk_bits = 0;
		m_disk_last_bit = false;
	}
	m_disk_mode = data;
}

// 04 read: bit 0: byte received, bit 1: ready for a byte, bit 4: not synchronized yet
u8 pwp250_state::disk_status_r()
{
	return (m_disk_rx_full ? 0x01 : 0) | (m_disk_tx_full ? 0 : 0x02) | (m_disk_hunt ? 0x10 : 0);
}

u8 pwp250_state::disk_data_r()
{
	if (!machine().side_effects_disabled())
	{
		m_disk_rx_full = false;
		if (BIT(m_disk_control, 0))
			crc_w(m_disk_rx);
	}
	return m_disk_rx;
}

void pwp250_state::disk_data_w(u8 data)
{
	m_disk_tx = data;
	m_disk_tx_full = true;
	if (BIT(m_disk_control, 0))
		crc_w(data);
}

// 05 write: bit 0: feed disk data to the CRC generator, bit 1: CRC generator enable (0 clears it), bit 3: motor
void pwp250_state::disk_control_w(u8 data)
{
	m_disk_control = data;
	if (!BIT(data, 1))
		m_crc = 0;
	m_drive->mon_w(BIT(~data, 3));
	if (!BIT(data, 3))
	{
		m_disk_timer->adjust(attotime::never);
		m_disk_active = false;
		m_disk_writing = false;
	}
	else if (m_disk_timer->expire().is_never())
		m_disk_timer->adjust(DISK_CELL * 2, 0, DISK_CELL * 2);
}

// 05 read: bit 4: write protected, bit 5: no disk, bit 6: not ready
u8 pwp250_state::drive_status_r()
{
	return ((m_drive->exists() && m_drive->wpt_r()) ? 0x10 : 0) | (m_drive->exists() ? 0 : 0x20) | (m_drive->ready_r() ? 0x40 : 0);
}

void pwp250_state::crc_w(u8 data)
{
	m_crc ^= data;
	for (int i = 0; i < 8; i++)
		m_crc = (m_crc >> 1) ^ (BIT(m_crc, 0) ? 0xa001 : 0);
}

// low byte first
u8 pwp250_state::crc_r()
{
	u8 const data = m_crc & 0xff;
	if (!machine().side_effects_disabled())
		m_crc >>= 8;
	return data;
}

// Blocks are preceded by zeros and by a few 5F bytes. Bytes are recorded in MFM, LSB first.
TIMER_CALLBACK_MEMBER(pwp250_state::disk_bit)
{
	attotime const now = machine().time();

	if (m_drive->ready_r())
	{
		m_disk_active = false;
		m_disk_writing = false;
		return;
	}

	if ((m_disk_mode & 0x0a) == 0x0a)
	{
		if (!m_disk_writing)
		{
			m_drive->write_start(now);
			m_disk_writing = true;
		}

		if (!m_disk_bits)
		{
			m_disk_shift = m_disk_tx_full ? m_disk_tx : 0;
			m_disk_tx_full = false;
		}

		bool const bit = BIT(m_disk_shift, m_disk_bits);
		if (bit)
			m_drive->write_flux_change(now + DISK_CELL * 3 / 2);
		else if (!m_disk_last_bit)
			m_drive->write_flux_change(now + DISK_CELL / 2);
		m_disk_last_bit = bit;
		m_disk_bits = (m_disk_bits + 1) & 7;
		m_disk_active = false;
		return;
	}

	if (m_disk_writing)
	{
		m_drive->write_end(now);
		m_disk_writing = false;
	}

	if (!m_disk_active)
	{
		m_disk_pll.set_clock(DISK_CELL);
		m_disk_pll.reset(now);
		m_disk_active = true;
		m_disk_synced = false;
		m_disk_cells = 0;
		m_disk_clock_cell = false;
		m_disk_bits = 0;
	}

	attotime when;
	int cell;
	while ((cell = m_disk_pll.get_next_bit(when, m_drive, now)) >= 0)
	{
		m_disk_cells = (m_disk_cells << 1) | cell;
		m_disk_clock_cell = !m_disk_clock_cell;

		if (m_disk_hunt && m_disk_cells == 0xaaaa5544) // 00 5F
		{
			m_disk_hunt = false;
			m_disk_synced = true;
			m_disk_clock_cell = false;
			m_disk_bits = 0;
			m_disk_rx = 0x5f;
			m_disk_rx_full = true;
			continue;
		}

		// tell clock and data cells apart on a run of zeros
		if (!m_disk_synced && m_disk_cells == 0xaaaaaaaa)
			m_disk_clock_cell = false;

		if (!m_disk_clock_cell)
		{
			m_disk_shift = (m_disk_shift >> 1) | (cell << 7);
			m_disk_bits = (m_disk_bits + 1) & 7;
			if (!m_disk_bits && BIT(m_disk_mode, 0) && !m_disk_hunt)
			{
				m_disk_rx = m_disk_shift;
				m_disk_rx_full = true;
			}
		}
	}
}


//**************************************************************************
//  KEYBOARD AND MOTOR CONTROLLERS
//**************************************************************************

// Messages to the main CPU, first bit sent in bit 0:
//   length 9:  0, then a status byte that acknowledges the last message
//   length 9:  1, then a key byte (bit 0 is always 0: it also tells keys from short acknowledges)
//   length 3:  1, 1, x: acknowledge
// The first bit is sampled during the initial handshake.
constexpr u16 MSG_STATUS = 0x9000;
constexpr u16 MSG_KEY    = 0x9001;
constexpr u16 MSG_ACK    = 0x3003;

void pwp250_state::link_send(u16 message)
{
	u8 const next = (m_queue_tail + 1) % std::size(m_queue);
	if (next != m_queue_head)
	{
		m_queue[m_queue_tail] = message;
		m_queue_tail = next;
	}
}

TIMER_CALLBACK_MEMBER(pwp250_state::link_poll)
{
	// a key is reported as its position in the matrix, with bit 7 set when pressed
	auto const scan =
			[this] (u8 current, u8 &previous, u8 base)
			{
				for (int i = 0; i < 8; i++)
					if (BIT(current ^ previous, i))
						link_send(MSG_KEY | (((BIT(current, i) << 7) | base | (i << 1)) << 1));
				previous = current;
			};

	scan(m_modifiers->read(), m_modifier_state, 0x00);
	for (int row = 0; row < 8; row++)
		scan(m_keys[row]->read(), m_key_state[row], row << 4);

	if (m_link == LINK_IDLE && !BIT(m_link_in, 1) && m_queue_head != m_queue_tail)
	{
		m_link_shift = m_queue[m_queue_head] & 0x0fff;
		m_link_length = m_queue[m_queue_head] >> 12;
		m_queue_head = (m_queue_head + 1) % std::size(m_queue);
		m_link = LINK_TX_REQUEST;
		m_link_out |= 0x02;
	}
}

// Both sides move a bit on each edge of the clock, which is driven by the main CPU and echoed by the controllers
void pwp250_state::link_w(u8 data)
{
	u8 const changed = (data ^ m_link_in) & 0x02;
	int const clock = BIT(data, 1);
	m_link_in = data & 0x03;

	switch (m_link)
	{
	case LINK_IDLE:
		if (changed && clock)
		{
			m_link_out &= ~0x01;
			m_link = LINK_RX_START;
		}
		break;

	case LINK_RX_START:
		if (!clock)
		{
			// 1: 8 bits, code to print or function; 0: 12 bits, command and parameter
			m_link_out |= 0x01;
			m_link_length = BIT(data, 0) ? 8 : 12;
			m_link_count = 0;
			m_link_shift = 0;
			m_link = LINK_RX;
		}
		break;

	case LINK_RX:
		if (changed)
		{
			m_link_shift |= BIT(data, 0) << m_link_count++;
			m_link_out = (m_link_out & ~0x02) | (clock << 1);
			if (m_link_count == m_link_length)
			{
				m_link = LINK_IDLE;
				link_received(m_link_length == 12, m_link_shift);
			}
		}
		break;

	case LINK_TX_REQUEST:
		if (!BIT(data, 0))
		{
			m_link_out = BIT(m_link_shift, 0);
			m_link_count = 1;
			m_link = LINK_TX_START;
		}
		break;

	case LINK_TX_START:
		if (BIT(data, 0))
		{
			m_link_out = 0x02 | BIT(m_link_shift, m_link_count++);
			m_link = LINK_TX;
		}
		break;

	case LINK_TX:
		if (changed)
		{
			if (m_link_count < m_link_length)
				m_link_out = (clock ? 0 : 0x02) | BIT(m_link_shift, m_link_count++);
			else
			{
				m_link_out = 0x01;
				m_link = LINK_IDLE;
			}
		}
		break;
	}
}

void pwp250_state::link_received(bool command, u16 data)
{
	if (command)
	{
		LOG("command %x %02x\n", data & 0x0f, data >> 4);
		link_send(MSG_STATUS);
	}
	else
	{
		LOG("code %02x\n", data);
		link_send(MSG_ACK);
	}
}


//**************************************************************************
//  INPUT PORTS
//**************************************************************************

static INPUT_PORTS_START( pwp250 )
	PORT_START("ROW0")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_K) PORT_NAME("K  KB II") PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_U) PORT_NAME("U  Undo") PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_7) PORT_NAME("7  &  Dec Tab") PORT_CHAR('7') PORT_CHAR('&')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_TILDE)      PORT_NAME("Tab Set  Menu")
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_TAB)        PORT_NAME("Tab  Tab Clear") PORT_CHAR(9)
	PORT_BIT(0xe0, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("ROW1")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_L) PORT_NAME("L  List") PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_I)          PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_8) PORT_NAME("8  *  Auto Center") PORT_CHAR('8') PORT_CHAR('*')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_1) PORT_NAME("1  !  Search") PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Q)          PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_A)          PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Z)          PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_SLASH)      PORT_CHAR('/') PORT_CHAR('?')

	PORT_START("ROW2")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_COLON)      PORT_CHAR(';') PORT_CHAR(':')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_O)          PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_9) PORT_NAME("9  (  Auto Return") PORT_CHAR('9') PORT_CHAR('(')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_2) PORT_NAME("2  @  Insert") PORT_CHAR('2') PORT_CHAR('@')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_W) PORT_NAME("W  Count") PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_S) PORT_NAME("S  Stop") PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_X)          PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LCONTROL)   PORT_NAME("Code") PORT_CHAR(UCHAR_SHIFT_2)

	PORT_START("ROW3")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_QUOTE)      PORT_CHAR('\'') PORT_CHAR('"')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_P)          PORT_CHAR('p') PORT_CHAR('P')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_0) PORT_NAME("0  )  Auto Under") PORT_CHAR('0') PORT_CHAR(')')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_3) PORT_NAME("3  #  Marker") PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_E)          PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_D)          PORT_CHAR('d') PORT_CHAR('D')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_C)          PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LALT)       PORT_NAME("Margin L  Margin R")

	PORT_START("ROW4")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_M)          PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_OPENBRACE)  PORT_CHAR(0xbd) PORT_CHAR(0xbc)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_MINUS) PORT_NAME("-  _  Auto Spell") PORT_CHAR('-') PORT_CHAR('_')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_4) PORT_NAME("4  $  Page End") PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_R)          PORT_CHAR('r') PORT_CHAR('R')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_F) PORT_NAME("F  Find") PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_V) PORT_NAME("V  View") PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_SPACE) PORT_NAME("Space  Half Space") PORT_CHAR(' ')

	PORT_START("ROW5")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_COMMA)      PORT_CHAR(',')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_ENTER)      PORT_NAME("Return  Reloc") PORT_CHAR(13)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_EQUALS) PORT_NAME("=  +  Settings") PORT_CHAR('=') PORT_CHAR('+')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_5) PORT_NAME("5  %  Indent") PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_T) PORT_NAME("T  Thes") PORT_CHAR('t') PORT_CHAR('T')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_G)          PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_B) PORT_NAME("B  Bold") PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_DEL)        PORT_NAME("WordEraser")

	PORT_START("ROW6")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_STOP)       PORT_CHAR('.')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_J)          PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSPACE)  PORT_NAME("Back Space") PORT_CHAR(8)
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_6) PORT_NAME("6  \xc2\xa2  Reformat") PORT_CHAR('6') PORT_CHAR(0xa2)
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_Y)          PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_H)          PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_N) PORT_NAME("N  Next") PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_BACKSLASH)  PORT_NAME("Correct") PORT_CHAR(UCHAR_MAMEKEY(DEL))

	PORT_START("ROW7")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_UP)         PORT_NAME("Cursor Up  Superscript") PORT_CHAR(UCHAR_MAMEKEY(UP))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LEFT)       PORT_NAME("Cursor Left  Previous Screen") PORT_CHAR(UCHAR_MAMEKEY(LEFT))
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_RIGHT)      PORT_NAME("Cursor Right  Next Screen") PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT(0x38, IP_ACTIVE_HIGH, IPT_UNUSED) // other events
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_END)        PORT_NAME("Cursor Advance")
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_DOWN)       PORT_NAME("Cursor Down  Subscript") PORT_CHAR(UCHAR_MAMEKEY(DOWN))

	PORT_START("MODIFIERS")
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_CAPSLOCK)   PORT_NAME("Lock  Caps Lock") PORT_CHAR(UCHAR_MAMEKEY(CAPSLOCK))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_LSHIFT)     PORT_NAME("Left Shift") PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_CODE(KEYCODE_RSHIFT)     PORT_NAME("Right Shift  WP/Type")
	PORT_BIT(0x1f, IP_ACTIVE_HIGH, IPT_UNUSED)
INPUT_PORTS_END


//**************************************************************************
//  MACHINE
//**************************************************************************

void pwp250_state::machine_start()
{
	m_rombank->configure_entries(0, 8, &m_program[0], 0x4000);
	m_link_timer = timer_alloc(FUNC(pwp250_state::link_poll), this);
	m_disk_timer = timer_alloc(FUNC(pwp250_state::disk_bit), this);

	save_item(NAME(m_bank));
	save_item(NAME(m_dictionary_bank));
	save_item(NAME(m_nmi_control));
	save_item(NAME(m_crtc_address));
	save_item(NAME(m_interlace));
	save_item(NAME(m_disk_mode));
	save_item(NAME(m_disk_control));
	save_item(NAME(m_disk_rx));
	save_item(NAME(m_disk_tx));
	save_item(NAME(m_disk_rx_full));
	save_item(NAME(m_disk_tx_full));
	save_item(NAME(m_disk_hunt));
	save_item(NAME(m_disk_pll.ctime));
	save_item(NAME(m_disk_pll.period));
	save_item(NAME(m_disk_pll.min_period));
	save_item(NAME(m_disk_pll.max_period));
	save_item(NAME(m_disk_pll.period_adjust_base));
	save_item(NAME(m_disk_pll.phase_adjust));
	save_item(NAME(m_disk_pll.freq_hist));
	save_item(NAME(m_disk_active));
	save_item(NAME(m_disk_synced));
	save_item(NAME(m_disk_clock_cell));
	save_item(NAME(m_disk_last_bit));
	save_item(NAME(m_disk_shift));
	save_item(NAME(m_disk_bits));
	save_item(NAME(m_disk_cells));
	save_item(NAME(m_crc));
	save_item(NAME(m_link));
	save_item(NAME(m_link_in));
	save_item(NAME(m_link_out));
	save_item(NAME(m_link_shift));
	save_item(NAME(m_link_count));
	save_item(NAME(m_link_length));
	save_item(NAME(m_queue));
	save_item(NAME(m_queue_head));
	save_item(NAME(m_queue_tail));
	save_item(NAME(m_key_state));
	save_item(NAME(m_modifier_state));
}

void pwp250_state::device_post_load()
{
	driver_device::device_post_load();
	m_disk_writing = false; // the drive must be told again
}

void pwp250_state::machine_reset()
{
	bank_w(0);
	m_dictionary_bank = 0;
	m_nmi_control = 0;
	disk_mode_w(0);
	disk_control_w(0);

	m_link = LINK_IDLE;
	m_link_in = 0x03;
	m_link_out = 0x01;
	m_queue_head = m_queue_tail = 0;
	std::fill(std::begin(m_key_state), std::end(m_key_state), 0);
	m_modifier_state = 0;

	// the firmware waits for the motor controller to be ready
	link_send(MSG_ACK);
	m_link_timer->adjust(attotime::from_msec(500), 0, attotime::from_msec(5));
}

void pwp250_state::pwp250(machine_config &config)
{
	Z80(config, m_maincpu, 5'400'000); // unverified, see above
	m_maincpu->set_addrmap(AS_PROGRAM, &pwp250_state::mem_map);
	m_maincpu->set_addrmap(AS_IO, &pwp250_state::io_map);

	SCREEN(config, m_screen);
	m_screen->set_raw(14.318181_MHz_XTAL * 2, 114 * 8, 0, 80 * 8, 263 * 2, 0, 48 * 8); // crystal unverified, two fields
	m_screen->set_screen_update(FUNC(pwp250_state::screen_update));

	MC6845(config, m_crtc, 14.318181_MHz_XTAL / 8); // or an equivalent with the same interlace mode, see screen_update
	m_crtc->set_screen(m_screen);
	m_crtc->set_show_border_area(false);
	m_crtc->set_char_width(8);
	m_crtc->set_reconfigure_callback(FUNC(pwp250_state::reconfigure));
	m_crtc->set_update_row_callback(FUNC(pwp250_state::update_row));
	m_crtc->out_hsync_callback().set(FUNC(pwp250_state::hsync_w));
	m_crtc->out_vsync_callback().set(FUNC(pwp250_state::vsync_w));

	QUICKDISK(config, m_drive);
}

//**************************************************************************
//  ROM DEFINITIONS
//**************************************************************************

ROM_START( pwp250 )
	ROM_REGION(0x20000, "maincpu", 0)
	ROM_LOAD("786240.u4", 0x00000, 0x20000, CRC(64bf1885) SHA1(257f9d2547f1ab007f1b8224d3f2bc4d6359119c))

	ROM_REGION(0x80000, "dictionary", ROMREGION_ERASEFF)
	ROM_LOAD("786049.u37", 0x00000, 0x80000, NO_DUMP)

	ROM_REGION(0x8000, "chargen", 0)
	ROM_LOAD("786228.u8", 0x0000, 0x8000, CRC(0237f97f) SHA1(1ff4bd740c25d236c376eaa166d4058ca887ed6d))

	ROM_REGION(0x1000, "keyboard", 0)
	ROM_LOAD("910180-02.u1", 0x0000, 0x1000, NO_DUMP) // type and size unknown

	ROM_REGION(0x2000, "motor", 0)
	ROM_LOAD("750832.u2", 0x0000, 0x2000, NO_DUMP)
ROM_END

} // anonymous namespace


//    YEAR  NAME    PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY         FULLNAME   FLAGS
COMP( 1989, pwp250, 0,      0,      pwp250,  pwp250, pwp250_state, empty_init, "Smith Corona", "PWP 250", MACHINE_NOT_WORKING | MACHINE_NODEVICE_PRINTER | MACHINE_NO_SOUND | MACHINE_SUPPORTS_SAVE )
