// license:BSD-3-Clause
// copyright-holders:Philip Bennett

/***************************************************************************

    Atari Metal Maniax

    Preliminary driver

***************************************************************************/

/***************************************************************************

Metal Maniax
Atari Prototype

This is a truly insane board stack. Side view:

 +----(1l)----+              +----(1r)----+
+-----(2l)------------+    +------(2r)------------+
+-----(3l)-------------+   +------(3r)------------+
+-----------------------(4)-----------------------+
+-----------------------(5)-----------------------+

The two bottom boards (4) and (5) are common.
The top stack of 3 boards are duplicated twice.

Here, in detail, is a list of components on each board:

----------------------
Layer 1: (1l) and (1r)
----------------------
Dimensions: 5" x 8"
ID: ROMCH31 A053443 ATARI GAMES (c) 94 MADE IN U.S.A.
Title: "Teenage Kicks Right Through the Night"

Programmable:
16 x 27C040-10 EPROMs, labelled datametl 0-15, 10/19/94 11:08:05
 1 x 27C040-10 EPROM, labelled bootmetl rel 34, 10/19/94 16:22:49
 1 x GAL16V8B, labelled 136103-1500

Logic:
 3 x SN74F245

 |------------------------------------------------------------------|
 |                      datametl4                       datametl12  |
 |      datametl0                       datametl8                   |
 |                      datametl5                       datametl13  |
 |      datametl1                       datametl9                   |
 |                      datametl6                       datametl14  |
 |      datametl2                       datametl10                  |
 |                      datametl7                       datametl15  |
 |      datametl3                       datametl11                  |
 |                                                      bootmetl34  |
 |              SN74F245    SN74F245                                |
 |              136103-1500 SN74F245                                |
 |      |------------------------------|socket                      |
 |      |------------------------------|JROMBUS                     |
 |------------------------------------------------------------------|


----------------------
Layer 2: (2l) and (2r)
----------------------
Dimensions: 5.5" x 8"
ID: CH31.2 A053304 ATARI GAMES (c) 93 MADE IN U.S.A.
Title: "Silly Putty: Thixotropic or Dilatent"

Programmable:
 4 x unpopulated 42-pin sockets (11B-11E)
 1 x unpopulated 32-pin socket (11A)
 1 x GAL16V8A-25, labelled DSP
 1 x GAL16V8A-25, labelled IRQ2
 1 x GAL16V8A-25, labelled XDEC

CPU/DSP:
 1 x TMS320C31PQL DSP
 1 x 33.8688MHz crystal

RAM:
 4 x CY7C199-20 32k*8 SRAM

DAC:
 2 x Asahi Kasei AK4316-VS

Logic:
 1 x SN74F138
 4 x SN74LS374

 |--------------------------------------------------|
 |                                                  |
 |                                                  |
 |  JXBUS                                           |
 |  ||          AK4136-VS   AK4136-VS               |
 |  ||                                              |
 |  ||                                              |
 |  ||  SN74LS374   CY7C199     --------            |
 |  ||  SN74LS374   CY7C199     |320C31|    SN74F138|
 |  ||  SN74LS374   CY7C199     |      |            |
 |  ||  SN74LS374   CY7C199     --------        LED |
 |  ||                                  XDEC        |
 |  ||  11A   11B   11C   11D   11E     IRQ2Q       |
 |                                              LED |
 |                                      DSP         |
 |                                          33.8MHz |
 |      |------------------------------|socket      |
 |      |------------------------------|JROMBUS     |
 |--------------------------------------------------|


----------------------
Layer 3: (3l) and (3r)
----------------------
Dimensions: 9" x 12"
ID: MCUBE A052137 ATARI GAMES (c) 93

Programmable:
 4 x 27C040-10 EPROMs, labelled tgs665e 0-3, 9/28/94 15:53:52
 4 x 27C040-10 EPROMs, labelled st665e 0-3, 9/28/94 15:56:02
 1 x 27C512-IJL EPROM, labelled MTL MANIAX 136103-2308PP
 1 x GAL20V8B-15, labelled 136103-1300

CPU/DSP:
 1 x ADSP-2105 KP-40 DSP
 1 x 10.000MHz crystal
 1 x MC68EC020FG16 CPU
 1 x 14.318180MHz crystal

RAM:
 1 x MK48Z02B-15 ZEROPOWER RAM
 1 x MK48T02B-15 TIMEKEEPER RAM
 4 x MOSEL 62256H-20NC 32k*8 SRAM

Unknown:
 1 x XILINX FPGA XC3142-3 TQ144C X25839M AIG9326
 1 x XILINX 1736DPC, labelled 3302 (checksum?)
 1 x DALLAS DS1232 MicroMonitor

ADCs:
 1 x AD7582KN 12-bit ADC
 1 x ADC0809CCN 8-bit ADC with 8-way mux

Logic:
 1 x SN74F138
 7 x SN74F244
15 x SN74F245
 1 x SN74LS240
 3 x SN74LS259
 5 x SN74LS374
 1 x SN75ALS194
 1 x SN75ALS195
 1 x 74F04PC

Misc:
 1 x 8-position DIP switch
 3 x green LEDs
 2 x red LEDs


------------
Layer 4: (4)
------------
Dimensions: 8" x 18"
ID: TGSMATH A052043 ATARI GAMES (c) 93 MADE IN U.S.A.

Programmable:
 2 x GAL22V10B, labelled 136103-1200
 1 x GAL22V10B, labelled 136103-1202
 1 x GAL22V10B, labelled 136103-1203
 1 x GAL22V10B, labelled 136103-1204
 1 x GAL22V10B, labelled 136103-1205
 1 x GAL22V10B, labelled 136103-1218
 1 x GAL20V8B, labelled 136103-1217
 4 x GAL16V8B, labelled 136103-1219

CPU/DSP:
 4 x DSP32C F33 DSPs, labelled Freda, Gus, Herb, Irene

RAM:
32 x MOSEL 62256H-20NC 32k*8 SRAM
16 x MT5C1008-20 128k*8 SRAM

Logic:
 4 x 74F04PC
 1 x SN74LS74
 2 x SN74LS174
16 x SN74ALS373
 2 x SN74ALS374


------------
Layer 5: (5)
------------
Dimensions: 12" x 18"
ID: ATARI GAMES (c) 93 MADE IN U.S.A. TGS A051985

Programmable:
 8 x 27C040-10, labelled TEX0-7 0
 8 x 27C040-10, labelled TEX0-7 1
 2 x GAL16V8B, labelled 136103-1114
 1 x GAL16V8B, labelled 136103-1116
 1 x GAL22V10B, labelled 136103-1106
 1 x GAL22V10B, labelled 136103-1107
 2 x GAL22V10B, labelled 136103-1108
 2 x GAL22V10B, labelled 136103-1111
 2 x GAL22V10B, labelled 136103-1112
 2 x N82S147 512*8 BPROM, labelled RED
 2 x N82S147 512*8 BPROM, labelled GREEN
 2 x N82S147 512*8 BPROM, labelled BLUE

CPU/DSP:
 2 x TMS34020-40
 1 x unknown crystal
 1 x 16.00000MHz crystal

RAM:
 4 x TMS45160DZ-80 256k*16 DRAM
 4 x TMS55160DGH-70 256k*16 VRAM

Unknown:
 1 x HP FPGA 1FY5-0003 9351-HONG KONG NPFY5B5880
 1 x XILINX FPGA XC3190-3 PQ160C X35728M AIG9427
 1 x XILINX FPGA CX4003-6 PQ100C X25788M ASG9325
 2 x XILINX 1765DPC

Logic:
 8 x SN74BCT652
20 x DM74ALS541
 5 x ACT7814-25 64x18 strobed FIFO
 1 x 74F04PC
 4 x 74F273
 1 x SN74ALS2232
 6 x 74HCT374
 1 x 74ALS164


    The board stack drives a two-seat cabinet.
    Each side uses the following CPUs:

    Main:         68EC020
    Network:      ADSP-2105
    2D Engine:    TMS34020
    3D Math:      2 x DSP32C
    Sound (CAGE): TMS320C31

    Two cabinets can be linked together to support 4 players.

    Interrupts:
    IRQ3 = Mathbox CPUs and CAGE
    IRQ4 = TMS34020
    IRQ5 = Network
    IRQ6 = Timer

   The code also supports a board revision (selected by bit 27 of f03000) with
   IRQ2 = Mathbox, IRQ3 = TMS34020, IRQ4 = CAGE

***************************************************************************/

#include "emu.h"

#include "cage.h"

#include "cpu/adsp2100/adsp2100.h"
#include "cpu/m68000/m68020.h"
#include "cpu/tms34010/tms34010.h"
#include "cpu/dsp32/dsp32.h"
#include "machine/input_merger.h"
#include "machine/nvram.h"
#include "machine/timekpr.h"
#include "machine/timer.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"

#include "layout/generic.h"


namespace {

// One side of the cabinet: a complete set of boards with its own monitor, controls and speakers

class metalmx_side_device : public device_t
{
public:
	metalmx_side_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0) ATTR_COLD;

	// strap that identifies the side of the cabinet
	void set_left(bool left) { m_left = left; }

	// network
	auto net_tx() { return m_net_tx_cb.bind(); }
	void net_rx_w(uint16_t data);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset_after_children() override ATTR_COLD;
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;

private:
	required_device<m68ec020_device> m_maincpu;
	required_device<tms34020_device> m_gsp;
	required_device<adsp2105_device> m_adsp;
	required_device_array<dsp32c_device, 2> m_dsp32c;
	required_device<atari_cage_device> m_cage;
	required_device<input_merger_device> m_irq3;
	required_device<timekeeper_device> m_timekeeper;
	required_device<timer_device> m_irq_timer;
	required_device<timer_device> m_adsp_timer;
	required_device<timer_device> m_adsp_sport_timer;
	memory_share_creator<uint8_t> m_zram;
	required_region_ptr<uint8_t> m_adsp_boot;

	required_shared_ptr<uint32_t> m_adsp_internal_program_ram;
	required_shared_ptr<uint32_t> m_gsp_dram;
	required_shared_ptr<uint32_t> m_gsp_vram;
	required_region_ptr<uint16_t> m_texture;
	required_ioport_array<8> m_adc8;
	required_ioport_array<4> m_adc12;

