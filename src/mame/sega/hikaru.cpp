// license:BSD-3-Clause
// copyright-holders:MetalliC
// thanks-to: Stefano Teso, Wind, DreamZzz, CaH4e3
/* Sega Hikaru / 'Samurai' */

/*

Sega Hikaru Hardware Overview (last updated 5th August 2009 at 3:45pm)
-----------------------------

Note! This document will be updated from time to time when more dumps are available.

This document covers all the known Sega Hikaru games. The graphics are quite breathtaking
and this system is said to be one of the most expensive arcade boards developed by Sega.
The games on this system include....
Air Trix                     (C) Sega, 2001
Brave Fire Fighters          (C) Sega, 1999
Cyber Troopers Virtual On 4  (C) Sega, 2001
Nascar Arcade                (C) Sega, 2000
Planet Harriers              (C) Sega, 2001
Star Wars Racer Arcade       (C) Sega, 2000

The Sega Hikaru system comprises the following PCBs.....
Main board     - 2 known versions exists. They're mostly the same. It contains many thin BGAs,
                 lots of RAM, 2x SH4 CPUs and 1x 16MBit boot EPROM. Because of the use of many thin BGA
                 ICs, the main board is VERY fragile and is mounted inside a metal box.
ROM PCB        - 2 known versions exist. They contain EPROMs, up to 16x TSOP48 flashROMs or SOP44
                 maskROMs, a small amount of SRAM and some security ICs that are also used on
                 NAOMI ROM carts (315-5881 - with a unique 317-xxxx number per game, a couple
                 of PLCC FPGAs and a X76F100 secured EEPROM). Plugs into mainboard into CONN3 and CONN4
Network PCB    - Contains a 68000, some SRAM, a few Sega ICs and a CPLD. Plugs into the top of the ROM board
AICA PCB       - Contains one RAM and one QFP100 IC. Plugs into the mainboard into CONN5
I/O PCB        - Uses a standard Sega JVS I/O board. Contains USB connectors type A & B, a
                 couple of long IDC cable connectors for controls and a Toshiba TMP90PH44 MCU
Filter PCB     - Contains external connectors for power, network, USB, audio and video. This board is mounted
                 to the metal box and plugs into the main board into CONN1 and CONN2


Main Board
----------
Version 1 - 837-13402 171-7639E SEGA 1998
Version 2 - 837-14097 171-7639F SEGA 1998
|------------------------------------------------------------------------------------|
|       MC33470.103            DSW(4)                           CONN4                |
|                                    93C46.115                                       |
|                          SH-4.13                          62256.72       93C46.78  |-|
|        SH-4.21                               PAL1         62256.73                 | |
|                        5264165FTTA60.15      (GAL16V8)                    3771     | |
|                        5264165FTTA60.16                      315-6146.74           | |
|    5264165FTTA60.22    5264165FTTA60.17S                               14.7456MHz  | |
|    5264165FTTA60.23    5264165FTTA60.18S                               32MHz       | |CONN1
|    5264165FTTA60.24S                                                               | |
|    5264165FTTA60.25S                                         3771 3771             | |
|                         315-6154.19                                                | |
|      315-6154.26                                                          PC910.102| |
|               33.3333MHz                                        CY37128.95         | |
|               CY2308SC.4                         CY2292SL.1     (=315-6202)        |-|
|HY57V161610.28                                                           ADM485.80  |
| PAL2                      CONN3                                 62256.91S          |
| (GAL16V8)                                                       62256.92S          |
|HY57V161610.35                                                                      |
|HY57V161610.36S                 315-6087.43  HY57V161610.44                         |-|
|HY57V161610.33 315-6083A.31                  HY57V161610.45S         EPR-23400(A).94| |
|HY57V161610.34S          D432232.32                   24.576MHz                     | |
|(PAL on V2 MB)                              HY57V161610.46   ADV7120      BATTERY   | |CONN2
|LED1                                        HY57V161610.47S  ADV7120                | |
|LED2                                                                                | |
|LED3                                                                                |-|
|LED4               315-6197.38                     315-6084.41  CONN5               |
|SW1                                315-6085.40                        K4S641632.98  |
|SW2                                                                                 |
|SW3    315-6086.37                                                   315-6232.96    |
|                                                   315-6084.42                      |
|                   315-6197.39     CY2308SC.2                  33.8688MHz           |
|(LED 1-4 moved here)          41.6666MHz                       25MHz                |
|(on V2 MB)                                                                          |
|------------------------------------------------------------------------------------|
Notes:
      In test mode, the ROM test will show only 'GOOD' for all ROMs. On test completion
      the screen will show 'PRESS TEST BUTTON TO EXIT'
      However if the SERVICE button is pressed, the screen will show the byte
      checksums of all ROMs.


ROM PCB
-------

Type 1 - 837-14140   171-8144B
|------------------------------------------------------------------------------------|
|                                                                                    |
|   IC45   IC41   IC37   IC50   IC46   IC42   IC38                                   |
|                                                                                    |
|                                                                        LATTICE     |
|   IC49   IC57   IC53   IC66   IC62   IC58   IC54                       M4A3-32/32  |
|                                                                        (315-6323)  |
|                                                                  X76F100           |
|   IC61                                                                             |
|                                                                         CY7C1399   |
|                                                                         CY7C1399   |
|   IC65                                                                             |
|           IC29  IC30  IC31  IC32  IC33  IC34  IC35  IC36                           |
|                                                                       28MHz        |
|                                                                            LATTICE |
|                                                                 315-5881   PLSI2032|
|                                                                          (315-6050)|
|------------------------------------------------------------------------------------|
ROM usage -                                                   CRC (from ROM test)
           Game       Sega Part No.     ROM Type              Byte   Word
           --------------------------------------------------------------
           Air Trix -
                      MPR-23573.IC37    128M TSOP48 mask ROM  B9A5   9E67
                      MPR-23577.IC38    "                     A52A   BCE0
                      MPR-23574.IC41    "                     DABB   B621
                      MPR-23578.IC42    "                     4BD4   5E6B
                      MPR-23575.IC45    "                     0D06   AD63
                      MPR-23579.IC46    "                     790F   A27E
                      MPR-23576.IC49    "                     BDBB   4F01
                      MPR-23580.IC50    "                     14A7   6A4E
                      IC53, IC54, IC57, \
                      IC58, IC61, IC62,  Not Used
                      IC65, IC66        /

                      EPR-23601A.IC29   27C322 EPROM          FEE8   C889
                      EPR-23602A.IC30   "                     97C2   620C
                      other EPROM sockets not used

                      315-5881 stamped 317-0294-COM


                                                              CRC (from ROM test)
           Game       Sega Part No.     ROM Type              Byte   Word
           --------------------------------------------------------------
           Planet Harriers -
                      MPR-23549.IC37    128M TSOP48 mask ROM  7F16   2C37
                      MPR-23553.IC38    "                     1F9F   AAE5
                      MPR-23550.IC41    "                     986C   8D7A
                      MPR-23554.IC42    "                     BD1D   5304
                      MPR-23551.IC45    "                     9784   B33D
                      MPR-23555.IC46    "                     CB75   B08B
                      MPR-23552.IC49    "                     5056   B3A9
                      MPR-23556.IC50    "                     CBDE   BE85
                      MPR-23557.IC53    "                     3D36   05BF
                      MPR-23561.IC54    "                     D629   8ED6
                      MPR-23558.IC57    "                     B9F5   0082
                      MPR-23562.IC58    "                     5875   8163
                      MPR-23559.IC61    "                     B19D   E7CC
                      MPR-23563.IC62    "                     158C   D180
                      MPR-23560.IC65    "                     34BC   677B
                      MPR-23564.IC66    "                     5524   349E

                      EPR-23565A.IC29   27C322 EPROM          8AC6
                      EPR-23566A.IC30   "                     1CC3
                      EPR-23567A.IC31   "                     388C   13B5
                      EPR-23568A.IC32   "                     D289   5910
                      EPR-23569A.IC33   "                     09A8   578F
                      EPR-23570A.IC34   "                     73E5   94F7
                      EPR-23571A.IC35   "                     B1DE   6DAD
                      EPR-23572A.IC36   "                     9019   6DD5
                      all EPROM sockets populated

                      315-5881 stamped 317-0297-COM


Type 2 - 837-13403   171-7640B
|------------------------------------------------------------------------------------|
|               LATTICE        CY7C199               X76F100                         |
|  315-5881     PLSI2032                                                             |
|                       28MHz  CY7C199               MACH111                         |
|                                                    (315-6203A)         IC30   IC32 |
|                                                                                    |
| IC37  IC39  IC41  IC43  IC45  IC47  IC49  IC51                                     |
|                                                                                    |
|                                                                                    |
| IC53  IC55  IC57  IC59  IC61  IC63  IC65  IC67  <-- these on other side of PCB     |
|                                                                                    |
|                                                                                    |
| IC38  IC40  IC42  IC44  IC46  IC48  IC50  IC52                                     |
|                                                                                    |
|                                                IC29  IC31  IC33  IC35  IC34  IC36  |
| IC54  IC56  IC58  IC60  IC62  IC64  IC66  IC68 <-- these on other side of PCB      |
|                                                                                    |
|------------------------------------------------------------------------------------|
ROM usage -                                                   CRC (from ROM test)
           Game       Sega Part No.     ROM Type              Byte   Word
           --------------------------------------------------------------
           Star Wars Racer Arcade
                      MPR-23086.IC37    64M SOP44 mask ROM    7993  8E18
                      MPR-23087.IC38    "                     4D44  D239
                      MPR-23088.IC39    "                     4135  BEAB
                      MPR-23089.IC40    "                     F0C8  04E2
                      MPR-23090.IC41    "                     9532  4C1C
                      MPR-23091.IC42    "                     925D  02FB
                      MPR-23092.IC43    "                     0809  7050
                      MPR-23093.IC44    "                     72BC  9311
                      MPR-23094.IC45    "                     DE84  9D8A
                      MPR-23095.IC46    "                     7A5C  E7FC
                      MPR-23096.IC47    "                     6806  1392
                      MPR-23097.IC48    "                     EDF1  7BD1
                      MPR-23098.IC49    "                     B82D  E114
                      MPR-23099.IC50    "                     5792  E5E5
                      MPR-23100.IC51    "                     3AF3  A97C
                      MPR-23101.IC52    "                     A8CC  721D
                      MPR-23102.IC53    "                     CED7  D3CF
                      MPR-23103.IC54    "                     6B67  FC76
                      MPR-23104.IC55    "                     586C  6954
                      MPR-23105.IC56    "                     13A0  DB38
                      MPR-23106.IC57    "                     4F03  42BF
                      MPR-23107.IC58    "                     8EA6  ADB6
                      MPR-23108.IC59    "                     8645  FC30
                      MPR-23109.IC60    "                     3847  CA6B
                      MPR-23110.IC61    "                     4140  01C4
                      MPR-23111.IC62    "                     EBE6  8085
                      MPR-23112.IC63    "                     B68B  7467
                      MPR-23113.IC64    "                     4715  4787
                      MPR-23114.IC65    "                     3CD6  144A
                      MPR-23115.IC66    "                     E5D3  BA35
                      MPR-23116.IC67    "                     E668  08ED
                      MPR-23117.IC68    "                     1FE8  C4A1

                      EPR-23174.IC29    27C322 EPROM          3B2E
                      EPR-23175.IC30    "                     F377
                      EPR-23176.IC31    "                     5F01   4174
                      EPR-23177.IC32    "                     3594   38B3
                      other EPROM sockets not used

                      315-5881 stamped 317-0277-COM


AICA PCB
--------------

837-13629  171-7911B  SEGA 1998
|------------------------|
|       K4S641632        |
|                        |
|                        |
|                        |
| C                      |
| N                    C |
| 1      315-6232      N |
|                      3 |
|                        |
|                        |
|      CN4         CN2   |
|------------------------|
Notes:
      K4S641632 - Samsung K4S641632 64Mbit SDRAM (1M x 16Bit x 4 Banks Synchronous DRAM)
      CN2       - AICA JTAG connector. Pinout:
                   VTref  1  8  GND
                   nTRST  2  9  GND
                   TDI    3 10  GND
                   TMS    4 11  GND
                   TCK    5 12  GND
                   TDO    6 13  RESET
                   VTref  7 14  GND

Network PCB
-----------

837-13404  171-7641B
|-----------------------------------|
| 40MHz      LATTICE     315-5917   |
|            PLSI2032               |
|            (315-5958A)    315-5917|
|   PAL                             |
|                          62256    |
|             315-5804     62256    |
|                          62256    |
|                          62256    |
|  68000          PAL               |
|  62256                            |
|  62256          PAL               |
|-----------------------------------|
Notes:
      62256 - 32k x8 SRAM


I/O PCB
-------

837-13551  171-7780D
|----------------------------|
|CN4  CN5     CN6     CN7 CN8|
| LED2  ADM485               |
|       TMP90PH44            |
|    14.745MHz          LED1 |
|CN1 CN2     CN3             |
|----------------------------|
Notes:
      TMP90PH44 - Toshiba TMP90PH44 TLCS-90 series microcontroller with
                  16k internal OTP PROM and 512 bytes internal RAM
            CN1 - 5 pin connector for +12v
            CN2 - 5 pin connector for +12v
            CN3 - 60 pin flat cable connector for digital controls & buttons
            CN4 - USB connector
            CN5 - USB connector
            CN6 - 26 pin flat cable connector for analog controls
            CN7 - 4 pin connector for +5v
            CN8 - 4 pin connector for +5v


Filter PCB
----------

839-1079  171-7789B SEGA 1998
|----------------------------------------------------|
|                CN6                CN11        CN9  |
|                               CN12   CN10          |
|                CN5  CN4   CN3           CN2   CN1  |
|                                                    |
|                                                    |
|  CNTX CNRX CN7       DN2               DN1         |
|----------------------------------------------------|
Notes:
      CN1  - 8 pin JVS power connector
      CN2  - 6 pin JVS power connector
      CN3  - 15 pin VGA connector 24k/31k
      CN4  - 15 pin VGA connector 24k/31k. Not populated
      CN5  - red/white RCA audio connectors
      CN6  - red/white RCA audio connectors
      CN7  - USB connector. Plugs into JVS I/O PCB using common A-B USB cable
      CN8  - Optical network connector, re-labelled CNTX. Sometimes not populated
      CN9  - Optical network connector, re-labelled CNTR. Sometimes not populated
      CN10 - Unknown. Not populated
      CN11 - RS422 connector. Not populated
      CN12 - Midi connector. Not populated
   DN1/DN2 - Connectors joining to main board. These connectors
             are on the other side of the PCB

*/

/*
    New hardware notes from Stefano Teso:

  - The master SH-4 port A: the bit layout for this thing is (MSB left)

    xxxx xxii iiee eexM

    x = unused
    i = IRQ causes (active low)
    e = Mainboard EEPROM (active low)
    M = connected to the slave SH-4 NMI pin; writing a specific bit
    pattern here (3 ones, 3 zeros, 7 ones) sends an NMI to the slave

    Bit 1 of the slave port A is used for master-slave communication as
    well, but I have yet to figure out how. It doesn't seem to be needed
    for emulation at this point though. Master-slave communication seems
    to work okay after emulating the M bit here.

  - There's an additional indirect-DMA-like device on the GPU at
    150000(0C,10,14). The table indicating where the data is, how long it
    is, and how to operate on it, is located at the bottom of GPU command
    RAM (14xxxxxx), defaulting at 143FC000 (whose bus address, specified
    by 1500000C is 483FC000.) It is used for (my guess) on-the-fly texture
    format conversion. Upon termination, it raises a GPU IRQ. It looks
    like airtrix first uploads the data to be converted somewhere using
    the memory controller's DMA, then instructs the GPU indirect DMA thing
    to read it and perform the conversion.

  - GPU IRQs: it looks like the GPU IRQs are as follows:

    15000088:

    bit 0: the GPU indirect-DMA-like device is done
    bit 1: vblank (or hblank)
    bit 2: the GPU at 15xxxxxx is done and needs feeding (means that
    commands are uploaded to CMDRAM and registers fiddled with, see bit 2
    below.)
    bit 8: any bit of 1A000018 is set

    1A000018:

    bit 1: vblank (or hblank)
    bit 2: GPU at 1Axxxxxx is done and needs feeding (same as bit 2
    above; note that both IRQs must be raised -- not necessarily at the
    same time -- for the whole "let's upload data to the GPU" routine to
    be performed.)

    My gut feeling tells me that there are two different GPUs: one
    processes the command stream and does the rendering on even frames,
    the other does the same for odd frames. Registers 1500007x may specify
    where the command stream start is (the initial GPU PC) and possibly
    the location of two distinct stack pointers (the GPU supports
    subroutines, after all.)

  - the serial device at 0080000(A|C) is not an EEPROM; it's likely some
    weird device that is used to query the hierarchy of the attached
    input/output devices. Probably the naomi has something similar, I
    haven't looked into it yet.

*/

#include "emu.h"
#include "cpu/sh/sh4.h"
#include "cpu/arm7/arm7.h"
#include "screen.h"
#include "speaker.h"
#include "315-6154.h"
#include "315-5881_crypt.h"
#include "machine/eepromser.h"
#include "machine/x76f100.h"
#include "machine/nvram.h"
#include "machine/aicartc.h"
#include "machine/jvsdev.h"
#include "mie.h"
#include "jvs13551.h"
#include "sound/aica.h"
#include "m3comm.h"

#include "corefloat.h"
#include "endianness.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#define LOG_2D (1U << 1)

#define VERBOSE (0)
#include "logmacro.h"

namespace {

#define CPU_CLOCK (200000000)

/*
    Antarctic triangle rasterizer

    Triangles are collected while the display list is parsed, then drawn from the lowest to the
    highest viewport priority: opaque meshes first, translucent ones after them in list order.
    The screen is split in horizontal bands, drawn by worker threads while emulation goes on.
    Call wait() before touching the picture or the textures.

    TODO: fog, texture wrap modes, depth functions, culling
*/

struct hikaru_mesh
{
	const uint16_t *tex;        // texture bank, or nullptr if untextured
	const uint16_t *mips;       // smaller levels of the same bank
	uint32_t basex, basey;      // position in the bank, in pixels
	uint32_t umask, vmask;
	uint8_t maxlevel;           // smallest mipmap available
	uint8_t format;             // 0 - ABGR1555, 1 - ABGR4444, 2 - 4bpp intensity
	bool translucent;
	uint8_t alpha;
	uint8_t color[3];           // R, G, B
	uint8_t specular[3];
	bool lit;                   // use the vertex colors
	uint8_t priority;
	rectangle clip;
};

class hikaru_renderer
{
public:
	static constexpr int WIDTH = 640;
	static constexpr int HEIGHT = 480;

	static constexpr int PARAMS = 7;

	// texture banks are 2048x1024, level n is stored as a bank scaled down by 2^n
	static constexpr int MAX_LEVEL = 7;
	static constexpr uint32_t MIPS_SIZE = 2048 * 1024 / 3 + 1;
	static constexpr uint32_t level_offset(int level)
	{
		uint32_t offset = 0;
		for (int i = 1; i < level; i++)
			offset += (2048 * 1024) >> (i * 2);
		return offset;
	}

