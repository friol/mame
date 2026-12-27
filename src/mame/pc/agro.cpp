// license:BSD-3-Clause
// copyright-holders:
/**************************************************************************************************

Agro's ~~Good~~ Fantastic Video Game
(where Good is strikethrough)

Redemption machine, single button.

DOS 6.21 on El Torito CD

- PCChips/Hsin Tech M590 motherboard;
- SiS5591 + SiS5595;
- SiS 3D Pro on-board (SiS6326 equivalent);
- SoundPro HT1869 on-board, CMI8330A/C3D equivalent (ISA PnP);
- ITE IT8770F Super I/O, seems a minor undocumented upgrade from IT8661F (cfr. BIOS at $ffe90);
- Unspecified RAM size, 384MB is the max;
- 3x PCI + 2x ISA card slots;
- Winbond W83194R-17 PLL;

Has no config.sys, autoexec.bat just has a BOOT.EXE inside, which should eventually call GAME.EXE
over the same boot partition.

The game doesn't touch the on-board video or sound at all, everything goes through a custom card with a
Xilinx FPGA (PCI32.BIN is the bitstream, length count compatible with a XC3042, cfr. ice/calchase.cpp).
BOOT.EXE uploads the bitstream, shows LOGO.PCI then executes GAME.EXE.
Neither uses PCI configuration cycles: the card is expected at physical address $0200'0000 (16MB window),
so the system must have 32MB of RAM at most.

TODO:
- Boots from CD and it's playable, but CMOS needs to be configured on first boot. In SETUP load the optimal
  defaults, then set Sec Master to CDROM (Standard CMOS) and 1st Boot Device to CDROM (Advanced CMOS);
- Operator settings are kept in CMOS ($1c-$25 and $34-$39) and have no defaults: with a cleared CMOS a credit
  costs 0 coins, so the title screen is never shown. Configure them in the test menu;
- Game saves jackpot at CMOS $39 without updating the BIOS extended checksum ($3e-$3f, covers $37 onwards), next
  boot then stops at "CMOS Checksum Bad". Verify if it happens on real HW, may use a different BIOS revision;
- BIOS crashes when leaving SETUP with save, needs a manual reset (cfr. sis5595.cpp);
- ITE IT8770F is hooked up as IT8661F, on-board sound is missing;
- Card: verify pixel clock, sync timings, color DAC and actual VRAM size;
- Card: verify protection equations, only the bits checked by the game are known;
- Card: identify output bit 3;

**************************************************************************************************/

#include "emu.h"

#include "bus/isa/isa_cards.h"
#include "bus/pci/sis6326.h"
#include "bus/rs232/hlemouse.h"
#include "bus/rs232/null_modem.h"
#include "bus/rs232/rs232.h"
#include "bus/rs232/terminal.h"
#include "cpu/i386/i386.h"
#include "machine/intelfsh.h"
#include "machine/it8671f.h"
#include "machine/pci.h"
#include "machine/sis5513_ide.h"
#include "machine/sis5591_host.h"
#include "machine/sis5595.h"
#include "machine/sis7001_usb.h"
#include "machine/ticket.h"
#include "sound/dac.h"

#include "screen.h"
#include "speaker.h"

#define LOG_CONFIG      (1U << 1)
#define LOG_PROT        (1U << 2)

#define VERBOSE (LOG_GENERAL)
//#define LOG_OUTPUT_FUNC osd_printf_info

#include "logmacro.h"

#define LOGCONFIG(...)  LOGMASKED(LOG_CONFIG, __VA_ARGS__)
#define LOGPROT(...)    LOGMASKED(LOG_PROT, __VA_ARGS__)


class agro_card_device : public pci_device
{
public:
	agro_card_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

protected:
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual ioport_constructor device_input_ports() const override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void config_map(address_map &map) override ATTR_COLD;
	virtual void map_extra(uint64_t memory_window_start, uint64_t memory_window_end, uint64_t memory_offset, address_space *memory_space,
						   uint64_t io_window_start, uint64_t io_window_end, uint64_t io_offset, address_space *io_space) override;

private:
	required_device<screen_device> m_screen;
	required_device<dac_word_interface> m_dac;
	required_device<ticket_dispenser_device> m_ticket;
	memory_share_creator<uint32_t> m_vram;
	required_ioport m_inputs;
	output_finder<> m_lamp;
	output_finder<> m_unk_out;