	devcb_write16 m_net_tx_cb;
	bool m_left = true;

	// the swap request is active high on the left side and active low on the right one
	uint8_t dsp_buffer_idle() const { return m_left ? 0 : 2; }

	// 68EC020 <-> ADSP-2105 mailbox
	uint16_t m_net_command = 0;
	uint16_t m_net_reply = 0;
	bool m_net_command_full = false;
	bool m_net_reply_full = false;
	bool m_net_irq = false;
	bool m_net_read_irq = false;
	bool m_net_tx_enable = false;

	// ADSP-2105 on-chip peripherals
	uint16_t m_adsp_control[0x20]{};
	bool m_adsp_timer_enable = false;
	uint16_t m_sport_tx = 0;
	uint16_t m_sport_shift = 0;
	uint16_t m_sport_rx = 0;
	bool m_sport_tx_full = false;
	bool m_sport_busy = false;

	uint8_t m_dsp_buffer = 0;

	// 3D engine
	struct vertex
	{
		double y;
		double w;           // 1/z
		double u, v;        // 0x40 per texel, plus 0x40
		double color[3];    // 0-ffff
	};

	struct edge
	{
		int32_t x;          // 16.16
		int32_t dxdy;
		uint8_t from, to;   // vertices at the ends
	};

	uint16_t m_fifo_latch = 0;
	uint32_t m_tgs_command[16]{};
	uint8_t m_tgs_count = 0;
	uint32_t m_tgs_regs[3]{};
	bool m_tgs_textured = false;
	vertex m_tgs_vertex[8]{};
	edge m_tgs_edge[2]{};

	emu_timer *m_swap_timer = nullptr;
	uint8_t m_adc_latch = 0;
	uint16_t m_adc12_data = 0;
	uint8_t m_timer_latch = 0;

	uint32_t watchdog_r();
	void shifter_w(uint32_t data);
	void motor_w(uint32_t data);
	void reset_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	uint32_t sound_data_r(offs_t offset, uint32_t mem_mask = ~0);
	void sound_data_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	template<int Chip> void dsp32c_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	template<int Chip> uint32_t dsp32c_r(offs_t offset, uint32_t mem_mask = ~0);
	void dsp_buffer_w(uint32_t data);
	void dsp_fifo_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	void tgs_reset();
	void tgs_execute();
	void tgs_load_edge(int which, uint32_t x, uint32_t dxdy, uint8_t from, uint8_t to);
	void tgs_draw_trapezoid(int y, int height);
	void vblank_w(int state);
	TIMER_CALLBACK_MEMBER(swap_buffers);
	void host_gsp_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	uint32_t host_gsp_r(offs_t offset);
	uint32_t host_dram_r(offs_t offset);
	void host_dram_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	uint32_t host_vram_r(offs_t offset);
	void host_vram_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	void timer_w(offs_t offset, uint32_t data);
	void timer_ack_w(uint32_t data);
	TIMER_DEVICE_CALLBACK_MEMBER(irq_timer);
	void adc_latch_w(offs_t offset, uint32_t data);
	uint32_t adc8_r();
	uint32_t adc12_r();
	void adc12_start_w(uint32_t data);
	uint8_t zram_r(offs_t offset);
	void zram_w(offs_t offset, uint8_t data);

	void adsp_boot(int page);
	void net_reset_w(uint32_t data);
	uint32_t net_status_r();
	void net_irq_ack_w(uint32_t data);
	uint32_t net_data_r();
	void net_data_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	TIMER_CALLBACK_MEMBER(net_command_sync);
	TIMER_CALLBACK_MEMBER(net_read_sync);
	void net_irq2();
	uint16_t adsp_command_r();
	void adsp_reply_w(uint16_t data);
	uint16_t adsp_status_r();
	void adsp_control_w(offs_t offset, uint16_t data);
	uint16_t adsp_control_reg_r(offs_t offset);
	void adsp_control_reg_w(offs_t offset, uint16_t data);
	void adsp_peripheral_reset();
	void adsp_timer_enable_w(int state);
	uint16_t adsp_timer_count();
	void adsp_timer_update();
	TIMER_DEVICE_CALLBACK_MEMBER(adsp_timer_tick);
	void adsp_sport_tx_w(offs_t offset, uint32_t data);
	void adsp_sport_load();
	TIMER_DEVICE_CALLBACK_MEMBER(adsp_sport_tick);

	void cage_irq_callback(uint8_t data);
	TMS340X0_SCANLINE_IND16_CB_MEMBER(scanline_update);
	void adsp_data_map(address_map &map) ATTR_COLD;
	void adsp_program_map(address_map &map) ATTR_COLD;
	void dsp32c_1_map(address_map &map) ATTR_COLD;
	void dsp32c_2_map(address_map &map) ATTR_COLD;
	void gsp_map(address_map &map) ATTR_COLD;
	void main_map(address_map &map) ATTR_COLD;
};


class metalmx_state : public driver_device
{
public:
	metalmx_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_left(*this, "left_side"),
		m_right(*this, "right_side")
	{ }

	void metalmx(machine_config &config) ATTR_COLD;

private:
	required_device<metalmx_side_device> m_left;
	required_device<metalmx_side_device> m_right;
};

} // anonymous namespace

DEFINE_DEVICE_TYPE_PRIVATE(METALMX_SIDE, metalmx_side_device, metalmx_side_device, "metalmx_side", "Metal Maniax cabinet side")

namespace {

metalmx_side_device::metalmx_side_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock) :
	device_t(mconfig, METALMX_SIDE, tag, owner, clock),
	m_maincpu(*this, "maincpu"),
	m_gsp(*this, "gsp"),
	m_adsp(*this, "adsp"),
	m_dsp32c(*this, "dsp32c_%u", 1U),
	m_cage(*this, "cage"),
	m_irq3(*this, "irq3"),
	m_timekeeper(*this, "timekeeper"),
	m_irq_timer(*this, "irq_timer"),
	m_adsp_timer(*this, "adsp_timer"),
	m_adsp_sport_timer(*this, "adsp_sport_timer"),
	m_zram(*this, "zram", 0x800, ENDIANNESS_BIG),
	m_adsp_boot(*this, ":adspboot"),
	m_adsp_internal_program_ram(*this, "adsp_intprog"),
	m_gsp_dram(*this, "gsp_dram"),
	m_gsp_vram(*this, "gsp_vram"),
	m_texture(*this, ":tex"),
	m_adc8(*this, "ADC8.%u", 0U),
	m_adc12(*this, "ADC12.%u", 0U),
	m_net_tx_cb(*this)
{
}


/*************************************
 *
 *  Video hardware (move to /video)
 *
 *************************************/

TMS340X0_SCANLINE_IND16_CB_MEMBER(metalmx_side_device::scanline_update)
{
	// 16 bits per pixel; the game flips between two pages, 80000 bytes apart
	uint32_t address = ((uint32_t(params->rowaddr) << 16) | params->coladdr) >> 5;
	uint16_t *dest = &bitmap.pix(scanline, params->heblnk);

	for (int x = params->heblnk; x < params->hsblnk; x += 2)
	{
		uint32_t const data = m_gsp_vram[address++ & 0x3ffff];
		*dest++ = data & 0xffff;
		*dest++ = data >> 16;
	}
}


/*************************************
 *
 *  3D engine
 *
 *************************************/

// The DSPs do all of the geometry, including the slopes of the edges, and send commands through
// a FIFO. The engine fills trapezoids in the hidden page of the frame buffer of the GSP, which
// has already drawn the background, and will draw the text later. There is no depth buffer: the
// DSPs sort the polygons.
//
// Commands are 32 bits wide, with the number of data words that follow in bits 16-19:
//
//  0080rrrr  write register r (one data word)
//            0 = bit 0: drawing enable?, bit 5: page to draw to
//            1 = texture: bits 0-7: Y / 32, bits 8-11: width, bits 12-15: height (0x400 >> n)
//            2 = texture X
//  1xxxabcd  draw a trapezoid: start line and height, then the edges, and an unknown value for
//            each edge if they have a 1/z
//            bit 24 = new right edge, bit 25 = new left edge, bit 26 = edges have a 1/z
//            a-b, c-d = vertices at the ends of the left and right edge (bit 3 of a is always set)
//  2010xxxx  mode: bit 13 = texture enable
//  2813000n  vertex n: Y, color (red and green, blue)
//  2912xxxx  ? (always fffe, might be the transparent color)
//  2a13xxxx  ? (always 512 x 512, might be the scale of the texture coordinates)
//  2c16000n  vertex n: Y, 1/z, ?, texture coordinates, color
//  4010xxxx  ? (sent in groups, probably to flush the pipeline)

void metalmx_side_device::dsp_fifo_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	// the DSP always writes the lower half first
	if (ACCESSING_BITS_0_15)
		m_fifo_latch = data;
	if (!ACCESSING_BITS_16_31)
		return;

	m_tgs_command[m_tgs_count++] = (data & 0xffff0000) | m_fifo_latch;

	int const length = (BIT(m_tgs_command[0], 16, 16) == 0x0080) ? 1 : BIT(m_tgs_command[0], 16, 4);
	if (m_tgs_count > length)
	{
		tgs_execute();
		m_tgs_count = 0;
	}
}

void metalmx_side_device::tgs_reset()
{
	m_tgs_count = 0;
	m_tgs_textured = false;
	std::fill(std::begin(m_tgs_regs), std::end(m_tgs_regs), 0);
	std::fill(std::begin(m_tgs_vertex), std::end(m_tgs_vertex), vertex{ });
	std::fill(std::begin(m_tgs_edge), std::end(m_tgs_edge), edge{ });
}

