// license:BSD-3-Clause
// copyright-holders:David Haywood
/******************************************************************************

handhelds using Sonix SNC7320 series SoCs
(these may be split up later)

********************************************************************************

tamapix main SoC is marked

SONIX
SN73231M1N-000
215EATB1e^^e3  (^^ are some kind of graphic)

Dual-core ARM Cortex-M3 SoC (Sonix SNC7320 series)

Other sources mention that the Tamagotchi Pix uses a GeneralPlus GP32 (ARM)
series CPU, apparently the GP32 was only used for the first production run.

device has a camera

Boot process

The boot ROM inside the SoC (not dumped) reads the load table at the start of
the SPI flash ("SNC7320A" magic), copies the user code it describes (64KB at
flash offset 0x1000 for tamapix) to PRAM at address 0 and runs it.  This is
simulated here.  That code is FreeRTOS plus a boot loader, which copies 1MB
from flash offset 0x11000 to RAM at 0x30700000 and remaps it to 0x10000000.

Table format: https://github.com/GMMan/snc73xx-firmware-encryption

Memory map and hardware as used by the tamapix firmware:

00000000  PRAM
08000000  boot ROM (two functions are called: flash ID at 0x0800603c, and one
          used by the error handler at 0x08001490)
10000000  remapped RAM (control at 0x4002f000)
18000000  RAM
20000000  RAM
30000000  PSRAM, 8MB
40000000  8 timers, 0x1000 apart
40008000  watchdog (probably)
40011000  I2C (PCF8563 compatible clock at address 0x51)
40018000  GPIO ports, 0x1000 apart; the three buttons are bits 0-2 of port 2
40022000  SPI flash controller
4003a000  ADC, interrupt 9 (battery level)
40040000  PSRAM controller (probably)
40050000  graphics unit, frame interrupt is interrupt 4
400500c0  LCD interface (ST7735, 128x128)
45000000  system control
60000000  SPI flash

Status: FreeRTOS and the application start, the LCD is initialised and the
application reaches its frame loop.  Only the sprites of the graphics unit are
drawn, from what has been worked out so far.  The ADC always reports a charged
battery.  The buttons work.  There are no timers, flash programming or sound.  Other registers return
the last value written (enable VERBOSE to log the accesses).

*******************************************************************************/

#include "emu.h"

#include "cpu/cortexm/cortexm3.h"
#include "video/st7735_lcdc.h"

#include "bus/generic/slot.h"
#include "bus/generic/carts.h"

#include "screen.h"
#include "softlist_dev.h"
#include "speaker.h"


#include <map>

#define VERBOSE (0)
#include "logmacro.h"

namespace {

class tamagotchi_pix_state : public driver_device
{
public:
	tamagotchi_pix_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_screen(*this, "screen")
		, m_lcdc(*this, "lcdc")
		, m_buttons(*this, "BUTTONS")
		, m_power(*this, "POWER")
		, m_flash(*this, "maincpu")
		, m_pram(*this, "pram")
		, m_bootrom(*this, "bootrom", 0x10000, ENDIANNESS_LITTLE)
		, m_sysram(*this, "sysram")
		, m_overlay(*this, "overlay")
	{ }

	void tamapix(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	required_device<cortexm3_device> m_maincpu;
	required_device<screen_device> m_screen;
	required_device<st7735_lcdc_device> m_lcdc;
	required_ioport m_buttons;
	required_ioport m_power;
	required_region_ptr<u32> m_flash;
	required_shared_ptr<u32> m_pram;
	memory_share_creator<u32> m_bootrom;
	required_shared_ptr<u32> m_sysram;
	memory_bank_creator m_overlay;

	std::map<u32, u32> m_periph;
	u32 m_remap_base;
	u32 m_remap_control;

	u32 m_i2c_ctrl;
	u8 m_i2c_event;
	u8 m_i2c_data;
	u8 m_i2c_phase;
	u8 m_rtc_address;
	u8 m_rtc_regs[16];

	u32 m_lcd_regs[6];

	uint32_t screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);
	void draw_sprites(bitmap_rgb32 &bitmap, const rectangle &cliprect);
	u16 gfx_reg16(u32 address) const;

	void mem_map(address_map &map) ATTR_COLD;

