// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI Impact (MGRAS) graphics, Octane version (SI)

    - HQ4 host interface and command processor, with page table based DMA
    - GE11 geometry engine
    - RE4 and PP1 raster engine and pixel processors
    - VC3 video controller (timing, cursor and window identifiers)
    - XMAP9 pixel formats, CMAP colour maps and a RAMDAC

    There is no public documentation; register names and functions come from
    the OpenBSD impact driver and from the code of the IP30 PROM, and of the
    IRIX 6.4 kernel and X server.

    TODO:
    - the microcode of the geometry engine can be loaded and read back, but does
      not run: the commands of OpenGL and IRIS GL are interpreted directly, see
      impact_ge.cpp
    - texture memory (SSI and MXI boards); without it the library applies the
      textures in software
    - OpenGL pixel transfers
    - only one display timing (1280x1024 at 60Hz)
    - line patterns have not been verified

**********************************************************************/

#include "emu.h"
#include "impact.h"

#include "impact_ge.h"

#include "sgi_nic.h"

#include "screen.h"

#include <bit>

#define LOG_REG     (1U << 1)
#define LOG_FIFO    (1U << 2)
#define LOG_VC3     (1U << 3)
#define LOG_XMAP    (1U << 4)
#define LOG_DRAW    (1U << 5)
#define LOG_UNKNOWN (1U << 6)
#define LOG_INT     (1U << 7)

#define VERBOSE (0)
#include "logmacro.h"

namespace {

class sgi_impact_device : public device_t, public device_xtalk_interface
{
public:
	sgi_impact_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	virtual void xtalk_install(address_space &space, offs_t base) override ATTR_COLD;

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;

private:
	static constexpr unsigned FB_WIDTH = 2048;
	static constexpr unsigned FB_HEIGHT = 2048;

	enum re_reg : unsigned
	{
		RE_IR2          = 0x13,
		RE_LINEXYSTART  = 0x40,
		RE_LINEXYEND    = 0x41,
		RE_IR           = 0x45,
		RE_BLOCKXYSTART = 0x46,
		RE_BLOCKXYEND   = 0x47,
		RE_PACKEDCOLOR  = 0x5b,
		RE_SHADE_R      = 0x5c,
		RE_SHADE_G      = 0x5d,
		RE_SHADE_B      = 0x5e,
		RE_LINEPATTERN  = 0x6f, // not verified
		RE_CHAR_H       = 0x70,
		RE_CHAR_L       = 0x71,
		RE_FILLMODE     = 0x110,
		RE_CONFIG       = 0x112,
		RE_XYWIN        = 0x115,
		RE_BKGRD_RG     = 0x140,
		RE_BKGRD_BA     = 0x141,
		RE_SCISSOR_X    = 0x147,
		RE_SCISSOR_Y    = 0x148,
		RE_SCISSOR_MODE = 0x14f,
		RE_XFRSIZE      = 0x153,
		RE_STATUS       = 0x15e,
		RE_XFRMODE      = 0x159,
		RE_XFRCONTROL   = 0x102,
		RE_PP1FILLMODE  = 0x161,
		RE_COLORMASKMSBS = 0x162,
		RE_COLORMASKLSBSA = 0x163,
		RE_COLORMASKLSBSB = 0x164,
		RE_DRBPOINTERS  = 0x16d,
		RE_FASTFILL_R   = 0x176,
		RE_FASTFILL_G   = 0x177,
		RE_FASTFILL_B   = 0x178,
	};

	static constexpr unsigned CONTEXT_WORDS = 63;
	static constexpr unsigned GE_RAM_SIZE = 0x1000;

	enum interrupt_mask : u32
	{
		INT_SWAP    = 0x0000'0400,
		INT_SAVE    = 0x0008'0000,
		INT_RESTORE = 0x1000'0000,
	};

	struct fifo
	{
		u32 header;
		u32 target; // command that a data block belongs to
		u32 count;
		u32 data[64];
		u32 block[3]; // entry of a register list
	};

	void map(address_map &map) ATTR_COLD;

	u32 widget_r(offs_t offset);
	void widget_w(offs_t offset, u32 data, u32 mem_mask);
	u32 hq_r(offs_t offset);
	void hq_w(offs_t offset, u32 data, u32 mem_mask);
	u32 status_r(offs_t offset);
	void status_w(offs_t offset, u32 data);
	u32 re_r(offs_t offset);
	u32 hq_ucode_r(offs_t offset) { return m_hq_ucode[offset]; }
	void hq_ucode_w(offs_t offset, u32 data, u32 mem_mask) { COMBINE_DATA(&m_hq_ucode[offset]); }
	void ge_w(offs_t offset, u32 data);
	u32 ge_r(offs_t offset);
	u32 reg_r(offs_t offset, u32 mem_mask);
	void reg_w(offs_t offset, u32 data, u32 mem_mask);

	template <unsigned Port> void cfifo_w(offs_t offset, u64 data, u64 mem_mask);
	void context_w(u32 data);
	void restore_w(offs_t offset, u64 data, u64 mem_mask);
	void token_w(unsigned port, u32 data);
	void command(u32 command, unsigned count, u32 const *data);
	void block_w(fifo &f, u32 data);
	void ge_reg_w(u32 reg, u32 data, u32 address);
	void ge_return(u32 address, s32 index, u32 mode);
	void re_w(unsigned reg, u32 data);
	void re_exec(unsigned reg);

	void execute();
	void block_fill();
	void line();
	u32 *plane() const;
	bool ci_format() const;
	unsigned image_bytes() const;
	void image_w(u64 data);
	void image_row(int y, u8 const *data);
	void image_read(int line, u8 *data);
	void dma(u32 control);
	offs_t dma_address(u64 table, u32 offset);
	void char_w(u32 h, u32 l);
	bool address(int &x, int &y) const;
	void pixel(int x, int y, u32 color);
	u32 color() const;

	u32 dcb_r(offs_t offset, u32 mem_mask);
	void dcb_w(offs_t offset, u32 data, u32 mem_mask);
	u16 vc3_r();
	void vc3_w(u32 data);
	void vc3_reg_w(unsigned reg, u16 data);
	void xmap_w(unsigned crs, u32 data, unsigned size);
	void dac_w(unsigned crs, u32 data, unsigned size);

	void interrupt(u32 status);
	void update_int();
	void vblank_w(int state);
	rgb_t decode(u32 mode, u32 pixel, bool second) const;
	template <typename T> void windows(u16 table, int y, rectangle const &cliprect, T &&draw) const;
	void draw_cursor(bitmap_rgb32 &bitmap, rectangle const &cliprect);
	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, rectangle const &cliprect);

	required_device<screen_device> m_screen;
	required_device<sgi_nic_device> m_nic;

	u32 m_widget[0x20];
	u32 m_hq[0x40];
	u32 m_int_status;
	u32 m_int_enable;
	u32 m_flags;
	u32 m_restore;
	u32 m_flow_enable;
	bool m_int_state;

	// microcode, the geometry engine instructions are three words long
	static constexpr unsigned GE_UCODE_SIZE = 0x10000 * 3;
	std::unique_ptr<u32[]> m_hq_ucode;
	std::unique_ptr<u32[]> m_ge_ucode;
	u32 m_ge_address;
	s32 m_ge_pointer;
	bool m_ge_reading;
	std::unique_ptr<u32[]> m_ge_ram;
	u32 m_ge_return;

	fifo m_fifo[2];

	u32 m_re[0x200];

	// state that belongs to a graphics context
	void context_switch(u32 id);
	u32 *ge_state() { return reinterpret_cast<u32 *>(&m_ge.get_state()); }
	unsigned window_id(int x, int y) const;
	unsigned context_window(impact_ge::target const &t) const;
	void gl_command(u32 header, unsigned count, u32 const *data);