	struct vertex_t
	{
		float x, y;
		float p[PARAMS];        // 1/z, then u, v, light R, G, B and specular intensity divided by z
	};

	hikaru_renderer()
		: m_bitmap(WIDTH, HEIGHT)
		, m_depth(WIDTH * HEIGHT)
		, m_queue(osd_work_queue_alloc(WORK_QUEUE_FLAG_MULTI | WORK_QUEUE_FLAG_HIGH_FREQ | WORK_QUEUE_FLAG_COARSE))
	{
		m_bitmap.fill(0);
		for (int i = 0; i < 0x10000; i++)
		{
			m_abgr1555[i] = rgb_t(BIT(i, 15) ? 0xff : 0, pal5bit(i), pal5bit(i >> 5), pal5bit(i >> 10));
			m_abgr4444[i] = rgb_t(pal4bit(i >> 12), pal4bit(i), pal4bit(i >> 4), pal4bit(i >> 8));
		}
		for (int i = 0; i <= MAX_LEVEL; i++)
			m_level_offset[i] = level_offset(i);
	}

	~hikaru_renderer()
	{
		wait();
		osd_work_queue_free(m_queue);
	}

	bitmap_rgb32 &bitmap() { return m_bitmap; }

	void wait()
	{
		while (!osd_work_queue_wait(m_queue, osd_ticks_per_second())) { }
	}

	void begin()
	{
		wait();
		m_meshes.clear();
		m_tris.clear();
	}

	void add_mesh(const hikaru_mesh &mesh) { m_meshes.push_back(mesh); }

	void add_triangle(const vertex_t &a, const vertex_t &b, const vertex_t &c)
	{
		const vertex_t *v[3] = { &a, &b, &c };
		if (v[1]->y < v[0]->y) std::swap(v[0], v[1]);
		if (v[2]->y < v[1]->y) std::swap(v[1], v[2]);
		if (v[1]->y < v[0]->y) std::swap(v[0], v[1]);

		const double x1 = double(v[1]->x) - v[0]->x, y1 = double(v[1]->y) - v[0]->y;
		const double x2 = double(v[2]->x) - v[0]->x, y2 = double(v[2]->y) - v[0]->y;
		const double det = x1 * y2 - x2 * y1;
		if (!(std::abs(det) > 1e-9)) // also rejects NaN
			return;

		// a line is covered if its center is
		const rectangle &clip = m_meshes.back().clip;
		triangle tri;
		tri.top = int(std::ceil(std::clamp<double>(v[0]->y - 0.5, clip.top(), clip.bottom() + 1)));
		tri.bottom = int(std::ceil(std::clamp<double>(v[2]->y - 0.5, clip.top(), clip.bottom() + 1))) - 1;
		if (tri.top > tri.bottom)
			return;

		for (int i = 0; i < 3; i++)
		{
			tri.x[i] = v[i]->x;
			tri.y[i] = v[i]->y;
		}
		for (int i = 0; i < (m_meshes.back().lit ? PARAMS : 3); i++)
		{
			const double p1 = double(v[1]->p[i]) - v[0]->p[i];
			const double p2 = double(v[2]->p[i]) - v[0]->p[i];
			tri.start[i] = v[0]->p[i];
			tri.dx[i] = (p1 * y2 - p2 * y1) / det;
			tri.dy[i] = (p2 * x1 - p1 * x2) / det;
		}
		tri.mesh = m_meshes.size() - 1;
		m_tris.push_back(tri);
	}

	// start drawing, returns immediately
	void finish()
	{
		// sort by priority and pass, keeping the list order
		for (auto &pass : m_order)
			pass.clear();
		for (uint32_t i = 0; i < m_tris.size(); i++)
		{
			const hikaru_mesh &mesh = m_meshes[m_tris[i].mesh];
			m_order[mesh.priority * 2 + (mesh.translucent ? 1 : 0)].push_back(i);
		}
		for (int i = 0; i < BANDS; i++)
		{
			m_bands[i].renderer = this;
			m_bands[i].top = i * BAND_HEIGHT;
		}
		osd_work_item_queue_multiple(m_queue, &hikaru_renderer::draw_band, BANDS, m_bands, sizeof(m_bands[0]), WORK_ITEM_FLAG_AUTO_RELEASE);
	}

private:
	static constexpr int BAND_HEIGHT = 16;
	static constexpr int BANDS = HEIGHT / BAND_HEIGHT;

	struct triangle
	{
		double x[3], y[3];      // sorted from top to bottom
		double start[PARAMS], dx[PARAMS], dy[PARAMS];
		int top, bottom;
		uint32_t mesh;
	};

	struct band
	{
		hikaru_renderer *renderer;
		int top;
	};

	static void *draw_band(void *param, int threadid)
	{
		const band &b = *reinterpret_cast<const band *>(param);
		b.renderer->draw_band(b.top, b.top + BAND_HEIGHT - 1);
		return nullptr;
	}

	void draw_band(int top, int bottom)
	{
		for (int y = top; y <= bottom; y++)
			std::fill_n(&m_bitmap.pix(y), WIDTH, 0);

		for (int priority = 0; priority < 8; priority++)
		{
			if (m_order[priority * 2].empty() && m_order[priority * 2 + 1].empty())
				continue;
			std::fill_n(&m_depth[top * WIDTH], (bottom - top + 1) * WIDTH, 0.0f);
			for (int pass = 0; pass < 2; pass++)
			{
				for (const uint32_t index : m_order[priority * 2 + pass])
				{
					const triangle &tri = m_tris[index];
					const int last = std::min(tri.bottom, bottom);
					for (int y = std::max(tri.top, top); y <= last; y++)
						scanline(tri, m_meshes[tri.mesh], y);
				}
			}
		}
	}

	uint32_t fetch(const hikaru_mesh &mesh, int level, uint32_t u, uint32_t v) const
	{
		if (mesh.format == 2)
		{
			// a 2x2 block in each 16-bit word
			const uint16_t data = mesh.tex[((((mesh.basey + (v >> 1)) & 0x3ff) << 11) | ((mesh.basex + (u >> 1)) & 0x7ff)) ^ NATIVE_ENDIAN_VALUE_LE_BE(1U, 0U)];
			return (uint32_t(pal4bit(data >> (12 - ((v & 1) * 8 + (u & 1) * 4)))) << 24) | 0xffffff;
		}

		uint16_t data;
		if (level == 0) // the first pixel is in the upper half of each 32-bit word
			data = mesh.tex[((((mesh.basey + v) & 0x3ff) << 11) | ((mesh.basex + u) & 0x7ff)) ^ NATIVE_ENDIAN_VALUE_LE_BE(1U, 0U)];
		else
			data = mesh.mips[m_level_offset[level] + ((((mesh.basey >> level) + v) & (0x3ff >> level)) << (11 - level)) + (((mesh.basex >> level) + u) & (0x7ff >> level))];
		return (mesh.format == 1) ? m_abgr4444[data] : m_abgr1555[data];
	}

	// bilinear filter, colors are weighted by alpha to keep transparent pixels from bleeding in
	uint32_t sample(const hikaru_mesh &mesh, int level, float u, float v) const
	{
		const float scale = 256.0f / (1 << level);
		const int32_t iu = int32_t(std::floor(u * scale)) - 128;
		const int32_t iv = int32_t(std::floor(v * scale)) - 128;
		const uint32_t umask = mesh.umask >> level;
		const uint32_t vmask = mesh.vmask >> level;
		const uint32_t u0 = (iu >> 8) & umask, u1 = (u0 + 1) & umask;
		const uint32_t v0 = (iv >> 8) & vmask, v1 = (v0 + 1) & vmask;
		const uint32_t fu = iu & 0xff, fv = iv & 0xff;

		const uint32_t texel[4] = { fetch(mesh, level, u0, v0), fetch(mesh, level, u1, v0), fetch(mesh, level, u0, v1), fetch(mesh, level, u1, v1) };
		uint32_t weight[4] = { (256 - fu) * (256 - fv), fu * (256 - fv), (256 - fu) * fv, fu * fv }; // total 65536

		if ((texel[0] & texel[1] & texel[2] & texel[3]) >= 0xff000000)
		{
			uint32_t r = 0, g = 0, b = 0;
			for (int i = 0; i < 4; i++)
			{
				r += BIT(texel[i], 16, 8) * weight[i];
				g += BIT(texel[i], 8, 8) * weight[i];
				b += BIT(texel[i], 0, 8) * weight[i];
			}
			return 0xff000000 | (r & 0xff0000) | ((g >> 8) & 0xff00) | (b >> 16);
		}

		uint32_t a = 0, r = 0, g = 0, b = 0;
		for (int i = 0; i < 4; i++)
		{
			const uint32_t w = (weight[i] >> 4) * (texel[i] >> 24); // total 4096 * 255
			a += w;
			r += BIT(texel[i], 16, 8) * w;
			g += BIT(texel[i], 8, 8) * w;
			b += BIT(texel[i], 0, 8) * w;
		}
		if (!a)
			return 0;
		return ((a >> 12) << 24) | ((r / a) << 16) | ((g / a) << 8) | (b / a);
	}

	void scanline(const triangle &tri, const hikaru_mesh &mesh, int y)
	{
		const double yc = y + 0.5;
		const auto edge = [&tri, yc] (int a, int b) { return tri.x[a] + (tri.x[b] - tri.x[a]) * ((yc - tri.y[a]) / (tri.y[b] - tri.y[a])); };
		double left = edge(0, 2);
		double right = (yc < tri.y[1]) ? edge(0, 1) : edge(1, 2);
		if (right < left)
			std::swap(left, right);
		const int startx = int(std::ceil(std::clamp<double>(left - 0.5, mesh.clip.left(), mesh.clip.right() + 1)));
		const int stopx = int(std::ceil(std::clamp<double>(right - 0.5, mesh.clip.left(), mesh.clip.right() + 1)));
		if (startx >= stopx)
			return;

		const double xo = startx + 0.5 - tri.x[0], yo = yc - tri.y[0];
		float ooz = tri.start[0] + tri.dx[0] * xo + tri.dy[0] * yo;
		float uoz = tri.start[1] + tri.dx[1] * xo + tri.dy[1] * yo;
		float voz = tri.start[2] + tri.dx[2] * xo + tri.dy[2] * yo;
		const float doozdx = tri.dx[0], duozdx = tri.dx[1], dvozdx = tri.dx[2];

		uint32_t *const dest = &m_bitmap.pix(y);
		float *const depth = &m_depth[y * WIDTH];
		float light[4] = { }, dlight[4] = { };
		if (mesh.lit)
		{
			for (int i = 0; i < 4; i++)
			{
				light[i] = tri.start[3 + i] + tri.dx[3 + i] * xo + tri.dy[3 + i] * yo;
				dlight[i] = tri.dx[3 + i];
			}
		}
		int level = 0;
		int levelcount = 0;

		for (int x = startx; x < stopx; x++, ooz += doozdx, uoz += duozdx, voz += dvozdx)
		{
			// overlays are coplanar with what they cover, tolerate interpolation errors
			if (!(ooz > 0.0f) || ooz * (1.0f + 1.0f / 65536) < depth[x])
				continue;

			uint32_t r = mesh.color[0], g = mesh.color[1], b = mesh.color[2], a = mesh.alpha;
			const float z = 1.0f / ooz;
			if (mesh.tex)
			{
				const float u = uoz * z;
				const float v = voz * z;

				// pick the mipmap from the texture area covered by the pixel, once every few pixels
				if (mesh.maxlevel && x >= levelcount)
				{
					levelcount = x + 8;
					const float dudx = (duozdx - u * doozdx) * z, dvdx = (dvozdx - v * doozdx) * z;
					const float dudy = (float(tri.dy[1]) - u * float(tri.dy[0])) * z, dvdy = (float(tri.dy[2]) - v * float(tri.dy[0])) * z;
					float area = std::max(dudx * dudx + dvdx * dvdx, dudy * dudy + dvdy * dvdy);
					level = 0;
					while (area > 2.0f && level < mesh.maxlevel)
					{
						area *= 0.25f;
						level++;
					}
				}

				const uint32_t texel = sample(mesh, level, u, v);
				const uint32_t ta = texel >> 24;
				if (mesh.translucent ? (ta == 0) : (ta < 0x80))
					continue;
				r = r * BIT(texel, 16, 8) / 255;
				g = g * BIT(texel, 8, 8) / 255;
				b = b * BIT(texel, 0, 8) / 255;
				a = a * ta / 255;
			}
			if (mesh.lit)
			{
				const float pos = (x - startx) * z;
				const auto intensity = [&light, &dlight, z, pos] (int i) { return uint32_t(std::clamp(light[i] * z + dlight[i] * pos, 0.0f, 1.0f) * 256.0f); };
				const uint32_t specular = intensity(3);
				r = std::min<uint32_t>((r * intensity(0) + mesh.specular[0] * specular) >> 8, 0xff);
				g = std::min<uint32_t>((g * intensity(1) + mesh.specular[1] * specular) >> 8, 0xff);
				b = std::min<uint32_t>((b * intensity(2) + mesh.specular[2] * specular) >> 8, 0xff);
			}

			if (mesh.translucent)
			{
				const rgb_t old = dest[x];
				r = (r * a + old.r() * (255 - a)) / 255;
				g = (g * a + old.g() * (255 - a)) / 255;
				b = (b * a + old.b() * (255 - a)) / 255;
			}
			else
			{
				depth[x] = ooz;
			}
			dest[x] = rgb_t(r, g, b);
		}
	}

	bitmap_rgb32 m_bitmap;
	std::vector<float> m_depth;
	std::vector<hikaru_mesh> m_meshes;
	std::vector<triangle> m_tris;
	std::vector<uint32_t> m_order[8 * 2];
	band m_bands[BANDS];
	uint32_t m_abgr1555[0x10000];
	uint32_t m_abgr4444[0x10000];
	uint32_t m_level_offset[MAX_LEVEL + 1];
	osd_work_queue *m_queue;
};

class hikaru_state : public driver_device
{
public:
	hikaru_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_slave(*this, "slave")
		, m_315_6154(*this, "pci0:00.0")
		, s_315_6154(*this, "pci1:00.0")
		, m_mie(*this, "mie")
		, m_eeprom(*this, "main_eeprom")
		, m_mie_eeprom(*this, "mie_eeprom")
		, m_rombd_eeprom(*this, "rombd_eeprom")
		, m_main_ram(*this, "main_ram")
		, m_slave_ram(*this, "slave_ram")
		, m_vram(*this, "vram", 0x800000, ENDIANNESS_LITTLE)
		, m_texram(*this, "^texram%u", 0U)
		, m_screen(*this, "screen")
		, m_arm0(*this, "arm0")
		, m_aica0(*this, "aica0")
		, m_aica0_ram(*this, "aica0_ram")
		, m_arm1(*this, "arm1")
		, m_aica1(*this, "aica1")
		, m_aica1_ram(*this, "aica1_ram")
		, m_crypt(*this, "segam2crypt")
	{ }

	void hikaru(machine_config &config);
	void hikaru_5881(machine_config& config);
	void hikaru_jpn(machine_config& config);

	ioport_value sgnascar_shifter_r();
	DECLARE_INPUT_CHANGED_MEMBER(sgnascar_gear_changed);

private:
	virtual void video_start() override ATTR_COLD;
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

	void sh4_map_main(address_map &map) ATTR_COLD;
	void sh4_io_main(address_map& map) ATTR_COLD;
	void sh4_map_slave(address_map &map) ATTR_COLD;
	void sh4_io_slave(address_map& map) ATTR_COLD;
	void localbus_map(address_map& map) ATTR_COLD;
	void localbus_map_5881(address_map& map) ATTR_COLD;

	void aica0_map(address_map& map) ATTR_COLD;
	void arm0_map(address_map& map) ATTR_COLD;
	void aica1_map(address_map& map) ATTR_COLD;
	void arm1_map(address_map& map) ATTR_COLD;

