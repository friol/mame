// license:BSD-3-Clause
// copyright-holders:Miodrag Milanovic
/***************************************************************************

UKNC (Educational Computer by Scientific Centre) PDP-11 clone.
Also known as Elektronika MS-0511.

Two K1801VM2 processors:
- the central processor (CPU) runs user programs,
- the peripheral processor (PPU) owns the ROM, video, keyboard, timer, tape
  and disks.  It also releases the CPU from reset.

RAM is 192K, organized as three planes of 64K bytes.  Plane 0 holds the PPU
RAM, planes 1 and 2 are the low and high bytes of CPU RAM.  Each group of 8
pixels is a byte from each plane, at the same address.  Which address goes to
which scanline is defined by a linked list in PPU RAM.
Graphics 640x288 pixels, ROM = 32K.

2009-05-12 Skeleton driver.

References:
- https://sergev.org/_media/pdp11/uknc.doc (technical description, 1987)
- https://github.com/nzeemin/ukncbtl-doc

TODO:
- CPU side: it is held in reset, as K1801VM2 emulation lacks HALT mode.
  The CPU halves of the inter-processor channels are missing too.
- ROM cartridges, tape, sound, serial and network ports
- when RAM is enabled in windows 1-3, the high byte read back should come from
  the preceding RAM access
- memory and video timings (first displayed line, keyboard scan rate)

****************************************************************************/

#include "emu.h"

#include "bus/qbus/qbus.h"
#include "cpu/t11/t11.h"
#include "imagedev/cassette.h"
#include "machine/i8255.h"
#include "machine/timer.h"

#include "screen.h"


namespace {

class uknc_state : public driver_device
{
public:
	uknc_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_subcpu(*this, "subcpu")
		, m_qbus(*this, "qbus")
		, m_cart(*this, "cart")
		, m_cassette(*this, "cassette")
		, m_screen(*this, "screen")
		, m_rom(*this, "subcpu")
		, m_ppu_ram(*this, "ppu_ram")
		, m_ppu_window_ram(*this, "ppu_window_ram")
		, m_window{ { *this, "window0" }, { *this, "window1" }, { *this, "window2" }, { *this, "window3" } }
		, m_keyboard(*this, "Y%u", 0U)
	{ }

	void uknc(machine_config &config);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	// PPU interrupt sources, highest priority first
	enum : unsigned
	{
		IRQ_EVENT = 0,
		IRQ_TIMER,
		IRQ_KEYBOARD,
		IRQ_CPU_RESET,
		IRQ_RX0,
		IRQ_TX0,
		IRQ_RX1,
		IRQ_TX1,
		IRQ_RX2,
		IRQ_COUNT
	};

	// timer status register
	static constexpr uint8_t TIMER_RUN      = 0001;
	static constexpr uint8_t TIMER_OVERFLOW = 0010;
	static constexpr uint8_t TIMER_EVENT_IE = 0020;
	static constexpr uint8_t TIMER_EVENT    = 0040;
	static constexpr uint8_t TIMER_ZERO_IE  = 0100;
	static constexpr uint8_t TIMER_ZERO     = 0200;

	// keyboard status register
	static constexpr uint8_t KBD_IE    = 0100;
	static constexpr uint8_t KBD_READY = 0200;

	// address space control register
	static constexpr uint16_t WINDOW_ROM0      = 00001;
	static constexpr uint16_t WINDOW_RAM0      = 00020;
	static constexpr uint16_t WINDOW_EVNT_MASK = 00400;
	static constexpr uint16_t WINDOW_INIT      = 01401;

	static constexpr uint16_t DISPLAY_LIST = 0270;

	void uknc_mem(address_map &map) ATTR_COLD;
	void uknc_sub_mem(address_map &map) ATTR_COLD;

	uint32_t screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);
	TIMER_DEVICE_CALLBACK_MEMBER(scanline);
	uint16_t display_list_fetch();
	void draw_line(uint32_t *dest, uint16_t address);
	static rgb_t color(uint8_t yrgb, uint8_t dim);

	uint8_t plane_r(unsigned plane, uint16_t address) const;
	void plane_w(unsigned plane, uint16_t address, uint8_t data);