	// external memory of the geometry engine, with the contexts; the supervisor
	// moves them to main memory when there are more than fit
	static constexpr unsigned ERAM_SIZE = 0x10000;
	static constexpr unsigned CONTEXT_SIZE = 0x1832;
	static constexpr u32 CONTEXT_VALID = 0x4d41'4d45;
	std::unique_ptr<u32[]> m_eram;
	u32 m_eram_data[0x400]; // on its way from main memory
	u64 m_eram_table;       // destination of the next copy to main memory
	u32 m_eram_offset;
	u32 m_context_id;
	u32 m_pending_result;
	u32 m_pending_valid;
	fifo m_pending_command;
	u32 m_context_window; // window identifier, all ones when not known
	impact_ge m_ge;
	u32 m_context_word[CONTEXT_WORDS];

	// character state
	int m_char_x;
	int m_char_y;
	bool m_char_active;

	// image transfers
	bool m_image_active;
	unsigned m_image_line;
	unsigned m_image_count;
	u8 m_image_data[FB_WIDTH * 4 + 16];

	// direct memory access
	address_space *m_space;
	u32 m_dma[0x80];
	u64 m_dma_table[5];

	// video controller
	u16 m_vc3_reg[32];
	u8 m_vc3_index;
	std::unique_ptr<u16[]> m_vc3_ram;

	// colour map
	u16 m_cmap_address;
	u8 m_cmap_control;
	std::unique_ptr<u32[]> m_cmap;

	// pixel format
	u8 m_xmap_index;
	u8 m_xmap_select;
	u32 m_xmap_config;
	u32 m_xmap_buffer[2];
	u32 m_xmap_main[32];
	u32 m_xmap_overlay[8];
	u32 m_xmap_timing[16];
	u32 m_xmap_rac[8];

	// digital to analogue converter
	u16 m_dac_address;
	u8 m_dac_mode[16];
	u16 m_dac_gamma[256][3];
	u8 m_dac_component;

	// frame buffer planes
	std::unique_ptr<u32[]> m_main;
	std::unique_ptr<u32[]> m_overlay;
	std::unique_ptr<u32[]> m_aux;
	std::unique_ptr<u32[]> m_depth;
};

sgi_impact_device::sgi_impact_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, SGI_IMPACT_SI, tag, owner, clock)
	, device_xtalk_interface(mconfig, *this)
	, m_screen(*this, "screen")
	, m_nic(*this, "nic")
{
}

void sgi_impact_device::xtalk_install(address_space &space, offs_t base)
{
	m_space = &space;
	space.install_device(base, base + 0xff'ffff, *this, &sgi_impact_device::map);
}

void sgi_impact_device::map(address_map &map)
{
	map(0x000000, 0x0000ff).rw(FUNC(sgi_impact_device::widget_r), FUNC(sgi_impact_device::widget_w));
	map(0x000100, 0xffffff).rw(FUNC(sgi_impact_device::reg_r), FUNC(sgi_impact_device::reg_w));
	map(0x011000, 0x0110ff).rw(FUNC(sgi_impact_device::hq_r), FUNC(sgi_impact_device::hq_w));
	map(0x020000, 0x0203ff).rw(FUNC(sgi_impact_device::status_r), FUNC(sgi_impact_device::status_w));
	map(0x020400, 0x0207ff).w(FUNC(sgi_impact_device::cfifo_w<0>));
	map(0x02c000, 0x02c7ff).r(FUNC(sgi_impact_device::re_r));
	map(0x028004, 0x028007).lr32(NAME([this] () { return m_ge_return; })); // the microcode leaves its revision here
	map(0x050000, 0x057fff).rw(FUNC(sgi_impact_device::hq_ucode_r), FUNC(sgi_impact_device::hq_ucode_w));
	map(0x058040, 0x058047).w(FUNC(sgi_impact_device::ge_w));
	map(0x058380, 0x0583a7).lr32(NAME([this] (offs_t offset) { return u32(m_dma_table[offset >> 1] >> (BIT(offset, 0) ? 0 : 32)); }));
	map(0x0583c0, 0x0583d3).lr32(NAME([this] (offs_t offset) { return m_dma[0x30 + offset]; }));
	map(0x05822c, 0x058233).r(FUNC(sgi_impact_device::ge_r));
	map(0x070000, 0x073fff).rw(FUNC(sgi_impact_device::dcb_r), FUNC(sgi_impact_device::dcb_w));
	map(0x120400, 0x1207ff).w(FUNC(sgi_impact_device::restore_w));
	map(0x130400, 0x1304ff).w(FUNC(sgi_impact_device::cfifo_w<1>));
	map(0x130500, 0x130503).w(FUNC(sgi_impact_device::context_w));
}

void sgi_impact_device::device_add_mconfig(machine_config &config)
{
	// 1280x1024 at 60Hz
	SCREEN(config, m_screen).set_raster();
	m_screen->set_raw(107'352'000, 1680, 0, 1280, 1065, 0, 1024);
	m_screen->set_screen_update(FUNC(sgi_impact_device::screen_update));
	m_screen->screen_vblank().set(FUNC(sgi_impact_device::vblank_w));

	SGI_NIC(config, m_nic);
	m_nic->add_part(0x0000'0000'2001, "030-0938-003", "MOT10", "MAME000005", "A");
}

void sgi_impact_device::device_start()
{
	m_vc3_ram = make_unique_clear<u16[]>(0x8000);
	m_cmap = make_unique_clear<u32[]>(0x2000);
	m_hq_ucode = make_unique_clear<u32[]>(0x8000 / 4);
	m_ge_ucode = make_unique_clear<u32[]>(GE_UCODE_SIZE);
	m_ge_ram = make_unique_clear<u32[]>(GE_RAM_SIZE);
	m_eram = make_unique_clear<u32[]>(ERAM_SIZE);
	std::fill(std::begin(m_eram_data), std::end(m_eram_data), 0);
	m_eram_table = 0;
	m_eram_offset = 0;
	m_context_id = 0;
	m_context_window = ~0U;
	std::fill(std::begin(m_context_word), std::end(m_context_word), 0);
	m_main = make_unique_clear<u32[]>(FB_WIDTH * FB_HEIGHT);
	m_overlay = make_unique_clear<u32[]>(FB_WIDTH * FB_HEIGHT);
	m_aux = make_unique_clear<u32[]>(FB_WIDTH * FB_HEIGHT);
	m_depth = make_unique_clear<u32[]>(FB_WIDTH * FB_HEIGHT);

	std::fill(std::begin(m_hq), std::end(m_hq), 0);
	std::fill(std::begin(m_dma), std::end(m_dma), 0);
	std::fill(std::begin(m_dma_table), std::end(m_dma_table), 0);
	std::fill(std::begin(m_re), std::end(m_re), 0);
	std::fill(std::begin(m_vc3_reg), std::end(m_vc3_reg), 0);
	std::fill(std::begin(m_xmap_main), std::end(m_xmap_main), 0);
	std::fill(std::begin(m_xmap_overlay), std::end(m_xmap_overlay), 0);
	std::fill(std::begin(m_xmap_timing), std::end(m_xmap_timing), 0);
	std::fill(std::begin(m_xmap_rac), std::end(m_xmap_rac), 0);
	std::fill(std::begin(m_xmap_buffer), std::end(m_xmap_buffer), 0);
	m_xmap_config = 0;
	m_vc3_index = 0;
	m_cmap_address = 0;
	m_dac_address = 0;
	m_dac_component = 0;
	for (unsigned i = 0; i < 256; i++)
		for (unsigned j = 0; j < 3; j++)
			m_dac_gamma[i][j] = i << 2;

	save_pointer(NAME(m_vc3_ram), 0x8000);
	save_pointer(NAME(m_cmap), 0x2000);
	save_pointer(NAME(m_hq_ucode), 0x8000 / 4);
	save_pointer(NAME(m_ge_ucode), GE_UCODE_SIZE);
	save_pointer(NAME(m_main), FB_WIDTH * FB_HEIGHT);
	save_pointer(NAME(m_overlay), FB_WIDTH * FB_HEIGHT);
	save_pointer(NAME(m_aux), FB_WIDTH * FB_HEIGHT);
	save_pointer(NAME(m_depth), FB_WIDTH * FB_HEIGHT);
	save_item(STRUCT_MEMBER(m_fifo, header));
	save_item(STRUCT_MEMBER(m_fifo, target));
	save_item(STRUCT_MEMBER(m_fifo, count));
	save_item(STRUCT_MEMBER(m_fifo, data));
	save_item(STRUCT_MEMBER(m_fifo, block));
	save_item(NAME(m_pending_result));
	save_item(NAME(m_pending_valid));
	save_item(NAME(m_pending_command.header));
	save_item(NAME(m_pending_command.target));
	save_item(NAME(m_pending_command.count));
	save_item(NAME(m_pending_command.data));
	save_item(NAME(m_pending_command.block));
	save_item(NAME(m_widget));
	save_item(NAME(m_hq));
	save_item(NAME(m_int_status));
	save_item(NAME(m_int_enable));
	save_item(NAME(m_flags));
	save_item(NAME(m_restore));
	save_item(NAME(m_flow_enable));
	save_item(NAME(m_int_state));
	save_item(NAME(m_ge_address));
	save_item(NAME(m_ge_pointer));
	save_item(NAME(m_ge_reading));
	save_pointer(NAME(m_ge_ram), GE_RAM_SIZE);
	save_item(NAME(m_context_id));
	save_pointer(NAME(m_eram), ERAM_SIZE);
	save_item(NAME(m_eram_data));
	save_item(NAME(m_eram_table));
	save_item(NAME(m_eram_offset));
	save_item(NAME(m_context_window));
	save_pointer(ge_state(), "m_ge_state", impact_ge::STATE_WORDS);
	save_item(NAME(m_context_word));
	save_item(NAME(m_ge_return));
	save_item(NAME(m_re));
	save_item(NAME(m_char_x));
	save_item(NAME(m_char_y));
	save_item(NAME(m_char_active));
	save_item(NAME(m_image_active));
	save_item(NAME(m_image_line));
	save_item(NAME(m_image_count));
	save_item(NAME(m_image_data));
	save_item(NAME(m_dma));
	save_item(NAME(m_dma_table));
	save_item(NAME(m_vc3_reg));
	save_item(NAME(m_vc3_index));
	save_item(NAME(m_cmap_address));
	save_item(NAME(m_cmap_control));
	save_item(NAME(m_xmap_index));
	save_item(NAME(m_xmap_select));
	save_item(NAME(m_xmap_config));
	save_item(NAME(m_xmap_buffer));
	save_item(NAME(m_xmap_main));
	save_item(NAME(m_xmap_overlay));
	save_item(NAME(m_xmap_timing));
	save_item(NAME(m_xmap_rac));
	save_item(NAME(m_dac_address));
	save_item(NAME(m_dac_mode));
	save_item(NAME(m_dac_gamma));
	save_item(NAME(m_dac_component));
}

void sgi_impact_device::device_reset()
{
	std::fill(std::begin(m_widget), std::end(m_widget), 0);
	for (fifo &f : m_fifo)
		f.header = f.target = f.count = 0;

	m_int_status = 0;
	m_int_enable = 0;
	m_flow_enable = 0;
	m_int_state = false;
	m_flags = 0;
	m_restore = 0;
	m_pending_result = 0;
	m_pending_valid = 0;
	m_pending_command = fifo{ };
	m_ge_address = 0;
	m_ge_pointer = 0;
	m_ge_reading = false;
	m_ge_return = 2;
	m_image_active = false;
	m_cmap_control = 0;
	m_xmap_index = 0;
	m_xmap_select = 0;
	m_char_active = false;
}

/*
 * Crosstalk widget registers.
 */
u32 sgi_impact_device::widget_r(offs_t offset)
{
	// identification is visible in both halves
	if (offset < 2)
		return 0x2c00'3555; // revision 2, part 0xc003, manufacturer 0x2aa

	return m_widget[offset >> 1];
}

void sgi_impact_device::widget_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_REG, "widget_w %02x = %08x (%s)\n", offset << 2, data, machine().describe_context());
	COMBINE_DATA(&m_widget[offset >> 1]);
}