	uint32_t screen_update_hikaru(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

	required_device<sh7091_device> m_maincpu;
	required_device<sh7091_device> m_slave;
	required_device<sega_315_6154_device> m_315_6154;
	required_device<sega_315_6154_device> s_315_6154;
	required_device<mie_device> m_mie;
	required_device<eeprom_serial_93cxx_device> m_eeprom;
	required_device<eeprom_serial_93cxx_device> m_mie_eeprom;
	required_device<x76f100_device> m_rombd_eeprom;
	required_shared_ptr<uint64_t> m_main_ram;
	required_shared_ptr<uint64_t> m_slave_ram;
	memory_share_creator<uint32_t> m_vram;
	required_shared_ptr_array<uint32_t, 2> m_texram;
	required_device<screen_device> m_screen;

	required_device<cpu_device> m_arm0;
	required_device<aica_device> m_aica0;
	required_shared_ptr<uint16_t> m_aica0_ram;
	required_device<cpu_device> m_arm1;
	required_device<aica_device> m_aica1;
	required_shared_ptr<uint16_t> m_aica1_ram;

	optional_device<sega_315_5881_crypt_device> m_crypt;

	address_space* space_main_sh4;
	address_space* space_slave_sh4;
	address_space* space_6154;

	uint16_t aica0ram_r(offs_t offset);
	void aica0ram_w(offs_t offset, uint16_t data, uint16_t mem_mask);
	uint32_t arm0_aica_r(offs_t offset);
	void arm0_aica_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	uint32_t aica0_reg_r(offs_t offset, uint32_t mem_mask);
	void aica0_reg_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	void arm0_irq(int state);
	u8 m_arm0rst;
	uint16_t aica1ram_r(offs_t offset);
	void aica1ram_w(offs_t offset, uint16_t data, uint16_t mem_mask);
	uint32_t arm1_aica_r(offs_t offset);
	void arm1_aica_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	uint32_t aica1_reg_r(offs_t offset, uint32_t mem_mask);
	void aica1_reg_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	void arm1_irq(int state);
	u8 m_arm1rst;

	uint64_t main_io_r();
	uint64_t slave_io_r();
	void main_io_w(uint64_t data);
	void slave_io_w(uint64_t data);

	// inter-CPU interrupts, 0 = main to slave, 1 = slave to main
	template <int Which> void ipi_w(int state);
	template <int Which> TIMER_CALLBACK_MEMBER(ipi_expire);
	template <int Which> IRQ_CALLBACK_MEMBER(ipi_ack);
	cpu_device &ipi_target(int which) { return which ? *m_maincpu : *m_slave; }
	emu_timer *m_ipi_timer[2];
	uint8_t m_ipi_line[2];
	uint8_t m_ipi_acked[2];

	void irq_update();
	void gpu_irq(int state);
	void szk_irq(int state);

	// Antarctic (3D command processor)
	uint32_t antarctic_r(offs_t offset);
	void antarctic_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	void antarctic_raise(int bit);
	void antarctic_irq_update();
	TIMER_CALLBACK_MEMBER(antarctic_dma_done);
	TIMER_CALLBACK_MEMBER(antarctic_cp_done);
	void antarctic_idma();
	void antarctic_draw_list();

	struct antarctic_viewport
	{
		float px, py;
		float znear;
		int32_t cx, cy;
		int32_t left, top, right, bottom;
		uint32_t priority;
		uint32_t ambient;
	};
	struct antarctic_light
	{
		float dir[3]; // from the surface to the light, in view space
		float color[3];
	};
	enum : uint32_t { MAT_DIFFUSE, MAT_COLOR, MAT_SPECULAR, MAT_AMBIENT_R, MAT_AMBIENT_GB, MAT_FLAGS, MAT_SIZE };
	static constexpr uint32_t ANTARCTIC_TABLE_SIZE = 0x4000;

	std::unique_ptr<hikaru_renderer> m_renderer;
	std::unique_ptr<uint16_t []> m_mipmaps[2];
	uint8_t m_maxlevel[2][64 * 128]; // smallest mipmap loaded for each 16x16 slot
	antarctic_viewport m_viewport[8];
	antarctic_light m_lights[0x100];
	uint16_t m_lightsets[0x100][4];
	std::unique_ptr<uint32_t []> m_materials; // MAT_SIZE words each
	std::unique_ptr<uint32_t []> m_texheads;  // format, slot

	// Eurasia (2D)
	uint32_t eurasia_r(offs_t offset);
	void eurasia_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	void eurasia_raise(int bit);
	TIMER_CALLBACK_MEMBER(eurasia_draw_done);
	uint32_t eurasia_blit_r(offs_t offset);
	void eurasia_blit_w(offs_t offset, uint32_t data, uint32_t mem_mask);
	void vblank_w(int state);
	void install_eurasia();

	uint8_t m_gear; // selected gear, 0 = neutral

	uint32_t m_antarctic_regs[0x100 / 4];
	uint32_t m_eurasia_regs[0x400 / 4];
	uint32_t m_eurasia_blit_regs[0x10 / 4];
	uint32_t m_eurasia_status;
	uint32_t m_eurasia_page; // bit 0/1 - buffer shown by display 0/1
	uint32_t m_eurasia_flip; // bit 0/1 - display 0/1 flip pending
	emu_timer *m_antarctic_dma_timer;
	emu_timer *m_antarctic_cp_timer;
	emu_timer *m_eurasia_draw_timer;

	uint16_t prot_ram_r(uint32_t addr);

	u32 m_irq_pending;
	u32 m_irq_mask;
public:
	void init_hikaru();
	int mie_b_r();
	void mie_c_w(int state);
	void mie_f_w(int state);
};

void hikaru_state::video_start()
{
}

void hikaru_state::machine_start()
{
	space_main_sh4 = &m_maincpu->space(AS_PROGRAM);
	space_slave_sh4 = &m_slave->space(AS_PROGRAM);
	space_6154 = &m_315_6154->space(sega_315_6154_device::AS_PCI_MEMORY);
	machine().save().register_postload(save_prepost_delegate(FUNC(hikaru_state::install_eurasia), this));

	m_renderer = std::make_unique<hikaru_renderer>();
	for (int i = 0; i < 2; i++)
		m_mipmaps[i] = make_unique_clear<uint16_t []>(hikaru_renderer::MIPS_SIZE);
	std::fill_n(&m_maxlevel[0][0], sizeof(m_maxlevel), 0);
	m_materials = make_unique_clear<uint32_t []>(ANTARCTIC_TABLE_SIZE * MAT_SIZE);
	std::fill(std::begin(m_lights), std::end(m_lights), antarctic_light{ });
	std::fill_n(&m_lightsets[0][0], 0x100 * 4, 0xffff);
	m_texheads = make_unique_clear<uint32_t []>(ANTARCTIC_TABLE_SIZE * 2);
	std::fill(std::begin(m_viewport), std::end(m_viewport), antarctic_viewport{ });
	m_antarctic_dma_timer = timer_alloc(FUNC(hikaru_state::antarctic_dma_done), this);
	m_antarctic_cp_timer = timer_alloc(FUNC(hikaru_state::antarctic_cp_done), this);
	m_eurasia_draw_timer = timer_alloc(FUNC(hikaru_state::eurasia_draw_done), this);

	m_ipi_timer[0] = timer_alloc(FUNC(hikaru_state::ipi_expire<0>), this);
	m_ipi_timer[1] = timer_alloc(FUNC(hikaru_state::ipi_expire<1>), this);
	m_ipi_line[0] = m_ipi_line[1] = 1;
	m_ipi_acked[0] = m_ipi_acked[1] = 0;

	m_irq_pending = 0;
	m_irq_mask = 0;

	save_item(NAME(m_ipi_line));
	save_item(NAME(m_ipi_acked));

	m_gear = 4; // races have a rolling start
	save_item(NAME(m_gear));

	save_item(NAME(m_antarctic_regs));
	save_item(STRUCT_MEMBER(m_viewport, px));
	save_item(STRUCT_MEMBER(m_viewport, py));
	save_item(STRUCT_MEMBER(m_viewport, znear));
	save_item(STRUCT_MEMBER(m_viewport, cx));
	save_item(STRUCT_MEMBER(m_viewport, cy));
	save_item(STRUCT_MEMBER(m_viewport, left));
	save_item(STRUCT_MEMBER(m_viewport, top));
	save_item(STRUCT_MEMBER(m_viewport, right));
	save_item(STRUCT_MEMBER(m_viewport, bottom));
	save_item(STRUCT_MEMBER(m_viewport, priority));
	save_item(STRUCT_MEMBER(m_viewport, ambient));
	save_item(STRUCT_MEMBER(m_lights, dir));
	save_item(STRUCT_MEMBER(m_lights, color));
	save_item(NAME(m_lightsets));
	save_pointer(NAME(m_mipmaps[0]), hikaru_renderer::MIPS_SIZE);
	save_pointer(NAME(m_mipmaps[1]), hikaru_renderer::MIPS_SIZE);
	save_item(NAME(m_maxlevel));
	save_pointer(NAME(m_materials), ANTARCTIC_TABLE_SIZE * MAT_SIZE);
	save_pointer(NAME(m_texheads), ANTARCTIC_TABLE_SIZE * 2);
	save_item(NAME(m_eurasia_regs));
	save_item(NAME(m_eurasia_blit_regs));
	save_item(NAME(m_eurasia_status));
	save_item(NAME(m_eurasia_page));
	save_item(NAME(m_eurasia_flip));
	save_item(NAME(m_irq_pending));
	save_item(NAME(m_irq_mask));
}

ioport_value hikaru_state::sgnascar_shifter_r()
{
	// up, down, left, right
	static constexpr uint8_t positions[5] = { 0x0, 0xa, 0x6, 0x8, 0x4 };
	return positions[m_gear];
}

INPUT_CHANGED_MEMBER(hikaru_state::sgnascar_gear_changed)
{
	if (newval)
		m_gear = param;
}

void hikaru_state::install_eurasia()
{
	// TODO: Eurasia should be a PCI device, boot ROM never programs its BARs
	space_6154->install_readwrite_handler(0xf2000000, 0xf20003ff, read32sm_delegate(*this, FUNC(hikaru_state::eurasia_r)), write32s_delegate(*this, FUNC(hikaru_state::eurasia_w)));
	space_6154->install_readwrite_handler(0xf2040000, 0xf204000f, read32sm_delegate(*this, FUNC(hikaru_state::eurasia_blit_r)), write32s_delegate(*this, FUNC(hikaru_state::eurasia_blit_w)));
	space_6154->install_ram(0xf3000000, 0xf37fffff, m_vram.target());
}

void hikaru_state::machine_reset()
{
	install_eurasia();

	m_arm0rst = 1;
	m_arm1rst = 1;
	m_arm0->set_input_line(INPUT_LINE_RESET, ASSERT_LINE);
	m_arm1->set_input_line(INPUT_LINE_RESET, ASSERT_LINE);

	std::fill(std::begin(m_antarctic_regs), std::end(m_antarctic_regs), 0);
	std::fill(std::begin(m_eurasia_regs), std::end(m_eurasia_regs), 0);
	std::fill(std::begin(m_eurasia_blit_regs), std::end(m_eurasia_blit_regs), 0);
	m_antarctic_regs[0x84 / 4] = 0xff;
	m_eurasia_status = 0;
	m_eurasia_page = 0;
	m_eurasia_flip = 0;
	m_antarctic_dma_timer->adjust(attotime::never);
	m_antarctic_cp_timer->adjust(attotime::never);
	m_eurasia_draw_timer->adjust(attotime::never);
}

/*
    Antarctic ASIC, 3D command processor. See antarctic_draw_list() for the display list format.

    0c  indirect DMA table address
    10  indirect DMA table entries count
    14  bit 0: indirect DMA start/busy, cleared by software from the interrupt handler
    58  3 = start command list processing
    84  interrupt mask, 1 = disabled
    88  interrupt status, write 0 to clear
         0 - indirect DMA done
         1 - vblank
         2 - command list done
         7 - Eurasia interrupt
    2000 bit 0: ? tested along with Eurasia register 24, software goes on to the next frame if set
*/
void hikaru_state::antarctic_irq_update()
{
	gpu_irq((m_antarctic_regs[0x88 / 4] & ~m_antarctic_regs[0x84 / 4] & 0xff) ? 1 : 0);
}

void hikaru_state::antarctic_raise(int bit)
{
	m_antarctic_regs[0x88 / 4] |= 1 << bit;
	antarctic_irq_update();
}

TIMER_CALLBACK_MEMBER(hikaru_state::antarctic_dma_done)
{
	antarctic_raise(0);
}

TIMER_CALLBACK_MEMBER(hikaru_state::antarctic_cp_done)
{
	antarctic_raise(2);
}

// copy the textures listed in the indirect DMA table to the texture banks
void hikaru_state::antarctic_idma()
{
	m_renderer->wait();

	uint32_t entry = m_antarctic_regs[0x0c / 4];
	const uint32_t count = std::min<uint32_t>(m_antarctic_regs[0x10 / 4], 0x1000);

	for (uint32_t i = 0; i < count; i++, entry += 0x10)
	{
		const uint32_t src = space_6154->read_dword(entry);
		const uint32_t size = space_6154->read_dword(entry + 4);
		const uint32_t dest = space_6154->read_dword(entry + 8);
		const uint32_t bank = space_6154->read_dword(entry + 12) & 1;
		const uint32_t width = 16 << BIT(dest, 16, 3);
		const uint32_t height = 16 << BIT(dest, 19, 3);
		const uint32_t slotx = dest & 0xff;
		const uint32_t sloty = BIT(dest, 8, 8);

		if (slotx < 0x80 || sloty < 0xc0 || size < width * height * 2)
		{
			logerror("IDMA: unhandled entry %08X %08X %08X %d\n", src, size, dest, bank);
			continue;
		}

		for (uint32_t y = 0; y < height; y++)
		{
			const uint32_t line = (((sloty - 0xc0) * 16 + y) & 0x3ff) * 1024;
			for (uint32_t x = 0; x < width / 2; x++)
				m_texram[bank][line + (((slotx - 0x80) * 8 + x) & 0x3ff)] = space_6154->read_dword(src + (y * width + x * 2) * 2);
		}

		// smaller mipmaps follow. TODO: they must be somewhere in the texture banks, keep them aside
		uint32_t offset = width * height;
		uint32_t level = 1;
		for ( ; level <= hikaru_renderer::MAX_LEVEL; level++)
		{
			const uint32_t w = width >> level;
			const uint32_t h = height >> level;
			if (!w || !h || (offset + w * h) * 2 > size)
				break;

			uint16_t *const dst = &m_mipmaps[bank][hikaru_renderer::level_offset(level)];
			for (uint32_t y = 0; y < h; y++)
			{
				const uint32_t line = (((((sloty - 0xc0) * 16) >> level) + y) & (0x3ff >> level)) << (11 - level);
				for (uint32_t x = 0; x < w; x++, offset++)
					dst[line + ((((slotx - 0x80) * 16 >> level) + x) & (0x7ff >> level))] = space_6154->read_word(src + (offset ^ 1) * 2);
			}
		}
		for (uint32_t y = 0; y < height / 16; y++)
			for (uint32_t x = 0; x < width / 16; x++)
				m_maxlevel[bank][((sloty - 0xc0 + y) & 0x3f) * 128 + ((slotx - 0x80 + x) & 0x7f)] = level - 1;
	}
}

/*
    Display list interpreter. The low bits of the first word are the opcode, bits 4-5 its length
    (1, 2, 4 or 8 words). Addresses are bus addresses divided by 4.

    x004/x003   store/select viewport       x084/x083   store/select material
    x0C4/x0C3   store/select texture        161         matrix row (3 = translation)
    561, 005    bounding sphere             095         level of detail fade distances
    012/052     jump/call                   082         return
    303/D03     opaque/translucent mesh     901         exponent of fixed point vertices
    091-691     material colors             881         material flags (bits 16-17 lit, 19 textured)
    051, 961    light color, direction      104         store light
    064         store set of 4 lights       043         select set, bits 24-27 disable lights
    12C-12F     fixed point vertex          1AC-1BF     vertex with texture coordinates and normal
    158-15B     texture coordinates of the last vertex
    0E8-0EB     texture coordinates of the triangle

    Material and texture indices are relative to the last selected one when bit 12 is set.
    Vertices with bits 9-11 set complete a triangle, bit 1 keeps the first vertex (fan).
*/
void hikaru_state::antarctic_draw_list()
{
	using vertex_t = hikaru_renderer::vertex_t;
	struct vtx
	{
		float x, y, z, u, v;
		float light[4]; // R, G, B, specular
	};

	const auto fl = [] (uint32_t data) { return u2f(data); };

	uint32_t pagebase = 1;
	const uint32_t *page = nullptr;
	uint32_t flip = 0;
	const auto fetch = [this, &pagebase, &page, &flip] (uint32_t addr) -> uint32_t
	{
		if ((addr & ~0xffff) != pagebase)
		{
			pagebase = addr & ~0xffff;
			flip = BIT(pagebase, 27) ? 0 : NATIVE_ENDIAN_VALUE_LE_BE(0, 1);
			// work RAM of both CPUs is accessed directly for speed, 64-bit shares are in host order
			if ((pagebase & 0xfe000000) == 0x40000000)
				page = reinterpret_cast<const uint32_t *>(m_slave_ram.target()) + ((pagebase & 0x1ffffff) >> 2);
			else if ((pagebase & 0xfe000000) == 0x70000000)
				page = reinterpret_cast<const uint32_t *>(m_main_ram.target()) + ((pagebase & 0x1ffffff) >> 2);
			else
				page = reinterpret_cast<const uint32_t *>(space_6154->get_read_ptr(pagebase));
		}
		return page ? page[((addr & 0xffff) >> 2) ^ flip] : space_6154->read_dword(addr);
	};

	antarctic_viewport curvp{ };
	int vp = 0;
	float matrix[4][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, 0 } };
	vtx tri[3] = { };
	float exponent = 1.0f, spherez = 0.0f, distance = 0.0f, radius = 0.0f;
	uint32_t lodfar = 0, lodnear = 0;
	uint32_t matbase = 0, mat = 0, texbase = 0, tex = 0;
	uint32_t curmat[MAT_SIZE] = { 0xffffff, 0xffffff };
	uint32_t curformat = 0, curslot = 0;
	antarctic_light curlight{ };
	uint32_t lightset = 0, lightmask = 0;
	uint32_t meshmode = 0xff000303;
	bool dirty = true;
	uint32_t stack[32];
	unsigned sp = 0;
	unsigned zeros = 0;

	const auto transform = [&matrix] (float x, float y, float z, float *out)
	{
		for (int i = 0; i < 3; i++)
			out[i] = x * matrix[0][i] + y * matrix[1][i] + z * matrix[2][i] + matrix[3][i];
	};

	// per-vertex lighting
	const auto shade = [&] (float nx, float ny, float nz, float *out)
	{
		const uint32_t *const m = &m_materials[mat * MAT_SIZE];
		std::fill_n(out, 4, 0.0f);
		if (!BIT(m[MAT_FLAGS], 16, 2))
			return;

		float n[3];
		for (int i = 0; i < 3; i++)
			n[i] = nx * matrix[0][i] + ny * matrix[1][i] + nz * matrix[2][i];
		const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
		if (length > 0.0f)
		{
			for (float &c : n)
				c /= length;
		}

		float diffuse[3] = { 0.0f, 0.0f, 0.0f };
		for (int i = 0; i < 4; i++)
		{
			const uint32_t index = m_lightsets[lightset][i];
			if (BIT(lightmask, i) || index >= std::size(m_lights))
				continue;
			const antarctic_light &light = m_lights[index];
			const float dot = n[0] * light.dir[0] + n[1] * light.dir[1] + n[2] * light.dir[2];
			if (dot <= 0.0f)
				continue;
			for (int c = 0; c < 3; c++)
				diffuse[c] += dot * light.color[c];

			if (m[MAT_SPECULAR] & 0xffffff)
			{
				// TODO: exponent is a guess, viewer is assumed to be far away on the z axis
				const float hx = light.dir[0], hy = light.dir[1], hz = light.dir[2] + 1.0f;
				const float hlen = std::sqrt(hx * hx + hy * hy + hz * hz);
				const float ndoth = (hlen > 0.0f) ? (n[0] * hx + n[1] * hy + n[2] * hz) / hlen : 0.0f;
				if (ndoth > 0.0f)
					out[3] += light.color[0] * std::pow(ndoth, float(m[MAT_SPECULAR] >> 24));
			}
		}

		const uint32_t ambient[3] = { BIT(m[MAT_AMBIENT_R], 16, 10), BIT(m[MAT_AMBIENT_GB], 0, 10), BIT(m[MAT_AMBIENT_GB], 16, 10) };
		for (int c = 0; c < 3; c++)
		{
			const float level = (ambient[c] / 255.0f) * (BIT(m_viewport[vp].ambient, c * 8, 8) / 255.0f);
			out[c] = std::min(level * BIT(m[MAT_COLOR], c * 8, 8) / 255.0f + diffuse[c] * BIT(m[MAT_DIFFUSE], c * 8, 8) / 255.0f, 1.0f);
		}
		out[3] = std::min(out[3], 1.0f);
	};