	u32 periph_r(u32 address, u32 mem_mask);
	void periph_w(u32 address, u32 data, u32 mem_mask);
	void remap_w(offs_t offset, u32 data, u32 mem_mask);
	void update_overlay();
	void flash_command();
	void vblank(int state);

	u32 i2c_r(offs_t offset);
	void i2c_w(offs_t offset, u32 data, u32 mem_mask);
	void rtc_latch_time();

	u32 lcd_r(offs_t offset);
	void lcd_w(offs_t offset, u32 data, u32 mem_mask);
	void lcd_send(u32 value);
};

class precur2w_state : public tamagotchi_pix_state
{
public:
	precur2w_state(const machine_config &mconfig, device_type type, const char *tag)
		: tamagotchi_pix_state(mconfig, type, tag)
		, m_cart(*this, "cartslot")
	{ }

	void precur2w(machine_config &config) ATTR_COLD;

protected:

private:
	required_device<generic_slot_device> m_cart;

	DECLARE_DEVICE_IMAGE_LOAD_MEMBER(cart_load) ATTR_COLD;
};

uint32_t tamagotchi_pix_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	// once the graphics unit has been set up, assume its output goes to the panel
	if (!gfx_reg16(0x40050000))
		return m_lcdc->render_to_bitmap(screen, bitmap, cliprect);

	bitmap.fill(rgb_t::black(), cliprect);
	draw_sprites(bitmap, cliprect);
	return 0;
}

// the graphics unit registers and tables are only kept in the generic storage
u16 tamagotchi_pix_state::gfx_reg16(u32 address) const
{
	auto const found = m_periph.find(address & ~u32(3));
	return (found != m_periph.end()) ? u16(found->second >> (BIT(address, 1) * 16)) : 0;
}

/*
  Sprite list at 0x40056800, 384 entries of four 16-bit words, later entries on
  top:
   0  tile number
   1  bits 0-9: X of the centre relative to the centre of the screen
   2  bits 0-9: Y of the same, upwards; bits 10-12: width; bits 13-15: height
      (8 << n pixels)
   3  bits 0-1: depth (0: 2bpp, 1: 4bpp, 2: assumed 8bpp)
      bits 2-3: assumed X and Y flip
      bits 8-11: palette (16 colours each, xRGB 1555 at 0x40054800)
      bit 15: enable
  Tile data starts at the address in 0x4005004c, the tile number counts in
  units of the sprite's own size.  Palette entries with bit 15 set are taken to
  be transparent.  Rotation and scaling (matrices at 0x40057000), background
  layers and the other attribute bits aren't emulated.
*/
void tamagotchi_pix_state::draw_sprites(bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	address_space &space = m_maincpu->space(AS_PROGRAM);
	u32 const base = gfx_reg16(0x4005004c) | (u32(gfx_reg16(0x4005004e)) << 16);
	int const centre_x = (cliprect.left() + cliprect.right() + 1) / 2;
	int const centre_y = (cliprect.top() + cliprect.bottom() + 1) / 2;

	for (unsigned entry = 0; entry < 384; entry++)
	{
		u32 const address = 0x40056800 + (entry * 8);
		u16 const attr = gfx_reg16(address + 6);
		if (!BIT(attr, 15))
			continue;

		u16 const tile = gfx_reg16(address);
		u16 const xword = gfx_reg16(address + 2);
		u16 const yword = gfx_reg16(address + 4);
		unsigned const depth = BIT(attr, 0, 2);
		unsigned const bpp = 2 << depth;
		int const width = 8 << BIT(yword, 10, 3);
		int const height = 8 << BIT(yword, 13, 3);
		if (depth > 2 || width > 256 || height > 256)
			continue;

		int const left = centre_x + util::sext(xword, 10) - (width / 2);
		int const top = centre_y - util::sext(yword, 10) - (height / 2);
		unsigned const pitch = width * bpp / 8;
		u32 const data = base + (u32(tile) * pitch * height);
		u32 const palette = 0x40054800 + (BIT(attr, 8, 4) * 32);

		// rows of 16 bits are packed with the first one in the upper half of
		// each 32 bit word
		u32 const swap = (pitch == 2) ? 2 : 0;

		for (int y = 0; y < height; y++)
		{
			int const dy = top + y;
			if (dy < cliprect.top() || dy > cliprect.bottom())
				continue;
			int const sy = BIT(attr, 3) ? (height - 1 - y) : y;
			for (int x = 0; x < width; x++)
			{
				int const dx = left + x;
				if (dx < cliprect.left() || dx > cliprect.right())
					continue;
				int const sx = BIT(attr, 2) ? (width - 1 - x) : x;
				unsigned const bit = sx * bpp;
				u32 const offset = (sy * pitch) + (bit / 8);
				u8 const pen = (space.read_byte(data + (offset ^ swap)) >> (bit & 7)) & make_bitmask<unsigned>(bpp);
				u16 const colour = gfx_reg16(palette + (pen * 2));
				if (!BIT(colour, 15))
					bitmap.pix(dy, dx) = rgb_t(pal5bit(colour >> 10), pal5bit(colour >> 5), pal5bit(colour));
			}
		}
	}
}