/*
 * Host interface (HQ4).
 */
u32 sgi_impact_device::hq_r(offs_t offset)
{
	switch (offset << 2)
	{
	case 0x20:
		return m_int_status;
	case 0x40:
	case 0x48:
		return m_int_enable;
	case 0x50:
		return m_flow_enable;
	case 0x98:
		return m_nic->read();
	default:
		LOGMASKED(LOG_REG, "hq_r %02x (%s)\n", offset << 2, machine().describe_context());
		return m_hq[offset];
	}
}

void sgi_impact_device::hq_w(offs_t offset, u32 data, u32 mem_mask)
{
	if (offset << 2 != 0x98)
		LOGMASKED(LOG_REG, "hq_w %02x = %08x (%s)\n", offset << 2, data, machine().describe_context());

	COMBINE_DATA(&m_hq[offset]);
	switch (offset << 2)
	{
	case 0x28: // clear status
		m_int_status &= ~data;
		update_int();
		break;
	case 0x40: // set enable
		m_int_enable |= data;
		update_int();
		break;
	case 0x48: // clear enable
		m_int_enable &= ~data;
		update_int();
		break;
	case 0x50:
		m_flow_enable |= data;
		break;
	case 0x58:
		m_flow_enable &= ~data;
		break;
	case 0x98:
		m_nic->write(data);
		break;
	}
}

void sgi_impact_device::interrupt(u32 status)
{
	m_int_status |= status;
	update_int();
}

void sgi_impact_device::update_int()
{
	bool const state = m_int_status & m_int_enable;

	if (state && !m_int_state)
	{
		u8 const vector = m_hq[0x70 >> 2] >> 8;

		LOGMASKED(LOG_INT, "general interrupt %08x vector %d\n", m_int_status & m_int_enable, vector);
		m_xtalk->set_isr(vector);
	}
	m_int_state = state;
}

void sgi_impact_device::vblank_w(int state)
{
	// retrace interrupts are enabled in the video controller
	if (state && BIT(m_vc3_reg[0x1e], 0))
		m_xtalk->set_isr(m_hq[0x70 >> 2] >> 16);
}