	uint16_t cpu_ram_r(offs_t offset);
	void cpu_ram_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);

	uint16_t ppu_bus_error_r();
	void ppu_bus_error_w(uint16_t data);
	template <unsigned N> uint16_t ppu_window_r(offs_t offset);
	template <unsigned N> void ppu_window_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t reserved_r() { return 0; }
	void reserved_w(uint16_t data) { }

	uint16_t plane_address_r() { return m_plane_address; }
	void plane_address_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t plane0_data_r() { return m_plane0_data; }
	void plane0_data_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t plane12_data_r() { return m_plane12_data; }
	void plane12_data_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t pixel_color_r() { return m_pixel_color; }
	void pixel_color_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t background_r(offs_t offset) { return m_background[offset]; }
	void background_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0) { COMBINE_DATA(&m_background[offset]); }
	uint16_t pixels_r();
	void pixels_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t plane_mask_r() { return m_plane_mask; }
	void plane_mask_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);

	uint16_t window_control_r() { return m_window_control; }
	void window_control_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	void update_windows();

	uint16_t channel_rx_data_r(offs_t offset);
	uint16_t channel_rx_status_r();
	void channel_rx_status_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	void channel_tx_data_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t channel_tx_status_r();
	void channel_tx_status_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	void update_channel_irqs();

	uint16_t keyboard_status_r() { return m_kbd_status; }
	void keyboard_status_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t keyboard_data_r();
	void keyboard_scan();
	void update_keyboard_irq();

	uint16_t timer_status_r();
	void timer_status_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	void timer_reload_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint16_t timer_count_r();
	uint32_t timer_clock() const;
	uint16_t timer_current() const;
	void timer_start(uint16_t count);
	void update_timer_irq();
	TIMER_CALLBACK_MEMBER(timer_zero);

	uint16_t system_control_r();
	void system_control_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);

	void ppu_init_w(int state);
	void peripheral_init();
	void set_ppu_irq(unsigned source, bool state);
	void update_ppu_irq();
	uint8_t ppu_iack_r();

	required_device<k1801vm2_device> m_maincpu;
	required_device<k1801vm2_device> m_subcpu;
	required_device<qbus_device> m_qbus;
	required_device<qbus_device> m_cart;
	required_device<cassette_image_device> m_cassette;
	required_device<screen_device> m_screen;
	required_region_ptr<uint16_t> m_rom;
	memory_bank_creator m_ppu_ram;
	memory_bank_creator m_ppu_window_ram;
	memory_view m_window[4];
	required_ioport_array<16> m_keyboard;

	bitmap_rgb32 m_bitmap;
	emu_timer *m_timer = nullptr;

	std::unique_ptr<uint16_t []> m_plane0;  // PPU accesses this one as words
	std::unique_ptr<uint8_t []> m_plane12[2];

	uint16_t m_plane_address = 0;
	uint8_t m_plane0_data = 0;
	uint16_t m_plane12_data = 0;
	uint8_t m_pixel_color = 0;
	uint16_t m_background[2]{};
	uint8_t m_plane_mask = 0;
	uint16_t m_window_control = 0;
	uint16_t m_system_control = 0;

	uint8_t m_rx_data[3]{};
	uint8_t m_rx_ready = 0;
	uint8_t m_rx_ie = 0;
	uint8_t m_tx_data[2]{};
	uint8_t m_tx_ready = 0;
	uint8_t m_tx_ie = 0;

	uint8_t m_kbd_status = 0;
	uint8_t m_kbd_data = 0;
	uint8_t m_kbd_code = 0;
	uint16_t m_kbd_down = 0;

	uint8_t m_timer_status = 0;
	uint16_t m_timer_reload = 0;
	uint16_t m_timer_start = 0;
	uint16_t m_timer_latch = 0;

	uint16_t m_irq_state = 0;
	uint16_t m_irq_pending = 0;

	uint16_t m_list_address = 0;
	uint8_t m_list_type = 0;
	uint16_t m_cursor_control = 0;
	uint16_t m_scale_control = 0;
	uint32_t m_color_map = 0;
	bool m_cursor_on = false;
};


//**************************************************************************
//  MEMORY PLANES
//**************************************************************************

uint8_t uknc_state::plane_r(unsigned plane, uint16_t address) const
{
	if (plane == 0)
		return BIT(m_plane0[address >> 1], BIT(address, 0) * 8, 8);
	else
		return m_plane12[plane - 1][address];
}

void uknc_state::plane_w(unsigned plane, uint16_t address, uint8_t data)
{
	if (plane == 0)
	{
		unsigned const shift = BIT(address, 0) * 8;
		uint16_t &word = m_plane0[address >> 1];
		word = (word & ~(0xff << shift)) | (data << shift);
	}
	else
		m_plane12[plane - 1][address] = data;
}

uint16_t uknc_state::cpu_ram_r(offs_t offset)
{
	return m_plane12[0][offset] | (m_plane12[1][offset] << 8);
}

void uknc_state::cpu_ram_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
		m_plane12[0][offset] = data & 0xff;
	if (ACCESSING_BITS_8_15)
		m_plane12[1][offset] = data >> 8;
}

// setting the address loads the data registers; reading them does not access RAM
void uknc_state::plane_address_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_plane_address);
	m_plane0_data = plane_r(0, m_plane_address);
	m_plane12_data = plane_r(1, m_plane_address) | (plane_r(2, m_plane_address) << 8);
}

void uknc_state::plane0_data_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
	{
		m_plane0_data = data & 0xff;
		plane_w(0, m_plane_address, m_plane0_data);
	}
}

void uknc_state::plane12_data_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_plane12_data);
	if (ACCESSING_BITS_0_7)
		plane_w(1, m_plane_address, m_plane12_data & 0xff);
	if (ACCESSING_BITS_8_15)
		plane_w(2, m_plane_address, m_plane12_data >> 8);
}

void uknc_state::pixel_color_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
		m_pixel_color = data & 7;
}

void uknc_state::plane_mask_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
		m_plane_mask = data & 7;
}

// The background registers hold one 4-bit cell per pixel, bits 0-2 of the cell
// being the pixel's bits in planes 0-2.  Reading the pixel register loads them
// from RAM, writing it replaces pixels which are set in the written byte with
// the pixel color and stores the result.
uint16_t uknc_state::pixels_r()
{
	if (!machine().side_effects_disabled())
	{
		m_background[0] = m_background[1] = 0;
		for (unsigned plane = 0; plane < 3; plane++)
		{
			uint8_t const data = plane_r(plane, m_plane_address);
			for (unsigned x = 0; x < 8; x++)
				m_background[x >> 2] |= BIT(data, x) << ((x & 3) * 4 + plane);
		}
	}
	return 0;
}