	uint64_t m_config_shift;
	uint32_t m_config_clocks;
	uint32_t m_config_length;
	uint8_t m_config_latch;
	uint8_t m_prot_latch;

	void card_map(address_map &map) ATTR_COLD;

	uint32_t screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

	void config_w(uint8_t data);
	void output_w(uint16_t data);
	void prot_w(uint16_t data);
	uint16_t prot_r();
	uint16_t status_r();
	uint16_t inputs_r();
};

DEFINE_DEVICE_TYPE(AGRO_CARD, agro_card_device, "agro_card", "Agro's Fantastic Video Game custom card")

agro_card_device::agro_card_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: pci_device(mconfig, AGRO_CARD, tag, owner, clock)
	, m_screen(*this, "screen")
	, m_dac(*this, "dac")
	, m_ticket(*this, "ticket")
	, m_vram(*this, "vram", 0x40000, ENDIANNESS_LITTLE)
	, m_inputs(*this, "INPUTS")
	, m_lamp(*this, "lamp0")
	, m_unk_out(*this, "unk_out3")
{
}

// doesn't answer to PCI configuration cycles, address is hardwired
void agro_card_device::config_map(address_map &map)
{
}

void agro_card_device::map_extra(uint64_t memory_window_start, uint64_t memory_window_end, uint64_t memory_offset, address_space *memory_space,
								 uint64_t io_window_start, uint64_t io_window_end, uint64_t io_offset, address_space *io_space)
{
	memory_space->install_device(0x02000000, 0x02ffffff, *this, &agro_card_device::card_map);
}

void agro_card_device::card_map(address_map &map)
{
	map(0x800000, 0x800000).w(FUNC(agro_card_device::config_w));
	map(0x800020, 0x800021).w(FUNC(agro_card_device::output_w));
	map(0x800040, 0x800041).w(m_dac, FUNC(dac_word_interface::data_w));
	map(0x800044, 0x800047).nopw(); // dummy accesses, used as delay during bitstream upload
	map(0x800070, 0x800071).w(FUNC(agro_card_device::prot_w));
	map(0x800080, 0x800081).r(FUNC(agro_card_device::status_r));
	map(0x8000b0, 0x8000b1).r(FUNC(agro_card_device::prot_r));
	map(0x8000c0, 0x8000c1).r(FUNC(agro_card_device::inputs_r));
	map(0xa00000, 0xa3ffff).lrw32(
		NAME([this] (offs_t offset) { return m_vram[offset]; }),
		NAME([this] (offs_t offset, uint32_t data, uint32_t mem_mask) { COMBINE_DATA(&m_vram[offset]); }));
}