u32 sgi_impact_device::status_r(offs_t offset)
{
	switch (offset << 2)
	{
	case 0x000:
		return 0x12 | (m_screen->vblank() ? 0x0008'0000 : 0);
	case 0x008: // command fifo levels, the commands are executed at once
		return m_flags & ~0xff;
	case 0x010: // flags set by the command stream
		return m_flags;
	case 0x100: // display control bus fifo level
	case 0x200: // dma busy
		return 0;
	default:
		LOGMASKED(LOG_REG, "status_r %03x (%s)\n", offset << 2, machine().describe_context());
		return 0;
	}
}

void sgi_impact_device::status_w(offs_t offset, u32 data)
{
	if (offset << 2 == 0x018)
		m_flags &= ~data;
	else
		LOGMASKED(LOG_REG, "status_w %03x = %08x (%s)\n", offset << 2, data, machine().describe_context());
}

u32 sgi_impact_device::re_r(offs_t offset)
{
	LOGMASKED(LOG_REG, "re_r %03x (%s)\n", offset, machine().describe_context());

	// always idle
	if (offset == RE_STATUS)
		return m_re[offset] | 0x100;

	return m_re[offset];
}

// geometry engine internal address and data
void sgi_impact_device::ge_w(offs_t offset, u32 data)
{
	if (offset)
	{
		m_ge_address = data;
		if (BIT(data, 21))
			m_ge_pointer = (data & 0xffff) * 3;
		m_ge_reading = false;
	}
	else if (BIT(m_ge_address, 21))
	{
		if (m_ge_pointer < GE_UCODE_SIZE)
			m_ge_ucode[m_ge_pointer++] = data;
	}
	else
		LOGMASKED(LOG_REG, "ge_w %08x = %08x\n", m_ge_address, data);
}

u32 sgi_impact_device::ge_r(offs_t offset)
{
	// two dummy transfers precede the data when starting from an odd instruction
	if (!m_ge_reading && !machine().side_effects_disabled())
	{
		m_ge_reading = true;
		if (BIT(m_ge_pointer, 0))
			m_ge_pointer -= 4;
	}

	int const pointer = m_ge_pointer + offset;
	u32 const data = (pointer >= 0 && pointer < GE_UCODE_SIZE) ? m_ge_ucode[pointer] : 0;

	// the second word is read first
	if (!offset && !machine().side_effects_disabled())
		m_ge_pointer += 2;

	return data;
}

u32 sgi_impact_device::reg_r(offs_t offset, u32 mem_mask)
{
	LOGMASKED(LOG_REG, "reg_r %06x mask %08x (%s)\n", 0x100 + (offset << 2), mem_mask, machine().describe_context());

	return 0;
}

void sgi_impact_device::reg_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_REG, "reg_w %06x = %08x mask %08x (%s)\n", 0x100 + (offset << 2), data, mem_mask, machine().describe_context());
}

/*
 * The command FIFO is a stream of words; each command is a header holding
 * the operation and the size in bytes of the data which follows.
 */
template <unsigned Port> void sgi_impact_device::cfifo_w(offs_t offset, u64 data, u64 mem_mask)
{
	if (ACCESSING_BITS_32_63)
		token_w(Port, data >> 32);
	if (ACCESSING_BITS_0_31)
		token_w(Port, u32(data));
}

// request a context save, there is no state to transfer to the host
// The microcode copies its state to host memory and back. Here the state is
// kept by the device, under the address that the host gives for each context.
// The identifier of a context is its address in the memory of the geometry
// engine. The layout that is used here is different from the real one.
void sgi_impact_device::context_switch(u32 id)
{
	static_assert(std::size(decltype(m_re){}) + GE_RAM_SIZE + impact_ge::SAVE_WORDS + sizeof(fifo) / 4 + 3 <= CONTEXT_SIZE);

	if (id != m_context_id)
	{
		if (m_context_id + CONTEXT_SIZE <= ERAM_SIZE)
		{
			u32 *data = &m_eram[m_context_id];

			*data++ = CONTEXT_VALID;
			data = std::copy_n(m_re, std::size(m_re), data);
			data = std::copy_n(m_ge_ram.get(), GE_RAM_SIZE, data);
			m_ge.save(data);
			data += impact_ge::SAVE_WORDS;
			*data++ = m_pending_result;
			*data++ = m_pending_valid;
			std::copy_n(reinterpret_cast<u32 const *>(&m_pending_command), sizeof(fifo) / 4, data);
		}
		if (id + CONTEXT_SIZE <= ERAM_SIZE && m_eram[id] == CONTEXT_VALID)
		{
			u32 const *data = &m_eram[id + 1];

			std::copy_n(data, std::size(m_re), m_re);
			data += std::size(m_re);
			std::copy_n(data, GE_RAM_SIZE, m_ge_ram.get());
			data += GE_RAM_SIZE;
			m_ge.load(data);
			data += impact_ge::SAVE_WORDS;
			m_pending_result = *data++;
			m_pending_valid = *data++;
			std::copy_n(data, sizeof(fifo) / 4, reinterpret_cast<u32 *>(&m_pending_command));
		}
		else
		{
			impact_ge::reset(m_ge.get_state());
			m_pending_valid = 0;
			m_pending_command.header = 0;
		}
		m_context_id = id;
	}
	m_context_window = ~0U;
	m_ge_return = m_pending_result;
	m_flags = (m_flags & ~4) | m_pending_valid;
	m_fifo[0] = m_pending_command;

	m_re[RE_XYWIN] = m_context_word[2];
	m_re[RE_SCISSOR_X] = m_context_word[11];
	m_re[RE_SCISSOR_Y] = m_context_word[12];
}

void sgi_impact_device::context_w(u32 data)
{
	LOGMASKED(LOG_INT, "context save %08x\n", data);

	// the switch can happen in the middle of a command, or of a read
	m_pending_result = m_ge_return;
	m_pending_valid = m_flags & 4;
	m_pending_command = m_fifo[0];
	m_fifo[0].header = 0;

	m_restore = CONTEXT_WORDS;
	interrupt(INT_SAVE);
}

// after a save, the supervisor sends back the context of the next process
void sgi_impact_device::restore_w(offs_t offset, u64 data, u64 mem_mask)
{
	if (!m_restore)
	{
		cfifo_w<0>(offset, data, mem_mask);
		return;
	}

	if (ACCESSING_BITS_32_63)
		m_context_word[CONTEXT_WORDS - m_restore--] = data >> 32;
	if (ACCESSING_BITS_0_31 && m_restore)
		m_context_word[CONTEXT_WORDS - m_restore--] = u32(data);
	if (!m_restore)
	{
		context_switch(m_context_word[0]);
		interrupt(INT_RESTORE);
	}
}

void sgi_impact_device::token_w(unsigned port, u32 data)
{
	fifo &f = m_fifo[port];

	if (!f.header)
	{
		if (!data)
			return;

		f.header = data;
		f.count = 0;
	}
	else if (BIT(f.header, 31))
		block_w(f, data);
	else if (f.count < std::size(f.data))
		f.data[f.count++] = data;

	// data blocks can start in the middle of a word
	u32 const length = BIT(f.header, 31) ? (f.header & 0xfffff) + BIT(f.header, 22, 2) : f.header & 0xff;

	if (f.count >= (length + 3) >> 2)
	{
		u32 const header = f.header;

		if (BIT(header, 31))
		{
			f.header = 0;
			return;
		}
		f.target = header >> 8 & 0x7fff;

		f.header = 0;
		if (f.target < 0x100 && f.target != 0x7c && f.target != 0x7f && f.target != 0xa1 && f.target != 0xa2)
			gl_command(header, f.count, f.data);
		else
			command(header >> 8, f.count, f.data);
	}
}

// data blocks follow the command that they belong to
void sgi_impact_device::block_w(fifo &f, u32 data)
{
	unsigned const index = f.count++;

	switch (f.target)
	{
	case 0x7c: // registers with their copies in memory
		f.block[index % 3] = data;
		if (index % 3 == 2)
			ge_reg_w(f.block[0], f.block[1], f.block[2]);
		break;
	case 0x7f: // registers
		if (!(index & 1))
			f.block[0] = data;
		else
			ge_reg_w(f.block[0], data, ~0U);
		break;
	case 0x82: // tables of the microcode
		// the library loads this one only when it initializes a context
		if (index == 2 && data == 0x944)
			impact_ge::reset(m_ge.get_state());
		break;
	case 0x94:
		m_ge.bitmap(index, data, BIT(f.header, 22, 2));
		break;
	default:
		break;
	}
}

void sgi_impact_device::ge_reg_w(u32 reg, u32 data, u32 address)
{
	LOGMASKED(LOG_FIFO, "ge reg %08x = %08x address %04x\n", reg, data, address);

	if (address < GE_RAM_SIZE)
		m_ge_ram[address] = data;
	if ((reg & 0xffff) < 0x200)
		re_w(reg & 0x1ff, data);
}

