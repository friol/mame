// license:BSD-3-Clause
// copyright-holders:Patrick Mackinlay

/*
 * Eidgenössische Technische Hochschule (ETH) Zürich Ceres-1
 *
 * Sources:
 *   - http://bitsavers.org/pdf/eth/ceres/Eberle_Hardware_Description_of_the_Workstation_Ceres_198701.pdf
 *
 * The boot ROM dated 30.6.89 loads the boot file from sector 2 of the hard disk
 * at drive select 1, or from a floppy when the middle mouse button is held down
 * during reset. The hard disk has 5 heads and 9 sectors of 1024 bytes per track.
 *
 * The older CBUG ROM waits a few seconds for a key from the keyboard: Ctrl-A
 * and Ctrl-B boot from the hard disk, Ctrl-F from a floppy, and Return starts
 * the monitor on the V24 port (9600 baud, 8 data bits, no parity). The monitor
 * first sends SOH and expects ACK (Ctrl-F) in reply. If no key is pressed, it
 * boots from the hard disk.
 *
 * TODO:
 *   - RS-485 network ports
 *   - I/O devices are also visible at 07xxxx until the boot flip-flop is reset
 *   - WFC interrupt for floppy commands
 */

#include "emu.h"

#include "ceres_kbd.h"

// cpus and memory
#include "cpu/ns32000/ns32000.h"
#include "machine/ram.h"

// various hardware
#include "machine/ns32081.h"
#include "machine/ns32082.h"
#include "machine/mc68681.h"
#include "machine/z80scc.h"
#include "machine/m3002.h"
#include "machine/am9519.h"
#include "machine/wd1002_05.h"

// busses and connectors
#include "bus/rs232/rs232.h"
#include "imagedev/harddriv.h"
#include "imagedev/floppy.h"

// video
#include "screen.h"

#define VERBOSE 0
#include "logmacro.h"

namespace {

class ceres1_state : public driver_device
{
public:
	ceres1_state(machine_config const &mconfig, device_type type, char const *tag)
		: driver_device(mconfig, type, tag)
		, m_cpu(*this, "cpu")
		, m_fpu(*this, "fpu")
		, m_mmu(*this, "mmu")
		, m_ram(*this, RAM_TAG)
		, m_uart(*this, "uart")
		, m_serial(*this, "v24")
		, m_scc(*this, "scc")
		, m_rtc(*this, "rtc")
		, m_icu(*this, "icu")
		, m_wfc(*this, "wfc")
		, m_screen(*this, "screen")
		, m_vram(*this, "vram")
		, m_boot(*this, "boot")
	{
	}

protected:
	// driver_device overrides
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

	// address maps
	void cpu_map(address_map &map) ATTR_COLD;
	void iam_map(address_map &map) ATTR_COLD;

public:
	// machine config
	void ceres1(machine_config &config);

	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, rectangle const &cliprect);

	DECLARE_INPUT_CHANGED_MEMBER(mouse_x);
	DECLARE_INPUT_CHANGED_MEMBER(mouse_y);

protected:
	required_device<ns32032_device> m_cpu;
	required_device<ns32081_device> m_fpu;
	required_device<ns32082_device> m_mmu;
	required_device<ram_device> m_ram;

	required_device<scn2681_device> m_uart;
	required_device<rs232_port_device> m_serial;
	required_device<z80scc_device> m_scc;
	required_device<m3002_device> m_rtc;
	required_device<am9519_device> m_icu;

	required_device<wd1002_05_device> m_wfc;

	required_device<screen_device> m_screen;
	required_shared_ptr<u32> m_vram;
	memory_view m_boot;

	u8 m_dcr = 0;
	u16 m_mouse_x = 0;
	u16 m_mouse_y = 0;
};

void ceres1_state::machine_start()
{
	save_item(NAME(m_dcr));
	save_item(NAME(m_mouse_x));
	save_item(NAME(m_mouse_y));

	m_boot[1].install_ram(0, m_ram->size() - 1, m_ram->pointer());
}

void ceres1_state::machine_reset()
{
	m_dcr = 0;
	m_mouse_x = 0;
	m_mouse_y = 0;

	// set the boot flip-flop
	m_boot.select(0);
}