void uknc_state::pixels_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (!ACCESSING_BITS_0_7)
		return;

	for (unsigned plane = 0; plane < 3; plane++)
	{
		if (BIT(m_plane_mask, plane))
			continue;

		uint8_t result = 0;
		for (unsigned x = 0; x < 8; x++)
		{
			uint8_t const cell = BIT(data, x) ? m_pixel_color : (m_background[x >> 2] >> ((x & 3) * 4));
			result |= BIT(cell, plane) << x;
		}
		plane_w(plane, m_plane_address, result);
	}
}


//**************************************************************************
//  PPU ADDRESS SPACE
//**************************************************************************

uint16_t uknc_state::ppu_bus_error_r()
{
	if (!machine().side_effects_disabled())
		m_subcpu->pulse_input_line(t11_device::BUS_ERROR, attotime::zero);
	return 0;
}

void uknc_state::ppu_bus_error_w(uint16_t data)
{
	m_subcpu->pulse_input_line(t11_device::BUS_ERROR, attotime::zero);
}

// in windows 1-3 ROM is always enabled, and wire-ORed with RAM on reads
template <unsigned N> uint16_t uknc_state::ppu_window_r(offs_t offset)
{
	return m_rom[(N << 12) + offset] | m_plane0[((4 + N) << 12) + offset];
}

template <unsigned N> void uknc_state::ppu_window_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_plane0[((4 + N) << 12) + offset]);
}

void uknc_state::window_control_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_window_control);
	m_window_control &= 01777;
	update_windows();
}

void uknc_state::update_windows()
{
	if (m_window_control & WINDOW_RAM0)
		m_window[0].select(1);
	else if (m_window_control & WINDOW_ROM0)
		m_window[0].select(0);
	else
		m_window[0].disable(); // TODO: ROM cartridges, bits 1-3

	for (unsigned i = 1; i < 4; i++)
		m_window[i].select(BIT(m_window_control, 4 + i));
}


//**************************************************************************
//  PPU INTERRUPTS
//**************************************************************************

void uknc_state::set_ppu_irq(unsigned source, bool state)
{
	uint16_t const mask = 1 << source;
	if (state)
	{
		m_irq_pending |= mask & ~m_irq_state;
		m_irq_state |= mask;
	}
	else
	{
		m_irq_pending &= ~mask;
		m_irq_state &= ~mask;
	}
	update_ppu_irq();
}

void uknc_state::update_ppu_irq()
{
	m_subcpu->set_input_line(t11_device::VEC_LINE, m_irq_pending ? ASSERT_LINE : CLEAR_LINE);
}

uint8_t uknc_state::ppu_iack_r()
{
	static constexpr uint8_t vectors[IRQ_COUNT] = { 0310, 0304, 0300, 0314, 0320, 0324, 0330, 0334, 0340 };

	for (unsigned source = 0; source < IRQ_COUNT; source++)
	{
		if (BIT(m_irq_pending, source))
		{
			if (!machine().side_effects_disabled())
			{
				m_irq_pending &= ~(1 << source);
				update_ppu_irq();
			}
			return vectors[source];
		}
	}
	return 0;
}


//**************************************************************************
//  INTER-PROCESSOR CHANNELS, PPU SIDE
//**************************************************************************

uint16_t uknc_state::channel_rx_data_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
	{
		m_rx_ready &= ~(1 << offset);
		update_channel_irqs();
	}
	return m_rx_data[offset];
}

uint16_t uknc_state::channel_rx_status_r()
{
	return (m_rx_ready << 3) | m_rx_ie;
}

void uknc_state::channel_rx_status_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
	{
		m_rx_ie = data & 0107;
		update_channel_irqs();
	}
}

void uknc_state::channel_tx_data_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
	{
		m_tx_data[offset] = data & 0xff;
		m_tx_ready &= ~(1 << offset); // TODO: set again when CPU takes the byte
		update_channel_irqs();
	}
}

uint16_t uknc_state::channel_tx_status_r()
{
	return (m_tx_ready << 3) | m_tx_ie;
}

void uknc_state::channel_tx_status_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
	{
		m_tx_ie = data & 7; // bit 2 hides channel 0 from the CPU
		update_channel_irqs();
	}
}

void uknc_state::update_channel_irqs()
{
	set_ppu_irq(IRQ_RX0, BIT(m_rx_ready & m_rx_ie, 0));
	set_ppu_irq(IRQ_RX1, BIT(m_rx_ready & m_rx_ie, 1));
	set_ppu_irq(IRQ_RX2, BIT(m_rx_ready & m_rx_ie, 2));
	set_ppu_irq(IRQ_TX0, BIT(m_tx_ready & m_tx_ie, 0));
	set_ppu_irq(IRQ_TX1, BIT(m_tx_ready & m_tx_ie, 1));
}


//**************************************************************************
//  KEYBOARD
//**************************************************************************

void uknc_state::keyboard_status_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (ACCESSING_BITS_0_7)
	{
		m_kbd_status = (m_kbd_status & ~KBD_IE) | (data & KBD_IE);
		update_keyboard_irq();
	}
}

uint16_t uknc_state::keyboard_data_r()
{
	if (!machine().side_effects_disabled())
	{
		m_kbd_status &= ~KBD_READY;
		update_keyboard_irq();
	}
	return m_kbd_data;
}

void uknc_state::update_keyboard_irq()
{
	set_ppu_irq(IRQ_KEYBOARD, (m_kbd_status & (KBD_READY | KBD_IE)) == (KBD_READY | KBD_IE));
}