void metalmx_side_device::tgs_execute()
{
	uint32_t const command = m_tgs_command[0];
	uint32_t const *const data = &m_tgs_command[1];

	switch (command >> 16)
	{
	case 0x0080:
		if (BIT(command, 0, 16) < std::size(m_tgs_regs))
			m_tgs_regs[BIT(command, 0, 16)] = data[0];
		else
			logerror("3D engine: write to unknown register %04x = %08x\n", BIT(command, 0, 16), data[0]);
		break;

	case 0x1116: case 0x1216: case 0x131a:
	case 0x1519: case 0x1619: case 0x171f:
		{
			uint32_t const *src = &data[1];
			int const edge_length = BIT(command, 26) ? 6 : 4;
			if (BIT(command, 25))
			{
				tgs_load_edge(0, src[0], src[1], BIT(command, 12, 3), BIT(command, 8, 3));
				src += edge_length;
			}
			if (BIT(command, 24))
				tgs_load_edge(1, src[0], src[1], BIT(command, 4, 3), BIT(command, 0, 3));
			tgs_draw_trapezoid(data[0] >> 16, data[0] & 0xffff);
		}
		break;

	case 0x2010:
		m_tgs_textured = BIT(command, 13);
		break;

	case 0x2813:
	case 0x2c16:
		{
			vertex &v = m_tgs_vertex[command & 7];
			bool const perspective = BIT(command, 26);
			uint32_t const *const color = &data[perspective ? 4 : 1];
			v.y = data[0] / 65536.0;
			v.w = perspective ? (data[1] / 65536.0) : 1.0;
			v.u = perspective ? (data[3] >> 16) : 0;
			v.v = perspective ? (data[3] & 0xffff) : 0;
			v.color[0] = color[0] >> 16;
			v.color[1] = color[0] & 0xffff;
			v.color[2] = color[1] >> 16;
		}
		break;

	case 0x2912:
	case 0x2a13:
	case 0x4010:
		break;

	default:
		logerror("3D engine: unknown command %08x\n", command);
		break;
	}
}

void metalmx_side_device::tgs_load_edge(int which, uint32_t x, uint32_t dxdy, uint8_t from, uint8_t to)
{
	edge &e = m_tgs_edge[which];
	e.x = x;
	e.dxdy = dxdy;
	e.from = from;
	e.to = to;

	// the fraction goes from just above 0 up to 1, so 0 really means 1
	if (!(dxdy & 0xffff))
		e.dxdy += 0x10000;
}

void metalmx_side_device::tgs_draw_trapezoid(int y, int height)
{
	// parameters that are linear on the screen
	enum { W, U, V, R, G, B, PARAMS };

	auto const edge_params =
			[this] (edge const &e, int line, double (&result)[PARAMS])
			{
				vertex const &a = m_tgs_vertex[e.from];
				vertex const &b = m_tgs_vertex[e.to];
				double const t = (b.y != a.y) ? std::clamp((line - a.y) / (b.y - a.y), 0.0, 1.0) : 0.0;
				auto const lerp = [t] (double from, double to) { return from + (to - from) * t; };
				result[W] = lerp(a.w, b.w);
				result[U] = lerp(a.u * a.w, b.u * b.w);
				result[V] = lerp(a.v * a.w, b.v * b.w);
				for (int i = 0; i < 3; i++)
					result[R + i] = lerp(a.color[i], b.color[i]);
			};

	int const tex_width_mask = (0x400 >> BIT(m_tgs_regs[1], 8, 4)) - 1;
	int const tex_height_mask = (0x400 >> BIT(m_tgs_regs[1], 12, 4)) - 1;
	int const tex_x = m_tgs_regs[2];
	int const tex_y = BIT(m_tgs_regs[1], 0, 8) << 5;
	uint32_t *const page = &m_gsp_vram[BIT(m_tgs_regs[0], 5) ? 0x20000 : 0];

	edge &left = m_tgs_edge[0];
	edge &right = m_tgs_edge[1];
	for (int line = y; line < y + height; line++, left.x += left.dxdy, right.x += right.dxdy)
	{
		// the pixels under the edges themselves are not drawn
		int const x0 = (left.x >> 16) + 1;
		int const x1 = (right.x >> 16) - 1;
		if (line >= 512 || x1 < x0)
			continue;

		double param[PARAMS], end[PARAMS], step[PARAMS];
		edge_params(left, line, param);
		edge_params(right, line, end);
		int const start = (std::max)(x0, 0);
		for (int i = 0; i < PARAMS; i++)
		{
			step[i] = (end[i] - param[i]) / (std::max)(x1 - x0, 1);
			param[i] += step[i] * (start - x0);
		}

		for (int x = start; x <= (std::min)(x1, 511); x++)
		{
			uint16_t texel = 0xffff;
			if (m_tgs_textured && param[W] > 0)
			{
				int const u = (int(param[U] / param[W]) - 0x40) >> 6;
				int const v = (int(param[V] / param[W]) - 0x40) >> 6;
				texel = m_texture[(((tex_y + (v & tex_height_mask)) & 0x7ff) << 11) | ((tex_x + (u & tex_width_mask)) & 0x7ff)];
			}

			// white is transparent in textures
			if (!m_tgs_textured || texel != 0xffff)
			{
				uint32_t const r = (BIT(texel, 11, 5) * uint32_t(param[R]) + 0x7fff) >> 16;
				uint32_t const g = (BIT(texel, 5, 6) * uint32_t(param[G]) + 0x7fff) >> 16;
				uint32_t const b = (BIT(texel, 0, 5) * uint32_t(param[B]) + 0x7fff) >> 16;
				uint32_t const color = (r << 11) | (g << 5) | b;
				uint32_t &dest = page[(line << 8) | (x >> 1)];
				dest = BIT(x, 0) ? ((dest & 0x0000ffff) | (color << 16)) : ((dest & 0xffff0000) | color);
			}

			for (int i = 0; i < PARAMS; i++)
				param[i] += step[i];
		}
	}
}


/*************************************
 *
 *  Miscellany
 *
 *************************************/

uint32_t metalmx_side_device::watchdog_r()
{
	return 0xffffffff;
}

void metalmx_side_device::shifter_w(uint32_t data)
{
}

void metalmx_side_device::motor_w(uint32_t data)
{
}

void metalmx_side_device::reset_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	if (ACCESSING_BITS_16_31)
	{
		data >>= 16;

		// the reset lines of the two DSPs are swapped between the sides of the cabinet
		int const swap = m_left ? 0 : 1;
		m_dsp32c[0]->set_input_line(INPUT_LINE_RESET, BIT(data, 0 ^ swap) ? CLEAR_LINE : ASSERT_LINE);
		m_dsp32c[1]->set_input_line(INPUT_LINE_RESET, BIT(data, 1 ^ swap) ? CLEAR_LINE : ASSERT_LINE);
		m_gsp->set_input_line(INPUT_LINE_RESET, data & 4 ? CLEAR_LINE : ASSERT_LINE);

		// The external interrupt 1 input is strapped to identify the side of the cabinet.
		// The host reads it from INTPEND, which the GSP core clears on reset.
		m_gsp->set_input_line(0, m_left ? ASSERT_LINE : CLEAR_LINE);
	}
}


/*************************************
 *
 *  Sound I/O
 *
 *************************************/

uint32_t metalmx_side_device::sound_data_r(offs_t offset, uint32_t mem_mask)
{
	uint32_t result = 0;

	if (ACCESSING_BITS_0_15)
		result |= m_cage->control_r();
	if (ACCESSING_BITS_16_31)
		result |= m_cage->main_r() << 16;
	return result;
}

void metalmx_side_device::sound_data_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	if (ACCESSING_BITS_0_15)
		m_cage->control_w(data);
	if (ACCESSING_BITS_16_31)
		m_cage->main_w(data >> 16);
}

void metalmx_side_device::cage_irq_callback(uint8_t data)
{
	m_irq3->in_w<2>(data ? 1 : 0);
}

/*************************************
 *
 *  Host/DSP32C parallel interface
 *
 *************************************/

template<int Chip>
void metalmx_side_device::dsp32c_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	offset <<= 1;

	if (ACCESSING_BITS_0_15)
		offset += 1;
	else if (ACCESSING_BITS_16_31)
		data >>= 16;

	m_dsp32c[Chip]->pio_w(offset, data);
}

template<int Chip>
uint32_t metalmx_side_device::dsp32c_r(offs_t offset, uint32_t mem_mask)
{
	offset <<= 1;

	if (ACCESSING_BITS_0_15)
		offset += 1;

	uint32_t data = m_dsp32c[Chip]->pio_r(offset);

	// Reading PIR releases the DSP, which sets a flag that the host clears a few microseconds
	// later, so the two must stay in step.
	if (offset == 8 && !machine().side_effects_disabled())
	{
		machine().scheduler().perfect_quantum(attotime::from_usec(200));
		machine().scheduler().abort_timeslice();
	}

	if (ACCESSING_BITS_16_31)
		data <<= 16;

	return data;
}


// The DSPs share a 2-bit counter, which advances on any write. Bit 0 is the DSP that owns
// the FIFO of the 3D hardware, bit 1 is set to ask for a buffer swap when the frame is
// complete. A DSP reads it back one bit at a time, and writes again until it reaches the
// value it wants.
void metalmx_side_device::dsp_buffer_w(uint32_t data)
{
	m_dsp_buffer = (m_dsp_buffer + 1) & 3;

	// the DSP checks the value again after writing, before the other one can move it on
	machine().scheduler().perfect_quantum(attotime::from_usec(200));
	machine().scheduler().abort_timeslice();
}

void metalmx_side_device::vblank_w(int state)
{
	// The swap also needs the 2D side to be ready. The DSPs wait for the counter to return
	// to its idle value before drawing the next frame. It also goes through the request value
	// for an instant while the second DSP finishes, so make sure that the value is stable.
	if (state && BIT(m_timer_latch, 3) && m_dsp_buffer == (dsp_buffer_idle() ^ 2))
		m_swap_timer->adjust(attotime::from_usec(5));
}

TIMER_CALLBACK_MEMBER(metalmx_side_device::swap_buffers)
{
	if (m_dsp_buffer == (dsp_buffer_idle() ^ 2))
		m_dsp_buffer = dsp_buffer_idle();
}


/*************************************
 *
 *  Host/TMS34020 accessors
 *
 *************************************/

void metalmx_side_device::host_gsp_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	address_space &gsp_space = m_gsp->space(AS_PROGRAM);

	for (int half = 0; half < 2; half++)
	{
		int const shift = half ? 0 : 16;
		uint16_t const mask = mem_mask >> shift;
		if (!mask)
			continue;

		// the host control registers respond differently to the host than to the GSP itself
		offs_t const reg = offset * 2 + half;
		if (reg == 0x0f)
			m_gsp->host_w(TMS34010_HOST_CONTROL, data >> shift, mask & 0x00ff);
		else if (reg == 0x10)
			m_gsp->host_w(TMS34010_HOST_CONTROL, data >> shift, mask & 0xff00);
		else
			gsp_space.write_word(0xc0000000 + (reg << 4), data >> shift, mask);
	}
}