	const auto emit = [&] ()
	{
		const antarctic_viewport &view = m_viewport[vp];
		if (dirty)
		{
			hikaru_mesh mesh{ };
			const uint32_t *const material = &m_materials[mat * MAT_SIZE];
			mesh.lit = BIT(material[MAT_FLAGS], 16, 2) != 0;
			// unlit: the game sets bit 18 and uses the first color, its test mode uses the second one with the first set to black
			const uint32_t color = mesh.lit ? 0xffffff : material[BIT(material[MAT_FLAGS], 18) ? MAT_DIFFUSE : MAT_COLOR];
			for (int i = 0; i < 3; i++)
				mesh.specular[i] = material[MAT_SPECULAR] >> (i * 8);
			const uint32_t format = m_texheads[tex * 2];
			const uint32_t slot = m_texheads[tex * 2 + 1];
			const int slotx = int(BIT(slot, 16, 8)) - 0x80;
			const int sloty = int(BIT(slot, 24, 8)) - 0xc0;
			if (BIT(material[MAT_FLAGS], 19) && slotx >= 0 && sloty >= 0)
				mesh.tex = reinterpret_cast<const uint16_t *>(m_texram[BIT(slot, 12)].target());
			mesh.basex = slotx * 16;
			mesh.basey = sloty * 16;
			mesh.umask = (16 << BIT(format, 16, 3)) - 1;
			mesh.vmask = (16 << BIT(format, 19, 3)) - 1;
			mesh.format = BIT(format, 26, 2);
			if (mesh.tex && mesh.format != 2)
			{
				mesh.mips = m_mipmaps[BIT(slot, 12)].get();
				mesh.maxlevel = m_maxlevel[BIT(slot, 12)][sloty * 128 + slotx];
				while (mesh.maxlevel && !(std::min(mesh.umask, mesh.vmask) >> mesh.maxlevel))
					mesh.maxlevel--;
			}
			if (mesh.format == 2)
			{
				mesh.umask = mesh.umask * 2 + 1;
				mesh.vmask = mesh.vmask * 2 + 1;
			}
			mesh.translucent = (meshmode & 0xc00) == 0xc00;
			mesh.alpha = meshmode >> 24;
			mesh.color[0] = color;
			mesh.color[1] = color >> 8;
			mesh.color[2] = color >> 16;
			mesh.priority = view.priority;
			mesh.clip.set(view.left, view.right - 1, view.top, view.bottom - 1);
			mesh.clip &= rectangle(0, hikaru_renderer::WIDTH - 1, 0, hikaru_renderer::HEIGHT - 1);
			m_renderer->add_mesh(mesh);
			dirty = false;
		}

		// clip against the near plane, the view direction is -z
		const float znear = std::max(view.znear, 0.01f);
		vertex_t out[4];
		int count = 0;
		const auto project = [&view, &out, &count] (const vtx &v)
		{
			const float ooz = -1.0f / v.z;
			out[count].x = view.cx + view.px * v.x * ooz;
			out[count].y = view.cy - view.py * v.y * ooz;
			out[count].p[0] = ooz;
			out[count].p[1] = v.u * ooz;
			out[count].p[2] = v.v * ooz;
			for (int i = 0; i < 4; i++)
				out[count].p[3 + i] = v.light[i] * ooz;
			count++;
		};
		for (int i = 0; i < 3; i++)
		{
			const vtx &a = tri[i];
			const vtx &b = tri[(i + 1) % 3];
			const bool ina = -a.z >= znear;
			const bool inb = -b.z >= znear;
			if (ina)
				project(a);
			if (ina != inb)
			{
				const float t = (-znear - a.z) / (b.z - a.z);
				vtx mid{ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, -znear, a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t };
				for (int j = 0; j < 4; j++)
					mid.light[j] = a.light[j] + (b.light[j] - a.light[j]) * t;
				project(mid);
			}
		}
		for (int i = 2; i < count; i++)
		{
			const auto [minx, maxx] = std::minmax({ out[0].x, out[i - 1].x, out[i].x });
			const auto [miny, maxy] = std::minmax({ out[0].y, out[i - 1].y, out[i].y });
			if (maxx >= view.left && minx < view.right && maxy >= view.top && miny < view.bottom)
				m_renderer->add_triangle(out[0], out[i - 1], out[i]);
		}
	};

	m_renderer->begin();

	uint32_t pc = 0x48000100;
	for (unsigned executed = 0; executed < 1000000; executed++)
	{
		uint32_t w[8];
		w[0] = fetch(pc);
		const unsigned length = 1 << BIT(w[0], 4, 2);
		for (unsigned i = 1; i < length; i++)
			w[i] = fetch(pc + i * 4);
		uint32_t next = pc + length * 4;

		// unused parts of the list are filled with zeros, the end is not marked by the game
		if (w[0])
			zeros = 0;
		else if (++zeros > 64)
			break;

		const uint32_t imm = w[0] >> 16;
		const uint32_t cond = BIT(w[0], 12, 4);
		const uint32_t op = w[0] & 0xfff;

		switch (op & 0x1ff)
		{
		case 0x012: // jump
		case 0x052: // call
			{
				bool taken = false;
				switch (cond)
				{
				case 0x0: taken = true; break;
				case 0x1: taken = distance > imm; break;
				case 0x6: taken = distance > lodfar; break;
				case 0x7: taken = distance < lodnear; break;
				case 0x8: taken = spherez - radius <= 0.0f; break; // bounding sphere visible
				case 0xd: taken = distance < imm; break;
				default: logerror("Antarctic: unknown condition %08X at %08X\n", w[0], pc); break;
				}
				if (taken)
				{
					if (BIT(op, 6))
					{
						if (sp == std::size(stack))
						{
							logerror("Antarctic: stack overflow at %08X\n", pc);
							next = 0;
							break;
						}
						stack[sp++] = next;
					}
					next = BIT(op, 11) ? (pc + (w[1] << 2)) : (w[1] << 2);
				}
			}
			break;

		case 0x082: // return
			if (cond == 0 || (cond == 4 && spherez - radius > 0.0f))
				next = sp ? stack[--sp] : 0;
			break;

		case 0x1c2: // end
			next = 0;
			break;

		case 0x095:
			lodfar = w[1] >> 16;
			lodnear = w[1] & 0xffff;
			break;

		case 0x021:
			switch (op)
			{
			case 0x021:
				curvp.px = fl(w[1]);
				curvp.py = fl(w[2]);
				break;
			case 0x221:
				curvp.cx = int16_t(w[1]);
				curvp.cy = int16_t(w[1] >> 16);
				curvp.left = int16_t(w[2]);
				curvp.top = int16_t(w[2] >> 16);
				curvp.right = int16_t(w[3]);
				curvp.bottom = int16_t(w[3] >> 16);
				break;
			case 0x421:
				curvp.znear = fl(w[1]);
				curvp.priority = w[3] >> 29;
				break;
			case 0x621:
				curvp.ambient = w[1];
				break;
			}
			break;

		case 0x004:
			if (op == 0x004)
				m_viewport[imm & 7] = curvp;
			break;

		case 0x003:
			if (op == 0x003 && cond == 0)
			{
				vp = imm & 7;
				dirty = true;
			}
			break;

		case 0x161:
			if (op == 0x161)
			{
				for (int i = 0; i < 3; i++)
					matrix[imm & 3][i] = fl(w[1 + i]);
			}
			else if (op == 0x961)
			{
				// TODO: bit 15 clear = position instead of direction, with attenuation from command 261
				float length = 0.0f;
				for (int i = 0; i < 3; i++)
				{
					curlight.dir[i] = fl(w[1 + i]);
					length += curlight.dir[i] * curlight.dir[i];
				}
				if (length > 0.0f)
				{
					for (float &c : curlight.dir)
						c /= std::sqrt(length);
				}
			}
			else if (op == 0x561)
			{
				float center[3];
				transform(fl(w[1]), fl(w[2]), fl(w[3]), center);
				spherez = center[2];
				distance = std::sqrt(center[0] * center[0] + center[1] * center[1] + center[2] * center[2]);
			}
			break;

		case 0x005:
			radius = fl(w[0] & 0xffff0000);
			break;

		case 0x091:
			switch (op)
			{
			case 0x091: curmat[MAT_DIFFUSE] = w[1]; break;
			case 0x291: curmat[MAT_COLOR] = w[1]; break;
			case 0x491: curmat[MAT_SPECULAR] = w[1]; break;
			case 0x691: curmat[MAT_AMBIENT_R] = w[0]; curmat[MAT_AMBIENT_GB] = w[1]; break;
			}
			break;

		case 0x081:
			if (op == 0x881)
				curmat[MAT_FLAGS] = w[0];
			break;

		case 0x051:
			if (op == 0x051)
			{
				for (int i = 0; i < 3; i++)
					curlight.color[i] = BIT(w[1], i * 10, 10) / 255.0f;
			}
			break;

		case 0x104:
			if (op == 0x104)
				m_lights[imm & 0xff] = curlight;
			break;

		case 0x064:
			if (op == 0x064)
			{
				uint16_t *const set = m_lightsets[imm & 0xff];
				set[0] = w[1];
				set[1] = w[1] >> 16;
				set[2] = w[2];
				set[3] = w[2] >> 16;
			}
			break;

		case 0x043:
			if (BIT(cond, 0))
			{
				lightset = imm & 0xff;
				lightmask = BIT(imm, 8, 4);
			}
			break;

		case 0x084:
			{
				const uint32_t index = ((BIT(cond, 0) ? matbase : 0) + imm) % ANTARCTIC_TABLE_SIZE;
				std::copy_n(curmat, uint32_t(MAT_SIZE), &m_materials[index * MAT_SIZE]);
				dirty = true;
			}
			break;

		case 0x083:
			if (!BIT(cond, 0))
				matbase = imm;
			mat = (BIT(cond, 0) ? matbase + imm : imm) % ANTARCTIC_TABLE_SIZE;
			dirty = true;
			break;

		case 0x0c1:
			if (op == 0x2c1)
				curformat = w[0];
			else if (op == 0x4c1)
				curslot = w[0];
			break;

		case 0x0c4:
			{
				const uint32_t index = ((BIT(cond, 0) ? texbase : 0) + imm) % ANTARCTIC_TABLE_SIZE;
				m_texheads[index * 2] = curformat;
				m_texheads[index * 2 + 1] = curslot;
				dirty = true;
			}
			break;

		case 0x0c3:
			if (!BIT(cond, 0))
				texbase = imm;
			tex = (BIT(cond, 0) ? texbase + imm : imm) % ANTARCTIC_TABLE_SIZE;
			dirty = true;
			break;

		case 0x103:
			meshmode = w[0];
			dirty = true;
			break;

		case 0x101:
			if (op == 0x901) // exponent of the fixed point vertices
				exponent = std::ldexp(1.0f, int(imm & 0xff) - 127 - 30);
			break;

		case 0x12c: case 0x12d: case 0x12e: case 0x12f:
		case 0x1ac: case 0x1ad: case 0x1ae: case 0x1af:
		case 0x1b8: case 0x1b9: case 0x1ba: case 0x1bb:
		case 0x1bc: case 0x1bd: case 0x1be: case 0x1bf:
			{
				float pos[3];
				if (BIT(op, 7)) // floating point
					transform(fl(w[1]), fl(w[2]), fl(w[3]), pos);
				else
					transform(int32_t(w[1] & ~0x3ff) * exponent, int32_t(w[2] & ~0x3ff) * exponent, int32_t(w[3] & ~0x3ff) * exponent, pos);

				if (!BIT(op, 1))
					tri[0] = tri[1];
				tri[1] = tri[2];
				tri[2] = vtx{ pos[0], pos[1], pos[2], 0.0f, 0.0f };
				if (length == 8)
				{
					shade(fl(w[5]), fl(w[6]), fl(w[7]), tri[2].light);
				}
				else if (!BIT(op, 7))
				{
					// the low bits hold the normal
					const auto normal = [] (uint32_t data) { return float(util::sext(data, 10)); };
					shade(normal(w[1]), normal(w[2]), normal(w[3]), tri[2].light);
				}
				if (length == 8)
				{
					tri[2].u = int16_t(w[4]) / 16.0f;
					tri[2].v = int16_t(w[4] >> 16) / 16.0f;
				}
				if ((op & 0xe00) == 0xe00)
					emit();
			}
			break;

		case 0x0e8: case 0x0e9: case 0x0ea: case 0x0eb: // all three texture coordinates, last vertex first
			for (int i = 0; i < 3; i++)
			{
				tri[2 - i].u = int16_t(w[1 + i]) / 16.0f;
				tri[2 - i].v = int16_t(w[1 + i] >> 16) / 16.0f;
			}
			if ((op & 0xe00) == 0xe00)
				emit();
			break;

		case 0x158: case 0x159: case 0x15a: case 0x15b:
			tri[2].u = int16_t(w[1]) / 16.0f;
			tri[2].v = int16_t(w[1] >> 16) / 16.0f;
			if ((op & 0xe00) == 0xe00)
				emit();
			break;
		}

		if (!next)
			break;
		pc = next;
	}

	m_renderer->finish();
}

uint32_t hikaru_state::antarctic_r(offs_t offset)
{
	return m_antarctic_regs[offset];
}

void hikaru_state::antarctic_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	if (offset == 0x88 / 4)
	{
		m_antarctic_regs[offset] &= data | ~mem_mask;
		antarctic_irq_update();
		return;
	}

	COMBINE_DATA(&m_antarctic_regs[offset]);
	switch (offset)
	{
	case 0x14 / 4:
		if (BIT(data, 0))
		{
			antarctic_idma();
			m_antarctic_dma_timer->adjust(attotime::from_usec(100));
		}
		break;
	case 0x58 / 4:
		if ((data & 3) == 3)
		{
			antarctic_draw_list();
			m_antarctic_cp_timer->adjust(attotime::from_usec(1000));
		}
		break;
	case 0x84 / 4:
		antarctic_irq_update();
		break;
	}
}

/*
    Eurasia ASIC, 2D

    00-04    display 0/1 flip request
    08-14    interrupt 0-3 acknowledge
    18       interrupt status: 1 - vblank, 2 - drawing done
    1c       bits 23/24: buffer in use by display 0/1 (guess)
    24       bit 0: start/busy
    c4       interrupt enable
    100      display enable
    180/200  display 0/1 layers: start/end address pairs in 64-bit units (512 per line), two buffers for each of two layers
    1b4/234  display 0/1 layers enable

    BAR1 (blitter), addresses are in 16-bit pixels, 2048 per line, first pixel is in the upper half of 32-bit word
    0        source
    4        destination
    8        height (bits 16-31), width (bits 0-15)
    c        bit 0: start

    TODO:
    - registers 1b0, 1b8 and 1bc (format, priority, buffer select?), only the first buffer of each layer is shown
    - display 1
*/
void hikaru_state::eurasia_raise(int bit)
{
	m_eurasia_status |= 1 << bit;
	if (BIT(m_eurasia_regs[0xc4 / 4], bit))
		antarctic_raise(7);
}

TIMER_CALLBACK_MEMBER(hikaru_state::eurasia_draw_done)
{
	m_eurasia_regs[0x24 / 4] &= ~1;
	eurasia_raise(2);
}

void hikaru_state::vblank_w(int state)
{
	if (state)
	{
		m_eurasia_page ^= m_eurasia_flip;
		m_eurasia_flip = 0;
		eurasia_raise(1);
		antarctic_raise(1);
	}
}

uint32_t hikaru_state::eurasia_r(offs_t offset)
{
	switch (offset)
	{
	case 0x18 / 4:
		return m_eurasia_status;
	case 0x1c / 4:
		return m_eurasia_page << 23;
	}
	return m_eurasia_regs[offset];
}

void hikaru_state::eurasia_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	if (offset >= 0x80 / 4 && ((m_eurasia_regs[offset] ^ data) & mem_mask))
		LOGMASKED(LOG_2D, "%s: Eurasia reg %03x = %08x\n", machine().describe_context(), offset * 4, data);

	COMBINE_DATA(&m_eurasia_regs[offset]);
	switch (offset)
	{
	case 0x00 / 4:
	case 0x04 / 4:
		if (BIT(data, 0))
			m_eurasia_flip |= 1 << offset;
		break;
	case 0x08 / 4:
	case 0x0c / 4:
	case 0x10 / 4:
	case 0x14 / 4:
		if (BIT(data, 0))
			m_eurasia_status &= ~(1 << (offset - 0x08 / 4));
		break;
	case 0x24 / 4:
		if (BIT(data, 0))
			m_eurasia_draw_timer->adjust(attotime::from_usec(1000));
		break;
	}
}

uint32_t hikaru_state::eurasia_blit_r(offs_t offset)
{
	return m_eurasia_blit_regs[offset];
}

void hikaru_state::eurasia_blit_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	LOGMASKED(LOG_2D, "%s: Eurasia blitter %x = %08x\n", machine().describe_context(), offset * 4, data);
	COMBINE_DATA(&m_eurasia_blit_regs[offset]);

	if (offset == 0x0c / 4 && BIT(data, 0))
	{
		const uint32_t src = m_eurasia_blit_regs[0];
		const uint32_t dst = m_eurasia_blit_regs[1];
		const uint32_t width = m_eurasia_blit_regs[2] & 0xffff;
		const uint32_t height = m_eurasia_blit_regs[2] >> 16;
		const uint32_t mask = m_vram.length() * 2 - 1;

		for (uint32_t y = 0; y < height; y++)
			for (uint32_t x = 0; x < width; x++)
			{
				const uint32_t s = (src + y * 2048 + x) & mask;
				const uint32_t d = (dst + y * 2048 + x) & mask;
				const uint32_t pix = (m_vram[s >> 1] >> (BIT(~s, 0) * 16)) & 0xffff;
				const int shift = BIT(~d, 0) * 16;
				m_vram[d >> 1] = (m_vram[d >> 1] & ~(0xffffU << shift)) | (pix << shift);
			}

		m_eurasia_blit_regs[0x0c / 4] &= ~1;
	}
}

uint32_t hikaru_state::screen_update_hikaru(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	bitmap.fill(rgb_t::black(), cliprect);

	if (!BIT(m_eurasia_regs[0x100 / 4], 0))
		return 0;

	// TODO: the 3D picture is really written to the VRAM, layer 0 shows it
	const rectangle &visarea = screen.visible_area();
	m_renderer->wait();
	copybitmap(bitmap, m_renderer->bitmap(), 0, 0, visarea.left(), visarea.top(), cliprect);

	const uint32_t *const vram = m_vram.target();
	const uint32_t mask = m_vram.length() - 1;

	for (int layer = 0; layer < 2; layer++)
	{
		if (!BIT(m_eurasia_regs[0x1b4 / 4], layer))
			continue;

		const uint32_t start = m_eurasia_regs[(0x180 + layer * 0x10) / 4];
		const uint32_t end = m_eurasia_regs[(0x184 + layer * 0x10) / 4];
		const int width = int(end & 0x1ff) - int(start & 0x1ff) + 1;
		const bool direct = width * 2 >= visarea.width(); // one 32-bit pixel or two 16-bit pixels

		for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
		{
			const uint32_t line = start * 2 + (y - visarea.top()) * 1024;
			uint32_t *const dest = &bitmap.pix(y);

			for (int x = cliprect.left(); x <= cliprect.right(); x++)
			{
				const int sx = x - visarea.left();
				if (direct)
				{
					const uint32_t pix = vram[(line + sx) & mask];
					if (pix >> 24)
						dest[x] = pix | 0xff000000;
				}
				else
				{
					const uint16_t pix = vram[(line + (sx >> 1)) & mask] >> (BIT(~sx, 0) * 16);
					if (BIT(pix, 15))
						dest[x] = rgb_t(pal5bit(pix >> 10), pal5bit(pix >> 5), pal5bit(pix));
				}
			}
		}
	}

	return 0;
}