u32 tamagotchi_pix_state::periph_r(u32 address, u32 mem_mask)
{
	auto const found = m_periph.find(address);
	u32 data = (found != m_periph.end()) ? found->second : 0;

	// clock source selection: bits 0-2 are the request, bits 4-6 the current source
	if (address == 0x4500000c)
		data = (data & ~u32(0x70)) | ((data & 7) << 4);

	// PSRAM controller (probably): report calibration as complete
	if (address == 0x40040018 && BIT(data, 16))
		data |= 0x03000000;
	if (address == 0x400400e0)
		data |= 0x00000002;
	if (address == 0x40040000 && BIT(data, 16))
		data |= 0x00020000;
	// answer read back from the PSRAM, the firmware expects 0x80
	if (address == 0x400400ec && (data & 0xfff) == 0x440)
		data |= 0x80000000;
	// ADC result in bits 6-15.  The only input known to be used is the battery
	// voltage, which the firmware takes to be raw / 1024 * 3.3V and considers
	// low below 2.0V, so report about 2.5V.
	if (address == 0x4003a008)
		data = 0x300 << 6;
	// GPIO port 2, bits 0-2: the three buttons
	if (address == 0x4001a000)
		data = (data & ~u32(7)) | m_buttons->read();
	// bit 15: the power button, active low
	if (address == 0x45000300)
		data = (data & ~u32(0x8000)) | m_power->read();

	if (!machine().side_effects_disabled())
		LOG("%s: read %08x (%08x) = %08x\n", machine().describe_context(), address, mem_mask, data);
	return data;
}

void tamagotchi_pix_state::periph_w(u32 address, u32 data, u32 mem_mask)
{
	LOG("%s: write %08x (%08x) = %08x\n", machine().describe_context(), address, mem_mask, data);
	// frame interrupt status, write 1 to clear
	if (address == 0x400500b4)
	{
		if (BIT(data & mem_mask, 1))
		{
			m_periph[address] &= ~u32(2);
			m_maincpu->set_input_line(4, CLEAR_LINE);
		}
		return;
	}

	COMBINE_DATA(&m_periph[address]);

	// 0x40000000-0x40007000: timers, the counter reset bit clears itself
	if (address < 0x40008000 && !(address & 0xfff))
		m_periph[address] &= ~u32(2);

	if (address == 0x40022004)
		flash_command();

	// start bit of a transfer to an unknown device, completes immediately
	if (address == 0x40050054)
		m_periph[address] &= ~u32(0x8000);
}

/*
  SPI flash controller at 0x40022000.  The command bits of the register at +4
  clear themselves when the command is done:
   bits 8, 9, 10  erase 64KB, 32KB or 4KB; the address, in 16 bit words from
                  0x60000000, is in +8 (upper half) and +12 (lower half)
   bit 11         write the status register
   bit 14         read the status register into +0x14
  Bit 1 is a busy flag.  Page programming isn't emulated yet, and the erased
  state isn't saved.
*/
void tamagotchi_pix_state::flash_command()
{
	u32 &command = m_periph[0x40022004];
	for (auto const &[bit, size] : { std::pair<unsigned, u32>(8, 0x10000), std::pair<unsigned, u32>(9, 0x8000), std::pair<unsigned, u32>(10, 0x1000) })
	{
		if (BIT(command, bit))
		{
			u32 const address = (((m_periph[0x40022008] << 16) | (m_periph[0x4002200c] & 0xffff)) << 1) & (m_flash.bytes() - 1) & ~(size - 1);
			LOG("%s: flash erase %06x-%06x\n", machine().describe_context(), address, address + size - 1);
			std::fill_n(&m_flash[address / 4], size / 4, 0xffffffff);
		}
	}
	if (BIT(command, 14))
		m_periph[0x40022014] = 0; // ready, not protected
	command &= ~u32(0x4f02);
}