uint32_t metalmx_side_device::host_gsp_r(offs_t offset)
{
	address_space &gsp_space = m_gsp->space(AS_PROGRAM);

	uint32_t val = gsp_space.read_dword(0xc0000000 + (offset << 5));
	return (val << 16) | (val >> 16);
}


uint32_t metalmx_side_device::host_dram_r(offs_t offset)
{
	return (m_gsp_dram[offset] << 16) | (m_gsp_dram[offset] >> 16);
}

void metalmx_side_device::host_dram_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	data = (data << 16) | (data >> 16);
	mem_mask = (mem_mask << 16) | (mem_mask >> 16);
	COMBINE_DATA(&m_gsp_dram[offset]);
}

uint32_t metalmx_side_device::host_vram_r(offs_t offset)
{
	return (m_gsp_vram[offset] << 16) | (m_gsp_vram[offset] >> 16);
}

void metalmx_side_device::host_vram_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	data = (data << 16) | (data >> 16);
	mem_mask = (mem_mask << 16) | (mem_mask >> 16);
	COMBINE_DATA(&m_gsp_vram[offset]);
}


/*************************************
 *
 *  Timers
 *
 *************************************/

void metalmx_side_device::timer_w(offs_t offset, uint32_t data)
{
	// Addressable latch: A12-A14 select the output, A15 is the value
	// 0 = clock rate (0 = 1ms, 1 = 4ms)
	// 1 = clock source (0 = external, 1 = link clock)
	// 2 = counter rate (0 = 1ms, 1 = 4ms)
	// 3 = allow a frame buffer swap (cleared while the GSP is drawing)
	// 4, 5 = ?
	uint8_t const old = m_timer_latch;
	offset <<= 2;
	m_timer_latch = (m_timer_latch & ~(1 << BIT(offset, 12, 3))) | (BIT(offset, 15) << BIT(offset, 12, 3));

	if (BIT(old ^ m_timer_latch, 0))
	{
		attotime const period = attotime::from_msec(BIT(m_timer_latch, 0) ? 4 : 1);
		m_irq_timer->adjust(period, 0, period);
	}
}

TIMER_DEVICE_CALLBACK_MEMBER(metalmx_side_device::irq_timer)
{
	m_maincpu->set_input_line(M68K_IRQ_6, ASSERT_LINE);
}

void metalmx_side_device::timer_ack_w(uint32_t data)
{
	m_maincpu->set_input_line(M68K_IRQ_6, CLEAR_LINE);
}


/*************************************
 *
 *  Analog inputs
 *
 *************************************/

void metalmx_side_device::adc_latch_w(offs_t offset, uint32_t data)
{
	// Addressable latch: A5-A7 select the output, A8 is the value
	// 0-2 = ADC0809 channel
	// 3   = ADC0809 start
	// 4-5 = AD7582 channel
	// 7   = AD7582 byte select (1 = high)
	offset <<= 2;
	m_adc_latch = (m_adc_latch & ~(1 << BIT(offset, 5, 3))) | (BIT(offset, 8) << BIT(offset, 5, 3));
}

uint32_t metalmx_side_device::adc8_r()
{
	int const channel = m_adc_latch & 7;
	uint32_t data = m_adc8[channel]->read();
	if (channel == 0)
		data = data * 0xff / 100;
	return data << 24;
}

void metalmx_side_device::adc12_start_w(uint32_t data)
{
	m_adc12_data = m_adc12[BIT(m_adc_latch, 4, 2)]->read();
}

uint32_t metalmx_side_device::adc12_r()
{
	return (BIT(m_adc_latch, 7) ? (m_adc12_data >> 8) : (m_adc12_data & 0xff)) << 16;
}


/*************************************
 *
 *  Zero power RAM
 *
 *************************************/

uint8_t metalmx_side_device::zram_r(offs_t offset)
{
	return m_zram[offset];
}

void metalmx_side_device::zram_w(offs_t offset, uint8_t data)
{
	m_zram[offset] = data;
}


/*************************************
 *
 *  Host/ADSP-2105 network interface
 *
 *************************************/

void metalmx_side_device::adsp_boot(int page)
{
	m_adsp->load_boot_data(&m_adsp_boot[page * 0x2000], m_adsp_internal_program_ram);
}

void metalmx_side_device::net_reset_w(uint32_t data)
{
	m_net_command_full = false;
	m_net_reply_full = false;
	m_net_irq = false;
	m_net_read_irq = false;
	m_maincpu->set_input_line(M68K_IRQ_5, CLEAR_LINE);
	m_adsp->set_input_line(ADSP2105_IRQ2, CLEAR_LINE);
	adsp_peripheral_reset();
	adsp_boot(0);
	m_adsp->pulse_input_line(INPUT_LINE_RESET, attotime::zero);
}

uint32_t metalmx_side_device::net_status_r()
{
	// bit 12 = interrupt from the DSP (active low)
	// bit 14 = data from the DSP available
	// bit 15 = data to the DSP not read yet
	uint32_t const result = (m_net_irq ? 0 : 0x1000) | (m_net_reply_full ? 0x4000 : 0) | (m_net_command_full ? 0x8000 : 0);
	return result << 16;
}

void metalmx_side_device::net_irq_ack_w(uint32_t data)
{
	m_net_irq = false;
	m_maincpu->set_input_line(M68K_IRQ_5, CLEAR_LINE);
}

uint32_t metalmx_side_device::net_data_r()
{
	if (!machine().side_effects_disabled())
	{
		m_net_reply_full = false;

		// Lets the DSP send the next word of a longer reply. It disables this right after writing
		// the last one, so the enable must be checked once the DSP has caught up.
		machine().scheduler().synchronize(timer_expired_delegate(FUNC(metalmx_side_device::net_read_sync), this));
	}
	return m_net_reply << 16;
}

void metalmx_side_device::net_data_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	// data goes to f00000 and commands to f00002; both interrupt the DSP
	if (ACCESSING_BITS_16_31)
		data >>= 16;
	m_net_command_full = true;
	machine().scheduler().synchronize(timer_expired_delegate(FUNC(metalmx_side_device::net_command_sync), this), data & 0xffff);
}

TIMER_CALLBACK_MEMBER(metalmx_side_device::net_command_sync)
{
	m_net_command = param;
	net_irq2();
}

TIMER_CALLBACK_MEMBER(metalmx_side_device::net_read_sync)
{
	if (m_net_read_irq)
		net_irq2();
}

void metalmx_side_device::net_irq2()
{
	m_adsp->set_input_line(ADSP2105_IRQ2, CLEAR_LINE);
	m_adsp->set_input_line(ADSP2105_IRQ2, ASSERT_LINE);
}

uint16_t metalmx_side_device::adsp_command_r()
{
	if (!machine().side_effects_disabled())
	{
		m_net_command_full = false;
		m_adsp->set_input_line(ADSP2105_IRQ2, CLEAR_LINE);
	}
	return m_net_command;
}

void metalmx_side_device::adsp_reply_w(uint16_t data)
{
	m_net_reply = data;
	m_net_reply_full = true;
}

uint16_t metalmx_side_device::adsp_status_r()
{
	return (m_net_command_full ? 0x4000 : 0) | (m_net_reply_full ? 0x8000 : 0);
}

void metalmx_side_device::adsp_control_w(offs_t offset, uint16_t data)
{
	switch (offset)
	{
	case 1: // interrupt the host
		m_net_irq = true;
		m_maincpu->set_input_line(M68K_IRQ_5, ASSERT_LINE);
		break;

	case 3: // enable IRQ2 when the host reads a reply
		m_net_read_irq = BIT(data, 0);
		break;

	case 2: // serial port 1 transmit enable (active low)
		m_net_tx_enable = !BIT(data, 0);
		break;

	case 4: // serial port 0 transmit enable (active low)
	default:
		break;
	}
}

// on-chip control registers, at 3fe0-3fff in data memory
enum
{
	S1_AUTOBUF = 0x0f,
	S1_SCLKDIV = 0x11,
	S1_CONTROL = 0x12,
	TIMER_SCALE = 0x1b,
	TIMER_COUNT = 0x1c,
	TIMER_PERIOD = 0x1d,
	SYSCONTROL = 0x1f
};

void metalmx_side_device::adsp_peripheral_reset()
{
	m_adsp_control[S1_AUTOBUF] = 0;
	m_adsp_control[SYSCONTROL] = 0;
	m_adsp->set_sport1_serial(false);
	m_adsp_timer_enable = false;
	m_adsp_timer->adjust(attotime::never);
	m_sport_tx_full = false;
	m_sport_busy = false;
	m_adsp_sport_timer->adjust(attotime::never);
}

uint16_t metalmx_side_device::adsp_control_reg_r(offs_t offset)
{
	return (offset == TIMER_COUNT) ? adsp_timer_count() : m_adsp_control[offset];
}

void metalmx_side_device::adsp_control_reg_w(offs_t offset, uint16_t data)
{
	switch (offset)
	{
	case TIMER_SCALE:
		m_adsp_control[TIMER_COUNT] = adsp_timer_count();
		m_adsp_control[offset] = data & 0xff;
		adsp_timer_update();
		break;

	case TIMER_COUNT:
		m_adsp_control[offset] = data;
		adsp_timer_update();
		break;

	case SYSCONTROL:
		m_adsp_control[offset] = data;
		m_adsp->set_sport1_serial(BIT(data, 10));

		// bit 9 forces a boot from the page in bits 6-8
		if (BIT(data, 9))
		{
			adsp_peripheral_reset();
			m_adsp->pulse_input_line(INPUT_LINE_RESET, attotime::zero);
			adsp_boot(BIT(data, 6, 3));
		}
		break;

	default:
		m_adsp_control[offset] = data;
		break;
	}
}