// Checks one position of the matrix.  Key codes have X in bits 4-6 and Y in
// bits 0-3; release codes only have Y, so a row is released as a whole.
void uknc_state::keyboard_scan()
{
	if (m_kbd_status & KBD_READY)
		return;

	unsigned const row = m_kbd_code & 15;
	uint8_t const keys = m_keyboard[row]->read();

	if (!BIT(m_kbd_down, row))
	{
		if (BIT(keys, m_kbd_code >> 4))
		{
			m_kbd_down |= 1 << row;
			m_kbd_data = m_kbd_code;
			m_kbd_status |= KBD_READY;
		}
	}
	else if (!keys)
	{
		m_kbd_down &= ~(1 << row);
		m_kbd_data = 0200 | row;
		m_kbd_status |= KBD_READY;
	}

	m_kbd_code = (m_kbd_code + 1) & 0177;
	update_keyboard_irq();
}


//**************************************************************************
//  TIMER
//**************************************************************************

uint32_t uknc_state::timer_clock() const
{
	return 500'000 >> BIT(m_timer_status, 1, 2);
}

uint16_t uknc_state::timer_current() const
{
	if (!(m_timer_status & TIMER_RUN))
		return m_timer_reload;

	return uint16_t(m_timer_start - m_timer->elapsed().as_ticks(timer_clock())) & 07777;
}

void uknc_state::timer_start(uint16_t count)
{
	m_timer_start = count ? count : 010000;
	m_timer->adjust(attotime::from_ticks(m_timer_start, timer_clock()));
}

TIMER_CALLBACK_MEMBER(uknc_state::timer_zero)
{
	if (m_timer_status & TIMER_ZERO)
		m_timer_status |= TIMER_OVERFLOW;
	m_timer_status |= TIMER_ZERO;
	m_timer_latch = 0;
	timer_start(m_timer_reload);
	update_timer_irq();
}

void uknc_state::update_timer_irq()
{
	set_ppu_irq(IRQ_TIMER, (m_timer_status & (TIMER_ZERO | TIMER_ZERO_IE)) == (TIMER_ZERO | TIMER_ZERO_IE));
	set_ppu_irq(IRQ_EVENT, (m_timer_status & (TIMER_EVENT | TIMER_EVENT_IE)) == (TIMER_EVENT | TIMER_EVENT_IE));
}

uint16_t uknc_state::timer_status_r()
{
	uint8_t const data = m_timer_status;
	if (!machine().side_effects_disabled())
		m_timer_status &= ~TIMER_OVERFLOW;
	return data;
}

void uknc_state::timer_status_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	if (!ACCESSING_BITS_0_7)
		return;

	static constexpr uint8_t readonly = TIMER_ZERO | TIMER_EVENT | TIMER_OVERFLOW;
	static constexpr uint8_t mode = TIMER_RUN | 0006;
	uint16_t const count = timer_current();
	bool const changed = (m_timer_status ^ data) & mode;

	m_timer_status = (m_timer_status & readonly) | (data & ~readonly & 0xff);
	if (!(m_timer_status & TIMER_RUN))
		m_timer->adjust(attotime::never);
	else if (changed)
		timer_start(count);
	update_timer_irq();
}

// the counter follows this register while stopped
void uknc_state::timer_reload_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_timer_reload);
	m_timer_reload &= 07777;
}

// frozen from reaching zero (or external event) until read
uint16_t uknc_state::timer_count_r()
{
	if (!(m_timer_status & (TIMER_ZERO | TIMER_EVENT)))
		return timer_current();

	if (!machine().side_effects_disabled())
	{
		m_timer_status &= ~(TIMER_ZERO | TIMER_EVENT);
		update_timer_irq();
	}
	return m_timer_latch;
}


//**************************************************************************
//  SYSTEM CONTROL
//**************************************************************************

// bit 0: tape input, reads as 1 when disabled by bit 2
uint16_t uknc_state::system_control_r()
{
	return m_system_control | 1;
}

// bit 1: tape output
// bit 2: tape or index input enable
// bit 3: index (1) or tape (0) input select
// bit 4: CPU HALT line
// bit 5: CPU DCLO
// bits 7-12: sound
// bit 15: CPU ACLO
void uknc_state::system_control_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_system_control);
	m_system_control &= 0137676;
}

void uknc_state::ppu_init_w(int state)
{
	if (state)
	{
		peripheral_init();
		m_cart->init_w();
	}
}

void uknc_state::peripheral_init()
{
	m_window_control = WINDOW_INIT;
	update_windows();

	m_system_control &= 0100074;

	m_rx_ready = m_rx_ie = 0;
	m_tx_ready = 3;
	m_tx_ie = 0;
	update_channel_irqs();

	m_kbd_status = 0;
	update_keyboard_irq();

	m_timer_status = 0;
	m_timer->adjust(attotime::never);
	update_timer_irq();
}


//**************************************************************************
//  VIDEO
//**************************************************************************

// Fetches the current element of the display list, returns address of line data.
//
// An element is 2 or 4 words long, the first one always has 2.  Its last two
// words are the line address and a link to the next element:
//   bit 0: toggle cursor
//   bit 1: next element has 4 words
//   bit 2: (4 words) it loads color map (1) or cursor and scale registers (0)
uint16_t uknc_state::display_list_fetch()
{
	auto const fetch = [this] () { uint16_t const data = m_plane0[m_list_address >> 1]; m_list_address += 2; return data; };

	if (BIT(m_list_type, 1))
	{
		uint16_t const word0 = fetch();
		uint16_t const word1 = fetch();
		if (BIT(m_list_type, 2))
		{
			m_color_map = word0 | (uint32_t(word1) << 16);
		}
		else
		{
			m_cursor_control = word0;
			m_scale_control = word1;
		}
	}

	uint16_t const line = fetch();
	uint16_t const link = fetch();

	if (BIT(link, 0))
		m_cursor_on = !m_cursor_on;
	m_list_type = link & 7;
	m_list_address = link & (BIT(link, 1) ? ~7 : ~3);

	return line;
}