// 0x4002f000: bit 1 enables the remapping of RAM to 0x10000000, 0x4002f004: RAM address
void tamagotchi_pix_state::remap_w(offs_t offset, u32 data, u32 mem_mask)
{
	if (offset)
		COMBINE_DATA(&m_remap_base);
	else
		COMBINE_DATA(&m_remap_control);
	update_overlay();
}

void tamagotchi_pix_state::update_overlay()
{
	u32 offset = 0;
	if (BIT(m_remap_control, 1) && m_remap_base >= 0x30000000 && m_remap_base <= 0x30700000)
		offset = m_remap_base - 0x30000000;
	m_overlay->set_base(reinterpret_cast<u8 *>(m_sysram.target()) + offset);
}

// I2C controller: 0 = control, 1 = status, 2 = write data, 3 = read data
// The only device addressed is at 0x51, a PCF8563 compatible clock.
enum : u8 { I2C_IDLE, I2C_ADDRESS, I2C_REGISTER, I2C_WRITE, I2C_READ };

void tamagotchi_pix_state::rtc_latch_time()
{
	system_time time;
	machine().current_datetime(time);
	auto const bcd = [] (int value) { return u8(((value / 10) << 4) | (value % 10)); };

	m_rtc_regs[2] = bcd(time.local_time.second);
	m_rtc_regs[3] = bcd(time.local_time.minute);
	m_rtc_regs[4] = bcd(time.local_time.hour);
	m_rtc_regs[5] = bcd(time.local_time.mday);
	m_rtc_regs[6] = time.local_time.weekday;
	m_rtc_regs[7] = bcd(time.local_time.month + 1);
	m_rtc_regs[8] = bcd(time.local_time.year % 100);
}

u32 tamagotchi_pix_state::i2c_r(offs_t offset)
{
	switch (offset)
	{
	case 0: return m_i2c_ctrl;
	case 1: return 0x30 | m_i2c_event; // bits 4-5: bus lines high
	case 3: return m_i2c_data;
	default: return 0;
	}
}

void tamagotchi_pix_state::i2c_w(offs_t offset, u32 data, u32 mem_mask)
{
	// events: bit 0 = byte received, bit 1 = acknowledged, bit 2 = not acknowledged
	if (offset == 0)
	{
		COMBINE_DATA(&m_i2c_ctrl);
		if (m_i2c_ctrl & 0x20) // start
		{
			m_i2c_phase = I2C_ADDRESS;
			m_i2c_event = 0;
		}
		if (m_i2c_ctrl & 0x06) // receive a byte (bit 2: acknowledge, bit 1: don't)
		{
			m_i2c_data = (m_i2c_phase == I2C_READ) ? m_rtc_regs[m_rtc_address++ & 0x0f] : 0xff;
			m_i2c_event = 0x01;
		}
		if (m_i2c_ctrl & 0x10) // stop
		{
			m_i2c_phase = I2C_IDLE;
			m_i2c_event = 0;
		}
		m_i2c_ctrl &= ~u32(0x36); // the command bits clear themselves
	}
	else if (offset == 2)
	{
		m_i2c_event = 0x02;
		switch (m_i2c_phase)
		{
		case I2C_ADDRESS:
			if ((u8(data) >> 1) != 0x51)
			{
				m_i2c_phase = I2C_IDLE;
				m_i2c_event = 0x04;
			}
			else if (BIT(data, 0))
			{
				rtc_latch_time();
				m_i2c_phase = I2C_READ;
			}
			else
				m_i2c_phase = I2C_REGISTER;
			break;

		case I2C_REGISTER:
			m_rtc_address = data & 0x0f;
			m_i2c_phase = I2C_WRITE;
			break;

		case I2C_WRITE:
			// the time registers are overwritten by the host time on the next read
			m_rtc_regs[m_rtc_address++ & 0x0f] = data;
			break;

		default:
			m_i2c_event = 0x04;
			break;
		}
	}
}