// ugly trampolines, AICA needs to be devicefied
uint32_t hikaru_state::aica0_reg_r(offs_t offset, uint32_t mem_mask)
{
	if (offset == 0x2c00 / 4)
		return m_arm0rst;
	return m_aica0->read(offset * 2);
}
void hikaru_state::aica0_reg_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	if (offset == (0x2c00 / 4))
	{
		if (ACCESSING_BITS_0_7)
		{
			m_arm0rst = data & 1;
			m_arm0->set_input_line(INPUT_LINE_RESET, m_arm0rst ? ASSERT_LINE : CLEAR_LINE);
		}
	}
	m_aica0->write(offset * 2, data, 0xffff);
}
uint32_t hikaru_state::arm0_aica_r(offs_t offset)
{
	return m_aica0->read(offset * 2) & 0xffff;
}
void hikaru_state::arm0_aica_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	m_aica0->write(offset * 2, data, mem_mask & 0xffff);
}
uint16_t hikaru_state::aica0ram_r(offs_t offset)
{
	return m_aica0_ram[offset];
}
void hikaru_state::aica0ram_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_aica0_ram[offset]);
}
void hikaru_state::arm0_irq(int state)
{
	m_arm0->set_input_line(arm7_cpu_device::ARM7_FIRQ_LINE, state ? ASSERT_LINE : CLEAR_LINE);
}
void hikaru_state::arm0_map(address_map& map)
{
	map.unmap_value_high();
	map(0x00000000, 0x007fffff).rw(FUNC(hikaru_state::aica0ram_r), FUNC(hikaru_state::aica0ram_w));
	map(0x00800000, 0x00807fff).rw(FUNC(hikaru_state::arm0_aica_r), FUNC(hikaru_state::arm0_aica_w));
}
void hikaru_state::aica0_map(address_map& map)
{
	map.unmap_value_high();
	map(0x000000, 0x7fffff).ram().share("aica0_ram");
}

uint32_t hikaru_state::aica1_reg_r(offs_t offset, uint32_t mem_mask)
{
	if (offset == 0x2c00 / 4)
		return m_arm1rst;
	return m_aica1->read(offset * 2);
}
void hikaru_state::aica1_reg_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	if (offset == (0x2c00 / 4))
	{
		if (ACCESSING_BITS_0_7)
		{
			m_arm1rst = data & 1;
			m_arm1->set_input_line(INPUT_LINE_RESET, m_arm1rst ? ASSERT_LINE : CLEAR_LINE);
		}
	}
	m_aica1->write(offset * 2, data, 0xffff);
}
uint32_t hikaru_state::arm1_aica_r(offs_t offset)
{
	return m_aica1->read(offset * 2) & 0xffff;
}
void hikaru_state::arm1_aica_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	m_aica1->write(offset * 2, data, mem_mask & 0xffff);
}
uint16_t hikaru_state::aica1ram_r(offs_t offset)
{
	return m_aica1_ram[offset];
}
void hikaru_state::aica1ram_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_aica1_ram[offset]);
}
void hikaru_state::arm1_irq(int state)
{
	m_arm1->set_input_line(arm7_cpu_device::ARM7_FIRQ_LINE, state ? ASSERT_LINE : CLEAR_LINE);
}
void hikaru_state::arm1_map(address_map& map)
{
	map.unmap_value_high();
	map(0x00000000, 0x007fffff).rw(FUNC(hikaru_state::aica1ram_r), FUNC(hikaru_state::aica1ram_w));
	map(0x00800000, 0x00807fff).rw(FUNC(hikaru_state::arm1_aica_r), FUNC(hikaru_state::arm1_aica_w));
}
void hikaru_state::aica1_map(address_map& map)
{
	map.unmap_value_high();
	map(0x000000, 0x7fffff).ram().share("aica1_ram");
}
//

// main SH4 port A
// 0 - /IRL3 Slave SH4
// 1 - LED5 (active high)
// 2 - 93C46 DI / 76F100 SCL
// 3 - 93C46 SK / 76F100 SDA
// 4 - 93C46 CS / 76F100 RST
// 5 - 93C46 DO / 76F100 CS
// 6 - /INT0 ANT_INT
// 7 - /INT1 SZK_INT (AICA)
// 8 - /INT2 CN4_INT
// 9 - /INT4 CN3_INT1

uint64_t hikaru_state::main_io_r()
{
	return (m_eeprom->do_read() << 5) | (!BIT(m_irq_pending, 0) << 6) | (!BIT(m_irq_pending, 4) << 7) | (!BIT(m_irq_pending, 5) << 8) | (!BIT(m_irq_pending, 7) << 9);
}

void hikaru_state::main_io_w(uint64_t data)
{
	ipi_w<0>(BIT(data, 0));

	m_eeprom->di_write(BIT(data,2));
	m_eeprom->cs_write(BIT(data, 4));
	m_eeprom->clk_write(BIT(data, 3));
}

// slave SH4 port A
// 0 - /IRL3 Main SH4
// 1 - LED6 (active high)
// 6-9 - DIPSW 4

uint64_t hikaru_state::slave_io_r()
{
	return ioport("DIPSW")->read() << 6;
}

void hikaru_state::slave_io_w(uint64_t data)
{
	ipi_w<1>(BIT(data, 0));
}

// The software pulses the IRL3 line of the other SH-4 for a few cycles only, much less than the CPU interleave.
// Keep the interrupt asserted after the line is released until it is taken, or for a short time if it is not.
template <int Which>
void hikaru_state::ipi_w(int state)
{
	if (state == m_ipi_line[Which])
		return;

	m_ipi_line[Which] = state;
	if (!state)
	{
		m_ipi_acked[Which] = 0;
		m_ipi_timer[Which]->adjust(attotime::never);
		ipi_target(Which).set_input_line(SH4_IRL3, ASSERT_LINE);
	}
	else if (m_ipi_acked[Which])
		ipi_target(Which).set_input_line(SH4_IRL3, CLEAR_LINE);
	else
		m_ipi_timer[Which]->adjust(attotime::from_usec(10));
}

template <int Which>
TIMER_CALLBACK_MEMBER(hikaru_state::ipi_expire)
{
	ipi_target(Which).set_input_line(SH4_IRL3, CLEAR_LINE);
}

template <int Which>
IRQ_CALLBACK_MEMBER(hikaru_state::ipi_ack)
{
	if (irqline == SH4_IRL3)
	{
		m_ipi_acked[Which] = 1;
		if (m_ipi_line[Which])
		{
			m_ipi_timer[Which]->adjust(attotime::never);
			device.execute().set_input_line(SH4_IRL3, CLEAR_LINE);
		}
	}
	return 0;
}

void hikaru_state::irq_update()
{
	m_maincpu->set_input_line(SH4_IRL2, (m_irq_pending & m_irq_mask) ? ASSERT_LINE : CLEAR_LINE);
}

void hikaru_state::gpu_irq(int state)
{
	if (state)
		m_irq_pending |= 1;
	else
		m_irq_pending &= ~1;

	irq_update();
}

void hikaru_state::szk_irq(int state)
{
	if (state)
		m_irq_pending |= 0x10;
	else
		m_irq_pending &= ~0x10;

	irq_update();
}

int hikaru_state::mie_b_r()
{
	return m_irq_pending;
}

void hikaru_state::mie_c_w(int state)
{
	m_irq_mask = state;
	irq_update();
}

void hikaru_state::mie_f_w(int state)
{
	m_irq_pending &= ~0xe;
	m_irq_pending |= state << 1;
	irq_update();
}

/* MIE GPIO ports:
    A not populated DIPSW 6
    B pending IRQs (active high)
      0 - INT0 ANT_INT
      1 - PortF 4
      2 - PortF 5
      3 - PortF 6
      4 - INT1 SZK_INT (AICA)
      5 - INT2 CN4_INT
      6 - INT3 CN3_INT0
      7 - INT4 CN3_INT1
    C INT_MASK, for main SH4 IRL2, 1=enabled,
      0 - INT0 (ANT_INT)
      1 - portF 4
      2 - portF 5
      3 - portF 6
      4 - INT1 SZK_INT (AICA)
      5 - INT2 CN4_INT
      6 - INT3 CN3_INT0
      7 - INT4 CN3_INT1
    D Reset (active low) and clock control
      0 - System Reset
      1 - GP_RES (all GPU ASICs reset)
      2 - Slave SH4 Reset
      3 - CN4_RES
      4 - PCI1_RES (Eurasia)
      5 - SND_RES
      6 - V S0, video clock PLL control
      7 - V S1, video clock PLL control
    E LEDs and GPU JTAG
      0-3 - LEDs 7-10
      4 - TRST
      5 - TDO
      6 - TMS
      7 - TCK
    F
      0 - 93C46 SK
      1 - 93C46 DI
      2 - 93C46 ORG
      3 - 93C46 CS
      4 - PortF 4 interrupt
      5 - PortF 5 interrupt
      6 - PortF 6 interrupt
      7 - GPU JTAG control, 0 - port E, 1 - external
    G
      0 - 93C46 DO
      1 -
      2 - /Test SW7
      3 - /Service SW8
      4 - FAN2 sensor
      5 - FAN1 sensor (not populated)
      6 - FAN0 sensor (not populated)
      7 - GPU JTAG chain TDO input
*/