void ceres1_state::cpu_map(address_map &map)
{
	// address lines 19-23 are driven high until the boot flip-flop is reset
	map(0x000000, 0x7fffff).view(m_boot);
	m_boot[0](0x000000, 0x007fff).rom().region("eprom", 0);

	map(0xe00000, 0xe3ffff).ram().share("vram");
	map(0xf80000, 0xf87fff).rom().region("eprom", 0);

	map(0xfffa00, 0xfffa00).lw8(
		[this](u8 data)
		{
			m_dcr = data & 7;
		}, "dcr_w");
	map(0xfffc00, 0xfffc1f).mirror(0x20).rw(m_wfc, FUNC(wd1002_05_device::read), FUNC(wd1002_05_device::write)).umask32(0xff);
	map(0xfffc40, 0xfffc7f).lrw32(
		[this]() { if (!machine().side_effects_disabled()) m_cpu->set_input_line(INPUT_LINE_NMI, 0); return 0; }, "parity_clear_r",
		[this](u32 data) { m_cpu->set_input_line(INPUT_LINE_NMI, 0); }, "parity_clear_w");
	map(0xfffc80, 0xfffc80).rw(m_rtc, FUNC(m3002_device::read), FUNC(m3002_device::write));
	map(0xfffd00, 0xfffd01).mirror(0x30).lr16([this]() { return m_mouse_x; }, "mouse_x");
	map(0xfffd04, 0xfffd05).mirror(0x30).lr16([this]() { return m_mouse_y; }, "mouse_y");
	map(0xfffd08, 0xfffd0b).mirror(0x30).portr("mouse_buttons");
	map(0xfffd40, 0xfffd7f).rw(m_uart, FUNC(scn2681_device::read), FUNC(scn2681_device::write)).umask32(0xff);
	map(0xfffd80, 0xfffd8f).mirror(0x30).rw(m_scc, FUNC(z80scc_device::ab_dc_r), FUNC(z80scc_device::ab_dc_w)).umask32(0xff);
	map(0xfffdc0, 0xfffdc3).portr("SW1");
	map(0xfffdc0, 0xfffdc0).lw8(
		[this](u8 data)
		{
			m_boot.select(1);
		}, "bt_ff_w");
	map(0xfffe08, 0xfffe08).rw(m_icu, FUNC(am9519_device::data_r), FUNC(am9519_device::data_w));
	map(0xfffe0c, 0xfffe0c).rw(m_icu, FUNC(am9519_device::stat_r), FUNC(am9519_device::cmd_w));
}

void ceres1_state::iam_map(address_map &map)
{
	map(0xfffe00, 0xfffe00).lr8([this]() { return machine().side_effects_disabled() ? 0 : m_icu->acknowledge(); }, "iack");
	map(0xffff00, 0xffff03).nopr(); // non-maskable interrupt
}

// the counters are free-running, software reduces them to the screen size
INPUT_CHANGED_MEMBER(ceres1_state::mouse_x)
{
	m_mouse_x += s8(newval - oldval);
}

INPUT_CHANGED_MEMBER(ceres1_state::mouse_y)
{
	// y counts upwards
	m_mouse_y -= s8(newval - oldval);
}