// LCD interface at 0x400500c0
// 0 = control: bit 0 start, bit 1 data (not command), bit 2 write,
//              bits 3-4 item size (0: 8 bits, 1: 16 bits, 3: 24 bits)
// 2 = value for a single transfer, 3 = address of a block,
// 4 = bit 0 starts the block transfer, 5 = number of items in the block
void tamagotchi_pix_state::lcd_send(u32 value)
{
	if (!BIT(m_lcd_regs[0], 1))
		m_lcdc->lcdc_command_w(value);
	else
	{
		unsigned const size = BIT(m_lcd_regs[0], 3, 2);
		if (size == 3)
			m_lcdc->lcdc_data_w(value >> 16);
		if (size)
			m_lcdc->lcdc_data_w(value >> 8);
		m_lcdc->lcdc_data_w(value);
	}
}

u32 tamagotchi_pix_state::lcd_r(offs_t offset)
{
	return m_lcd_regs[offset];
}

void tamagotchi_pix_state::lcd_w(offs_t offset, u32 data, u32 mem_mask)
{
	COMBINE_DATA(&m_lcd_regs[offset]);

	if (offset == 0 && BIT(m_lcd_regs[0], 0))
	{
		if (BIT(m_lcd_regs[0], 2))
			lcd_send(m_lcd_regs[2]);
		else
			m_lcd_regs[2] = 0; // reading from the panel isn't supported
		m_lcd_regs[0] &= ~u32(1); // transfers complete immediately
	}
	else if (offset == 4 && BIT(m_lcd_regs[4], 0))
	{
		if (BIT(m_lcd_regs[0], 2))
		{
			address_space &space = m_maincpu->space(AS_PROGRAM);
			bool const words = BIT(m_lcd_regs[0], 3, 2) != 0;
			u32 address = m_lcd_regs[3];
			for (u32 i = 0; i < m_lcd_regs[5]; i++)
			{
				lcd_send(words ? space.read_word(address) : space.read_byte(address));
				address += words ? 2 : 1;
			}
		}
		m_lcd_regs[4] &= ~u32(1);
	}
}

// frame interrupt of the graphics unit: 0x400500b0 bit 1 enables it, 0x400500b4
// bit 1 is the status
void tamagotchi_pix_state::vblank(int state)
{
	// the ADC converts continuously once started (bit 0 of 0x4003a004), the
	// real conversion rate is unknown
	if (state && BIT(m_periph[0x4003a004], 0))
	{
		m_maincpu->set_input_line(9, ASSERT_LINE);
		m_maincpu->set_input_line(9, CLEAR_LINE);
	}

	if (state && BIT(m_periph[0x400500b0], 1))
	{
		m_periph[0x400500b4] |= 2;
		m_maincpu->set_input_line(4, ASSERT_LINE);
	}
}

void tamagotchi_pix_state::mem_map(address_map &map)
{
	map(0x00000000, 0x0000ffff).ram().share(m_pram);
	map(0x08000000, 0x0800ffff).rom().share("bootrom");
	map(0x10000000, 0x100fffff).bankrw(m_overlay);
	map(0x18000000, 0x1803ffff).ram();
	map(0x20000000, 0x2000ffff).ram(); // size unknown
	map(0x30000000, 0x307fffff).ram().share(m_sysram);
	map(0x60000000, 0x607fffff).rom().region("maincpu", 0); // SPI flash

	// unknown peripherals
	map(0x40000000, 0x400fffff).lrw32(
			NAME([this] (offs_t offset, u32 mem_mask) { return periph_r(0x40000000 + (offset << 2), mem_mask); }),
			NAME([this] (offs_t offset, u32 data, u32 mem_mask) { periph_w(0x40000000 + (offset << 2), data, mem_mask); }));
	map(0x40011000, 0x4001100f).rw(FUNC(tamagotchi_pix_state::i2c_r), FUNC(tamagotchi_pix_state::i2c_w));
	map(0x400500c0, 0x400500d7).rw(FUNC(tamagotchi_pix_state::lcd_r), FUNC(tamagotchi_pix_state::lcd_w));
	map(0x4002f000, 0x4002f007).w(FUNC(tamagotchi_pix_state::remap_w));
	map(0x45000000, 0x45ffffff).lrw32(
			NAME([this] (offs_t offset, u32 mem_mask) { return periph_r(0x45000000 + (offset << 2), mem_mask); }),
			NAME([this] (offs_t offset, u32 data, u32 mem_mask) { periph_w(0x45000000 + (offset << 2), data, mem_mask); }));
	map(0x50000000, 0x500fffff).lrw32(
			NAME([this] (offs_t offset, u32 mem_mask) { return periph_r(0x50000000 + (offset << 2), mem_mask); }),
			NAME([this] (offs_t offset, u32 data, u32 mem_mask) { periph_w(0x50000000 + (offset << 2), data, mem_mask); }));
}