static INPUT_PORTS_START( hikaru_common )
	PORT_START("MIE.0")
	PORT_BIT( 0xff, IP_ACTIVE_LOW, IPT_UNUSED ) // not populated DIPSW6, in theory may be used by some dev/debug code leftowers
	PORT_START("MIE.1")
	PORT_BIT( 0xff, IP_ACTIVE_HIGH, IPT_CUSTOM) PORT_READ_LINE_MEMBER(FUNC(hikaru_state::mie_b_r))
	PORT_START("MIE.2")
	PORT_BIT( 0xff, IP_ACTIVE_HIGH, IPT_OUTPUT) PORT_WRITE_LINE_MEMBER(FUNC(hikaru_state::mie_c_w))

	PORT_START("MIE.5")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_OUTPUT ) PORT_WRITE_LINE_DEVICE_MEMBER("mie_eeprom", FUNC(eeprom_serial_93cxx_device::clk_write))
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_OUTPUT ) PORT_WRITE_LINE_DEVICE_MEMBER("mie_eeprom", FUNC(eeprom_serial_93cxx_device::di_write))
//  PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_OUTPUT ) PORT_WRITE_LINE_DEVICE_MEMBER("mie_eeprom", FUNC(eeprom_serial_93cxx_device::org_write)) // not implemented 8/16 bit mode switch
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_OUTPUT ) PORT_WRITE_LINE_DEVICE_MEMBER("mie_eeprom", FUNC(eeprom_serial_93cxx_device::cs_write))
	PORT_BIT( 0x70, IP_ACTIVE_HIGH, IPT_OUTPUT ) PORT_WRITE_LINE_MEMBER(FUNC(hikaru_state::mie_f_w))

	PORT_START("MIE.6")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("mie_eeprom", FUNC(eeprom_serial_93cxx_device::do_read))
	PORT_SERVICE_NO_TOGGLE( 0x04, IP_ACTIVE_LOW )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_SERVICE1 )
	PORT_BIT( 0xf2, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("DIPSW")
	PORT_DIPNAME( 0x01, 0x01, DEF_STR( Unknown ) ) PORT_DIPLOCATION("SW4:1")
	PORT_DIPSETTING(    0x01, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
	PORT_DIPNAME( 0x02, 0x02, DEF_STR( Unknown ) ) PORT_DIPLOCATION("SW4:2")
	PORT_DIPSETTING(    0x02, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
	PORT_DIPNAME( 0x04, 0x04, DEF_STR( Unknown ) ) PORT_DIPLOCATION("SW4:3")
	PORT_DIPSETTING(    0x04, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
	PORT_DIPNAME( 0x08, 0x08, DEF_STR( Unknown ) ) PORT_DIPLOCATION("SW4:4")
	PORT_DIPSETTING(    0x08, DEF_STR( Off ) )
	PORT_DIPSETTING(    0x00, DEF_STR( On ) )
INPUT_PORTS_END

static INPUT_PORTS_START( hikaru )
	PORT_INCLUDE( hikaru_common )

	PORT_START("TILT")
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_TILT )
	PORT_BIT( 0x7f, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("P1")
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_START1 )
	PORT_BIT( 0x2000, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP ) PORT_8WAY
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN ) PORT_8WAY
	PORT_BIT( 0x0800, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT ) PORT_8WAY
	PORT_BIT( 0x0400, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_8WAY
	PORT_BIT( 0x0200, IP_ACTIVE_HIGH, IPT_BUTTON1 )
	PORT_BIT( 0x0100, IP_ACTIVE_HIGH, IPT_BUTTON2 )
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_BUTTON3 )
	PORT_BIT( 0x0040, IP_ACTIVE_HIGH, IPT_BUTTON4 )
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_BUTTON5 )
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_BUTTON6 )
	PORT_BIT( 0x400f, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("P2")
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_START2 )
	PORT_BIT( 0x2000, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP ) PORT_8WAY PORT_PLAYER(2)
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN ) PORT_8WAY PORT_PLAYER(2)
	PORT_BIT( 0x0800, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT ) PORT_8WAY PORT_PLAYER(2)
	PORT_BIT( 0x0400, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_8WAY PORT_PLAYER(2)
	PORT_BIT( 0x0200, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(2)
	PORT_BIT( 0x0100, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_PLAYER(2)
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_PLAYER(2)
	PORT_BIT( 0x0040, IP_ACTIVE_HIGH, IPT_BUTTON4 ) PORT_PLAYER(2)
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_BUTTON5 ) PORT_PLAYER(2)
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_BUTTON6 ) PORT_PLAYER(2)
	PORT_BIT( 0x400f, IP_ACTIVE_HIGH, IPT_UNUSED )

	/* Dummy high bytes so we can easily get the analog ch # */
	PORT_START("A0")
	PORT_BIT( 0x00ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A1")
	PORT_BIT( 0x01ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A2")
	PORT_BIT( 0x02ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A3")
	PORT_BIT( 0x03ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A4")
	PORT_BIT( 0x04ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A5")
	PORT_BIT( 0x05ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A6")
	PORT_BIT( 0x06ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("A7")
	PORT_BIT( 0x07ff, IP_ACTIVE_LOW, IPT_UNUSED )
INPUT_PORTS_END

static INPUT_PORTS_START( sgnascar )
	PORT_INCLUDE( hikaru )

	// test and service buttons are wired to the JVS I/O board
	PORT_MODIFY("TILT")
	PORT_SERVICE_NO_TOGGLE( 0x80, IP_ACTIVE_HIGH )

	// TODO: selecting a test menu entry with the test button doesn't work
	PORT_MODIFY("P1")
	PORT_BIT( 0x8000, IP_ACTIVE_HIGH, IPT_START1 )
	PORT_BIT( 0x4000, IP_ACTIVE_HIGH, IPT_SERVICE1 )
	PORT_BIT( 0x1000, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_NAME("View Change")
	PORT_BIT( 0x2fff, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	// 4-speed H-pattern shifter: up, down, left, right switches
	PORT_MODIFY("P2")
	PORT_BIT( 0x3c00, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_CUSTOM_MEMBER(FUNC(hikaru_state::sgnascar_shifter_r))
	PORT_BIT( 0xc3ff, IP_ACTIVE_HIGH, IPT_UNKNOWN )

	PORT_START("GEARS")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_NAME("Gear 1") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(hikaru_state::sgnascar_gear_changed), 1)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_NAME("Gear 2") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(hikaru_state::sgnascar_gear_changed), 2)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_BUTTON4 ) PORT_NAME("Gear 3") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(hikaru_state::sgnascar_gear_changed), 3)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_BUTTON5 ) PORT_NAME("Gear 4") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(hikaru_state::sgnascar_gear_changed), 4)

	PORT_MODIFY("A0")
	PORT_BIT( 0xff00, 0x8000, IPT_PADDLE ) PORT_MINMAX(0x0000, 0xff00) PORT_SENSITIVITY(30) PORT_KEYDELTA(30) PORT_NAME("Steering Wheel")

	PORT_MODIFY("A1")
	PORT_BIT( 0xff00, 0x0000, IPT_PEDAL ) PORT_MINMAX(0x0000, 0xff00) PORT_SENSITIVITY(100) PORT_KEYDELTA(40) PORT_NAME("Gas Pedal")
	PORT_BIT( 0x00ff, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_MODIFY("A2")
	PORT_BIT( 0xff00, 0x0000, IPT_PEDAL2 ) PORT_MINMAX(0x0000, 0xff00) PORT_SENSITIVITY(100) PORT_KEYDELTA(40) PORT_NAME("Brake Pedal")
	PORT_BIT( 0x00ff, IP_ACTIVE_LOW, IPT_UNUSED )
INPUT_PORTS_END

void hikaru_state::localbus_map(address_map& map)
{
	// Antarctic ASIC BAR0
	map(0x00000000, 0x000000ff).rw(tag(), FUNC(hikaru_state::antarctic_r), FUNC(hikaru_state::antarctic_w));
	map(0x00002000, 0x00002fff).lr32(NAME([](offs_t offset) { return offset ? 0 : 1; })); // other registers are read by the games every frame, performance counters?
	// Antarctic ASIC BAR1
	map(0x04000000, 0x043fffff).ram().share("^texram0");
	map(0x06000000, 0x063fffff).ram().share("^texram1");

	// master bridge "Local Bus" area
//  map(0x00000000, 0x001fffff).rom();   // boot ROM
	map(0x00400000, 0x007fffff).noprw(); // r/w trigger "OKB_CS" line to PLD between Antarctic and Africa, purpose unknown
	map(0x00800000, 0x0081ffff).m(m_mie, FUNC(mie_device::mie_port)).umask16(0x00ff);
	map(0x00820000, 0x0083ffff).rw(m_mie, FUNC(mie_device::mem_r), FUNC(mie_device::mem_w)).umask16(0x00ff);
	map(0x00c00000, 0x00c0ffff).ram().share("^nvram");
	map(0x02000000, 0x02ffffff).lrw32(
		NAME([this](offs_t offset) { return (!m_mie->busak_r() << 8) | 0x600; }),
		NAME([this](offs_t offset, u32 data) { m_mie->busrq_w(BIT(data, 8)); })
	);
	map(0x0c700000, 0x0c707fff).rw(tag(), FUNC(hikaru_state::aica0_reg_r), FUNC(hikaru_state::aica0_reg_w));
	map(0x0c710000, 0x0c71000f).rw("^aicartc0", FUNC(aicartc_device::read), FUNC(aicartc_device::write)).umask32(0x0000ffff);
	map(0x0c800000, 0x0cffffff).rw(tag(), FUNC(hikaru_state::aica0ram_r), FUNC(hikaru_state::aica0ram_w));
	map(0x0d700000, 0x0d707fff).rw(tag(), FUNC(hikaru_state::aica1_reg_r), FUNC(hikaru_state::aica1_reg_w));
	map(0x0d710000, 0x0d71000f).rw("^aicartc1", FUNC(aicartc_device::read), FUNC(aicartc_device::write)).umask32(0x0000ffff);
	map(0x0d800000, 0x0dffffff).rw(tag(), FUNC(hikaru_state::aica1ram_r), FUNC(hikaru_state::aica1ram_w));
//  map(0x0e000000, 0x0effffff).rw();    // optional Communication Board
	map(0x10000000, 0x13ffffff).rom().region("^user1", 0);
	map(0x14000000, 0x14ffffff).lrw32(
		NAME([this](offs_t offset) { return m_rombd_eeprom->read_sda(); }),
		NAME([this](offs_t offset, u32 data) {
			m_rombd_eeprom->write_cs(!BIT(data, 2));
			m_rombd_eeprom->write_rst(!BIT(data, 3));
			m_rombd_eeprom->write_scl(BIT(data, 1));
			m_rombd_eeprom->write_sda(BIT(data, 0));
			})
	);
	map(0x18000000, 0x1fffffff).nopr(); // suppress log, boot looking for ROM board 1st in this area
	map(0x20000000, 0x2fffffff).rom().region("^user2", 0);

// bridge mapped RAMs
	map(0x40000000, 0x41ffffff).lrw32(
		NAME([this](offs_t offset) { return space_slave_sh4->read_dword(0x0c000000 + (offset << 2)); }),
		NAME([this](offs_t offset, uint32_t data, uint32_t mem_mask) { space_slave_sh4->write_dword(0x0c000000 + (offset << 2), data, mem_mask); })
	);
	map(0x48000000, 0x483fffff).ram().share("^sharedram"); // slave bridge local RAM
	map(0x70000000, 0x71ffffff).lrw32(
		NAME([this](offs_t offset) { return space_main_sh4->read_dword(0x0c000000 + (offset << 2)); }),
		NAME([this](offs_t offset, uint32_t data, uint32_t mem_mask) { space_main_sh4->write_dword(0x0c000000 + (offset << 2), data, mem_mask); })
	);
//  78000000 master bridge local RAM, not present in Hikaru

	// Eurasia ASIC
	// 0xf2000000-0xf37fffff is mapped by install_eurasia(), PCI host unmaps this area on reset

// PCI

//  Antarctic ASIC 17C3:11DB (315-6083) 3D GPU Command Processor (CP), connected to slave bridge PCI port B (66MHz)
//  BAR0
//  map(0x00000000, 0x000000ff).rw();  // control/status registers, note: not clear how exactly it works as it clashing with boot ROM area
//  BAR1
//  map(0x04000000, 0x043fffff).ram(); // texture bank 0, IC41 Australia ASIC internal
//  map(0x06000000, 0x063fffff).ram(); // texture bank 1, IC42 Australia ASIC internal

//  Eurasia ASIC 17C7:11DB (315-6087) 2D GPU, connected to master bridge PCI port C (33MHz)
//  BAR0
//  map(0xf2000000, 0xf2000023).rw();  // control, interrupts, status registers
//  map(0xf2000080, 0xf20000d3).rw();  // CRTC config
//  map(0xf2000100, 0xf2000103).rw();  // display 0/1 enable
//  map(0xf2000180, 0xf20001bf).rw();  // display 0 layers registers
//  map(0xf2000200, 0xf200023f).rw();  // display 1 layers registers
//  BAR1
//  map(0xf2040000, 0xf204000f).rw();  // blitter/DMA registers
//  BAR2
//  map(0xf2080000, 0xf208000?);       // unused/unknown
//  BAR3
//  map(0xf3000000, 0xf37fffff).ram(); // video RAM (frame buffers and layers bitmaps)
}

uint16_t hikaru_state::prot_ram_r(uint32_t addr)
{
	u16 val = space_6154->read_word(0x0a000000 + (addr & 0x7fff) * 2);
	return swapendian_int16(val);
}

void hikaru_state::localbus_map_5881(address_map& map)
{
	localbus_map(map);
	map(0x0a000000, 0x0a00ffff).ram().share("^protram");
	map(0x0a010000, 0x0a01000f).m(m_crypt, FUNC(sega_315_5881_crypt_device::iomap_le));
}

void hikaru_state::sh4_io_main(address_map& map)
{
	map(0x00, 0x0f).rw(FUNC(hikaru_state::main_io_r), FUNC(hikaru_state::main_io_w));
}
void hikaru_state::sh4_io_slave(address_map& map)
{
	map(0x00, 0x0f).rw(FUNC(hikaru_state::slave_io_r), FUNC(hikaru_state::slave_io_w));
}

void hikaru_state::sh4_map_main(address_map &map)
{
	map(0x00000000, 0x03ffffff).rw(m_315_6154, FUNC(sega_315_6154_device::aperture_r<2>), FUNC(sega_315_6154_device::aperture_w<2>));
	map(0x00000000, 0x001fffff).rom().region("maincpu", 0);
	map(0x04000000, 0x040000ff).rw(m_315_6154, FUNC(sega_315_6154_device::registers_r), FUNC(sega_315_6154_device::registers_w));
	map(0x04000100, 0x07ffffff).nopr(); // suppress log, boot ROM loads 32MB from the 16MB aperture page
	map(0x0c000000, 0x0dffffff).ram().share("main_ram");
	map(0x14000000, 0x17ffffff).rw(m_315_6154, FUNC(sega_315_6154_device::aperture_r<0>), FUNC(sega_315_6154_device::aperture_w<0>));
	map(0x18000000, 0x1bffffff).rw(m_315_6154, FUNC(sega_315_6154_device::aperture_r<1>), FUNC(sega_315_6154_device::aperture_w<1>));
}

void hikaru_state::sh4_map_slave(address_map &map)
{
	map(0x00000000, 0x03ffffff).rw(s_315_6154, FUNC(sega_315_6154_device::aperture_r<2>), FUNC(sega_315_6154_device::aperture_w<2>));
	map(0x00000000, 0x001fffff).rom().region("maincpu", 0);
	map(0x04000000, 0x040000ff).rw(s_315_6154, FUNC(sega_315_6154_device::registers_r), FUNC(sega_315_6154_device::registers_w));
	map(0x0c000000, 0x0dffffff).ram().share("slave_ram");
	map(0x10000000, 0x103fffff).lrw64(
		NAME([this](offs_t offset) { return space_6154->read_qword(0x48000000 + (offset << 3)); }),
		NAME([this](offs_t offset, uint64_t data, uint64_t mem_mask) { space_6154->write_qword(0x48000000 + (offset << 3), data, mem_mask); })
	);
	map(0x14000000, 0x17ffffff).rw(s_315_6154, FUNC(sega_315_6154_device::aperture_r<0>), FUNC(sega_315_6154_device::aperture_w<0>));
	map(0x18000000, 0x1bffffff).rw(s_315_6154, FUNC(sega_315_6154_device::aperture_r<1>), FUNC(sega_315_6154_device::aperture_w<1>));
}


void hikaru_state::hikaru(machine_config &config)
{
	/* basic machine hardware */
	SH7091(config, m_maincpu, CPU_CLOCK);
	m_maincpu->set_md(0, 1);
	m_maincpu->set_md(1, 0);
	m_maincpu->set_md(2, 1);
	m_maincpu->set_md(3, 0);
	m_maincpu->set_md(4, 0);
	m_maincpu->set_md(5, 1);
	m_maincpu->set_md(6, 0);
	m_maincpu->set_md(7, 1);
	m_maincpu->set_md(8, 0);
	m_maincpu->set_sh4_clock(CPU_CLOCK);
	m_maincpu->set_addrmap(AS_PROGRAM, &hikaru_state::sh4_map_main);
	m_maincpu->set_addrmap(AS_IO, &hikaru_state::sh4_io_main);
	m_maincpu->set_irq_acknowledge_callback(FUNC(hikaru_state::ipi_ack<1>));
//  m_maincpu->set_force_no_drc(true);
//  m_maincpu->set_vblank_int("screen", FUNC(hikaru_state::vblank));

	SH7091(config, m_slave, CPU_CLOCK);
	m_slave->set_md(0, 1);
	m_slave->set_md(1, 0);
	m_slave->set_md(2, 1);
	m_slave->set_md(3, 0);
	m_slave->set_md(4, 0);
	m_slave->set_md(5, 1);
	m_slave->set_md(6, 0);
	m_slave->set_md(7, 1);
	m_slave->set_md(8, 0);
	m_slave->set_sh4_clock(CPU_CLOCK);
	m_slave->set_addrmap(AS_PROGRAM, &hikaru_state::sh4_map_slave);
	m_slave->set_addrmap(AS_IO, &hikaru_state::sh4_io_slave);
	m_slave->set_irq_acknowledge_callback(FUNC(hikaru_state::ipi_ack<0>));
//  m_slave->set_force_no_drc(true);

	PCI_ROOT(config, "pci0");
	SEGA315_6154(config, m_315_6154);
	m_315_6154->set_addrmap(sega_315_6154_device::AS_PCI_MEMORY, &hikaru_state::localbus_map);
	m_315_6154->set_mode(sega_315_6154_device::MODE_MASTER);
	m_315_6154->irq1_callback().set_inputline(m_maincpu, SH4_IRL1);
	PCI_ROOT(config, "pci1");
	SEGA315_6154(config, s_315_6154);
	s_315_6154->set_addrmap(sega_315_6154_device::AS_PCI_MEMORY, &hikaru_state::localbus_map);
	s_315_6154->set_mode(sega_315_6154_device::MODE_SLAVE);
	s_315_6154->irq1_callback().set_inputline(m_slave, SH4_IRL1);

	MAPLE_DC(config, "maple", m_maincpu); // TODO: get rid of this, there is no any Maple-host in Hikaru

	MIE(config, m_mie, 16000000, "maple", 0, "jvs");
	m_mie->set_gpio_name<0>("MIE.0");
	m_mie->set_gpio_name<1>("MIE.1");
	m_mie->set_gpio_name<2>("MIE.2");
	m_mie->set_gpio_name<5>("MIE.5");
	m_mie->set_gpio_name<6>("MIE.6");
	MIE_JVS(config, "jvs", 16000000);

	sega_837_13551_device& sega837(SEGA_837_13551(config, "837_13551", "jvs"));
	sega837.set_port_tags("TILT", "P1", "P2", "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7", "OUTPUT");

	EEPROM_93C46_8BIT(config, m_eeprom);
	EEPROM_93C46_8BIT(config, m_mie_eeprom);
	X76F100(config, m_rombd_eeprom);
	NVRAM(config, "nvram", nvram_device::DEFAULT_ALL_0);

	/* video hardware */
	screen_device &screen(SCREEN(config, "screen"));
	screen.set_raw(51894580 / 2, 818, 158, 798, 528, 36, 516); // 31KHz mode
	//screen.set_raw(31996040 / 2, 639, 120, 616, 416, 29, 406); // 24KHz mode
	screen.set_screen_update(FUNC(hikaru_state::screen_update_hikaru));
	screen.screen_vblank().set(FUNC(hikaru_state::vblank_w));

	SPEAKER(config, "speaker", 2).front();

	ARM7(config, m_arm0, ((XTAL(33'868'800) * 2) / 3) / 8);
	m_arm0->set_addrmap(AS_PROGRAM, &hikaru_state::arm0_map);

	AICA(config, m_aica0, (XTAL(33'868'800) * 2) / 3);
	m_aica0->irq().set(FUNC(hikaru_state::arm0_irq));
	m_aica0->main_irq().set(FUNC(hikaru_state::szk_irq));
	m_aica0->set_addrmap(0, &hikaru_state::aica0_map);
	m_aica0->add_route(0, "speaker", 1.0, 0);
	m_aica0->add_route(1, "speaker", 1.0, 1);

	AICARTC(config, "aicartc0", XTAL(32'768));

	ARM7(config, m_arm1, ((XTAL(33'868'800) * 2) / 3) / 8);
	m_arm1->set_addrmap(AS_PROGRAM, &hikaru_state::arm1_map);

	AICA(config, m_aica1, (XTAL(33'868'800) * 2) / 3);
	m_aica1->irq().set(FUNC(hikaru_state::arm1_irq));
	m_aica1->main_irq().set(FUNC(hikaru_state::szk_irq));
	m_aica1->set_addrmap(0, &hikaru_state::aica1_map);
	m_aica1->add_route(0, "speaker", 1.0, 0);
	m_aica1->add_route(1, "speaker", 1.0, 1);

	AICARTC(config, "aicartc1", XTAL(32'768));
}

// Boot ROM settings, two copies of 64 bytes: signature, country (offset 4, 1 = Japan, 2 = USA), ..., CRC.
// If they are not valid the boot ROM uses its defaults, which are the same as here but for USA,
// and refuses to start (error 7) ROM boards which do not have that country enabled in the header (offset 0x3f3).
// Handcrafted, not a dump.
static const uint8_t mie_eeprom_jpn[0x80] =
{
#define HIKARU_SETTINGS_JPN \
	0x17, 0x02, 0x62, 0x19, 0x01, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x00, \
	0x11, 0x11, 0x11, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, \
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x82, 0xd9
	HIKARU_SETTINGS_JPN,
	HIKARU_SETTINGS_JPN
#undef HIKARU_SETTINGS_JPN
};

void hikaru_state::hikaru_jpn(machine_config &config)
{
	hikaru(config);
	m_mie_eeprom->default_data(mie_eeprom_jpn, sizeof(mie_eeprom_jpn));
}

void hikaru_state::hikaru_5881(machine_config& config)
{
	hikaru(config);
	m_315_6154->set_addrmap(sega_315_6154_device::AS_PCI_MEMORY, &hikaru_state::localbus_map_5881);
	s_315_6154->set_addrmap(sega_315_6154_device::AS_PCI_MEMORY, &hikaru_state::localbus_map_5881);

	SEGA315_5881_CRYPT(config, m_crypt);
	m_crypt->set_read_cb(FUNC(hikaru_state::prot_ram_r));
}

void hikaru_state::init_hikaru()
{
	m_maincpu->sh2drc_set_options(SH2DRC_STRICT_VERIFY | SH2DRC_STRICT_PCREL);
	m_maincpu->sh2drc_add_fastram(0x0c000000, 0x0dffffff, false, m_main_ram);
	m_slave->sh2drc_set_options(SH2DRC_STRICT_VERIFY | SH2DRC_STRICT_PCREL);
	m_slave->sh2drc_add_fastram(0x0c000000, 0x0dffffff, false, m_slave_ram);
}


#define ROM_LOAD_BIOS(bios,name,offset,length,hash) \
		ROMX_LOAD(name, offset, length, hash, ROM_BIOS(bios))


#define HIKARU_BIOS \
	ROM_REGION( 0x200000, "maincpu", 0) \
	ROM_SYSTEM_BIOS( 0, "bios0", "epr23400a" ) \
	ROM_LOAD_BIOS( 0, "epr-23400a.ic94",  0x000000, 0x200000, CRC(2aa906a7) SHA1(098c9909b123ed6c338ac874f2ee90e3b2da4c02) ) \
	ROM_SYSTEM_BIOS( 1, "bios1", "epr23400" ) \
	ROM_LOAD_BIOS( 1, "epr-23400.ic94",   0x000000, 0x200000, CRC(3d557104) SHA1(d39879f5a1acbd54ad8ee4fbd412f870c9ff4aa5) ) \
	ROM_SYSTEM_BIOS( 2, "bios2", "epr21904" ) \
	ROM_LOAD_BIOS( 1, "epr-21904.ic94",   0x000000, 0x200000, CRC(d96298b6) SHA1(d10d837bc7d68eb7125c34beffe21a91305627b0) ) \
	ROM_SYSTEM_BIOS( 3, "bios3", "Development / prototype" ) \
	ROM_LOAD_BIOS( 1, "prot_bot.ic94",    0x000000, 0x200000, CRC(7cbf2fb6) SHA1(7384e3c9314add7d61f93c9edd9fb7788d08f423) )
// bios 0 is SAMURAI boot rom 0.96 / 2000/8/10
// bios 1 is SAMURAI boot rom 0.92 / 1999/7/22
// bios 2 is SAMURAI boot rom 0.84 / 1999/07/22
// bios 3 is SAMURAI boot rom 0.74 / 1999/5/01 Development version, have options to change country, SCSI ID, boot into debugger mode (will wait for commands from host via SCSI).

#define HIKARU_EEPROM \
	ROM_REGION( 0x80, "main_eeprom", 0) \
	ROM_LOAD( "93c46.ic115", 0, 0x80, CRC(737dc714) SHA1(852a90319ac2e787b94a4fc769424b79afbaaf9d) ) \
	ROM_REGION( 0x84, "rombd_eeprom", 0) \
	ROM_LOAD( "x76f100.ic85", 0, 0x84, BAD_DUMP CRC(194c6c18) SHA1(6c2de7dae32bef855d9bc556568c3a170f54caa5) )

ROM_START( hikaru )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
ROM_END


ROM_START( airtrix )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "epr-23601a.ic29", 0x0000000, 0x0400000, CRC(cd3ccc05) SHA1(49de32d3588511f37486aff900773453739d706d) )
	ROM_LOAD32_WORD( "epr-23602a.ic30", 0x0000002, 0x0400000, CRC(24f1bca9) SHA1(719dc4e003c1d13fcbb39604c156c89042c47dfd) )
	/* ic31 unpopulated */
	/* ic32 unpopulated */
	/* ic33 unpopulated */
	/* ic34 unpopulated */
	/* ic35 unpopulated */
	/* ic36 unpopulated */

	/* ROM board using 128M TSOP48 mask ROMs */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-23573.ic37" , 0x0000000, 0x1000000, CRC(e22a0734) SHA1(fc06d5972d285d09473874aaeb1efed2d19c8f36) )
	ROM_LOAD32_WORD( "mpr-23577.ic38" , 0x0000002, 0x1000000, CRC(d007680d) SHA1(a795057c40b1851adb0e19e5dfb39e16206215bf) )
	ROM_LOAD32_WORD( "mpr-23574.ic41" , 0x2000000, 0x1000000, CRC(a77034a5) SHA1(e6e8e2f747e7a972144436103741acfd7030fe84) )
	ROM_LOAD32_WORD( "mpr-23578.ic42" , 0x2000002, 0x1000000, CRC(db612dd6) SHA1(e6813a1e16099094d67347027e058be582750ad7) )
	ROM_LOAD32_WORD( "mpr-23575.ic45" , 0x4000000, 0x1000000, CRC(fe660f06) SHA1(73916f67d852df719fd65b1ed0f8b977c0c33390) )
	ROM_LOAD32_WORD( "mpr-23579.ic46" , 0x4000002, 0x1000000, CRC(55e656d2) SHA1(5d0b26807cf915ab0ae5cc3a7c9dd6bec43da7b2) )
	ROM_LOAD32_WORD( "mpr-23576.ic49" , 0x6000000, 0x1000000, CRC(c01e0329) SHA1(df1a3c83f338925d69912af56f675197e14e1793) )
	ROM_LOAD32_WORD( "mpr-23580.ic50" , 0x6000002, 0x1000000, CRC(d260f39c) SHA1(e5cdf399defaaa7dbcee62f7ab64b898c28d8f7d) )
	/* ic53 unpopulated */
	/* ic54 unpopulated */
	/* ic57 unpopulated */
	/* ic58 unpopulated */
	/* ic61 unpopulated */
	/* ic62 unpopulated */
	/* ic65 unpopulated */
	/* ic66 unpopulated */

	// 834-14149   2000     317-0294-COM   Hikaru
	ROM_PARAMETER( ":segam2crypt:key", "291b02c7" )
ROM_END

ROM_START( airtrixo )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE(0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "epr-23601.ic29", 0x0000000, 0x0400000, CRC(e0c642cb) SHA1(f04f8e13cc46d462c79ecebcded7dee9b3500bdc) )
	ROM_LOAD32_WORD( "epr-23602.ic30", 0x0000002, 0x0400000, CRC(fac11d21) SHA1(70b48a7e1ac4268fc09d96d6845c5a5099d4e301) )

	/* ROM board using 128M TSOP48 mask ROMs */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-23573.ic37" , 0x0000000, 0x1000000, CRC(e22a0734) SHA1(fc06d5972d285d09473874aaeb1efed2d19c8f36) )
	ROM_LOAD32_WORD( "mpr-23577.ic38" , 0x0000002, 0x1000000, CRC(d007680d) SHA1(a795057c40b1851adb0e19e5dfb39e16206215bf) )
	ROM_LOAD32_WORD( "mpr-23574.ic41" , 0x2000000, 0x1000000, CRC(a77034a5) SHA1(e6e8e2f747e7a972144436103741acfd7030fe84) )
	ROM_LOAD32_WORD( "mpr-23578.ic42" , 0x2000002, 0x1000000, CRC(db612dd6) SHA1(e6813a1e16099094d67347027e058be582750ad7) )
	ROM_LOAD32_WORD( "mpr-23575.ic45" , 0x4000000, 0x1000000, CRC(fe660f06) SHA1(73916f67d852df719fd65b1ed0f8b977c0c33390) )
	ROM_LOAD32_WORD( "mpr-23579.ic46" , 0x4000002, 0x1000000, CRC(55e656d2) SHA1(5d0b26807cf915ab0ae5cc3a7c9dd6bec43da7b2) )
	ROM_LOAD32_WORD( "mpr-23576.ic49" , 0x6000000, 0x1000000, CRC(c01e0329) SHA1(df1a3c83f338925d69912af56f675197e14e1793) )
	ROM_LOAD32_WORD( "mpr-23580.ic50" , 0x6000002, 0x1000000, CRC(d260f39c) SHA1(e5cdf399defaaa7dbcee62f7ab64b898c28d8f7d) )

	// 834-14149   2000     317-0294-COM   Hikaru
	ROM_PARAMETER( ":segam2crypt:key", "291b02c7" )
ROM_END


ROM_START( pharrier )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD("epr-23565a.ic29", 0x0000000, 0x0400000, CRC(ca9af8a7) SHA1(e7d6badc03ec5833ee89e49dd389ee19b45da29c) )
	ROM_LOAD32_WORD("epr-23566a.ic30", 0x0000002, 0x0400000, CRC(aad0057c) SHA1(c18c0f1797432c74dc21bcd806cb5760916e4936) )
	ROM_LOAD32_WORD("epr-23567.ic31",  0x1000000, 0x0400000, CRC(f0e3dcdc) SHA1(422978a13e39f439da54e43a65dcad1a5b1f2f27) )
	ROM_LOAD32_WORD("epr-23568.ic32",  0x1000002, 0x0400000, CRC(6eee734c) SHA1(0941761b1690ad4eeac0bf682459992c6f38a930) )
	ROM_LOAD32_WORD("epr-23569.ic33",  0x2000000, 0x0400000, CRC(867c7064) SHA1(5cf0d88a1c739ba69b33f1ba3a0e5544331f63f3) )
	ROM_LOAD32_WORD("epr-23570.ic34",  0x2000002, 0x0400000, CRC(556ff58b) SHA1(7eb527aee823d037d1045d850427efa42d5da787) )
	ROM_LOAD32_WORD("epr-23571.ic35",  0x3000000, 0x0400000, CRC(5a75fa92) SHA1(b5e0c8c995ecc954b74d5eb36f3ae2a732a5986b) )
	ROM_LOAD32_WORD("epr-23572.ic36",  0x3000002, 0x0400000, CRC(46054067) SHA1(449800bdc2c40c76aed9bc5e7e8831d8f03ef286) )

	/* ROM board using 128M TSOP48 mask ROMs */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-23549.ic37", 0x0000000, 0x1000000, CRC(ed764200) SHA1(ad840a40347345f72a443f284b1bb0ae2b37f7ac) )
	ROM_LOAD32_WORD( "mpr-23553.ic38", 0x0000002, 0x1000000, CRC(5e70ae78) SHA1(2ae6bdb5aa1434bb60b2b9bca7af12d6476cd35f) )
	ROM_LOAD32_WORD( "mpr-23550.ic41", 0x2000000, 0x1000000, CRC(841b4d3b) SHA1(d442078b6b4926e6e32b911d88a4408d20a8f0df) )
	ROM_LOAD32_WORD( "mpr-23554.ic42", 0x2000002, 0x1000000, CRC(5cce99de) SHA1(c39330e4bcfb4cec8b0b59ab184fad5093188765) )
	ROM_LOAD32_WORD( "mpr-23551.ic45", 0x4000000, 0x1000000, CRC(71f61d04) SHA1(6f24f82ddc5aaf9bbb41b8baddbcb855f1d37a16) )
	ROM_LOAD32_WORD( "mpr-23555.ic46", 0x4000002, 0x1000000, CRC(582e5453) SHA1(cf9fb8b52a169446b98630d67cdce745de917edc) )
	ROM_LOAD32_WORD( "mpr-23552.ic49", 0x6000000, 0x1000000, CRC(32487181) SHA1(a885747428c280f77dd861bf802d953da133ef59) )
	ROM_LOAD32_WORD( "mpr-23556.ic50", 0x6000002, 0x1000000, CRC(45002955) SHA1(85a27c86692ca79fc4e51a64af63a5e970b86cfa) )
	ROM_LOAD32_WORD( "mpr-23557.ic53", 0x8000000, 0x1000000, CRC(c20dff1b) SHA1(d90d3d85f4fddf39c109502c8f9e9f25a7fc43d1) )
	ROM_LOAD32_WORD( "mpr-23561.ic54", 0x8000002, 0x1000000, CRC(01237844) SHA1(7a8c6bfdea1d4db5e9f6850fdf1a03d703df3958) )
	ROM_LOAD32_WORD( "mpr-23558.ic57", 0xa000000, 0x1000000, CRC(e93cc8d7) SHA1(05fc23b8382daaca7ccd1ca80e7c5e93cbf2b6b1) )
	ROM_LOAD32_WORD( "mpr-23562.ic58", 0xa000002, 0x1000000, CRC(85e0816c) SHA1(28106404d1eef4c85dd425d3535a53c5d71e47a0) )
	ROM_LOAD32_WORD( "mpr-23559.ic61", 0xc000000, 0x1000000, CRC(1a7f2ba0) SHA1(e2a20138f21297f5313f5368ef9992da8fa23937) )
	ROM_LOAD32_WORD( "mpr-23563.ic62", 0xc000002, 0x1000000, CRC(e3dc328b) SHA1(d04ccc4025442c98b96f84c1b300671f3687ec6c) )
	ROM_LOAD32_WORD( "mpr-23560.ic65", 0xe000000, 0x1000000, CRC(24bb7072) SHA1(dad5135c89d292e4a1f96bd0ad28be6a17154be0) )
	ROM_LOAD32_WORD( "mpr-23564.ic66", 0xe000002, 0x1000000, CRC(255724b6) SHA1(1b382fad165831de3f2e39352c031146759dfc69) )

	// 834-14144   2001     317-0297-COM   Hikaru
	ROM_PARAMETER( ":segam2crypt:key", "2912c68a" )
ROM_END

ROM_START( swracer )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD("epr-23174.ic29", 0x0000000, 0x0400000, CRC(eae62b46) SHA1(f1458072b002d64bbb7c43c582e3191e8031e19a) )
	ROM_LOAD32_WORD("epr-23175.ic30", 0x0000002, 0x0400000, CRC(b92da060) SHA1(dd9ecbd0977aef7629441ff45f4ad807b2408603) )
	ROM_LOAD32_WORD("epr-23176.ic31", 0x1000000, 0x0400000, CRC(2f2824a7) SHA1(a375719e3cababab5b33d00d8696c7cd62c5af30) )
	ROM_LOAD32_WORD("epr-23177.ic32", 0x1000002, 0x0400000, CRC(7a5e3f0f) SHA1(e8ca00cfaaa9be4f9d269e4d8f6bcbbd7de8f6d6) )
	/* ic33 unpopulated */
	/* ic34 unpopulated */
	/* ic35 unpopulated */
	/* ic36 unpopulated */

	/* ROM board using 64M SOP44 mask ROM */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD("mpr-23086.ic37" ,  0x0000000, 0x0800000, CRC(ef6f20f1) SHA1(11fb66bf71223b4c6650d3adaea21e8709b8d67b))
	ROM_LOAD32_WORD("mpr-23087.ic38" ,  0x0000002, 0x0800000, CRC(54389822) SHA1(6357f0aa77ef0a5a08a751e085fa026d26ba47d1))
	ROM_LOAD32_WORD("mpr-23088.ic39" ,  0x1000000, 0x0800000, CRC(9f1a382e) SHA1(b846c3a091d04e49cc1e731237c9326ccac39a64))
	ROM_LOAD32_WORD("mpr-23089.ic40" ,  0x1000002, 0x0800000, CRC(6aae64fc) SHA1(392b6fba25d20bb41fd72be3a3a9ce95b2374065))
	ROM_LOAD32_WORD("mpr-23090.ic41" ,  0x2000000, 0x0800000, CRC(ba857872) SHA1(c07ff7955d3d07f2a60d9761b4bd692c0a9c9353))
	ROM_LOAD32_WORD("mpr-23091.ic42" ,  0x2000002, 0x0800000, CRC(66a73e27) SHA1(c4e7d190a80499225a78b7f788c2abc7ec4ebdca))
	ROM_LOAD32_WORD("mpr-23092.ic43" ,  0x3000000, 0x0800000, CRC(4f20a0f5) SHA1(0580feba6a6dd01a21d09ec2503ccf77030f8d2a))
	ROM_LOAD32_WORD("mpr-23093.ic44" ,  0x3000002, 0x0800000, CRC(e74d7d64) SHA1(c28e44319bf08aedd9aed625a12834ec76f1e5e0))
	ROM_LOAD32_WORD("mpr-23094.ic45" ,  0x4000000, 0x0800000, CRC(90f04c14) SHA1(b55846ea1edd920fd527e3257b13fea8df1f713f))
	ROM_LOAD32_WORD("mpr-23095.ic46" ,  0x4000002, 0x0800000, CRC(cc67cb5b) SHA1(85e99ec22d1c65139685a94f1ba0c52a0eb33a2e))
	ROM_LOAD32_WORD("mpr-23096.ic47" ,  0x5000000, 0x0800000, CRC(799ab79e) SHA1(c0ac85ad7f4cf46ff162f1ec2e85a3f22817de5e))
	ROM_LOAD32_WORD("mpr-23097.ic48" ,  0x5000002, 0x0800000, CRC(f68439de) SHA1(475d0f22e78e3c86431b742e37cbfd764ca8acee))
	ROM_LOAD32_WORD("mpr-23098.ic49" ,  0x6000000, 0x0800000, CRC(a1e2009c) SHA1(c6a600d47fd2a96d28c637631862150e6f303c3d))
	ROM_LOAD32_WORD("mpr-23099.ic50" ,  0x6000002, 0x0800000, CRC(ce36f642) SHA1(6cb2e69095efc7969255ebc637e2597c56442751))
	ROM_LOAD32_WORD("mpr-23100.ic51" ,  0x7000000, 0x0800000, CRC(0f966653) SHA1(1544af662188ea734e0a2e559e05e5f782fb292d))
	ROM_LOAD32_WORD("mpr-23101.ic52" ,  0x7000002, 0x0800000, CRC(2640fbaa) SHA1(59e9bd143734c71968beb9953122680d3350e69c))
	ROM_LOAD32_WORD("mpr-23102.ic53s" , 0x8000000, 0x0800000, CRC(080c5bcb) SHA1(0cf54348420ae9866edd64422cb82464990f1f2f))
	ROM_LOAD32_WORD("mpr-23103.ic54s" , 0x8000002, 0x0800000, CRC(19c7758f) SHA1(fed7f45dd91e1cb6bba7d8e80ed17dca27d92e43))
	ROM_LOAD32_WORD("mpr-23104.ic55s" , 0x9000000, 0x0800000, CRC(4ca74216) SHA1(0e65971359ba0e2b4fc032a26d1c10d8efadc205))
	ROM_LOAD32_WORD("mpr-23105.ic56s" , 0x9000002, 0x0800000, CRC(e2dd35ba) SHA1(2213e3195a49532a177086de8134ce8b753fc7ce))
	ROM_LOAD32_WORD("mpr-23106.ic57s" , 0xa000000, 0x0800000, CRC(dd325515) SHA1(8144e1a87f7d72a18791d1d452123a91cfb354dd))
	ROM_LOAD32_WORD("mpr-23107.ic58s" , 0xa000002, 0x0800000, CRC(a527a22a) SHA1(54c105b21797c9b0a2a6b2c7091de726c49a55e8))
	ROM_LOAD32_WORD("mpr-23108.ic59s" , 0xb000000, 0x0800000, CRC(47817d9a) SHA1(d2c6f1b2e800448eaf694d550733bba2280b6746))
	ROM_LOAD32_WORD("mpr-23109.ic60s" , 0xb000002, 0x0800000, CRC(8c61dec4) SHA1(25a1a5b236b3aed013fc94bd9695906ae5d7f305))
	ROM_LOAD32_WORD("mpr-23110.ic61s" , 0xc000000, 0x0800000, CRC(4ddae9f1) SHA1(d1c5e3f18932af806f166779cf14909ab17d052c))
	ROM_LOAD32_WORD("mpr-23111.ic62s" , 0xc000002, 0x0800000, CRC(c404cb1c) SHA1(e14855ec8a5a5ba243a2339c571928fdcc187157))
	ROM_LOAD32_WORD("mpr-23112.ic63s" , 0xd000000, 0x0800000, CRC(d001fe59) SHA1(ab395d2933b5d691259221168dfaa063cf9a4d1c))
	ROM_LOAD32_WORD("mpr-23113.ic64s" , 0xd000002, 0x0800000, CRC(f241cfd5) SHA1(5b85e8b50559becff7a76565c95487825bbd9351))
	ROM_LOAD32_WORD("mpr-23114.ic65s" , 0xe000000, 0x0800000, CRC(80049d7c) SHA1(56aab53e9317b1b5d10bd2af78fd83e7422d8939))
	ROM_LOAD32_WORD("mpr-23115.ic66s" , 0xe000002, 0x0800000, CRC(4fc540fe) SHA1(df580421d856566e067c2b319c8ac4671629682f))
	ROM_LOAD32_WORD("mpr-23116.ic67s" , 0xf000000, 0x0800000, CRC(9f567fce) SHA1(c35bcf968f139557e50ceafa9c6bad4deb87154f))
	ROM_LOAD32_WORD("mpr-23117.ic68s" , 0xf000002, 0x0800000, CRC(9d4d3529) SHA1(66008445629681ebf2f26b3f181d8524a8576d2f))

	// 834-14002   2001     317-0277-COM   Hikaru
	ROM_PARAMETER( ":segam2crypt:key", "2903dad5" )
ROM_END

ROM_START( braveff )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "epr-21994.ic29", 0x0000000, 0x200000, CRC(31b0a754) SHA1(b49c998a15fbc790b780ed6665a56681d4edd369) )
	ROM_LOAD32_WORD( "epr-21995.ic30", 0x0000002, 0x200000, CRC(bcccb56b) SHA1(6e7a69934e5b47495ae8e90c57759573bc519d24) )
	ROM_LOAD32_WORD( "epr-21996.ic31", 0x1000000, 0x200000, CRC(a8f88e17) SHA1(dbbd2a73335c740bcf2ff9680c575841af29b340) )
	ROM_LOAD32_WORD( "epr-21997.ic32", 0x1000002, 0x200000, CRC(36641a7f) SHA1(37931bde1ddebef61fa6d8caca3cb67328fd0b90) )
	ROM_LOAD32_WORD( "epr-21998.ic33", 0x2000000, 0x200000, CRC(bd1df696) SHA1(fd937894763fab5cb50f33c40f8047e0d3adc93b) )
	ROM_LOAD32_WORD( "epr-21999.ic34", 0x2000002, 0x200000, CRC(9425eee0) SHA1(0f6a23163022bbd7ec54dd638094f3e317a87919) )
	/* ic35 unpopulated */
	/* ic36 unpopulated */

	/* ROM board using 64M SOP44 mask ROM */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-22000.ic37",  0x0000000, 0x800000, CRC(53d641d6) SHA1(f47d7c77d0e36c4ec3b7171fd7a017f9f58ca5a0) )
	ROM_LOAD32_WORD( "mpr-22001.ic38",  0x0000002, 0x800000, CRC(234bc48f) SHA1(177c46884de0ba4bac1f9b778f99c905410a9345) )
	ROM_LOAD32_WORD( "mpr-22002.ic39",  0x1000000, 0x800000, CRC(d8f3aa9e) SHA1(f73208034fdd51fed086e912cb8580d2270122b6) )
	ROM_LOAD32_WORD( "mpr-22003.ic40",  0x1000002, 0x800000, CRC(2560fe98) SHA1(9bb5ffb6212ec6aa3f92e437eb424141f3b15e43) )
	ROM_LOAD32_WORD( "mpr-22004.ic41",  0x2000000, 0x800000, CRC(4e24d71d) SHA1(503344dd8cdd8e65ec7c801b0efae83b3f1f9ae2) )
	ROM_LOAD32_WORD( "mpr-22005.ic42",  0x2000002, 0x800000, CRC(2b96c97f) SHA1(707070c85f4b044236694daa13970c241b242d4d) )
	ROM_LOAD32_WORD( "mpr-22006.ic43",  0x3000000, 0x800000, CRC(f793a3ba) SHA1(80acd1d4f71cafd7328ff9b9ce30e5169b8f4f8c) )
	ROM_LOAD32_WORD( "mpr-22007.ic44",  0x3000002, 0x800000, CRC(62616e31) SHA1(dbe0d4b8fc085ed97884c105fd527af5cd8fbe79) )
	ROM_LOAD32_WORD( "mpr-22008.ic45",  0x4000000, 0x800000, CRC(e6905de8) SHA1(6bb4e43b1394788add15f0b78ccd5ab14f86516c) )
	ROM_LOAD32_WORD( "mpr-22009.ic46",  0x4000002, 0x800000, CRC(c37dfa5c) SHA1(5a3a5f2eb5a13831e36ca215147ec3c9740c50fc) )
	ROM_LOAD32_WORD( "mpr-22010.ic47",  0x5000000, 0x800000, CRC(b570b46c) SHA1(6e512fd1a2c8835f6aee307865b42d57ddf90ef5) )
	ROM_LOAD32_WORD( "mpr-22011.ic48",  0x5000002, 0x800000, CRC(d1f5fb58) SHA1(08a1282e00bda52d8d938225c65f67d22abfea05) )
	ROM_LOAD32_WORD( "mpr-22012.ic49",  0x6000000, 0x800000, CRC(3ab79029) SHA1(d4708446ba700d5f7c89827c80177ad2d1c0b222) )
	ROM_LOAD32_WORD( "mpr-22013.ic50",  0x6000002, 0x800000, CRC(42d8d00b) SHA1(ddce3c95258d8cf51792f2115f89ca658ffe97b6) )
	ROM_LOAD32_WORD( "mpr-22014.ic51",  0x7000000, 0x800000, CRC(0f49c00f) SHA1(877c654268edc9526ae3e21e21e3ecca706f300b) )
	ROM_LOAD32_WORD( "mpr-22015.ic52",  0x7000002, 0x800000, CRC(d3696e61) SHA1(247161c99c7061b8f391543af1812764a82399cb) )
	ROM_LOAD32_WORD( "mpr-22016.ic53s", 0x8000000, 0x800000, CRC(c1015e00) SHA1(f2ce2009d4f4f0f3cbfcce7a36fab2c54e738b07) )
	ROM_LOAD32_WORD( "mpr-22017.ic54s", 0x8000002, 0x800000, CRC(222a7cb0) SHA1(9f98ae3f13f85fae4596b671ea508b07c2116ab6) )
	ROM_LOAD32_WORD( "mpr-22018.ic55s", 0x9000000, 0x800000, CRC(f160e115) SHA1(ecf7f9f58fce6bff220568972ba7763537c9d7d7) )
	ROM_LOAD32_WORD( "mpr-22019.ic56s", 0x9000002, 0x800000, CRC(468b2f10) SHA1(f3fc0af7d4dd3f30ba84e684f3d9c217730564bb) )
	ROM_LOAD32_WORD( "mpr-22020.ic57s", 0xa000000, 0x800000, CRC(0c018d8a) SHA1(0447d7ad64061cca4c1231733e660ba51de5a216) )
	ROM_LOAD32_WORD( "mpr-22021.ic58s", 0xa000002, 0x800000, CRC(43b08604) SHA1(681142d8b95b2f9664d70b23262a64938774d4e3) )
	ROM_LOAD32_WORD( "mpr-22022.ic59s", 0xb000000, 0x800000, CRC(abd3d888) SHA1(9654c3a38feab46b4983a602831fb29cccdd0526) )
	ROM_LOAD32_WORD( "mpr-22023.ic60s", 0xb000002, 0x800000, CRC(07f00869) SHA1(92282d09d72d3e65a91128e06bb0d4426bb90be5) )

	ROM_PARAMETER( ":segam2crypt:key", "-1" ) // 315-5881 not populated
ROM_END

ROM_START( sgnascar )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "epr-23485a.ic35", 0x000000, 0x400000, CRC(1072f531) SHA1(ca07a8bfb7247e4aec57e18cb091d24dcef666c1) )
	ROM_LOAD32_WORD( "epr-23486a.ic36", 0x000002, 0x400000, CRC(02d4aab6) SHA1(b1b0e07dc71dc124177e27dfd8b459444e8ae4d3) )

	/* ROM board using 128M TSOP48 mask ROMs */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-23469.ic19", 0x0000000, 0x1000000, CRC(89cbad8d) SHA1(e4f103b96a3a842a90182172ddcf3bc5dfe6cca8) )
	ROM_LOAD32_WORD( "mpr-23473.ic20", 0x0000002, 0x1000000, CRC(977b87d6) SHA1(079eeebc6f9c60d0a016a46386bbe846d8a354da) )
	ROM_LOAD32_WORD( "mpr-23470.ic21", 0x2000000, 0x1000000, CRC(faf4940f) SHA1(72fee9ea5b78da260ed99ebe80ca6300f62cdbd7) )
	ROM_LOAD32_WORD( "mpr-23474.ic22", 0x2000002, 0x1000000, CRC(faf69ac5) SHA1(875c748151bf0e9cd73d86384665414b2f7b6f5a) )
	ROM_LOAD32_WORD( "mpr-23471.ic23", 0x4000000, 0x1000000, CRC(a3aad8ac) SHA1(afc8f3d1546e50afab4f540d59c87fe27cfb2cdd) )
	ROM_LOAD32_WORD( "mpr-23475.ic24", 0x4000002, 0x1000000, CRC(5f51597c) SHA1(02c0a5d463714082b7ebb2bec4d0f88aff186f82) )
	ROM_LOAD32_WORD( "mpr-23472.ic25", 0x6000000, 0x1000000, CRC(2495f678) SHA1(94b3160aabaea0596855c38ab1b63b16b20f2bae) )
	ROM_LOAD32_WORD( "mpr-23476.ic26", 0x6000002, 0x1000000, CRC(927cf31c) SHA1(7cab22a4113d92080a52e1d235bf075ce95f985f) )
	ROM_LOAD32_WORD( "mpr-23477.ic27", 0x8000000, 0x1000000, CRC(b4b7c477) SHA1(bcbfe081d509f0b87c6685b9b6617ae146987fe7) )
	ROM_LOAD32_WORD( "mpr-23481.ic28", 0x8000002, 0x1000000, CRC(27b8eb7d) SHA1(087b1ed13a3e2a0dbda82c454243214784429d24) )
	ROM_LOAD32_WORD( "mpr-23478.ic29", 0xa000000, 0x1000000, CRC(1fac431c) SHA1(2e3903c8cfd55d414555a1d23ba3a97c335991b3) )
	ROM_LOAD32_WORD( "mpr-23482.ic30", 0xa000002, 0x1000000, CRC(2e9a0420) SHA1(376d5f0b8274d741a702dc08da50ea5679991740) )
	ROM_LOAD32_WORD( "mpr-23479.ic31", 0xc000000, 0x1000000, CRC(9704e393) SHA1(0cb1403f4a268def3ce88db42e55d89ca913e2a0) )
	ROM_LOAD32_WORD( "mpr-23483.ic32", 0xc000002, 0x1000000, CRC(c37adebe) SHA1(e84f6d2cc364c743f7f3b73d8c8d0271952bb093) )
	ROM_LOAD32_WORD( "mpr-23480.ic33", 0xe000000, 0x1000000, CRC(f517b8b3) SHA1(c04740adb612473c4c9f8186e7e93d2f73d1bb1a) )
	ROM_LOAD32_WORD( "mpr-23484.ic34", 0xe000002, 0x1000000, CRC(2ebe1aa1) SHA1(16b39f7422da1a334dde27169c2949e1d95bddb3) )

	// 834-14125 317-0283-COM Actel A54SX32
	// ID 0x4252
	ROM_PARAMETER( ":rom_board:key", "56dedf33" )
ROM_END

ROM_START( sgnascaro )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "epr-23485.ic35", 0x000000, 0x400000, CRC(13b44fbf) SHA1(73416fa7b671ec5c96f0b084a427ff701bf6c399) )
	ROM_LOAD32_WORD( "epr-23486.ic36", 0x000002, 0x400000, CRC(ac3acd19) SHA1(1ec96be0bfceb2f1f808d78b07425d32056fbde0) )

	/* ROM board using 128M TSOP48 mask ROMs */
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-23469.ic19", 0x0000000, 0x1000000, CRC(89cbad8d) SHA1(e4f103b96a3a842a90182172ddcf3bc5dfe6cca8) )
	ROM_LOAD32_WORD( "mpr-23473.ic20", 0x0000002, 0x1000000, CRC(977b87d6) SHA1(079eeebc6f9c60d0a016a46386bbe846d8a354da) )
	ROM_LOAD32_WORD( "mpr-23470.ic21", 0x2000000, 0x1000000, CRC(faf4940f) SHA1(72fee9ea5b78da260ed99ebe80ca6300f62cdbd7) )
	ROM_LOAD32_WORD( "mpr-23474.ic22", 0x2000002, 0x1000000, CRC(faf69ac5) SHA1(875c748151bf0e9cd73d86384665414b2f7b6f5a) )
	ROM_LOAD32_WORD( "mpr-23471.ic23", 0x4000000, 0x1000000, CRC(a3aad8ac) SHA1(afc8f3d1546e50afab4f540d59c87fe27cfb2cdd) )
	ROM_LOAD32_WORD( "mpr-23475.ic24", 0x4000002, 0x1000000, CRC(5f51597c) SHA1(02c0a5d463714082b7ebb2bec4d0f88aff186f82) )
	ROM_LOAD32_WORD( "mpr-23472.ic25", 0x6000000, 0x1000000, CRC(2495f678) SHA1(94b3160aabaea0596855c38ab1b63b16b20f2bae) )
	ROM_LOAD32_WORD( "mpr-23476.ic26", 0x6000002, 0x1000000, CRC(927cf31c) SHA1(7cab22a4113d92080a52e1d235bf075ce95f985f) )
	ROM_LOAD32_WORD( "mpr-23477.ic27", 0x8000000, 0x1000000, CRC(b4b7c477) SHA1(bcbfe081d509f0b87c6685b9b6617ae146987fe7) )
	ROM_LOAD32_WORD( "mpr-23481.ic28", 0x8000002, 0x1000000, CRC(27b8eb7d) SHA1(087b1ed13a3e2a0dbda82c454243214784429d24) )
	ROM_LOAD32_WORD( "mpr-23478.ic29", 0xa000000, 0x1000000, CRC(1fac431c) SHA1(2e3903c8cfd55d414555a1d23ba3a97c335991b3) )
	ROM_LOAD32_WORD( "mpr-23482.ic30", 0xa000002, 0x1000000, CRC(2e9a0420) SHA1(376d5f0b8274d741a702dc08da50ea5679991740) )
	ROM_LOAD32_WORD( "mpr-23479.ic31", 0xc000000, 0x1000000, CRC(9704e393) SHA1(0cb1403f4a268def3ce88db42e55d89ca913e2a0) )
	ROM_LOAD32_WORD( "mpr-23483.ic32", 0xc000002, 0x1000000, CRC(c37adebe) SHA1(e84f6d2cc364c743f7f3b73d8c8d0271952bb093) )
	ROM_LOAD32_WORD( "mpr-23480.ic33", 0xe000000, 0x1000000, CRC(f517b8b3) SHA1(c04740adb612473c4c9f8186e7e93d2f73d1bb1a) )
	ROM_LOAD32_WORD( "mpr-23484.ic34", 0xe000002, 0x1000000, CRC(2ebe1aa1) SHA1(16b39f7422da1a334dde27169c2949e1d95bddb3) )

	// 834-14125 317-0283-COM Actel A54SX32
	// ID 0x4252
	ROM_PARAMETER( ":rom_board:key", "56dedf33" )
ROM_END

// known to exists
// factory release v7.5: Rev C ic29/30 and no rev ic31/32
// v7.6 update: Rev D ic29/30 and ??? ic31/32

// ROM board: 834-14247, main board: 833-14246-01 VOF
ROM_START( von4 )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "epr-23766e.ic29", 0x0000000, 0x0400000, CRC(188e93bc) SHA1(87488bb15e0ecc7d9d38ca151c2579bf4ca6bf4b) )
	ROM_LOAD32_WORD( "epr-23767e.ic30", 0x0000002, 0x0400000, CRC(d39e7ff1) SHA1(1081d607a955e28abe5d2e1185bad85cc5cf09dd) )
	ROM_LOAD32_WORD( "epr-23768a.ic31", 0x1000000, 0x0400000, CRC(2e1b3812) SHA1(6217763295a9ee0268033074639a9cd9bd0d0eaa) )
	ROM_LOAD32_WORD( "epr-23769a.ic32", 0x1000002, 0x0400000, CRC(34e95687) SHA1(ba7749165e177c2aa4cfc8f6b4221e6f3e84a9de) )

	// ROM board using 128M TSOP48 mask ROMs
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)
	ROM_LOAD32_WORD( "mpr-23750.ic37", 0x0000000, 0x1000000, CRC(2e40b246) SHA1(3393626787c5481d69cb4973662b28df49f96e25) )
	ROM_LOAD32_WORD( "mpr-23751.ic38", 0x0000002, 0x1000000, CRC(f345e8b3) SHA1(b5992a12586caef5db9ac3e4cbcf3a5eb0fcee7e) )
	ROM_LOAD32_WORD( "mpr-23752.ic41", 0x2000000, 0x1000000, CRC(2b8c33e1) SHA1(5616b28edf6ced64468b160dbf29bc6ea21b7e5d) )
	ROM_LOAD32_WORD( "mpr-23753.ic42", 0x2000002, 0x1000000, CRC(9e928f82) SHA1(05f667d61bbc6c06c2a44073c7c46e67cd361f5c) )
	ROM_LOAD32_WORD( "mpr-23754.ic45", 0x4000000, 0x1000000, CRC(a7129d77) SHA1(50a6386a67097e8b9227f057b2e14097f96f548c) )
	ROM_LOAD32_WORD( "mpr-23755.ic46", 0x4000002, 0x1000000, CRC(fbfc0470) SHA1(7293b95f19a10cb008763f10b8901c1d4a9454bf) )
	ROM_LOAD32_WORD( "mpr-23756.ic49", 0x6000000, 0x1000000, CRC(c5e9abb1) SHA1(385f966ec1d17fa5fb2cb5c68aa22e38db279008) )
	ROM_LOAD32_WORD( "mpr-23757.ic50", 0x6000002, 0x1000000, CRC(c8f1316e) SHA1(4d5eed238d4ac242e05d8beac4fd8391ccfbae17) )
	ROM_LOAD32_WORD( "mpr-23758.ic53", 0x8000000, 0x1000000, CRC(054e408a) SHA1(da394e8a58e4676dc2b8869a0a48964f80455323) )
	ROM_LOAD32_WORD( "mpr-23759.ic54", 0x8000002, 0x1000000, CRC(e49c6ed7) SHA1(8435ff9f7aee9a6f64f036587b6c5787e911c0ea) )
	ROM_LOAD32_WORD( "mpr-23760.ic57", 0xa000000, 0x1000000, CRC(261c24d0) SHA1(5d49273e48c6e65888cd883441d56234c1cdbe55) )
	ROM_LOAD32_WORD( "mpr-23761.ic58", 0xa000002, 0x1000000, CRC(be3681fa) SHA1(9ae095b09de8f249f9104089788a91c15ea59a4e) )
	ROM_LOAD32_WORD( "mpr-23762.ic61", 0xc000000, 0x1000000, CRC(d3aa6caf) SHA1(275adfe5a18bfd53b7e3a108f8cd2728ece9b32d) )
	ROM_LOAD32_WORD( "mpr-23763.ic62", 0xc000002, 0x1000000, CRC(648aecb0) SHA1(09e3e6cb83599b7b3918d7016f77b304dc07106e) )
	ROM_LOAD32_WORD( "mpr-23764.ic65", 0xe000000, 0x1000000, CRC(0aa472aa) SHA1(e56b62a80703a6b742f5dd4d85bb8d004e80e30a) )
	ROM_LOAD32_WORD( "mpr-23765.ic66", 0xe000002, 0x1000000, CRC(d904250f) SHA1(d428484c11862c9829e4fe700fe806d64fae5845) )

	ROM_PARAMETER( ":segam2crypt:key", "-1" )  // 315-5881 not populated
ROM_END

// HIKARU CHECK ROM BD, 837-13766
// Development ROM board type, looks same as Type 2/837-13403/171-7640B but have ZIF sockets instead of Mask ROMs and socketed 315-5881 chip.
ROM_START( hikcheck )
	HIKARU_BIOS
	HIKARU_EEPROM

	ROM_REGION32_LE( 0x4000000, "user1", 0)
	// Flash ROM module, label:
	// SEGA HIKARU
	// Manufacturer Test Use Program (Japanese)
	// 2000/5/19 IC 29 3199
	ROM_LOAD32_WORD("romc0.ic29", 0x0000000, 0x0400000, CRC(cb2b5b6c) SHA1(390807bc3a2c4832577abaf470eaa85168d68e51) )
	// Flash ROM module, label:
	// SEGA HIKARU
	// Manufacturer Test Use Program (Japanese)
	// 2000/5/19 IC 30 C750
	ROM_LOAD32_WORD("romc1.ic30", 0x0000002, 0x0400000, CRC(891c6b2b) SHA1(7cb2e40525dfb7c421c45fdd20f27f4e84ab0977) )
	// ic31 unpopulated
	// ic32 unpopulated
	// ic33 unpopulated
	// ic34 unpopulated
	// ic35 socket connected to "RTC BD HIKARU ROM IC35" PCB with M48T35Y Timekeeper
	ROM_LOAD32_WORD("m48t35y.ic35", 0x1800000, 0x0008000, CRC(1c25150c) SHA1(5ca4fee1515ade91677fe2c8ad7a4d5bc70a9958) )
	// ic36 unpopulated

	// SOP44 sockets, no ROMs populated
	ROM_REGION32_LE( 0x10000000, "user2", ROMREGION_ERASE00)

	// 315-5881 populated, have no 317-xxxx stamp, key is unknown.
	ROM_PARAMETER( ":segam2crypt:key", "-1" )
ROM_END

} // anonymous namespace


GAME( 2000, hikaru,    0,        hikaru,      hikaru, hikaru_state, init_hikaru, ROT0, "Sega",                    "Hikaru BIOS", MACHINE_NO_SOUND|MACHINE_NOT_WORKING|MACHINE_IS_BIOS_ROOT )
GAME( 1999, braveff,   hikaru,   hikaru,      hikaru, hikaru_state, init_hikaru, ROT0, "Sega",                    "Brave Firefighters", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, airtrix,   hikaru,   hikaru_5881, hikaru, hikaru_state, init_hikaru, ROT0, "Sega / Hitmaker",         "Air Trix (Rev A)", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, airtrixo,  airtrix,  hikaru_5881, hikaru, hikaru_state, init_hikaru, ROT0, "Sega / Hitmaker",         "Air Trix (original)", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, hikcheck,  hikaru,   hikaru_5881, hikaru, hikaru_state, init_hikaru, ROT0, "Sega",                    "Hikaru Check ROM Board", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, sgnascar,  hikaru,   hikaru_jpn,  sgnascar, hikaru_state, init_hikaru, ROT0, "Sega / Electronic Arts",  "NASCAR Arcade (Rev A)", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, sgnascaro, sgnascar, hikaru,      sgnascar, hikaru_state, init_hikaru, ROT0, "Sega / Electronic Arts",  "NASCAR Arcade (original)", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, pharrier,  hikaru,   hikaru_5881, hikaru, hikaru_state, init_hikaru, ROT0, "Sega / Amusement Vision", "Planet Harriers (Rev A)", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2000, swracer,   hikaru,   hikaru_5881, hikaru, hikaru_state, init_hikaru, ROT0, "Sega / Lucas Arts",       "Star Wars: Racer Arcade", MACHINE_NO_SOUND|MACHINE_NOT_WORKING )
GAME( 2001, von4,      hikaru,   hikaru,      hikaru, hikaru_state, init_hikaru, ROT0, "Sega / Hitmaker",         "Cyber Troopers Virtual-On 4: Force (Rev E)", MACHINE_NO_SOUND|MACHINE_NOT_WORKING ) // game version may be switched to 7.5, 7.6 or 7.7 via password in game test mode