static INPUT_PORTS_START(ceres1)
	PORT_START("mouse_x")
	PORT_BIT(0xff, 0x00, IPT_MOUSE_X) PORT_SENSITIVITY(100) PORT_KEYDELTA(0) PORT_PLAYER(1) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres1_state::mouse_x), 0)

	PORT_START("mouse_y")
	PORT_BIT(0xff, 0x00, IPT_MOUSE_Y) PORT_SENSITIVITY(100) PORT_KEYDELTA(0) PORT_PLAYER(1) PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(ceres1_state::mouse_y), 0)

	PORT_START("mouse_buttons")
	PORT_BIT(0x04, IP_ACTIVE_LOW, IPT_BUTTON1) PORT_NAME("Mouse Left Button")   PORT_CODE(MOUSECODE_BUTTON1)
	PORT_BIT(0x02, IP_ACTIVE_LOW, IPT_BUTTON2) PORT_NAME("Mouse Middle Button") PORT_CODE(MOUSECODE_BUTTON3)
	PORT_BIT(0x01, IP_ACTIVE_LOW, IPT_BUTTON3) PORT_NAME("Mouse Right Button")  PORT_CODE(MOUSECODE_BUTTON2)

	PORT_START("SW1")
	// The schematic lists diagnostic, FPU, MMU, unused and memory size in this
	// order, but the CBUG ROM takes the memory size from bits 5 and 6.
	PORT_DIPNAME(0x80, 0x00, "Diagnostic") PORT_DIPLOCATION("SW1:1")
	PORT_DIPSETTING(0x00, DEF_STR(Off))
	PORT_DIPSETTING(0x80, DEF_STR(On))

	PORT_DIPNAME(0x60, 0x20, "Memory Size") PORT_DIPLOCATION("SW1:2,3")
	PORT_DIPSETTING(0x00, "2M")
	PORT_DIPSETTING(0x20, "4M")
	PORT_DIPSETTING(0x40, "6M")
	PORT_DIPSETTING(0x60, "8M")

	PORT_DIPUNKNOWN_DIPLOC(0x10, 0x00, "SW1:4")
	PORT_DIPUNKNOWN_DIPLOC(0x08, 0x00, "SW1:5")
	PORT_DIPUNKNOWN_DIPLOC(0x04, 0x00, "SW1:6")
	PORT_DIPUNKNOWN_DIPLOC(0x02, 0x00, "SW1:7")
	PORT_DIPUNKNOWN_DIPLOC(0x01, 0x00, "SW1:8")
INPUT_PORTS_END

static void ceres_floppies(device_slot_interface &device)
{
	device.option_add("35dd", FLOPPY_35_DD);
}

void ceres1_state::ceres1(machine_config &config)
{
	NS32032(config, m_cpu, 10_MHz_XTAL);
	m_cpu->set_addrmap(0, &ceres1_state::cpu_map);
	m_cpu->set_addrmap(ns32000::ST_IAM, &ceres1_state::iam_map);

	NS32081(config, m_fpu, 10_MHz_XTAL);
	m_cpu->set_fpu(m_fpu);

	NS32082(config, m_mmu, 10_MHz_XTAL);
	m_cpu->set_mmu(m_mmu);

	RAM(config, m_ram);
	m_ram->set_default_size("4MiB");
	m_ram->set_default_value(0);
	m_ram->set_extra_options("2MiB,6MiB,8MiB");

	SCN2681(config, m_uart, 3.6864_MHz_XTAL);
	m_uart->irq_cb().set(m_icu, FUNC(am9519_device::ireq2_w)).invert();
	m_uart->b_tx_cb().set(m_serial, FUNC(rs232_port_device::write_txd));
	m_uart->outport_cb().set(m_serial, FUNC(rs232_port_device::write_dtr)).bit(0);
	m_uart->outport_cb().append(m_serial, FUNC(rs232_port_device::write_rts)).bit(1);
	m_uart->outport_cb().append(m_icu, FUNC(am9519_device::ireq0_w)).bit(3);
	m_uart->outport_cb().append(m_icu, FUNC(am9519_device::ireq4_w)).bit(4);

	ceres_keyboard_device &kbd(CERES_KEYBOARD(config, "kbd"));
	kbd.txd_callback().set(m_uart, FUNC(scn2681_device::rx_a_w));

	RS232_PORT(config, m_serial, default_rs232_devices, nullptr);
	m_serial->rxd_handler().set(m_uart, FUNC(scn2681_device::rx_b_w));
	m_serial->cts_handler().set(m_uart, FUNC(scn2681_device::ip1_w));
	m_serial->dcd_handler().set(m_uart, FUNC(scn2681_device::ip0_w));
	m_serial->dsr_handler().set(m_uart, FUNC(scn2681_device::ip2_w));

	// TODO: RS-485 ports "na" and "nb"
	SCC8530(config, m_scc, 6_MHz_XTAL);
	m_scc->configure_channels(m_uart->clock(), 0, m_uart->clock(), 0);
	m_scc->out_int_callback().set(m_icu, FUNC(am9519_device::ireq1_w)).invert();

	M3002(config, m_rtc, 32.768_kHz_XTAL);
	m_rtc->irq_out().set(m_icu, FUNC(am9519_device::ireq5_w));

	AM9519(config, m_icu);
	m_icu->out_int_callback().set_inputline(m_cpu, INPUT_LINE_IRQ0);

	WD1002_05(config, m_wfc);
	m_wfc->intrq_callback().set(m_icu, FUNC(am9519_device::ireq3_w)).invert();

	// the hard disk is at drive select 1
	config.device_remove("wfc:hdc:0");
	HARDDISK(config, "wfc:hdc:1", "st506_hdd");

	// one 3.5" double density drive (720K, MS-DOS compatible geometry)
	FLOPPY_CONNECTOR(config.replace(), "wfc:fd0", ceres_floppies, "35dd", floppy_image_device::default_pc_floppy_formats);
	config.device_remove("wfc:fd1");

	SCREEN(config, m_screen);
	m_screen->set_raw(70'000'000, 1344, 0, 1024, 838, 0, 800);
	m_screen->set_screen_update(FUNC(ceres1_state::screen_update));
}