void tamagotchi_pix_state::machine_start()
{
	// The internal ROM isn't dumped.  Stand-ins are provided for the functions
	// the firmware calls; anything else in there is an undefined instruction.
	std::fill_n(&m_bootrom[0], m_bootrom.length(), 0xde00de00);

	// 0x0800603c: returns the SPI flash ID (the value is a guess, the caller
	// only rejects 0x000000 and 0xffffff)
	m_bootrom[0x603c / 4] = 0x47704800; // ldr r0,[pc,#0]; bx lr
	m_bootrom[0x6040 / 4] = 0x00c84017;

	// 0x08001490: used by the error handler, report failure
	m_bootrom[0x1490 / 4] = 0x47702001; // movs r0,#1; bx lr

	m_remap_base = m_remap_control = 0;
	save_item(NAME(m_remap_base));
	save_item(NAME(m_remap_control));
	save_item(NAME(m_i2c_ctrl));
	save_item(NAME(m_i2c_event));
	save_item(NAME(m_i2c_data));
	save_item(NAME(m_i2c_phase));
	save_item(NAME(m_rtc_address));
	save_item(NAME(m_rtc_regs));
	save_item(NAME(m_lcd_regs));
	std::fill(std::begin(m_rtc_regs), std::end(m_rtc_regs), 0);
	machine().save().register_postload(save_prepost_delegate(FUNC(tamagotchi_pix_state::update_overlay), this));
}

// simulate the internal boot ROM
void tamagotchi_pix_state::machine_reset()
{
	m_periph.clear();
	std::fill(std::begin(m_lcd_regs), std::end(m_lcd_regs), 0);
	m_i2c_ctrl = 0;
	m_i2c_event = m_i2c_data = m_rtc_address = 0;
	m_i2c_phase = I2C_IDLE;
	// guess: the startup code only loads the application if 0x45000000 or
	// 0x4500000c is non-zero (meaning unknown)
	m_periph[0x45000000] = 1;
	m_remap_base = m_remap_control = 0;
	update_overlay();

	std::fill_n(m_pram.target(), m_pram.length(), 0);

	auto const flash32 = [this] (u32 offset) { return m_flash[offset >> 2]; };
	u32 const source = flash32(0x10) - 0x60000000;
	u32 const length = flash32(0x14);
	if (flash32(0) == 0x37434e53 && flash32(4) == 0x41303233 && length <= m_pram.bytes() && source <= m_flash.bytes() - length && !(source & 3))
	{
		for (u32 i = 0; i < length / 4; i++)
			m_pram[i] = flash32(source + i * 4);
	}
	else
	{
		logerror("no supported load table in flash\n");
	}

	// the CPU has to fetch its vectors after the code is in place
	m_maincpu->reset();
}