void sgi_impact_device::ge_return(u32 address, s32 index, u32 mode)
{
	m_ge_return = m_ge_ram[address & (GE_RAM_SIZE - 1)];
	m_ge.read(address, m_ge_return);
	m_flags |= 0x0000'0004;

	LOGMASKED(LOG_FIFO, "ge return %x,%d,%x = %08x\n", address, index, mode, m_ge_return);
}

// identifier of the window at a position, in the main planes
unsigned sgi_impact_device::window_id(int x, int y) const
{
	rectangle const area(x, x, y, y);
	unsigned result = 0;

	windows(m_vc3_reg[4], y, area,
		[&result] (unsigned did, int start, int end)
		{
			if (start < end)
				result = did;
		});

	return result;
}

// identifier of the window of a context, from one of its visible pixels
unsigned sgi_impact_device::context_window(impact_ge::target const &t) const
{
	for (unsigned step = 16; step; step = (step > 1) ? 1 : 0)
		for (int y = std::max(t.top, 0); y <= t.bottom; y += step)
			for (int x = std::max(t.left, 0); x <= t.right; x += step)
				if (!t.hidden(x, y))
					return window_id(x, y);

	return 0;
}

// commands for the microcode of the geometry engine
void sgi_impact_device::gl_command(u32 header, unsigned count, u32 const *data)
{
	rectangle const &screen = m_screen->visible_area();
	u32 const command = header >> 8 & 0xff;
	impact_ge::target t;

	t.color = m_main.get();
	t.depth = m_depth.get();
	t.pitch = FB_WIDTH;
	t.origin_x = s16(m_re[RE_XYWIN]);
	t.origin_y = screen.bottom() - s16(m_re[RE_XYWIN] >> 16);
	t.left = screen.left();
	t.right = screen.right();
	t.top = screen.top();
	t.bottom = screen.bottom();

	// the supervisor supplies up to four rectangles with the context, each of
	// them is either the visible area or an area that is covered
	u32 const mode = m_context_word[3];
	t.clips = 0;
	for (unsigned i = 0; i < 4; i++)
	{
		if (!BIT(mode, i))
			continue;

		u32 const x = m_context_word[11 - i * 2], y = m_context_word[12 - i * 2];
		int const left = s16(x >> 16), right = s16(x);
		int const top = screen.bottom() - s16(y), bottom = screen.bottom() - s16(y >> 16);

		if (BIT(mode, 4 + i))
		{
			t.left = std::max(t.left, left);
			t.right = std::min(t.right, right);
			t.top = std::max(t.top, top);
			t.bottom = std::min(t.bottom, bottom);
		}
		else
			t.clip[t.clips++] = { left, right, top, bottom };
	}

	// when that does not suffice, the window system marks the visible area
	t.id = BIT(m_context_word[4], 5) ? m_aux.get() : nullptr;
	t.id_mask = 7 << 3;
	t.id_value = BIT(m_context_word[4], 2, 3) << 3;
	t.mask[0] = m_re[RE_COLORMASKLSBSA];
	t.mask[1] = m_re[RE_COLORMASKLSBSB];
	t.format = ci_format() ? 0 : !t.mask[1] ? 4 : (t.mask[0] == 0x4000'7fff) ? 7 : 5;

	if (m_context_window >= 32)
		m_context_window = context_window(t);
	t.visible = BIT(m_xmap_buffer[0], m_context_window);

	if (m_ge.command(t, command, header, count, data))
		return;

	switch (command)
	{
	case 0xfb: // copy data from main memory to a context
		for (unsigned i = 0; i < std::min<unsigned>(data[1], std::size(m_eram_data)); i++)
			m_eram[(data[0] + i) & (ERAM_SIZE - 1)] = m_eram_data[i];
		break;
	case 0xfc: // copy a context to main memory
		if (m_space && m_eram_table)
			for (unsigned i = 0; i < std::min(data[1], ERAM_SIZE); i++)
				m_space->write_dword(dma_address(m_eram_table, m_eram_offset + i * 4), m_eram[(data[0] + i) & (ERAM_SIZE - 1)]);
		m_eram_table = 0;
		break;
	case 0xfd: // length of the data that follows
		break;
	case 0x37: // end of a frame
		m_flags |= 0x0000'0401;
		interrupt(INT_SWAP);
		break;
	default:
		LOGMASKED(LOG_UNKNOWN, "unknown gl command %08x count %d data %08x %08x\n", header, count, count ? data[0] : 0, count > 1 ? data[1] : 0);
		break;
	}
}

void sgi_impact_device::command(u32 command, unsigned count, u32 const *data)
{
	// raster engine registers
	if (command >= 0x1800 && command < 0x1e00)
	{
		unsigned const reg = command & 0x1ff;

		for (unsigned i = 0; i < count; i++)
			re_w((reg + i) & 0x1ff, data[i]);
		if (BIT(command, 10))
			re_exec(reg);
		return;
	}

	// host interface registers, the supervisor uses a second address range
	if ((command & ~0x407f) == 0x800)
	{
		command &= ~0x4000;

		LOGMASKED(LOG_FIFO, "dma %03x = %08x %08x\n", command, count > 0 ? data[0] : 0, count > 1 ? data[1] : 0);
		if (count > 0)
			m_dma[command & 0x7f] = data[count - 1];
		if (command >= 0x820 && command < 0x82a && count == 2)
			m_dma_table[(command - 0x820) >> 1] = u64(data[0]) << 32 | data[1];
		if (command == 0x80b && count > 0)
			dma(data[0]);
		return;
	}
	if (command == 0xa1 && count == 1)
	{
		m_ge_return = m_ge.current(data[0], ci_format());
		m_flags |= 0x0000'0004;
		return;
	}
	if (command == 0xa2 && count == 3)
	{
		ge_return(data[0], data[1], data[2]);
		return;
	}
	if (command == 0xe04)
	{
		m_flags |= 0x0001'0000;
		return;
	}

	LOGMASKED(LOG_FIFO, "command %06x count %d data %08x %08x %08x %08x\n", command, count,
		count > 0 ? data[0] : 0, count > 1 ? data[1] : 0, count > 2 ? data[2] : 0, count > 3 ? data[3] : 0);
}

/*
 * Raster engine.
 */
void sgi_impact_device::re_w(unsigned reg, u32 data)
{
	if (reg != 0x15c && reg != 0x15d)
		LOGMASKED(LOG_FIFO, "re_w %03x = %08x\n", reg, data);
	m_re[reg] = data;
}

void sgi_impact_device::re_exec(unsigned reg)
{
	switch (reg)
	{
	case RE_IR2:
		m_re[RE_IR] = m_re[RE_IR2];
		[[fallthrough]];
	case RE_IR:
	case RE_BLOCKXYEND:
	case RE_LINEXYEND:
		execute();
		break;
	case RE_CHAR_H:
	case RE_CHAR_L:
		if (m_image_active)
			image_w(u64(m_re[RE_CHAR_H]) << 32 | m_re[RE_CHAR_L]);
		else
			char_w(m_re[RE_CHAR_H], m_re[RE_CHAR_L]);
		break;
	default:
		LOGMASKED(LOG_UNKNOWN, "re_exec %03x = %08x\n", reg, m_re[reg]);
		break;
	}
}

void sgi_impact_device::execute()
{
	LOGMASKED(LOG_DRAW, "ir %02x fill %08x pp1 %08x drb %08x color %08x %08x mask %08x %08x %08x start %08x end %08x mode %08x size %08x scissor %08x %08x %02x win %08x\n",
		m_re[RE_IR], m_re[RE_FILLMODE], m_re[RE_PP1FILLMODE], m_re[RE_DRBPOINTERS], m_re[RE_PACKEDCOLOR], m_re[RE_SHADE_R],
		m_re[RE_COLORMASKMSBS], m_re[RE_COLORMASKLSBSA], m_re[RE_COLORMASKLSBSB],
		m_re[RE_BLOCKXYSTART], m_re[RE_BLOCKXYEND], m_re[RE_XFRMODE], m_re[RE_XFRSIZE],
		m_re[RE_SCISSOR_X], m_re[RE_SCISSOR_Y], m_re[RE_SCISSOR_MODE], m_re[RE_XYWIN]);

	switch (m_re[RE_IR])
	{
	case 0x15:
		line();
		break;
	case 0x18:
		block_fill();
		break;
	default:
		LOGMASKED(LOG_UNKNOWN, "unknown instruction %02x\n", m_re[RE_IR]);
		break;
	}
}

// translate window coordinates, the first line is at the bottom of the screen
bool sgi_impact_device::address(int &x, int &y) const
{
	x += s16(m_re[RE_XYWIN]);
	y = s16(m_re[RE_XYWIN] >> 16) + (BIT(m_re[RE_CONFIG], 3) ? -y : y);

	if (BIT(m_re[RE_SCISSOR_MODE], 0))
	{
		if (x < s16(m_re[RE_SCISSOR_X] >> 16) || x > s16(m_re[RE_SCISSOR_X]) || y < s16(m_re[RE_SCISSOR_Y] >> 16) || y > s16(m_re[RE_SCISSOR_Y]))
			return false;
	}
	y = m_screen->visible_area().bottom() - y;

	return x >= 0 && x < FB_WIDTH && y >= 0 && y < FB_HEIGHT;
}

void sgi_impact_device::pixel(int x, int y, u32 color)
{
	if (!address(x, y))
		return;

	u32 &mem = plane()[y * FB_WIDTH + x];
	u32 const old = mem;
	u32 dst = color;
	if (BIT(m_re[RE_PP1FILLMODE], 2))
	{
		switch (m_re[RE_PP1FILLMODE] >> 26 & 15)
		{
		case 0x0: dst = 0; break;
		case 0x1: dst = color & old; break;
		case 0x2: dst = color & ~old; break;
		case 0x3: dst = color; break;
		case 0x4: dst = ~color & old; break;
		case 0x5: break;
		case 0x6: dst = color ^ old; break;
		case 0x7: dst = color | old; break;
		case 0x8: dst = ~(color | old); break;
		case 0x9: dst = ~(color ^ old); break;
		case 0xa: dst = ~old; break;
		case 0xb: dst = color | ~old; break;
		case 0xc: dst = ~color; break;
		case 0xd: dst = ~color | old; break;
		case 0xe: dst = ~(color & old); break;
		case 0xf: dst = ~0U; break;
		}
	}

	u32 const mask = (plane() == m_aux.get()) ? m_re[RE_COLORMASKMSBS] : m_re[RE_COLORMASKLSBSB];
	mem = (dst & mask) | (old & ~mask);
}

// select the frame buffer planes addressed by the current drawing format
u32 *sgi_impact_device::plane() const
{
	if (!(m_re[RE_PP1FILLMODE] & 0x0090'0000))
		return m_main.get();
	else if (BIT(m_re[RE_PP1FILLMODE], 8, 3) == 5)
		return m_overlay.get();
	else
		return m_aux.get();
}

bool sgi_impact_device::ci_format() const
{
	return BIT(m_re[RE_PP1FILLMODE], 9, 2) == 2;
}

u32 sgi_impact_device::color() const
{
	if (BIT(m_re[RE_FILLMODE], 20))
	{
		if (ci_format())
			return m_re[RE_FASTFILL_R] & 0xfff;
		else
			return ((m_re[RE_FASTFILL_R] >> 4) & 0xff) | ((m_re[RE_FASTFILL_G] << 4) & 0xff00) | ((m_re[RE_FASTFILL_B] << 12) & 0xff'0000);
	}

	// shaded, in colour index mode
	if (ci_format() || BIT(m_re[RE_FILLMODE], 15))
		return (m_re[RE_SHADE_R] >> 12) & 0xfff;

	return m_re[RE_PACKEDCOLOR];
}

void sgi_impact_device::block_fill()
{
	int const x0 = s16(m_re[RE_BLOCKXYSTART] >> 16), y0 = s16(m_re[RE_BLOCKXYSTART]);
	int const x1 = s16(m_re[RE_BLOCKXYEND] >> 16), y1 = s16(m_re[RE_BLOCKXYEND]);

	// data follows, either an image or a bitmap
	m_image_active = BIT(m_re[RE_FILLMODE], 22, 3) > 1;
	m_image_line = m_image_count = 0;
	m_char_active = BIT(m_re[RE_FILLMODE], 22) && !m_image_active;
	m_char_x = x0;
	m_char_y = y0;
	if (m_char_active || m_image_active || BIT(m_re[RE_FILLMODE], 24))
		return;

	for (int y = std::min(y0, y1); y <= std::max(y0, y1); y++)
		for (int x = std::min(x0, x1); x <= std::max(x0, x1); x++)
			pixel(x, y, color());
}

void sgi_impact_device::char_w(u32 h, u32 l)
{
	if (!m_char_active)
		return;

	int const x0 = s16(m_re[RE_BLOCKXYSTART] >> 16), y0 = s16(m_re[RE_BLOCKXYSTART]);
	int const x1 = s16(m_re[RE_BLOCKXYEND] >> 16), y1 = s16(m_re[RE_BLOCKXYEND]);
	u64 bits = u64(h) << 32 | l;

	// 4:8:4 background
	u32 const bg = ci_format() ? (m_re[RE_BKGRD_RG] & 0xfff)
		: ((m_re[RE_BKGRD_RG] >> 8) & 0xff00) | ((m_re[RE_BKGRD_RG] >> 4) & 0xff) | ((m_re[RE_BKGRD_BA] & 0xff0) << 12);

	for (unsigned i = 0; i < 64; i++, bits <<= 1)
	{
		if (BIT(bits, 63))
			pixel(m_char_x, m_char_y, color());
		else if (BIT(m_re[RE_FILLMODE], 4))
			pixel(m_char_x, m_char_y, bg);

		if (m_char_x == x1)
		{
			m_char_x = x0;
			if (m_char_y == y1)
				m_char_active = false;
			m_char_y += (y1 >= y0) ? 1 : -1;
			break;
		}
		m_char_x += (x1 >= x0) ? 1 : -1;
	}
}

void sgi_impact_device::line()
{
	int x = s16(m_re[RE_LINEXYSTART] >> 16), y = s16(m_re[RE_LINEXYSTART]);
	int const x1 = s16(m_re[RE_LINEXYEND] >> 16), y1 = s16(m_re[RE_LINEXYEND]);
	int const dx = std::abs(x1 - x), dy = -std::abs(y1 - y);
	int const sx = (x < x1) ? 1 : -1, sy = (y < y1) ? 1 : -1;
	u32 const c = color();
	bool const last = !BIT(m_re[RE_FILLMODE], 10);
	u32 const pattern = BIT(m_re[RE_FILLMODE], 2) ? m_re[RE_LINEPATTERN] : ~0U;
	unsigned step = 0;

	for (int error = dx + dy; ; step++)
	{
		bool const end = (x == x1) && (y == y1);

		if ((!end || last) && BIT(pattern, ~step & 31))
			pixel(x, y, c);
		if (end)
			break;

		int const e2 = 2 * error;
		if (e2 >= dy)
		{
			error += dy;
			x += sx;
		}
		if (e2 <= dx)
		{
			error += dx;
			y += sy;
		}
	}
}

/*
 * Images are sent as doublewords. Each line begins at a byte offset into the
 * first, and is padded to fill the last.
 */
void sgi_impact_device::image_w(u64 data)
{
	unsigned const width = m_re[RE_XFRSIZE] & 0xffff;
	unsigned const length = (BIT(m_re[RE_XFRMODE], 8, 3) + width * image_bytes() + 7) & ~7;

	for (int i = 56; i >= 0; i -= 8)
		if (m_image_count < std::size(m_image_data))
			m_image_data[m_image_count++] = data >> i;

	if (m_image_count >= length)
	{
		image_row(m_image_line++, m_image_data);
		m_image_count = 0;
		if (m_image_line >= m_re[RE_XFRSIZE] >> 16)
			m_image_active = false;
	}
}

unsigned sgi_impact_device::image_bytes() const
{
	switch (BIT(m_re[RE_PP1FILLMODE], 8, 3))
	{
	case 0: // 12 bit true colour
	case 1: // 15 bit true colour
	case 4: // 12 bit colour index
		return 2;
	case 5: // 8 bit colour index
		return 1;
	default:
		return 4;
	}
}

void sgi_impact_device::image_row(int line, u8 const *data)
{
	int const x0 = s16(m_re[RE_BLOCKXYSTART] >> 16), y0 = s16(m_re[RE_BLOCKXYSTART]);
	int const y1 = s16(m_re[RE_BLOCKXYEND]);
	int const y = (y1 >= y0) ? y0 + line : y0 - line;
	unsigned const width = m_re[RE_XFRSIZE] & 0xffff;
	unsigned const bytes = image_bytes();

	data += BIT(m_re[RE_XFRMODE], 8, 3);
	for (unsigned x = 0; x < width; x++)
	{
		u32 value = 0;
		for (unsigned i = 0; i < bytes; i++)
			value = value << 8 | *data++;
		pixel(x0 + x, y, value);
	}
}

void sgi_impact_device::dma(u32 control)
{
	// bit 3 selects the direction, bits 1 and 2 the page table
	u64 const table = m_dma_table[BIT(control, 1, 2)];
	u32 const offset = m_dma[6] + m_dma[5];
	unsigned const lines = m_dma[7], width = std::min<unsigned>(m_dma[8], FB_WIDTH * 4);
	unsigned const align = BIT(m_re[RE_XFRMODE], 8, 3);

	LOGMASKED(LOG_DRAW, "dma %02x: table %010x offset %08x stride %x lines %d width %d mode %08x size %08x\n",
		control, table, offset, m_dma[4], lines, width, m_re[RE_XFRMODE], m_re[RE_XFRSIZE]);

	if (!BIT(control, 0) || !m_space || !table)
		return;

	// memory of the geometry engine
	if (BIT(control, 1, 2) == 2)
	{
		if (BIT(control, 3))
		{
			m_eram_table = table;
			m_eram_offset = offset;
		}
		else
			for (unsigned i = 0; i < std::min<unsigned>(width / 4, std::size(m_eram_data)); i++)
				m_eram_data[i] = m_space->read_dword(dma_address(table, offset + i * 4));
		return;
	}

	for (unsigned i = 0; i < lines; i++)
	{
		u32 const line = offset + i * m_dma[4];

		if (BIT(control, 3))
		{
			image_read(i, m_image_data);
			for (unsigned j = 0; j < width; j++)
				m_space->write_byte(dma_address(table, line + j), m_image_data[align + j]);
		}
		else
		{
			for (unsigned j = 0; j < width; j++)
				m_image_data[align + j] = m_space->read_byte(dma_address(table, line + j));
			image_row(i, m_image_data);
		}
	}

	m_image_active = false;
}

// translate an address using the page table
offs_t sgi_impact_device::dma_address(u64 table, u32 offset)
{
	u32 const entry = m_space->read_dword((table & 0xff'ffff'ffffU) + (offset >> 12) * 4);

	return (offs_t(entry) << 12) | (offset & 0xfff);
}

void sgi_impact_device::image_read(int line, u8 *data)
{
	int const x0 = s16(m_re[RE_BLOCKXYSTART] >> 16), y0 = s16(m_re[RE_BLOCKXYSTART]);
	int const y1 = s16(m_re[RE_BLOCKXYEND]);
	unsigned const width = m_re[RE_XFRSIZE] & 0xffff;
	unsigned const bytes = image_bytes();

	data += BIT(m_re[RE_XFRMODE], 8, 3);
	for (unsigned i = 0; i < width; i++)
	{
		int x = x0 + i, y = (y1 >= y0) ? y0 + line : y0 - line;
		u32 const value = address(x, y) ? plane()[y * FB_WIDTH + x] : 0;

		for (int j = (bytes - 1) * 8; j >= 0; j -= 8)
			*data++ = value >> j;
	}
}

/*
 * Display control bus. Each device has eight registers, and transfers up to
 * four bytes, most significant first.
 */
u32 sgi_impact_device::dcb_r(offs_t offset, u32 mem_mask)
{
	u32 const address = offset << 2;
	unsigned const crs = BIT(address, 7, 3);

	switch (address & ~0x3ff)
	{
	case 0x1000: // colour maps
	case 0x1400:
		switch (crs)
		{
		case 4: // status
			return 0x0808'0808;
		case 6: // revision, and monitor identification
			return (address & 0x400) ? 0x9292'9292 : 0x0202'0202;
		}
		break;

	case 0x1c00: // xmap
		switch (crs)
		{
		case 2:
			switch (m_xmap_index & ~3)
			{
			case 0: return m_xmap_config;
			case 4: return 1; // revision
			case 8: return 0x0010; // mode table fifo space
			}
			break;
		case 3: return m_xmap_buffer[BIT(m_xmap_index, 2)];
		case 4: return m_xmap_main[BIT(m_xmap_index, 2, 5)];
		case 5: return m_xmap_overlay[BIT(m_xmap_index, 2, 3)];
		case 7: return (m_xmap_index == 7) ? 0x0001'0101 : m_xmap_rac[BIT(m_xmap_index, 2, 3)];
		}
		break;

	case 0x2000: // video controller
		if (crs == 1)
			return m_vc3_reg[m_vc3_index & 31] * 0x10001U;
		if (crs == 3)
		{
			u32 result = 0;
			if (ACCESSING_BITS_16_31)
				result |= vc3_r() << 16;
			if (ACCESSING_BITS_0_15)
				result |= vc3_r();
			return result;
		}
		break;

	case 0x2400: // board configuration
		if (crs == 0) // no texture memory
			return 0x0f00'0000;
		if (crs == 1) // Octane board, revision 1, one geometry engine
			return 0x4500'0000;
		break;
	}

	LOGMASKED(LOG_REG, "dcb_r %04x mask %08x (%s)\n", address, mem_mask, machine().describe_context());
	return 0;
}

void sgi_impact_device::dcb_w(offs_t offset, u32 data, u32 mem_mask)
{
	u32 const address = offset << 2;
	unsigned const crs = BIT(address, 7, 3);

	// align to the least significant bits
	u32 const value = (data & mem_mask) >> std::countr_zero(mem_mask);
	unsigned const size = (mem_mask == ~u32(0)) ? 4 : (mem_mask == 0xffff'0000 || mem_mask == 0xffff) ? 2 : 1;

	switch (address & ~0x3ff)
	{
	case 0x0c00: // both colour maps
	case 0x1000:
	case 0x1400:
		switch (crs)
		{
		case 0:
			if (size == 2)
				m_cmap_address = swapendian_int16(value);
			else
				LOGMASKED(LOG_UNKNOWN, "cmap address size %d value %08x\n", size, value);
			break;
		case 2:
			LOGMASKED(LOG_REG, "cmap[%04x] = %08x\n", m_cmap_address, value);
			m_cmap[m_cmap_address & 0x1fff] = value >> 8;
			m_cmap_address++;
			break;
		case 3:
			LOGMASKED(LOG_REG, "cmap control %02x\n", value);
			m_cmap_control = value;
			break;
		default:
			LOGMASKED(LOG_UNKNOWN, "cmap_w %d = %08x\n", crs, value);
			break;
		}
		break;

	case 0x1800:
		dac_w(crs, value, size);
		break;

	case 0x1c00:
		xmap_w(crs, value, size);
		break;

	case 0x2000:
		if (crs == 0 && size == 1)
			m_vc3_index = value;
		else if (crs == 0)
			vc3_w(value);
		else if (crs == 1)
			vc3_reg_w(m_vc3_index, value);
		else if (crs == 3)
		{
			if (size == 4)
			{
				m_vc3_ram[m_vc3_reg[7]++ & 0x7fff] = value >> 16;
				m_vc3_ram[m_vc3_reg[7]++ & 0x7fff] = value;
			}
			else
				m_vc3_ram[m_vc3_reg[7]++ & 0x7fff] = value;
		}
		else
			LOGMASKED(LOG_UNKNOWN, "vc3 %d = %08x size %d\n", crs, value, size);
		break;

	default:
		LOGMASKED(LOG_REG, "dcb_w %04x = %08x mask %08x (%s)\n", address, data, mem_mask, machine().describe_context());
		break;
	}
}

u16 sgi_impact_device::vc3_r()
{
	return m_vc3_ram[m_vc3_reg[7]++ & 0x7fff];
}

// register index and data in one transfer
void sgi_impact_device::vc3_w(u32 data)
{
	m_vc3_index = data >> 24;
	vc3_reg_w(m_vc3_index, data >> 8);
}

void sgi_impact_device::vc3_reg_w(unsigned reg, u16 data)
{
	m_context_window = ~0U;

	if (reg != 7)
		LOGMASKED(LOG_VC3, "vc3 %02x = %04x (%s)\n", reg, data, machine().describe_context());

	m_vc3_reg[reg & 31] = data;
}

void sgi_impact_device::xmap_w(unsigned crs, u32 data, unsigned size)
{
	if (crs > 1)
		LOGMASKED(LOG_XMAP, "xmap %d index %02x = %08x size %d\n", crs, m_xmap_index, data, size);

	switch (crs)
	{
	case 0: m_xmap_select = data; break;
	case 1: m_xmap_index = data; break;
	case 2:
		if (size == 4)
			m_xmap_config = data;
		else
		{
			unsigned const shift = (~m_xmap_index & 3) * 8;
			m_xmap_config = (m_xmap_config & ~(0xffU << shift)) | (data & 0xff) << shift;
		}
		break;
	case 3: // buffer that is displayed for each window identifier
		m_xmap_buffer[BIT(m_xmap_index, 2)] = data;
		break;
	case 4: m_xmap_main[BIT(m_xmap_index, 2, 5)] = data; break;
	case 5: m_xmap_overlay[BIT(m_xmap_index, 2, 3)] = data; break;
	case 6: m_xmap_timing[BIT(m_xmap_index, 2, 4)] = data; break;
	case 7: m_xmap_rac[BIT(m_xmap_index, 2, 3)] = data; break;
	}
}

void sgi_impact_device::dac_w(unsigned crs, u32 data, unsigned size)
{
	switch (crs)
	{
	case 0: // address, low byte first
		m_dac_address = (size == 2) ? swapendian_int16(data) : data & 0xff;
		m_dac_component = 0;
		break;
	case 1: // gamma tables, eight most significant bits first
		m_dac_gamma[m_dac_address & 0xff][m_dac_component] = ((data >> 6) & 0x3fc) | (data & 3);
		if (++m_dac_component == 3)
		{
			m_dac_component = 0;
			m_dac_address++;
		}
		break;
	case 2:
		LOGMASKED(LOG_REG, "dac mode %02x = %02x\n", m_dac_address, data);
		m_dac_mode[m_dac_address & 15] = data;
		break;
	}
}

// convert a pixel using the format and colour map selected by a display mode
rgb_t sgi_impact_device::decode(u32 mode, u32 pixel, bool second) const
{
	u32 const *const cmap = &m_cmap[(mode << 3) & 0x1f00];

	switch (mode & 0x1f)
	{
	case 0x01: // 8 bit colour index
		return cmap[pixel & 0xff];
	case 0x04: // 24 bit true colour
		return rgb_t(u8(pixel), u8(pixel >> 8), u8(pixel >> 16));
	case 0x05: // 12 bit true colour
	case 0x15:
		if (second)
			pixel >>= 12;
		return rgb_t(pal4bit(pixel), pal4bit(pixel >> 4), pal4bit(pixel >> 8));
	case 0x07: // 15 bit true colour
	case 0x17:
		if (second)
			pixel >>= 15;
		return rgb_t(pal5bit(pixel), pal5bit(pixel >> 5), pal5bit(pixel >> 10));
	default: // 12 bit colour index
		return m_cmap[((mode << 3) & 0x1000) | (pixel & 0xfff)];
	}
}

// each line is a list of window starting positions and display identifiers
template <typename T> void sgi_impact_device::windows(u16 table, int y, rectangle const &cliprect, T &&draw) const
{
	u16 entry = m_vc3_ram[(table + y) & 0x7fff];
	u16 window = m_vc3_ram[entry & 0x7fff];
	int const right = cliprect.right() + 1;

	for (int x = 0; x < right; )
	{
		u16 const next = m_vc3_ram[++entry & 0x7fff];
		int const end = ((next >> 5) > x) ? std::min<int>(next >> 5, right) : right;

		draw(window & 31, std::max(x, cliprect.left()), end);

		x = end;
		window = next;
	}
}

u32 sgi_impact_device::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, rectangle const &cliprect)
{
	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
	{
		u32 *const dst = &bitmap.pix(y);

		// main planes
		u32 const *src = &m_main[y * FB_WIDTH];
		windows(m_vc3_reg[4], y, cliprect,
			[this, src, dst] (unsigned did, int x, int end)
			{
				u32 const mode = m_xmap_main[did];

				if ((mode & 0x1f) == 0x01)
				{
					// 8 bit colour index is by far the most common format
					u32 const *const cmap = &m_cmap[(mode << 3) & 0x1f00];

					for (; x < end; x++)
						dst[x] = cmap[src[x] & 0xff];
				}
				else
				{
					for (; x < end; x++)
						dst[x] = decode(mode, src[x], BIT(m_xmap_buffer[0], did));
				}
			});

		// overlay planes, pixel zero is transparent
		src = &m_overlay[y * FB_WIDTH];
		windows(m_vc3_reg[5], y, cliprect,
			[this, src, dst] (unsigned did, int x, int end)
			{
				u32 const mode = m_xmap_overlay[did & 7];

				if (BIT(mode, 0))
				{
					u32 const *const cmap = &m_cmap[(mode << 5) & 0x1f00];

					for (; x < end; x++)
						if (src[x] & 0xff)
							dst[x] = cmap[src[x] & 0xff];
				}
			});
	}

	draw_cursor(bitmap, cliprect);

	return 0;
}

void sgi_impact_device::draw_cursor(bitmap_rgb32 &bitmap, rectangle const &cliprect)
{
	// video timing and cursor enables
	if (!BIT(m_vc3_reg[0x1d], 1))
		return;

	u32 const *const colors = &m_cmap[(m_xmap_config & 0x7ff) << 2];
	int const x0 = int(m_vc3_reg[2]) - 31, y0 = int(m_vc3_reg[3]) - 31;

	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 32; x++)
		{
			u16 const address = m_vc3_reg[1] + y * 2 + (x >> 4);
			unsigned const color = BIT(m_vc3_ram[address & 0x7fff], ~x & 15) | BIT(m_vc3_ram[(address + 64) & 0x7fff], ~x & 15) << 1;

			if (color && cliprect.contains(x0 + x, y0 + y))
				bitmap.pix(y0 + y, x0 + x) = rgb_t(colors[color]);
		}
}

} // anonymous namespace

DEFINE_DEVICE_TYPE_PRIVATE(SGI_IMPACT_SI, device_xtalk_interface, sgi_impact_device, "sgi_impact_si", "SGI Impact SI graphics")