u32 ceres1_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, rectangle const &cliprect)
{
	if (!BIT(m_dcr, 0))
	{
		offs_t offset = BIT(m_dcr, 1) ? 0x20000 / 4 : 0;
		u32 const invert = BIT(m_dcr, 2) ? 0xffffffffU : 0;

		for (int y = screen.visible_area().top(); y <= screen.visible_area().bottom(); y++)
		{
			auto *const dst = &bitmap.pix(y);
			for (int x = screen.visible_area().left(); x <= screen.visible_area().right(); x += 32)
			{
				u32 const data = m_vram[offset++] ^ invert;

				for (unsigned i = 0; i < 32; i++)
					dst[x + i] = BIT(data, i) ? rgb_t::white() : rgb_t::black();
			}
		}
	}

	else
		bitmap.fill(rgb_t::black(), cliprect);

	return 0;
}

ROM_START(ceres1)
	ROM_REGION32_LE(0x8000, "eprom", 0)
	ROM_SYSTEM_BIOS(0, "300689", "30.6.89")
	ROMX_LOAD("by0_u44__30_6_89.u44", 0x0000, 0x2000, CRC(8e1559fe) SHA1(2e11c144fd698b9576816f5cfb003c46ab9ce43b), ROM_BIOS(0) | ROM_SKIP(3))
	ROMX_LOAD("by1_u43__30_6_89.u43", 0x0001, 0x2000, CRC(18625b0c) SHA1(3319043507b7eeb488ecd839708032f968e6e53e), ROM_BIOS(0) | ROM_SKIP(3))
	ROMX_LOAD("by2_u42__30_6_89.u42", 0x0002, 0x2000, CRC(a56497c5) SHA1(85858bea9fd27031ee0191b1d508c7469a384f10), ROM_BIOS(0) | ROM_SKIP(3))
	ROMX_LOAD("by3_u41__30_6_89.u41", 0x0003, 0x2000, CRC(6b628912) SHA1(f76ea089e8bf82f572f27def344b5174e577ebbb), ROM_BIOS(0) | ROM_SKIP(3))

	ROM_SYSTEM_BIOS(1, "231087", "CBUG-Ceres32 V231087 Release 3.2")
	ROMX_LOAD("cbug32__by0__23_10_87.u44", 0x0000, 0x2000, CRC(177bab38) SHA1(ce8c9edbcd142b638a4e906b1d88b6770ac41702), ROM_BIOS(1) | ROM_SKIP(3))
	ROMX_LOAD("cbug32__by1__23_10_87.u43", 0x0001, 0x2000, CRC(4ed51850) SHA1(66b2ee07c88bfa3adac1d75eab463e7f280220a3), ROM_BIOS(1) | ROM_SKIP(3))
	ROMX_LOAD("cbug32__by2__23_10_87.u42", 0x0002, 0x2000, CRC(a05cdf91) SHA1(509b97bfb9e4631a3c6e9af27458d1099903a0ff), ROM_BIOS(1) | ROM_SKIP(3))
	ROMX_LOAD("cbug32__by3__23_10_87.u41", 0x0003, 0x2000, CRC(7e3fd512) SHA1(77a9590490f8fd2212b79cd6c4f81b8f46d6b486), ROM_BIOS(1) | ROM_SKIP(3))
ROM_END

}

/*   YEAR  NAME    PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY                                        FULLNAME   FLAGS */
COMP(1986, ceres1, 0,      0,      ceres1,  ceres1, ceres1_state, empty_init, "Eidgenössische Technische Hochschule Zürich", "Ceres-1", MACHINE_NO_SOUND_HW | MACHINE_NODEVICE_LAN)