// Y selects full or half amplitude, components can be dimmed further for a whole line
rgb_t uknc_state::color(uint8_t yrgb, uint8_t dim)
{
	auto const level = [yrgb, dim] (unsigned n) -> uint8_t
	{
		if (!BIT(yrgb, n))
			return 0;
		return (BIT(yrgb, 3) ? 0xff : 0x80) >> BIT(dim, n);
	};
	return rgb_t(level(2), level(1), level(0));
}

void uknc_state::draw_line(uint32_t *dest, uint16_t address)
{
	unsigned const shift = BIT(m_scale_control, 4, 2);
	uint8_t const dim = bitswap<3>(~m_scale_control, 0, 1, 2); // B is bit 2, R is bit 0

	rgb_t colors[8];
	for (unsigned i = 0; i < 8; i++)
		colors[i] = color(BIT(m_color_map, i * 4, 4), dim);

	rgb_t const cursor_color = color(m_cursor_control & 15, 0);
	unsigned const cursor_pos = BIT(m_cursor_control, 8, 7) >> shift;
	bool const cursor_graphic = BIT(m_cursor_control, 4);
	unsigned const cursor_pixel = BIT(m_cursor_control, 5, 3);

	for (unsigned pos = 0; pos < (80 >> shift); pos++, address++)
	{
		uint8_t const data[3] = { plane_r(0, address), plane_r(1, address), plane_r(2, address) };
		for (unsigned x = 0; x < 8; x++)
		{
			rgb_t pixel = colors[BIT(data[0], x) | (BIT(data[1], x) << 1) | (BIT(data[2], x) << 2)];
			if (m_cursor_on && (pos == cursor_pos) && (!cursor_graphic || (x == cursor_pixel)))
				pixel = cursor_color;
			for (unsigned i = 0; i < (1 << shift); i++)
				*dest++ = pixel;
		}
	}
}

TIMER_DEVICE_CALLBACK_MEMBER(uknc_state::scanline)
{
	int const y = param;

	if (y == 0)
	{
		m_list_address = DISPLAY_LIST;
		m_list_type = 0;
		m_cursor_on = false;

		if (!(m_window_control & WINDOW_EVNT_MASK))
		{
			m_subcpu->set_input_line(t11_device::CP2_LINE, ASSERT_LINE);
			m_subcpu->set_input_line(t11_device::CP2_LINE, CLEAR_LINE);
		}
	}

	rectangle const &visarea = m_screen->visible_area();
	if (y <= visarea.bottom())
	{
		uint16_t const address = display_list_fetch();
		if (y >= visarea.top())
			draw_line(&m_bitmap.pix(y), address);
	}

	keyboard_scan();
}

uint32_t uknc_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	copybitmap(bitmap, m_bitmap, 0, 0, 0, 0, cliprect);
	return 0;
}


//**************************************************************************
//  ADDRESS MAPS
//**************************************************************************

void uknc_state::uknc_mem(address_map &map)
{
	map.unmap_value_high();
	map(0x0000, 0xdfff).rw(FUNC(uknc_state::cpu_ram_r), FUNC(uknc_state::cpu_ram_w));
}