uint16_t metalmx_side_device::adsp_timer_count()
{
	uint16_t const count = m_adsp_control[TIMER_COUNT];
	if (!m_adsp_timer_enable)
		return count;

	uint64_t const elapsed = m_adsp->attotime_to_cycles(m_adsp_timer->elapsed()) / (m_adsp_control[TIMER_SCALE] + 1);
	return count - std::min<uint64_t>(elapsed, count);
}

void metalmx_side_device::adsp_timer_update()
{
	if (m_adsp_timer_enable)
		m_adsp_timer->adjust(m_adsp->cycles_to_attotime((m_adsp_control[TIMER_COUNT] + 1) * (m_adsp_control[TIMER_SCALE] + 1)));
	else
		m_adsp_timer->adjust(attotime::never);
}

void metalmx_side_device::adsp_timer_enable_w(int state)
{
	m_adsp_control[TIMER_COUNT] = adsp_timer_count();
	m_adsp_timer_enable = state;
	adsp_timer_update();
}

TIMER_DEVICE_CALLBACK_MEMBER(metalmx_side_device::adsp_timer_tick)
{
	m_adsp_control[TIMER_COUNT] = m_adsp_control[TIMER_PERIOD];
	adsp_timer_update();
	m_adsp->set_input_line(ADSP2105_TIMER, ASSERT_LINE);
	m_adsp->set_input_line(ADSP2105_TIMER, CLEAR_LINE);
}

void metalmx_side_device::adsp_sport_tx_w(offs_t offset, uint32_t data)
{
	// only port 1 exists on the ADSP-2105
	if (offset != 1 || !BIT(m_adsp_control[SYSCONTROL], 11))
		return;

	m_sport_tx = data;
	m_sport_tx_full = true;
	if (!m_sport_busy)
		adsp_sport_load();
}

void metalmx_side_device::adsp_sport_load()
{
	// the shifter takes the word, which leaves the transmit register free
	bool interrupt = true;
	m_sport_shift = m_sport_tx;
	m_sport_tx_full = false;
	m_sport_busy = true;

	uint16_t const autobuf = m_adsp_control[S1_AUTOBUF];
	if (BIT(autobuf, 1))
	{
		// the next word comes from a circular buffer, and the interrupt only when it wraps
		int const ireg = BIT(autobuf, 9, 3);
		int const mreg = (ireg & 4) | BIT(autobuf, 7, 2);
		uint16_t const address = m_adsp->state_int(ADSP2100_I0 + ireg);
		int const length = m_adsp->state_int(ADSP2100_L0 + ireg);
		int next = address + util::sext(m_adsp->state_int(ADSP2100_M0 + mreg), 14);

		interrupt = false;
		if (length)
		{
			int mask = 1;
			while (mask < length)
				mask <<= 1;
			int const base = address & ~(mask - 1);
			if (next >= base + length)
			{
				next -= length;
				interrupt = true;
			}
			else if (next < base)
			{
				next += length;
				interrupt = true;
			}
		}

		m_sport_tx = m_adsp->space(AS_DATA).read_word(address);
		m_sport_tx_full = true;
		m_adsp->set_state_int(ADSP2100_I0 + ireg, next & 0x3fff);
	}

	if (interrupt)
	{
		m_adsp->set_input_line(ADSP2105_SPORT1_TX, ASSERT_LINE);
		m_adsp->set_input_line(ADSP2105_SPORT1_TX, CLEAR_LINE);
	}

	int const bits = (m_adsp_control[S1_CONTROL] & 15) + 1;
	m_adsp_sport_timer->adjust(m_adsp->cycles_to_attotime(bits * 2 * (m_adsp_control[S1_SCLKDIV] + 1)));
}

TIMER_DEVICE_CALLBACK_MEMBER(metalmx_side_device::adsp_sport_tick)
{
	if (m_net_tx_enable)
		m_net_tx_cb(m_sport_shift);

	m_sport_busy = false;
	if (m_sport_tx_full)
		adsp_sport_load();
}

void metalmx_side_device::net_rx_w(uint16_t data)
{
	// receive needs the port enabled as a serial port, with the clock from the network
	if ((m_adsp_control[SYSCONTROL] & 0x0c00) != 0x0c00 || BIT(m_adsp_control[S1_CONTROL], 14))
		return;

	m_sport_rx = data;
	m_adsp->set_input_line(ADSP2105_SPORT1_RX, ASSERT_LINE);
	m_adsp->set_input_line(ADSP2105_SPORT1_RX, CLEAR_LINE);
}


/*************************************
 *
 *  Main 68EC020 Memory Map
 *
 *************************************/

void metalmx_side_device::main_map(address_map &map)
{
	map(0x000000, 0x3fffff).rom().region(":maincpu", 0);
	map(0x400000, 0x4000ff).rw(FUNC(metalmx_side_device::host_gsp_r), FUNC(metalmx_side_device::host_gsp_w));
	map(0x600000, 0x6fffff).rw(FUNC(metalmx_side_device::host_dram_r), FUNC(metalmx_side_device::host_dram_w));
	map(0x700000, 0x7fffff).rw(FUNC(metalmx_side_device::host_vram_r), FUNC(metalmx_side_device::host_vram_w));
	map(0x800000, 0x80001f).rw(FUNC(metalmx_side_device::dsp32c_r<1>), FUNC(metalmx_side_device::dsp32c_w<1>));
	map(0x800020, 0x85ffff).noprw();         // Unknown
	map(0x880000, 0x88001f).rw(FUNC(metalmx_side_device::dsp32c_r<0>), FUNC(metalmx_side_device::dsp32c_w<0>));
	map(0x980000, 0x9800ff).w(FUNC(metalmx_side_device::reset_w));
	map(0xb40000, 0xb40003).rw(FUNC(metalmx_side_device::sound_data_r), FUNC(metalmx_side_device::sound_data_w));
	map(0xf00000, 0xf00003).rw(FUNC(metalmx_side_device::net_data_r), FUNC(metalmx_side_device::net_data_w));
	map(0xf01000, 0xf011ff).w(FUNC(metalmx_side_device::adc_latch_w));
	map(0xf02000, 0xf02003).rw(FUNC(metalmx_side_device::watchdog_r), FUNC(metalmx_side_device::shifter_w));
	map(0xf03000, 0xf03003).portr("P1").w(FUNC(metalmx_side_device::motor_w));
	map(0xf04000, 0xf04003).portr("P2");
	map(0xf04000, 0xf041ff).nopw();    // LEDs
	map(0xf05000, 0xf05003).r(FUNC(metalmx_side_device::adc8_r));
	map(0xf05000, 0xf05fff).nopw();    // Lamps
	map(0xf06000, 0xf06003).rw(FUNC(metalmx_side_device::adc12_r), FUNC(metalmx_side_device::adc12_start_w));
	map(0xf08000, 0xf0bfff).noprw();   // TODO: free-running counter, written to reset
	map(0xf15000, 0xf15003).w(FUNC(metalmx_side_device::timer_ack_w));
	map(0xf19000, 0xf19003).w(FUNC(metalmx_side_device::net_reset_w));
	map(0xf1a000, 0xf1a003).nopw();
	map(0xf1b000, 0xf1b003).nopw();
	map(0xf1e000, 0xf1e003).rw(FUNC(metalmx_side_device::net_status_r), FUNC(metalmx_side_device::net_irq_ack_w));
	map(0xf20000, 0xf2ffff).w(FUNC(metalmx_side_device::timer_w));
	map(0xfc0000, 0xfc0fff).rw(m_timekeeper, FUNC(timekeeper_device::read), FUNC(timekeeper_device::write)).umask32(0xff00ff00);
	map(0xfc0000, 0xfc0fff).rw(FUNC(metalmx_side_device::zram_r), FUNC(metalmx_side_device::zram_w)).umask32(0x00ff00ff);
	map(0xfc1000, 0xfc1fff).ram();
	map(0xfc8000, 0xfc8003).nopw();    // Zero power RAM write protect
	map(0xfcc000, 0xfcc003).nopw();    // Zero power RAM write enable
	map(0xfd0000, 0xffffff).ram();         // Scratch RAM
}


/*************************************
 *
 *  Network ADSP-2105 Memory Map
 *
 *************************************/

void metalmx_side_device::adsp_program_map(address_map &map)
{
	// The network code needs twice the memory documented for the ADSP-2105, i.e. what an ADSP-2101 has
	map(0x0000, 0x07ff).ram().share(m_adsp_internal_program_ram);
}

void metalmx_side_device::adsp_data_map(address_map &map)
{
	map(0x2000, 0x2007).w(FUNC(metalmx_side_device::adsp_control_w));
	map(0x2000, 0x2000).r(FUNC(metalmx_side_device::adsp_command_r));
	map(0x2010, 0x2010).w(FUNC(metalmx_side_device::adsp_reply_w));
	map(0x2011, 0x2011).r(FUNC(metalmx_side_device::adsp_status_r));
	map(0x3800, 0x3bff).ram();
	map(0x3fe0, 0x3fff).rw(FUNC(metalmx_side_device::adsp_control_reg_r), FUNC(metalmx_side_device::adsp_control_reg_w));
}


/*************************************
 *
 *  2D Engine TMS34020 Memory Map
 *
 *************************************/

void metalmx_side_device::gsp_map(address_map &map)
{
	map(0x88800000, 0x8880001f).ram(); // ?
	map(0x88c00000, 0x88c0001f).ram(); // ?
	map(0xff000000, 0xff7fffff).ram().share(m_gsp_dram);
	map(0xff800000, 0xffffffff).ram().share(m_gsp_vram);
}


/*************************************
 *
 *  Math Box DSP32C 1 Memory Map
 *
 *************************************/

void metalmx_side_device::dsp32c_1_map(address_map &map)
{
	map.unmap_value_high();
	map(0x000000, 0x03ffff).ram();
	map(0x600000, 0x67ffff).ram();
	map(0x300000, 0x300003).w(FUNC(metalmx_side_device::dsp_buffer_w));
	map(0x700000, 0x700003).nopw();    // LEDs?
	map(0xa00000, 0xa00003).lr32(NAME([this] () -> uint32_t { return BIT(m_dsp_buffer, 0); }));
	map(0xb00000, 0xb00003).lr32(NAME([this] () -> uint32_t { return BIT(m_dsp_buffer, 1); }));
	map(0xc00000, 0xc00003).w(FUNC(metalmx_side_device::dsp_fifo_w));
	map(0xf00000, 0xffffff).ram();         // on-chip RAM is at the top
}