static INPUT_PORTS_START( agro_card )
	PORT_START("INPUTS")
	PORT_BIT( 0x0001, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_NAME("Swat / Service Select")
	PORT_BIT( 0x0002, IP_ACTIVE_LOW, IPT_COIN1 )
	PORT_BIT( 0x0004, IP_ACTIVE_LOW, IPT_SERVICE1 )
	PORT_BIT( 0x0008, IP_ACTIVE_LOW, IPT_COIN2 )
	PORT_BIT( 0x0010, IP_ACTIVE_LOW, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("ticket", FUNC(ticket_dispenser_device::line_r))
	PORT_BIT( 0x0020, IP_ACTIVE_LOW, IPT_SERVICE2 ) PORT_NAME("Service Mode / Next Item") PORT_CODE(KEYCODE_F2)
	PORT_BIT( 0x0040, IP_ACTIVE_LOW, IPT_SERVICE3 ) PORT_NAME("Service Value Up") PORT_CODE(KEYCODE_UP)
	PORT_BIT( 0x0080, IP_ACTIVE_LOW, IPT_SERVICE4 ) PORT_NAME("Service Value Down") PORT_CODE(KEYCODE_DOWN)
	PORT_BIT( 0xff00, IP_ACTIVE_LOW, IPT_UNUSED )
INPUT_PORTS_END

ioport_constructor agro_card_device::device_input_ports() const
{
	return INPUT_PORTS_NAME(agro_card);
}

void agro_card_device::device_add_mconfig(machine_config &config)
{
	// 15 kHz monitor
	// TODO: guessed timings, only the active area is known
	SCREEN(config, m_screen);
	m_screen->set_raw(10'000'000, 640, 0, 512, 262, 0, 240);
	m_screen->set_screen_update(FUNC(agro_card_device::screen_update));

	SPEAKER(config, "speaker").front_center();
	// unknown type, takes 12-bit samples in offset binary at PIT rate (about 10.2 kHz)
	DAC_12BIT_R2R(config, m_dac, 0).add_route(ALL_OUTPUTS, "speaker", 0.5);

	TICKET_DISPENSER(config, m_ticket, attotime::from_msec(100));
}

void agro_card_device::device_start()
{
	pci_device::device_start();

	m_config_shift = 0;
	m_config_clocks = 0;
	m_config_length = 0;
	m_config_latch = 0;
	m_prot_latch = 0;

	save_item(NAME(m_config_shift));
	save_item(NAME(m_config_clocks));
	save_item(NAME(m_config_length));
	save_item(NAME(m_config_latch));
	save_item(NAME(m_prot_latch));
}

void agro_card_device::device_reset()
{
	pci_device::device_reset();

	m_config_shift = 0;
	m_config_clocks = 0;
	m_config_length = 0;
	m_config_latch = 0;
	m_prot_latch = 0;

	// ticket motor off
	output_w(4);
}

uint32_t agro_card_device::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	// 512 pixels per line, xRGB555
	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
	{
		uint32_t const *const src = &m_vram[y << 8];
		uint32_t *const dst = &bitmap.pix(y);

		for (int x = cliprect.left(); x <= cliprect.right(); x++)
		{
			uint16_t const pix = src[x >> 1] >> (BIT(x, 0) * 16);
			dst[x] = rgb_t(pal5bit(pix >> 10), pal5bit(pix >> 5), pal5bit(pix >> 0));
		}
	}

	return 0;
}

/*
 * FPGA serial configuration
 *
 * ---x ---- CCLK (data shifted in at rising edge)
 * ---- ---x DIN
 * Other bits are $6f -> $ec before upload and $ac/$bc during it, bit 7 is assumed to be the FPGA reset.
 */
void agro_card_device::config_w(uint8_t data)
{
	if (!BIT(data, 7))
	{
		m_config_shift = 0;
		m_config_clocks = 0;
		m_config_length = 0;
	}
	else if (BIT(data, 4) && !BIT(m_config_latch, 4))
	{
		m_config_shift = (m_config_shift << 1) | BIT(data, 0);
		m_config_clocks++;

		// 8 dummy bits, 0010 preamble, 24-bit length count, 4 dummy bits
		if (m_config_clocks == 40 && BIT(m_config_shift, 28, 4) == 2)
			m_config_length = BIT(m_config_shift, 4, 24);

		if (m_config_length && m_config_clocks == m_config_length)
			LOGCONFIG("FPGA configured, %d bits\n", m_config_length);
	}

	m_config_latch = data;
}

/*
 * ---x ---- lamp
 * ---- x--- unknown, pulsed
 * ---- -x-- ticket dispenser motor (active low)
 * ---- --x- ticket meter
 * ---- ---x coin meter
 */
void agro_card_device::output_w(uint16_t data)
{
	machine().bookkeeping().coin_counter_w(0, BIT(data, 0));
	machine().bookkeeping().coin_counter_w(1, BIT(data, 1));
	m_ticket->motor_w(BIT(~data, 2));
	m_unk_out = BIT(data, 3);
	m_lamp = BIT(data, 4);
}

/*
 * Checked by the game:
 * - at boot, bit 0 must be 0 after writing $0000 and 1 after writing $00ff, will hang otherwise
 * - during gameplay, bit 7 must be the OR of latch bits 7-6 (latch is fed with GAME.EXE code words)
 * The equation for bit 0 is assumed to be the same as bit 7.
 */
void agro_card_device::prot_w(uint16_t data)
{
	LOGPROT("protection write %04x\n", data);
	m_prot_latch = data & 0xff;
}

uint16_t agro_card_device::prot_r()
{
	uint16_t const res = (BIT(m_prot_latch, 6, 2) ? 0x80 : 0) | (BIT(m_prot_latch, 0, 2) ? 0x01 : 0);

	if (!machine().side_effects_disabled())
		LOGPROT("protection read %04x (latch %02x)\n", res, m_prot_latch);

	return res;
}

uint16_t agro_card_device::status_r()
{
	return (m_screen->hblank() ? 2 : 0) | (m_screen->vblank() ? 1 : 0);
}

uint16_t agro_card_device::inputs_r()
{
	return m_inputs->read();
}


/*
 * M590 jumperless CPU clock/multiplier setting
 *
 * BIOS writes 5 times here when the "CPU Plug and Play" settings are changed in SETUP, then loops forever
 * expecting the system to be restarted by the hardware.
 */

class m590_clock_device : public device_t, public device_isa8_card_interface
{
public:
	m590_clock_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	virtual void remap(int space_id, offs_t start, offs_t end) override
	{
		if (space_id == AS_IO)
			m_isa->install_device(0x0368, 0x0368, read8smo_delegate(*this, FUNC(m590_clock_device::read)), write8smo_delegate(*this, FUNC(m590_clock_device::write)));
	}

protected:
	virtual void device_start() override ATTR_COLD
	{
		set_isa_device();

		m_count = 0;
		save_item(NAME(m_count));
	}

	virtual void device_reset() override ATTR_COLD
	{
		m_count = 0;
		remap(AS_IO, 0, 0xffff);
	}

private:
	uint8_t m_count;

	uint8_t read() { return 0xff; }

	void write(uint8_t data)
	{
		// TODO: apply the actual clock
		logerror("clock setting %02x\n", data);
		if (++m_count == 5)
			machine().schedule_soft_reset();
	}
};

DEFINE_DEVICE_TYPE(M590_CLOCK, m590_clock_device, "m590_clock", "PCChips M590 CPU clock setting")

m590_clock_device::m590_clock_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: device_t(mconfig, M590_CLOCK, tag, owner, clock)
	, device_isa8_card_interface(mconfig, *this)
{
}


namespace {

class agro_state : public driver_device
{
public:
	agro_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
	{ }

	void agro(machine_config &config) ATTR_COLD;

private:
	required_device<pentium_mmx_device> m_maincpu;

	static void superio_config(device_t *device) ATTR_COLD;
};


static void isa_com(device_slot_interface &device)
{
	device.option_add("microsoft_mouse", MSFT_HLE_SERIAL_MOUSE);
	device.option_add("null_modem", NULL_MODEM);
	device.option_add("terminal", SERIAL_TERMINAL);
}

static void isa_internal_devices(device_slot_interface &device)
{
	device.option_add("it8661f", IT8661F);
	device.option_add("m590_clock", M590_CLOCK);
}

void agro_state::superio_config(device_t *device)
{
	it8661f_device &ite = *downcast<it8661f_device *>(device);
	ite.txd1().set(":serport0", FUNC(rs232_port_device::write_txd));
	ite.ndtr1().set(":serport0", FUNC(rs232_port_device::write_dtr));
	ite.nrts1().set(":serport0", FUNC(rs232_port_device::write_rts));
	ite.txd2().set(":serport1", FUNC(rs232_port_device::write_txd));
	ite.ndtr2().set(":serport1", FUNC(rs232_port_device::write_dtr));
	ite.nrts2().set(":serport1", FUNC(rs232_port_device::write_rts));
}

void agro_state::agro(machine_config &config)
{
	// Socket 7 / PGA321
	// dump was using a Cyrix MII-333
	PENTIUM_MMX(config, m_maincpu, 66'000'000);
	m_maincpu->set_irq_acknowledge_callback("pci:01.0:pic_master", FUNC(pic8259_device::inta_cb));
	m_maincpu->smiact().set("pci:00.0", FUNC(sis5591_host_device::smi_act_w));

	// TODO: unknown flash type
	AMD_29F010(config, "flash");

	PCI_ROOT(config, "pci");
	// RAM must stay below custom card at $0200'0000
	SIS5591_HOST(config, "pci:00.0", 0, "maincpu", 32*1024*1024);
	sis5513_ide_device &ide(SIS5513_IDE(config, "pci:00.1", 0, "maincpu"));
	ide.irq_pri().set("pci:01.0", FUNC(sis5595_lpc_device::pc_iirqa_w));
	ide.irq_sec().set("pci:01.0", FUNC(sis5595_lpc_device::pc_iirqb_w));

	sis5595_lpc_device &lpc(SIS5595_LPC(config, "pci:01.0", XTAL(33'000'000), "maincpu", "flash", 0x20000));
	lpc.fast_reset_cb().set([this] (int state) { if (state) machine().schedule_soft_reset(); });
	SIS5595_PMU(config, "pci:01.1");
	SIS7001_USB(config, "pci:01.2", 0, 2);

	SIS5591_AGP(config, "pci:02.0");
	SIS6326_ONBOARD(config, "pci:02.0:00.0", 0);

	// TODO: actual slot unknown
	AGRO_CARD(config, "pci:0c.0");

	ISA16_SLOT(config, "superio", 0, "pci:01.0:isabus", isa_internal_devices, "it8661f", true).set_option_machine_config("it8661f", superio_config);

	ISA16_SLOT(config, "clkset", 0, "pci:01.0:isabus", isa_internal_devices, "m590_clock", true);

	rs232_port_device &serport0(RS232_PORT(config, "serport0", isa_com, nullptr));
	serport0.rxd_handler().set("superio:it8661f", FUNC(it8661f_device::rxd1_w));
	serport0.dcd_handler().set("superio:it8661f", FUNC(it8661f_device::ndcd1_w));
	serport0.dsr_handler().set("superio:it8661f", FUNC(it8661f_device::ndsr1_w));
	serport0.ri_handler().set("superio:it8661f", FUNC(it8661f_device::nri1_w));
	serport0.cts_handler().set("superio:it8661f", FUNC(it8661f_device::ncts1_w));

	rs232_port_device &serport1(RS232_PORT(config, "serport1", isa_com, nullptr));
	serport1.rxd_handler().set("superio:it8661f", FUNC(it8661f_device::rxd2_w));
	serport1.dcd_handler().set("superio:it8661f", FUNC(it8661f_device::ndcd2_w));
	serport1.dsr_handler().set("superio:it8661f", FUNC(it8661f_device::ndsr2_w));
	serport1.ri_handler().set("superio:it8661f", FUNC(it8661f_device::nri2_w));
	serport1.cts_handler().set("superio:it8661f", FUNC(it8661f_device::ncts2_w));
}

ROM_START( agro )
	// AMIBIOS based
	ROM_REGION( 0x100000, "dump", 0 )
	// BADADDR    -x-xxxxxxxxxxxxxxxxx, oversized: 128KB ROM, mirrored and with blanks when A17 is low
	ROM_LOAD( "du98504.u38", 0, 0x100000, CRC(f0d44dbe) SHA1(e66e1c4839ef6595e4ced6ac0f3651291abb0b28) )
//  ROM_LOAD( "5901202s.rom", 0xe0000, 0x20000, CRC(2ccdef7a) SHA1(ce2a62540e253679c31dbebd0a9bee7ff0afdeec) )

	ROM_REGION( 0x20000, "flash", 0 )
	ROM_COPY( "dump", 0xe0000, 0x00000, 0x20000 )

	DISK_REGION( "pci:00.1:ide2:0:cdrom" )
	DISK_IMAGE( "agro", 0, SHA1(edf27fd243944c0ff1468b532874f15346f74442) )
ROM_END

} // Anonymous namespace


// version 1 is a prototype JAMMA, unknown specifics
// distributed by Associated Leisure
GAME(1997, agro, 0, agro, 0, agro_state, empty_init, ROT0, "Kyle Hodgetts / The Game Room", "Agro's Fantastic Video Game (version 2)", MACHINE_NOT_WORKING )