void uknc_state::uknc_sub_mem(address_map &map)
{
	map(0x0000, 0x7fff).bankrw(m_ppu_ram);
	map(0x8000, 0xffff).rw(FUNC(uknc_state::ppu_bus_error_r), FUNC(uknc_state::ppu_bus_error_w));

	map(0x8000, 0x9fff).view(m_window[0]);
	m_window[0][0](0x8000, 0x9fff).rom().region("subcpu", 0x0000);
	m_window[0][1](0x8000, 0x9fff).bankrw(m_ppu_window_ram);
	map(0xa000, 0xbfff).view(m_window[1]);
	m_window[1][0](0xa000, 0xbfff).rom().region("subcpu", 0x2000);
	m_window[1][1](0xa000, 0xbfff).rw(FUNC(uknc_state::ppu_window_r<1>), FUNC(uknc_state::ppu_window_w<1>));
	map(0xc000, 0xdfff).view(m_window[2]);
	m_window[2][0](0xc000, 0xdfff).rom().region("subcpu", 0x4000);
	m_window[2][1](0xc000, 0xdfff).rw(FUNC(uknc_state::ppu_window_r<2>), FUNC(uknc_state::ppu_window_w<2>));
	map(0xe000, 0xfdff).view(m_window[3]);
	m_window[3][0](0xe000, 0xfdff).rom().region("subcpu", 0x6000);
	m_window[3][1](0xe000, 0xfdff).rw(FUNC(uknc_state::ppu_window_r<3>), FUNC(uknc_state::ppu_window_w<3>));

	map(0177010, 0177011).rw(FUNC(uknc_state::plane_address_r), FUNC(uknc_state::plane_address_w));
	map(0177012, 0177013).rw(FUNC(uknc_state::plane0_data_r), FUNC(uknc_state::plane0_data_w));
	map(0177014, 0177015).rw(FUNC(uknc_state::plane12_data_r), FUNC(uknc_state::plane12_data_w));
	map(0177016, 0177017).rw(FUNC(uknc_state::pixel_color_r), FUNC(uknc_state::pixel_color_w));
	map(0177020, 0177023).rw(FUNC(uknc_state::background_r), FUNC(uknc_state::background_w));
	map(0177024, 0177025).rw(FUNC(uknc_state::pixels_r), FUNC(uknc_state::pixels_w));
	map(0177026, 0177027).rw(FUNC(uknc_state::plane_mask_r), FUNC(uknc_state::plane_mask_w));
	map(0177030, 0177053).rw(FUNC(uknc_state::reserved_r), FUNC(uknc_state::reserved_w));
	map(0177054, 0177055).rw(FUNC(uknc_state::window_control_r), FUNC(uknc_state::window_control_w));

	map(0177060, 0177065).rw(FUNC(uknc_state::channel_rx_data_r), FUNC(uknc_state::reserved_w));
	map(0177066, 0177067).rw(FUNC(uknc_state::channel_rx_status_r), FUNC(uknc_state::channel_rx_status_w));
	map(0177070, 0177073).rw(FUNC(uknc_state::reserved_r), FUNC(uknc_state::channel_tx_data_w));
	map(0177074, 0177075).rw(FUNC(uknc_state::reserved_r), FUNC(uknc_state::reserved_w));
	map(0177076, 0177077).rw(FUNC(uknc_state::channel_tx_status_r), FUNC(uknc_state::channel_tx_status_w));

	map(0177100, 0177103).rw("ppi", FUNC(i8255_device::read), FUNC(i8255_device::write));

	map(0177700, 0177701).rw(FUNC(uknc_state::keyboard_status_r), FUNC(uknc_state::keyboard_status_w));
	map(0177702, 0177703).rw(FUNC(uknc_state::keyboard_data_r), FUNC(uknc_state::reserved_w));
	map(0177704, 0177705).rw(FUNC(uknc_state::reserved_r), FUNC(uknc_state::reserved_w));
	map(0177710, 0177711).rw(FUNC(uknc_state::timer_status_r), FUNC(uknc_state::timer_status_w));
	map(0177712, 0177713).rw(FUNC(uknc_state::reserved_r), FUNC(uknc_state::timer_reload_w));
	map(0177714, 0177715).rw(FUNC(uknc_state::timer_count_r), FUNC(uknc_state::reserved_w));
	map(0177716, 0177717).rw(FUNC(uknc_state::system_control_r), FUNC(uknc_state::system_control_w));
}


//**************************************************************************
//  INPUT PORTS
//**************************************************************************