static INPUT_PORTS_START( tamapix )
	PORT_START("BUTTONS")
	PORT_BIT( 0x00000001, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_NAME("A")
	PORT_BIT( 0x00000002, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_NAME("B")
	PORT_BIT( 0x00000004, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_NAME("C")

	PORT_START("POWER")
	PORT_BIT( 0x00008000, IP_ACTIVE_LOW, IPT_OTHER ) PORT_NAME("Power") PORT_CODE(KEYCODE_P)
INPUT_PORTS_END

void tamagotchi_pix_state::tamapix(machine_config &config)
{
	CORTEXM3(config, m_maincpu, 96'000'000); // the clock selected by the firmware
	m_maincpu->set_addrmap(AS_PROGRAM, &tamagotchi_pix_state::mem_map);

	SCREEN(config, m_screen).set_lcd();
	m_screen->set_refresh_hz(60);
	m_screen->set_size(132, 132);
	m_screen->set_visarea(2, 2+128-1, 1, 1+128-1); // the window the firmware sets up
	m_screen->set_screen_update(FUNC(tamagotchi_pix_state::screen_update));
	m_screen->screen_vblank().set(FUNC(tamagotchi_pix_state::vblank));

	ST7735(config, m_lcdc);

	SPEAKER(config, "mono").front_center();
}

DEVICE_IMAGE_LOAD_MEMBER(precur2w_state::cart_load)
{
	uint32_t const size = m_cart->common_get_size("rom");

	m_cart->rom_alloc(size, GENERIC_ROM16_WIDTH, ENDIANNESS_LITTLE);
	m_cart->common_load_rom(m_cart->get_rom_base(), size, "rom");

	return std::make_pair(std::error_condition(), std::string());
}

// Sonix SNC73231 (Dual-Core ARM SoC) + SNAUD01 (audio)
void precur2w_state::precur2w(machine_config &config)
{
	tamapix(config);

	GENERIC_CARTSLOT(config, m_cart, generic_plain_slot, "precur2w_cart");
	m_cart->set_width(GENERIC_ROM16_WIDTH);
	m_cart->set_device_load(FUNC(precur2w_state::cart_load));
	SOFTWARE_LIST(config, "cart_list").set_original("precur2w_cart");
}

ROM_START( tamapix )
	ROM_REGION( 0x800000, "maincpu", ROMREGION_ERASEFF )
	// this is an SPI ROM so there's an internal bootstrap at least
	ROM_LOAD( "25q64.u5", 0x000000, 0x800000, CRC(559d0cc8) SHA1(bd5510a38cd4b293bc89bced99718d2998c5b893) )
ROM_END

ROM_START( precur2w )
	// this is an SPI ROM so there's an internal bootstrap at least
	ROM_REGION( 0x800000, "maincpu", ROMREGION_ERASEFF )
	ROM_LOAD( "by25q64ess.bin", 0x000000, 0x800000, CRC(35351cd0) SHA1(0b07a613c3e9b638e531ba668d72ebefd459d0d4) )
ROM_END

ROM_START( rotom800 )
	// this is a NAND ROM so there's an internal bootstrap at least
	ROM_REGION( 0x10800000, "maincpu", ROMREGION_ERASEFF ) // SNC7320A header in ROM
	ROM_LOAD( "mx35lf2ge4ad.u1", 0x000000, 0x10800000, CRC(b0ad2e03) SHA1(ec2d5254b2a3e183389bcf1cbb50ceb08f9c7cd3) )
ROM_END

} // anonymous namespace

CONS( 2020, tamapix,       0,              0,      tamapix,  tamapix, tamagotchi_pix_state, empty_init, "Bandai", "Tamagotchi Pix", MACHINE_NO_SOUND | MACHINE_NOT_WORKING )

// デリシャスパーティ プリキュア ハートキュアウォッチ＆ハートフルーツペンダントカバースペシャルセット
// "Muscat A 2022 01 15" on PCB
CONS( 2022, precur2w,      0,              0,      precur2w, tamapix, precur2w_state,       empty_init, "Bandai", "Delicious Party PreCure Heart Cure Watch & Heart Fruit Pendant Cover Special Set (Japan)", MACHINE_NO_SOUND | MACHINE_NOT_WORKING )

// キミもポケモン博士！ スマホロトムPad
CONS( 2022, rotom800,      0,              0,      precur2w, tamapix, precur2w_state,       empty_init, "Bandai", "Kimi mo Pokemon Hakase! Rotom Pad (Japan)", MACHINE_NO_SOUND | MACHINE_NOT_WORKING )

// わんだふるぷりきゅあ！　どうぶつおせわがた～っぷり　あつめておせわしよ　キラニコトランク
// Wonderful Precure! Dōbutsu Osewa ga Ta~ppuri Atsumete Osewa Shiyo♥ Kiraniko Trunk (c)2024 Bandai