/*************************************
 *
 *  Math Box DSP32C 2 Memory Map
 *
 *************************************/

void metalmx_side_device::dsp32c_2_map(address_map &map)
{
	map.unmap_value_high();
	map(0x000000, 0x03ffff).ram();
	map(0x600000, 0x67ffff).ram();
	map(0x300000, 0x300003).w(FUNC(metalmx_side_device::dsp_buffer_w));
	map(0x700000, 0x700003).nopw();    // LEDs?
	map(0xa00000, 0xa00003).lr32(NAME([this] () -> uint32_t { return BIT(m_dsp_buffer, 0); }));
	map(0xb00000, 0xb00003).lr32(NAME([this] () -> uint32_t { return BIT(m_dsp_buffer, 1); }));
	map(0xc00000, 0xc00003).w(FUNC(metalmx_side_device::dsp_fifo_w));
	map(0xf00000, 0xffffff).ram();         // on-chip RAM is at the top
}


/*************************************
 *
 *  Input definitions
 *
 *************************************/

static INPUT_PORTS_START( metalmx_left )
	PORT_START("P1")
	PORT_BIT( 0x00000001, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000002, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000004, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000008, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000010, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000020, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000040, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000080, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000100, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000200, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000400, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000800, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00001000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00002000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00004000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00008000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	// COINS
	PORT_BIT( 0x00010000, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x00020000, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x00040000, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x00080000, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x00100000, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x00200000, IP_ACTIVE_HIGH, IPT_SERVICE ) PORT_TOGGLE
	PORT_BIT( 0x00400000, IP_ACTIVE_LOW, IPT_COIN2 )
	PORT_BIT( 0x00800000, IP_ACTIVE_LOW, IPT_COIN1 )

	// AUX
	PORT_BIT( 0x01000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x02000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x04000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x08000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x10000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x20000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x40000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )
	PORT_BIT( 0x80000000, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	PORT_START("P2")
	PORT_BIT( 0x00000001, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000002, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000004, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000008, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000010, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000020, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000040, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000080, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000100, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000200, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000400, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00000800, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00001000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00002000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00004000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00008000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00010000, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_NAME("P1 Gear Shift") PORT_TOGGLE
	PORT_BIT( 0x00020000, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_NAME("P1 Fire")
	PORT_BIT( 0x00040000, IP_ACTIVE_LOW, IPT_BUTTON3 ) PORT_NAME("P1 View Change")
	PORT_BIT( 0x00080000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00100000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00200000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00400000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x00800000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x01000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x02000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x04000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x08000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x10000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x20000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x40000000, IP_ACTIVE_LOW, IPT_UNKNOWN )
	PORT_BIT( 0x80000000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START("ADC8.0")    // volume pot inside the cabinet, in percent
	PORT_ADJUSTER( 100, "Left Cabinet Volume" )

	PORT_START("ADC8.1")
	PORT_BIT( 0xff, 0x80, IPT_UNKNOWN )

	PORT_START("ADC8.2")    // the reading falls when the pedal is pressed
	PORT_BIT( 0xff, 0x00, IPT_PEDAL ) PORT_MINMAX(0x00, 0xff) PORT_INVERT PORT_SENSITIVITY(100) PORT_KEYDELTA(20) PORT_CODE_INC(KEYCODE_UP) PORT_NAME("P1 Throttle")

	PORT_START("ADC8.3")
	PORT_BIT( 0xff, 0x80, IPT_UNKNOWN )

	PORT_START("ADC8.4")
	PORT_BIT( 0xff, 0x80, IPT_UNKNOWN )

	PORT_START("ADC8.5")
	PORT_BIT( 0xff, 0x80, IPT_UNKNOWN )

	PORT_START("ADC8.6")
	PORT_BIT( 0xff, 0x80, IPT_UNKNOWN )

	PORT_START("ADC8.7")
	PORT_BIT( 0xff, 0x80, IPT_UNKNOWN )

	PORT_START("ADC12.0")
	PORT_BIT( 0xfff, 0x800, IPT_PADDLE ) PORT_MINMAX(0x000, 0xfff) PORT_SENSITIVITY(100) PORT_KEYDELTA(80) PORT_NAME("P1 Steering Wheel")

	PORT_START("ADC12.1")
	PORT_BIT( 0xfff, 0x800, IPT_UNKNOWN )

	PORT_START("ADC12.2")
	PORT_BIT( 0xfff, 0x800, IPT_UNKNOWN )

	PORT_START("ADC12.3")
	PORT_BIT( 0xfff, 0x800, IPT_UNKNOWN )
INPUT_PORTS_END

static INPUT_PORTS_START( metalmx_right )
	PORT_INCLUDE( metalmx_left )

	PORT_MODIFY("P1")
	PORT_BIT( 0x00400000, IP_ACTIVE_LOW, IPT_COIN4 )
	PORT_BIT( 0x00800000, IP_ACTIVE_LOW, IPT_COIN3 )

	PORT_MODIFY("P2")
	PORT_BIT( 0x00010000, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_PLAYER(2) PORT_NAME("P2 Gear Shift") PORT_TOGGLE
	PORT_BIT( 0x00020000, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_PLAYER(2) PORT_NAME("P2 Fire")
	PORT_BIT( 0x00040000, IP_ACTIVE_LOW, IPT_BUTTON3 ) PORT_PLAYER(2) PORT_NAME("P2 View Change")

	PORT_MODIFY("ADC8.0")
	PORT_ADJUSTER( 100, "Right Cabinet Volume" )

	PORT_MODIFY("ADC8.2")
	PORT_BIT( 0xff, 0x00, IPT_PEDAL ) PORT_MINMAX(0x00, 0xff) PORT_INVERT PORT_SENSITIVITY(100) PORT_KEYDELTA(20) PORT_PLAYER(2) PORT_CODE_INC(KEYCODE_R) PORT_NAME("P2 Throttle")

	PORT_MODIFY("ADC12.0")
	PORT_BIT( 0xfff, 0x800, IPT_PADDLE ) PORT_MINMAX(0x000, 0xfff) PORT_SENSITIVITY(100) PORT_KEYDELTA(80) PORT_PLAYER(2) PORT_NAME("P2 Steering Wheel")
INPUT_PORTS_END

ioport_constructor metalmx_side_device::device_input_ports() const
{
	return m_left ? INPUT_PORTS_NAME( metalmx_left ) : INPUT_PORTS_NAME( metalmx_right );
}


/*************************************
 *
 *  Machine driver
 *
 *************************************/

void metalmx_side_device::device_add_mconfig(machine_config &config)
{
	M68EC020(config, m_maincpu, XTAL(14'318'181));
	m_maincpu->set_addrmap(AS_PROGRAM, &metalmx_side_device::main_map);

	ADSP2105(config, m_adsp, XTAL(10'000'000));
	m_adsp->set_addrmap(AS_PROGRAM, &metalmx_side_device::adsp_program_map);
	m_adsp->set_addrmap(AS_DATA, &metalmx_side_device::adsp_data_map);
	m_adsp->timer_fired().set(FUNC(metalmx_side_device::adsp_timer_enable_w));
	m_adsp->sport_tx().set(FUNC(metalmx_side_device::adsp_sport_tx_w));
	m_adsp->sport_rx().set([this] (offs_t offset) -> uint32_t { return (offset == 1) ? m_sport_rx : 0; });

	TIMER(config, m_adsp_timer).configure_generic(FUNC(metalmx_side_device::adsp_timer_tick));
	TIMER(config, m_adsp_sport_timer).configure_generic(FUNC(metalmx_side_device::adsp_sport_tick));

	TMS34020(config, m_gsp, 40'000'000);         // Unverified
	m_gsp->set_addrmap(AS_PROGRAM, &metalmx_side_device::gsp_map);
	m_gsp->set_halt_on_reset(true);
	m_gsp->set_pixel_clock(8'000'000);         // Unverified, gives 60Hz
	m_gsp->set_pixels_per_clock(2);
	m_gsp->set_scanline_ind16_callback(FUNC(metalmx_side_device::scanline_update));
	m_gsp->set_screen("screen");
	m_gsp->output_int().set_inputline(m_maincpu, M68K_IRQ_4);

	// shared by the math DSPs and CAGE
	INPUT_MERGER_ANY_HIGH(config, m_irq3).output_handler().set_inputline(m_maincpu, M68K_IRQ_3);

	M48T02(config, m_timekeeper, 0);
	NVRAM(config, "zram", nvram_device::DEFAULT_ALL_0);

	TIMER(config, m_irq_timer).configure_periodic(FUNC(metalmx_side_device::irq_timer), attotime::from_msec(1));

	DSP32C(config, m_dsp32c[0], 40'000'000);      // Unverified
	m_dsp32c[0]->set_addrmap(AS_PROGRAM, &metalmx_side_device::dsp32c_1_map);
	m_dsp32c[0]->out_cb().set([this] (uint32_t data) { m_irq3->in_w<0>(data & DSP32_OUTPUT_PIF ? 1 : 0); });

	DSP32C(config, m_dsp32c[1], 40'000'000);      // Unverified
	m_dsp32c[1]->set_addrmap(AS_PROGRAM, &metalmx_side_device::dsp32c_2_map);
	m_dsp32c[1]->out_cb().set([this] (uint32_t data) { m_irq3->in_w<1>(data & DSP32_OUTPUT_PIF ? 1 : 0); });

	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(16'000'000, 640, 114, 626, 417, 29, 413); // as programmed by the game
	screen.set_screen_update(m_gsp, FUNC(tms34020_device::tms340x0_ind16));
	screen.set_palette("palette");
	screen.screen_vblank().set(FUNC(metalmx_side_device::vblank_w));

	PALETTE(config, "palette", palette_device::RGB_565);

	// TODO: copied from atarigt.cpp; Same configurations as T-Mek?
	// 5 Channel output (4 Channel input connected to Quad Amp PCB)
	SPEAKER(config, "speaker", 4).front().headrest_left(2).headrest_right(3);
	//SPEAKER(config, "subwoofer").lfe(); Not implemented, Quad Amp PCB output;

	ATARI_CAGE(config, m_cage);
	m_cage->set_rom_regions(":cage:boot", ":cage");
	m_cage->set_speedup(0); // TODO: speedup address
	m_cage->irq_handler().set(FUNC(metalmx_side_device::cage_irq_callback));
	m_cage->add_route(0, "speaker", 1.0, 1); // Foward Right
	m_cage->add_route(1, "speaker", 1.0, 2); // Back Left
	m_cage->add_route(2, "speaker", 1.0, 0); // Foward Left
	m_cage->add_route(3, "speaker", 1.0, 3); // Back Right
}


void metalmx_state::metalmx(machine_config &config)
{
	// a word takes 6.4us on the network, and its first one comes about 10us after a DSP
	// starts to transmit
	config.set_maximum_quantum(attotime::from_usec(10));

	// Both sides are needed: they are the first two nodes of a network, and the left one is
	// the master. Another cabinet could be linked as nodes 3 and 4.
	METALMX_SIDE(config, m_left);
	m_left->set_left(true);
	m_left->net_tx().set(m_right, FUNC(metalmx_side_device::net_rx_w));

	METALMX_SIDE(config, m_right);
	m_right->set_left(false);
	m_right->net_tx().set(m_left, FUNC(metalmx_side_device::net_rx_w));
}


void metalmx_side_device::device_start()
{
	m_swap_timer = timer_alloc(FUNC(metalmx_side_device::swap_buffers), this);

	save_item(NAME(m_net_command));
	save_item(NAME(m_net_reply));
	save_item(NAME(m_net_command_full));
	save_item(NAME(m_net_reply_full));
	save_item(NAME(m_net_irq));
	save_item(NAME(m_net_read_irq));
	save_item(NAME(m_net_tx_enable));
	save_item(NAME(m_adsp_control));
	save_item(NAME(m_adsp_timer_enable));
	save_item(NAME(m_sport_tx));
	save_item(NAME(m_sport_shift));
	save_item(NAME(m_sport_rx));
	save_item(NAME(m_sport_tx_full));
	save_item(NAME(m_sport_busy));
	save_item(NAME(m_dsp_buffer));
	save_item(NAME(m_fifo_latch));
	save_item(NAME(m_tgs_command));
	save_item(NAME(m_tgs_count));
	save_item(NAME(m_tgs_regs));
	save_item(NAME(m_tgs_textured));
	save_item(STRUCT_MEMBER(m_tgs_vertex, y));
	save_item(STRUCT_MEMBER(m_tgs_vertex, w));
	save_item(STRUCT_MEMBER(m_tgs_vertex, u));
	save_item(STRUCT_MEMBER(m_tgs_vertex, v));
	save_item(STRUCT_MEMBER(m_tgs_vertex, color));
	save_item(STRUCT_MEMBER(m_tgs_edge, x));
	save_item(STRUCT_MEMBER(m_tgs_edge, dxdy));
	save_item(STRUCT_MEMBER(m_tgs_edge, from));
	save_item(STRUCT_MEMBER(m_tgs_edge, to));
	save_item(NAME(m_adc_latch));
	save_item(NAME(m_adc12_data));
	save_item(NAME(m_timer_latch));
}

void metalmx_side_device::device_reset_after_children()
{
	m_dsp32c[0]->set_input_line(INPUT_LINE_RESET, ASSERT_LINE);
	m_dsp32c[1]->set_input_line(INPUT_LINE_RESET, ASSERT_LINE);

	m_net_command_full = false;
	m_net_reply_full = false;
	m_net_irq = false;
	m_net_read_irq = false;
	m_net_tx_enable = false;
	m_adc_latch = 0;
	m_timer_latch = 0;
	m_dsp_buffer = dsp_buffer_idle();
	tgs_reset();
	adsp_peripheral_reset();
	adsp_boot(0);
}


/*************************************
 *
 *  ROM definitions
 *
 *************************************/

// The game uses the options before it checks them, so it cannot start from a blank zero power RAM.
// These are the values written by the "reset to factory defaults" options of the test menu, for a
// cabinet that is not linked to another one.  The words are split: high byte in the timekeeper,
// low byte in the zero power RAM.  The words at 01e, 19e and 1ce are checksums.
// The words at 180 and 182 are the ends of the steering wheel travel.  The game narrows them and then
// widens them as the wheel moves, so these values were chosen to start with the wheel centered.
#define METALMX_DEFAULT_NVRAM(side) \
	ROM_REGION( 0x800, side ":timekeeper", ROMREGION_ERASE00 ) \
	ROM_FILL( 0x01e / 2, 1, 0xff ) \
	ROM_FILL( 0x180 / 2, 1, 0x02 ) \
	ROM_FILL( 0x182 / 2, 1, 0x0f ) \
	ROM_FILL( 0x19e / 2, 1, 0xee ) \
	ROM_FILL( 0x1ce / 2, 1, 0xff ) \
	ROM_REGION( 0x800, side ":zram", ROMREGION_ERASE00 ) \
	ROM_FILL( 0x012 / 2, 1, 0x03 ) \
	ROM_FILL( 0x014 / 2, 1, 0x02 ) \
	ROM_FILL( 0x01a / 2, 1, 0x01 ) \
	ROM_FILL( 0x01c / 2, 1, 0x01 ) \
	ROM_FILL( 0x01e / 2, 1, 0xf9 ) \
	ROM_FILL( 0x182 / 2, 1, 0xb7 ) \
	ROM_FILL( 0x19e / 2, 1, 0x49 ) \
	ROM_FILL( 0x1a0 / 2, 1, 0x78 ) \
	ROM_FILL( 0x1a2 / 2, 1, 0x02 ) \
	ROM_FILL( 0x1a4 / 2, 1, 0x0a ) \
	ROM_FILL( 0x1a6 / 2, 1, 0x1e ) \
	ROM_FILL( 0x1a8 / 2, 1, 0x01 ) \
	ROM_FILL( 0x1aa / 2, 1, 0x02 ) \
	ROM_FILL( 0x1ac / 2, 1, 0x02 ) \
	ROM_FILL( 0x1b0 / 2, 1, 0x04 ) \
	ROM_FILL( 0x1b4 / 2, 1, 0x05 ) \
	ROM_FILL( 0x1b6 / 2, 1, 0x02 ) \
	ROM_FILL( 0x1ba / 2, 1, 0x01 ) \
	ROM_FILL( 0x1be / 2, 1, 0x01 ) \
	ROM_FILL( 0x1ce / 2, 1, 0x4c )

ROM_START( metalmx )
/* ------------------------------------------------
    MCUBE A052137 (there are 2 of these boards)
-------------------------------------------------*/
	ROM_REGION32_BE( 0x400000, "maincpu", 0 )
	ROM_LOAD32_BYTE( "st665e.0",  0x000000, 0x80000, CRC(b2a90fd0) SHA1(ae483ab0aa68493904ea8d1906e22fdaa16a8a27) )
	ROM_LOAD32_BYTE( "st665e.1",  0x000001, 0x80000, CRC(559fecb7) SHA1(092e7e358d02f179a59849db0cafad0b4a95c0ed) )
	ROM_LOAD32_BYTE( "st665e.2",  0x000002, 0x80000, CRC(ee64b773) SHA1(8b1f51450804f16e73045ac9198daa7bd92d993b) )
	ROM_LOAD32_BYTE( "st665e.3",  0x000003, 0x80000, CRC(42b78cde) SHA1(a441fcd1cd34e1a8234be44ab33e56fbb73bac79) )

	ROM_LOAD32_BYTE( "tgs665e.0", 0x200000, 0x80000, CRC(2a4102f1) SHA1(2d21956b27cc9ac3d418f4595c1b8aa08a0298f6) )
	ROM_LOAD32_BYTE( "tgs665e.1", 0x200001, 0x80000, CRC(7d0eff8f) SHA1(c815cfa55619c3363c86c843047fe8487daaa6c1) )
	ROM_LOAD32_BYTE( "tgs665e.2", 0x200002, 0x80000, CRC(3f965f1a) SHA1(7333e1cd5a9428d78236a5532b6a60203fd1485b) )
	ROM_LOAD32_BYTE( "tgs665e.3", 0x200003, 0x80000, CRC(bb0ea984) SHA1(92a273675b32a2e1782012d49a404c9e8658eb2d) )

	ROM_REGION( 0x10000, "adspboot", 0 )
	ROM_LOAD( "103-2308.bin", 0x00000, 0x10000, CRC(af1781d0) SHA1(f3f69e2fd83a949b447b71410ba9e165229e5aad) )

	ROM_REGION( 0x80000, "mcube_pals", 0 )
	ROM_LOAD( "103-1300.bin",  0x000, 0x157, CRC(eec18a29) SHA1(cc41cc921f59d385df805217f3b09bc289379f79) )

/* ------------------------------------------------
    ROMCH31 A053443 (there are 2 of these boards)
-------------------------------------------------*/
	ROM_REGION32_LE( 0x200000, "cage:boot", 0 )
	ROM_LOAD32_BYTE( "bootmetl.r34", 0x00000, 0x80000, CRC(ec799644) SHA1(32c77abb70fee1da8e3d7141bce2032e73e0eb35) )

	ROM_REGION32_LE( 0x1000000, "cage", ROMREGION_ERASE00 )
	ROM_LOAD32_BYTE( "datametl.0",  0x400003, 0x80000, CRC(004dc445) SHA1(e52e539cc38afa917d1c769f9ad1794f4bd833b2) )
	ROM_LOAD32_BYTE( "datametl.1",  0x400002, 0x80000, CRC(e0465fc5) SHA1(cd8584e48b6cf33bc103cdfdb68d32eef3f2bec5) )
	ROM_LOAD32_BYTE( "datametl.2",  0x400001, 0x80000, CRC(2fb4b470) SHA1(b5ec1f9579200684cfd7e46c7774687df9330e19) )
	ROM_LOAD32_BYTE( "datametl.3",  0x400000, 0x80000, CRC(00f2bab2) SHA1(20ee4b185c9ac637be28cdc96c003c8f3c7ba3ee) )
	ROM_LOAD32_BYTE( "datametl.4",  0x600003, 0x80000, CRC(45f3d3ed) SHA1(cc83e61f4572ebe0a32c12b7c463daa1db0b7d09) )
	ROM_LOAD32_BYTE( "datametl.5",  0x600002, 0x80000, CRC(866bad4d) SHA1(67ed2f183a8e0424ca8963032d34c24c1f0a1e9a) )
	ROM_LOAD32_BYTE( "datametl.6",  0x600001, 0x80000, CRC(82c52a2f) SHA1(4250749c5e7281248315986150040f00529439c4) )
	ROM_LOAD32_BYTE( "datametl.7",  0x600000, 0x80000, CRC(6d4f81ab) SHA1(94fcad3f9348e95022327562803583b2e0b94caa) )
	ROM_LOAD32_BYTE( "datametl.8",  0x800003, 0x80000, CRC(697dda37) SHA1(2d5b8c1c5ce52f10472c3bb0c4aa3d14cb67be27) )
	ROM_LOAD32_BYTE( "datametl.9",  0x800002, 0x80000, CRC(a54ab7a9) SHA1(c2cba71188aec74766413961aa78444e64005634) )
	ROM_LOAD32_BYTE( "datametl.10", 0x800001, 0x80000, CRC(532ace72) SHA1(84f3b112a7edba794c9ce7fdd0d81c57157203c8) )
	ROM_LOAD32_BYTE( "datametl.11", 0x800000, 0x80000, CRC(3a7ce25d) SHA1(2dc4cad858207b645b4cb71ce5be74e3ce5383d3) )
	ROM_LOAD32_BYTE( "datametl.12", 0xa00003, 0x80000, CRC(13b2b1c7) SHA1(ab37b04e04b8a6a6929e5f039c2bcf6fbd330545) )
	ROM_LOAD32_BYTE( "datametl.13", 0xa00002, 0x80000, CRC(e8894400) SHA1(7c094502404b897347950f943c79f6fa80c984a1) )
	ROM_LOAD32_BYTE( "datametl.14", 0xa00001, 0x80000, CRC(709df01f) SHA1(639d8d4cf79ae7e0406d11ed1c475986f3e595f6) )
	ROM_LOAD32_BYTE( "datametl.15", 0xa00000, 0x80000, CRC(c55dbfbf) SHA1(63de1b24f5024e94601bcdffa7a3e418a195342f) )

	ROM_REGION( 0x80000, "cage_rom_pals", 0 )
	ROM_LOAD( "103-1500.bin",  0x000, 0x117, CRC(9883af90) SHA1(62b4a0cce5832628149c48e6810055ad3919cc5b) )

/* ------------------------------------------------
    CH31.2 A053304 (there are 2 of these boards)
-------------------------------------------------*/
	ROM_REGION( 0x80000, "cage_pals", 0 )
	ROM_LOAD( "dsp.bin",   0x000, 0x117, CRC(321b5250) SHA1(8d9c2ed9b0375c4624ea3efa80ba0a78135b756c) )
	ROM_LOAD( "irq2q.bin", 0x000, 0x117, CRC(983cb6e1) SHA1(0222fd2b79691b3b249f6b353f5687be83e291a7) )
	ROM_LOAD( "xdec.bin",  0x000, 0x117, CRC(fcb37143) SHA1(c95a6714f151868d42722684c8b67e9356f70544) )

/* ------------------------------------------------
    TGSMATH A052043
-------------------------------------------------*/
	ROM_REGION( 0x80000, "tgsmath_pals", 0 )
	ROM_LOAD( "103-1200.bin",  0x000, 0x2e5, CRC(cf1d4df4) SHA1(2ae592df2f16af070620766b7ebf60918c7f725d) )
	ROM_LOAD( "103-1202.bin",  0x000, 0x2e5, CRC(dab3b17f) SHA1(ac825063a293a32ae6ba5cbf5cfb52aa4aea62c9) )
	ROM_LOAD( "103-1204.bin",  0x000, 0x2e5, CRC(bb675ce0) SHA1(e3b188ebfe13e826e3d14c1cc456810d85750314) )
	ROM_LOAD( "103-1217.bin",  0x000, 0x157, CRC(a6418db0) SHA1(5b23fcb6123f0402f7483ffd38625846b0432efa) )
	ROM_LOAD( "103-1219.bin",  0x000, 0x117, CRC(bf08d1e8) SHA1(5710cbc941830594087320ed2b22bcbb2b5c48de) )

/* ------------------------------------------------
    TGS A051985
-------------------------------------------------*/
	ROM_REGION16_LE( 0x800000, "tex", 0 )
	ROM_LOAD16_BYTE( "tex0h.bin", 0x000001, 0x80000, CRC(b4dc459e) SHA1(cd2c6616951bdedeb5bb0c81179b4eee42ed5148) )
	ROM_LOAD16_BYTE( "tex0l.bin", 0x000000, 0x80000, CRC(370f9dca) SHA1(e26633f0f78f821fc59d8070ad927507f33d04d2) )
	ROM_LOAD16_BYTE( "tex1h.bin", 0x100001, 0x80000, CRC(e9224c54) SHA1(741f34cfad23d54c5bb70536489d661e7a505812) )
	ROM_LOAD16_BYTE( "tex1l.bin", 0x100000, 0x80000, CRC(0cb0c44b) SHA1(463736719dc0d00df8b22455effb17d00355ffd7) )
	ROM_LOAD16_BYTE( "tex2h.bin", 0x200001, 0x80000, CRC(f7096b75) SHA1(cf976039e8c0e4a5b5155fa4f108ae6a19712dc8) )
	ROM_LOAD16_BYTE( "tex2l.bin", 0x200000, 0x80000, CRC(33c47b1e) SHA1(20f6aff0ef31d71244ce3d0277d264fac7fa5229) )
	ROM_LOAD16_BYTE( "tex3h.bin", 0x300001, 0x80000, CRC(0cf25571) SHA1(08d78dfcb80742fb1f15b92e2f686b554109b01b) )
	ROM_LOAD16_BYTE( "tex3l.bin", 0x300000, 0x80000, CRC(56ab7d89) SHA1(0f88bba8b685f4cc7264ce042b3950dbaadbb495) )
	ROM_LOAD16_BYTE( "tex4h.bin", 0x400001, 0x80000, CRC(900d9ecf) SHA1(d0f0cb6dcfc25cd0ff10716d8242a82e4b000773) )
	ROM_LOAD16_BYTE( "tex4l.bin", 0x400000, 0x80000, CRC(d87d909c) SHA1(0eb26e37449ffd3d5a132189cdcbfc9129808c50) )
	ROM_LOAD16_BYTE( "tex5h.bin", 0x500001, 0x80000, CRC(7fcf4516) SHA1(4bd307afda9f499d26c9a802775bf57989fd7376) )
	ROM_LOAD16_BYTE( "tex5l.bin", 0x500000, 0x80000, CRC(da3fa060) SHA1(338dc2510a0fbb242c054b03264bd88ba9aa152f) )
	ROM_LOAD16_BYTE( "tex6h.bin", 0x600001, 0x80000, CRC(b6e6a0b3) SHA1(e302c997be5a612b37bb947245331d2f941df8fa) )
	ROM_LOAD16_BYTE( "tex6l.bin", 0x600000, 0x80000, CRC(c0b0638f) SHA1(11805da9efff04ec835042c91cec861a80f27b6d) )
	ROM_LOAD16_BYTE( "tex7h.bin", 0x700001, 0x80000, CRC(ef32fb90) SHA1(393c0f219ff550c9e9d60dbd872349d770c33580) )
	ROM_LOAD16_BYTE( "tex7l.bin", 0x700000, 0x80000, CRC(d9278afd) SHA1(6d86e0608cbb7697d63d3dbb74365d46be74074b) )

	METALMX_DEFAULT_NVRAM( "left_side" )
	METALMX_DEFAULT_NVRAM( "right_side" )

	ROM_REGION( 0x80000, "proms", 0 )
	ROM_LOAD( "blue.bpr",  0x000, 0x200, CRC(58e48ec5) SHA1(b2dfc6ad2b60fa3d9898c5d7a5fcc65af39117a1) )
	ROM_LOAD( "green.bpr", 0x000, 0x200, CRC(a80fd47d) SHA1(5bdffe022cbe2527c89c17f37e90e7e49c48be99) )
	ROM_LOAD( "red.bpr",   0x000, 0x200, CRC(bc8a3266) SHA1(87f98ea3657ae08ae80282c7940f00f31a407035) )

	ROM_REGION( 0x80000, "tgs_pals", 0 )
	ROM_LOAD( "103-1106.bin",  0x000, 0x2e5, CRC(fd8a872e) SHA1(03f4033d77617d2c372f4656cb1cdb6ea6bd20d6) )
	ROM_LOAD( "103-1107.bin",  0x000, 0x2e5, CRC(c16e71fe) SHA1(6d1e9fa1894778381bb6b8954023e4d1816241bb) )
	ROM_LOAD( "103-1108.bin",  0x000, 0x2e5, CRC(b3680191) SHA1(36d006ca6bff5592a84fba812df43f2f5ddfe927) )
	ROM_LOAD( "103-1109.bin",  0x000, 0x2e5, CRC(ce803542) SHA1(9da822cedf0015399939524639fec9a0720626d4) )
	ROM_LOAD( "103-1111.bin",  0x000, 0x2e5, CRC(a48b2dc1) SHA1(18713aea428c8109fda4b6abec2ef0bb75f38078) )
	ROM_LOAD( "103-1112.bin",  0x000, 0x2e5, CRC(087bfb83) SHA1(330daf872e2e7dbdc30d65d74e487904e2091374) )
	ROM_LOAD( "103-1114.bin",  0x000, 0x117, CRC(47443136) SHA1(83ea193d9d10d74fed941d5a14dd84c8a03d229f) )
	ROM_LOAD( "103-1116.bin",  0x000, 0x117, CRC(37edc36c) SHA1(be53131c52e84cb3fe055af5ca4e2f6aa5442ff0) )
ROM_END

} // anonymous namespace


/*************************************
 *
 *  Game driver
 *
 *************************************/

GAMEL( 1994, metalmx, 0, metalmx, 0, metalmx_state, empty_init, ROT0, "Atari Games", "Metal Maniax (prototype)", MACHINE_NOT_WORKING, layout_dualhsxs )