// letter keys are placed by their Latin legends, the Cyrillic ones are in names
static INPUT_PORTS_START( uknc )
	PORT_START("Y0")
	PORT_BIT(0xff, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_START("Y1")
	PORT_BIT(0xff, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_START("Y2")
	PORT_BIT(0xff, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_START("Y3")
	PORT_BIT(0xff, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("Y4")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("STOP") PORT_CODE(KEYCODE_PGDN)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("Y5")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad ,") PORT_CODE(KEYCODE_PLUS_PAD) PORT_CHAR(UCHAR_MAMEKEY(COMMA_PAD))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad -") PORT_CODE(KEYCODE_MINUS_PAD) PORT_CHAR(UCHAR_MAMEKEY(MINUS_PAD))
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_UNUSED)
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Shift  НР") PORT_CODE(KEYCODE_LSHIFT) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1)
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 7") PORT_CODE(KEYCODE_7_PAD) PORT_CHAR(UCHAR_MAMEKEY(7_PAD))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 8") PORT_CODE(KEYCODE_8_PAD) PORT_CHAR(UCHAR_MAMEKEY(8_PAD))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 9") PORT_CODE(KEYCODE_9_PAD) PORT_CHAR(UCHAR_MAMEKEY(9_PAD))

	PORT_START("Y6")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("AR2  АР2") PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Tab  ТАБ") PORT_CODE(KEYCODE_TAB) PORT_CHAR(0x09)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Ctrl  УПР") PORT_CODE(KEYCODE_LCONTROL) PORT_CHAR(UCHAR_SHIFT_2)
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Graph  ГРАФ") PORT_CODE(KEYCODE_LALT)
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Alphabet  АЛФ") PORT_CODE(KEYCODE_CAPSLOCK)
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 0") PORT_CODE(KEYCODE_0_PAD) PORT_CHAR(UCHAR_MAMEKEY(0_PAD))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad .") PORT_CODE(KEYCODE_DEL_PAD) PORT_CHAR(UCHAR_MAMEKEY(DEL_PAD))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad Enter") PORT_CODE(KEYCODE_ENTER_PAD) PORT_CHAR(UCHAR_MAMEKEY(ENTER_PAD))

	PORT_START("Y7")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("; +") PORT_CODE(KEYCODE_TILDE) PORT_CHAR(';') PORT_CHAR('+')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("J  Й") PORT_CODE(KEYCODE_J) PORT_CHAR('J')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F  Ф") PORT_CODE(KEYCODE_F) PORT_CHAR('F')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Q  Я") PORT_CODE(KEYCODE_Q) PORT_CHAR('Q')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Lock  ФИКС") PORT_CODE(KEYCODE_RALT)
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 1") PORT_CODE(KEYCODE_1_PAD) PORT_CHAR(UCHAR_MAMEKEY(1_PAD))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 2") PORT_CODE(KEYCODE_2_PAD) PORT_CHAR(UCHAR_MAMEKEY(2_PAD))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 3") PORT_CODE(KEYCODE_3_PAD) PORT_CHAR(UCHAR_MAMEKEY(3_PAD))

	PORT_START("Y8")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K1  K6") PORT_CODE(KEYCODE_F1) PORT_CHAR(UCHAR_MAMEKEY(F1))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("1 !") PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("C  Ц") PORT_CODE(KEYCODE_C) PORT_CHAR('C')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Y  Ы") PORT_CODE(KEYCODE_Y) PORT_CHAR('Y')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("^  Ч") PORT_CODE(KEYCODE_SLASH) PORT_CHAR('^')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 4") PORT_CODE(KEYCODE_4_PAD) PORT_CHAR(UCHAR_MAMEKEY(4_PAD))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 5") PORT_CODE(KEYCODE_5_PAD) PORT_CHAR(UCHAR_MAMEKEY(5_PAD))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad 6") PORT_CODE(KEYCODE_6_PAD) PORT_CHAR(UCHAR_MAMEKEY(6_PAD))

	PORT_START("Y9")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K2  K7") PORT_CODE(KEYCODE_F2) PORT_CHAR(UCHAR_MAMEKEY(F2))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("2 \"") PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('"')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("U  У") PORT_CODE(KEYCODE_U) PORT_CHAR('U')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("W  В") PORT_CODE(KEYCODE_W) PORT_CHAR('W')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("S  С") PORT_CODE(KEYCODE_S) PORT_CHAR('S')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Keypad +")
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Execute  ИСП") PORT_CODE(KEYCODE_F7) PORT_CHAR(UCHAR_MAMEKEY(F7))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Reset  СБРОС") PORT_CODE(KEYCODE_F9) PORT_CHAR(UCHAR_MAMEKEY(F9))

	PORT_START("Y10")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K3  K8") PORT_CODE(KEYCODE_F3) PORT_CHAR(UCHAR_MAMEKEY(F3))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("3 #") PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K  К") PORT_CODE(KEYCODE_K) PORT_CHAR('K')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("A  А") PORT_CODE(KEYCODE_A) PORT_CHAR('A')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("M  М") PORT_CODE(KEYCODE_M) PORT_CHAR('M')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Backspace  ЗБ") PORT_CODE(KEYCODE_BACKSPACE) PORT_CHAR(0x08)
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Setup  УСТ") PORT_CODE(KEYCODE_F6) PORT_CHAR(UCHAR_MAMEKEY(F6))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Help  ПОМ") PORT_CODE(KEYCODE_F8) PORT_CHAR(UCHAR_MAMEKEY(F8))

	PORT_START("Y11")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("4 ¤") PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("E  Е") PORT_CODE(KEYCODE_E) PORT_CHAR('E')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("P  П") PORT_CODE(KEYCODE_P) PORT_CHAR('P')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("I  И") PORT_CODE(KEYCODE_I) PORT_CHAR('I')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Space") PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Right") PORT_CODE(KEYCODE_RIGHT) PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Enter  ВВОД") PORT_CODE(KEYCODE_ENTER) PORT_CHAR(0x0d)
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("/ ?") PORT_CODE(KEYCODE_EQUALS) PORT_CHAR('/') PORT_CHAR('?')

	PORT_START("Y12")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K4  K9") PORT_CODE(KEYCODE_F4) PORT_CHAR(UCHAR_MAMEKEY(F4))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("5 %") PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("N  Н") PORT_CODE(KEYCODE_N) PORT_CHAR('N')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("R  Р") PORT_CODE(KEYCODE_R) PORT_CHAR('R')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("T  Т") PORT_CODE(KEYCODE_T) PORT_CHAR('T')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Down") PORT_CODE(KEYCODE_DOWN) PORT_CHAR(UCHAR_MAMEKEY(DOWN))
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Up") PORT_CODE(KEYCODE_UP) PORT_CHAR(UCHAR_MAMEKEY(UP))
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME(": *") PORT_CODE(KEYCODE_QUOTE) PORT_CHAR(':') PORT_CHAR('*')

	PORT_START("Y13")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K5  K10") PORT_CODE(KEYCODE_F5) PORT_CHAR(UCHAR_MAMEKEY(F5))
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("6 &") PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR('&')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("G  Г") PORT_CODE(KEYCODE_G) PORT_CHAR('G')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("O  О") PORT_CODE(KEYCODE_O) PORT_CHAR('O')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("X  Ь") PORT_CODE(KEYCODE_X) PORT_CHAR('X')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME(". >") PORT_CODE(KEYCODE_STOP) PORT_CHAR('.') PORT_CHAR('>')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Ъ") PORT_CODE(KEYCODE_END)
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("- =") PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('=')

	PORT_START("Y14")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("7 '") PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('\'')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("[  Ш") PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR('[')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("L  Л") PORT_CODE(KEYCODE_L) PORT_CHAR('L')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("B  Б") PORT_CODE(KEYCODE_B) PORT_CHAR('B')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Left") PORT_CODE(KEYCODE_LEFT) PORT_CHAR(UCHAR_MAMEKEY(LEFT))
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("\\  Э") PORT_CODE(KEYCODE_BACKSLASH) PORT_CHAR('\\')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("H  Х") PORT_CODE(KEYCODE_H) PORT_CHAR('H')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("0") PORT_CODE(KEYCODE_0) PORT_CHAR('0')

	PORT_START("Y15")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("8 (") PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('(')
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("]  Щ") PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']')
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("D  Д") PORT_CODE(KEYCODE_D) PORT_CHAR('D')
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("@  Ю") PORT_CODE(KEYCODE_COLON) PORT_CHAR('@')
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME(", <") PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',') PORT_CHAR('<')
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("V  Ж") PORT_CODE(KEYCODE_V) PORT_CHAR('V')
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Z  З") PORT_CODE(KEYCODE_Z) PORT_CHAR('Z')
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("9 )") PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR(')')
INPUT_PORTS_END


//**************************************************************************
//  MACHINE
//**************************************************************************

void uknc_state::machine_start()
{
	m_plane0 = make_unique_clear<uint16_t []>(0x8000);
	for (auto &plane : m_plane12)
		plane = make_unique_clear<uint8_t []>(0x10000);

	m_ppu_ram->set_base(&m_plane0[0]);
	m_ppu_window_ram->set_base(&m_plane0[0x8000 >> 1]);

	m_screen->register_screen_bitmap(m_bitmap);
	m_timer = timer_alloc(FUNC(uknc_state::timer_zero), this);

	save_pointer(NAME(m_plane0), 0x8000);
	save_pointer(NAME(m_plane12[0]), 0x10000);
	save_pointer(NAME(m_plane12[1]), 0x10000);
	save_item(NAME(m_plane_address));
	save_item(NAME(m_plane0_data));
	save_item(NAME(m_plane12_data));
	save_item(NAME(m_pixel_color));
	save_item(NAME(m_background));
	save_item(NAME(m_plane_mask));
	save_item(NAME(m_window_control));
	save_item(NAME(m_system_control));
	save_item(NAME(m_rx_data));
	save_item(NAME(m_rx_ready));
	save_item(NAME(m_rx_ie));
	save_item(NAME(m_tx_data));
	save_item(NAME(m_tx_ready));
	save_item(NAME(m_tx_ie));
	save_item(NAME(m_kbd_status));
	save_item(NAME(m_kbd_data));
	save_item(NAME(m_kbd_code));
	save_item(NAME(m_kbd_down));
	save_item(NAME(m_timer_status));
	save_item(NAME(m_timer_reload));
	save_item(NAME(m_timer_start));
	save_item(NAME(m_timer_latch));
	save_item(NAME(m_irq_state));
	save_item(NAME(m_irq_pending));
	save_item(NAME(m_list_address));
	save_item(NAME(m_list_type));
	save_item(NAME(m_cursor_control));
	save_item(NAME(m_scale_control));
	save_item(NAME(m_color_map));
	save_item(NAME(m_cursor_on));
	save_item(NAME(m_bitmap));

	// the PPU fetches its start vector through window 3
	m_window_control = WINDOW_INIT;
	update_windows();
}

void uknc_state::machine_reset()
{
	m_system_control = 0;
	m_kbd_down = 0;
	m_kbd_code = 0;
	peripheral_init();
}

void uknc_state::uknc(machine_config &config)
{
	/* basic machine hardware */
	K1801VM2(config, m_maincpu, XTAL(16'000'000)/4); // external clock is /2 + internal divider /2
	m_maincpu->set_initial_mode(0x8000);
	m_maincpu->set_addrmap(AS_PROGRAM, &uknc_state::uknc_mem);
	m_maincpu->set_disable();

	QBUS(config, m_qbus, 0);
	m_qbus->set_space(m_maincpu, AS_PROGRAM);
	m_qbus->birq4().set_inputline(m_maincpu, t11_device::VEC_LINE);
	QBUS_SLOT(config, "qbus" ":1", qbus_cards, nullptr);

	K1801VM2(config, m_subcpu, XTAL(12'500'000)/4);
	m_subcpu->set_addrmap(AS_PROGRAM, &uknc_state::uknc_sub_mem);
	m_subcpu->set_initial_mode(0160000);
	m_subcpu->in_iack().set(FUNC(uknc_state::ppu_iack_r));
	m_subcpu->out_reset().set(FUNC(uknc_state::ppu_init_w));

	QBUS(config, m_cart, 0);
	m_cart->set_space(m_subcpu, AS_PROGRAM);
	QBUS_SLOT(config, "cart" ":1", qbus_cards, "mz");
	QBUS_SLOT(config, "cart" ":2", qbus_cards, nullptr);

	I8255(config, "ppi"); // KR580VV55A, printer port

	CASSETTE(config, m_cassette);
	m_cassette->set_default_state(CASSETTE_STOPPED | CASSETTE_MOTOR_ENABLED | CASSETTE_SPEAKER_ENABLED);

	/* video hardware */
	SCREEN(config, m_screen);
	m_screen->set_raw(XTAL(12'500'000), 800, 0, 640, 312, 19, 19 + 288);
	m_screen->set_screen_update(FUNC(uknc_state::screen_update));

	TIMER(config, "scantimer").configure_scanline(FUNC(uknc_state::scanline), "screen", 0, 1);
}

/* ROM definition */
ROM_START( uknc )
	ROM_REGION16_LE(0100000, "subcpu", ROMREGION_ERASE00)
	ROM_LOAD("uknc.rom", 0x0000, 0x8000, CRC(a1536994) SHA1(b3c7c678c41ffa9b37f654fbf20fef7d19e6407b))
ROM_END

} // anonymous namespace


/* Driver */

/*    YEAR  NAME  PARENT  COMPAT  MACHINE  INPUT  STATE       INIT        COMPANY             FULLNAME  FLAGS */
COMP( 1987, uknc, 0,      0,      uknc,    uknc,  uknc_state, empty_init, "Elektronika", "UKNC / MS-0511",   MACHINE_NOT_WORKING | MACHINE_NO_SOUND | MACHINE_SUPPORTS_SAVE )
