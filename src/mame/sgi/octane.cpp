// license:BSD-3-Clause
// copyright-holders:Ryan Holtz, friol
/**********************************************************************

    SGI Octane workstation

    Hardware (IP30 system board)
    - one or two MIPS R10000, R12000 or R14000 processors on a module
    - HEART memory and interrupt controller, up to 2GiB SDRAM in 8 DIMMs
    - XBOW crosstalk crossbar, connecting HEART, BRIDGE and four XIO slots
    - BRIDGE crosstalk to PCI bridge, with two 2MiB flash devices
      - slot 0, 1: QLogic ISP1040B SCSI (internal and external)
      - slot 2: IOC3 (ethernet, serial, parallel, keyboard, mouse, NVRAM/RTC)
      - slot 3: RAD audio
    - graphics in one or more XIO slots (Impact or Odyssey family)

    Usage
    - With a graphics board (the default) the PROM and IRIX use the screen,
      and the PS/2 keyboard and mouse.
    - Without one (-xio12 "") or without a keyboard (-pci:02.0:ps2_kbd "")
      the PROM uses serial port 1 (IOC3 port A) at 9600 baud, 8N1; connect a
      terminal to it with -pci:02.0:porta terminal
    - IRIX 6.4 can be installed from CD-ROM (external SCSI ID 4) with the
      second option of the System Maintenance Menu. The system disk must
      already have an SGI volume header.

    Sources:
    - OCTANE Workstation Owner's Guide, 007-3435-003
    - Linux and OpenBSD source code, and IP30 PROM

    TODO:
    - audio
    - some 3D graphics functions, see impact_ge.cpp
    - second processor
    - parallel port and power button
    - ethernet traffic is untested

**********************************************************************/

#include "emu.h"

#include "bridge.h"
#include "heart.h"
#include "impact.h"
#include "ioc3.h"
#include "isp1040.h"
#include "sgi_nic.h"
#include "xbow.h"
#include "xtalk.h"

#include "bus/nscsi/cd.h"
#include "bus/nscsi/devices.h"
#include "bus/rs232/rs232.h"
#include "cpu/mips/r4000.h"
#include "machine/ds17x85.h"
#include "machine/intelfsh.h"
#include "machine/nscsi_bus.h"
#include "machine/pci.h"
#include "machine/ram.h"

#define VERBOSE 0
#include "logmacro.h"


namespace {

class octane_state : public driver_device
{
public:
	octane_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_ram(*this, "ram")
		, m_heart(*this, "heart")
		, m_xbow(*this, "xbow")
		, m_bridge(*this, "bridge")
		, m_xio(*this, "xio%u", 9U)
		, m_scsi(*this, "pci:0%u.0", 0U)
		, m_ioc3(*this, "pci:02.0")
		, m_rtc(*this, "rtc")
		, m_flash(*this, "flash%u", 0U)
		, m_led(*this, "led%u", 0U)
		, m_prom_shadowed(false)
	{
	}

	void octane(machine_config &config) ATTR_COLD;

	DECLARE_INPUT_CHANGED_MEMBER(power_button);
	DECLARE_INPUT_CHANGED_MEMBER(reset_button);
	DECLARE_INPUT_CHANGED_MEMBER(nmi_button);

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;
	virtual void device_post_load() override ATTR_COLD;

private:
	void mem_map(address_map &map) ATTR_COLD;

	void prom_shadow(bool enable);
	void prom_w(offs_t offset, u16 data);

	offs_t physical_remap(u64 address);

	static constexpr offs_t PROM_BASE = 0x1fc0'0000;
	static constexpr offs_t PROM_SIZE = 0x0020'0000;

	required_device<r10000_device> m_maincpu;
	required_device<ram_device> m_ram;
	required_device<sgi_heart_device> m_heart;
	required_device<sgi_xbow_device> m_xbow;
	required_device<sgi_bridge_device> m_bridge;
	required_device_array<sgi_xtalk_slot_device, 4> m_xio;
	required_device_array<isp1040_device, 2> m_scsi;
	required_device<sgi_ioc3_device> m_ioc3;
	required_device<ds1687_device> m_rtc;
	required_device_array<intelfsh16_device, 2> m_flash;

	output_finder<2> m_led;

	std::unique_ptr<u64[]> m_prom;
	bool m_prom_shadowed;
};

void octane_state::machine_start()
{
	m_prom = std::make_unique<u64[]>(PROM_SIZE / 8);

	for (unsigned i = 0; i < 4; i++)
		m_xio[i]->install(m_maincpu->space(AS_PROGRAM), 0x1900'0000 + (i << 24));

	save_item(NAME(m_prom_shadowed));
}

void octane_state::machine_reset()
{
	for (unsigned i = 0; i < 4; i++)
		if (m_xio[i]->present())
			m_xbow->set_present(9 + i);

	prom_shadow(m_flash[0]->is_read_array());
}

void octane_state::device_post_load()
{
	prom_shadow(m_prom_shadowed);
}

/*
 * The processor executes from the first flash device, and composing every
 * instruction from device reads is very slow. Read from a copy instead while
 * the device is in read array mode.
 */
void octane_state::prom_shadow(bool enable)
{
	address_space &space = m_maincpu->space(AS_PROGRAM);

	if (enable)
	{
		for (offs_t i = 0; i < PROM_SIZE / 8; i++)
		{
			m_prom[i] = 0;
			for (unsigned j = 0; j < 4; j++)
				m_prom[i] = (m_prom[i] << 16) | m_flash[0]->read(i * 4 + j);
		}

		space.install_rom(PROM_BASE, PROM_BASE + PROM_SIZE - 1, m_prom.get());
	}
	else
		space.install_read_handler(PROM_BASE, PROM_BASE + PROM_SIZE - 1, emu::rw_delegate(*m_flash[0], FUNC(intelfsh16_device::read)));

	m_prom_shadowed = enable;
}

void octane_state::prom_w(offs_t offset, u16 data)
{
	m_flash[0]->write(offset, data);

	if (m_flash[0]->is_read_array() != m_prom_shadowed)
		prom_shadow(!m_prom_shadowed);
}

/*
 * Fold the 40-bit physical address space into 32 bits.
 */
offs_t octane_state::physical_remap(u64 address)
{
	// upper half of memory
	if (address < 0x1'2000'0000)
		return address - 0x8000'0000;

	unsigned widget;
	u64 offset;

	if (address >> 36)
	{
		// large windows
		widget = address >> 36;
		offset = address & 0xf'ffff'ffff;
	}
	else if (BIT(address, 35))
	{
		// medium windows
		widget = BIT(address, 31, 4);
		offset = address & 0x7fff'ffff;
	}
	else
		return 0xffff'fff8;

	// aliases of the small windows
	if (offset < 0x0100'0000)
		return 0x1000'0000 | (widget << 24) | offset;

	if (widget == 15)
	{
		if (offset >= 0x4000'0000 && offset < 0x5000'0000)
			return 0xc000'0000 | (offset & 0x0fff'ffff);
		if (offset >= 0x1'0000'0000 && offset < 0x1'1000'0000)
			return 0xd000'0000 | (offset & 0x0fff'ffff);
	}

	return 0xffff'fff8;
}

void octane_state::mem_map(address_map &map)
{
	// memory is installed by HEART
	map(0x0ff0'0000, 0x0fff'ffff).m(m_heart, FUNC(sgi_heart_device::piu_map));
	map(0x1000'0000, 0x10ff'ffff).m(m_xbow, FUNC(sgi_xbow_device::map));
	map(0x1800'0000, 0x18ff'ffff).m(m_heart, FUNC(sgi_heart_device::widget_map));
	map(0x1f00'0000, 0x1fff'ffff).m(m_bridge, FUNC(sgi_bridge_device::map));
	map(0x1fc0'0000, 0x1fdf'ffff).r(m_flash[0], FUNC(intelfsh16_device::read)).w(FUNC(octane_state::prom_w));
	map(0x1fe0'0000, 0x1fff'ffff).rw(m_flash[1], FUNC(intelfsh16_device::read), FUNC(intelfsh16_device::write));

	map(0xc000'0000, 0xcfff'ffff).m(m_bridge, FUNC(sgi_bridge_device::pci_mem_map));
	map(0xd000'0000, 0xdfff'ffff).m(m_bridge, FUNC(sgi_bridge_device::pci_io_map));
}

INPUT_CHANGED_MEMBER(octane_state::power_button)
{
	// TODO
}

INPUT_CHANGED_MEMBER(octane_state::reset_button)
{
	if (newval)
		machine().schedule_soft_reset();
}

INPUT_CHANGED_MEMBER(octane_state::nmi_button)
{
	m_maincpu->set_input_line(INPUT_LINE_NMI, newval ? ASSERT_LINE : CLEAR_LINE);
}

INPUT_PORTS_START(octane)
	PORT_START("BUTTONS")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_OTHER) PORT_NAME("Power Button") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(octane_state::power_button), 0)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_OTHER) PORT_NAME("Reset Button") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(octane_state::reset_button), 0)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_OTHER) PORT_NAME("NMI Button") PORT_CHANGED_MEMBER(DEVICE_SELF, FUNC(octane_state::nmi_button), 0)
INPUT_PORTS_END

static void xio_cards(device_slot_interface &device)
{
	device.option_add("si", SGI_IMPACT_SI);
}

void octane_state::octane(machine_config &config)
{
	R10000(config, m_maincpu, 195'000'000);
	m_maincpu->set_addrmap(AS_PROGRAM, &octane_state::mem_map);
	m_maincpu->set_physical_remap(0xa000'0000, FUNC(octane_state::physical_remap));

	RAM(config, m_ram);
	m_ram->set_default_size("256M");
	m_ram->set_extra_options("64M,128M,384M,512M,768M,1G,2G");

	// MicroLAN buses, the serial numbers are arbitrary
	sgi_nic_device &heart_nic(SGI_NIC(config, "heart_nic"));
	sgi_nic_device &bridge_nic(SGI_NIC(config, "bridge_nic"));
	sgi_nic_device &ioc3_nic(SGI_NIC(config, "ioc3_nic"));
	heart_nic.add_part(0x0000'0000'1001, "030-0961-001", "PM10195MHZ", "MAME000001", "A");
	bridge_nic.add_part(0x0000'0000'1002, "030-0887-003", "IP30", "MAME000002", "F");
	ioc3_nic.add_part(0x0000'0000'1003, "030-0891-003", "FP1", "MAME000003", "K");
	ioc3_nic.add_part(0x0000'0000'1004, "060-0035-002", "PWR.SPPLY.ER", "MAME000004", "A");
	ioc3_nic.add_eaddr(0x0000'0012'3456, 0x0800'690a'bcde);

	// the counter runs at 12.5MHz
	SGI_HEART(config, m_heart, 12'500'000, m_maincpu, m_ram);
	m_heart->set_nic_tag(heart_nic);
	m_heart->out_int_cb<0>().set_inputline(m_maincpu, INPUT_LINE_IRQ0);
	m_heart->out_int_cb<1>().set_inputline(m_maincpu, INPUT_LINE_IRQ1);
	m_heart->out_int_cb<2>().set_inputline(m_maincpu, INPUT_LINE_IRQ2);
	m_heart->out_int_cb<3>().set_inputline(m_maincpu, INPUT_LINE_IRQ3);
	m_heart->out_int_cb<4>().set_inputline(m_maincpu, INPUT_LINE_IRQ4);
	m_heart->out_reset_cb().set([this] (int state) { if (state) machine().schedule_soft_reset(); });

	SGI_XBOW(config, m_xbow);
	m_xbow->set_present(8);
	m_xbow->set_present(15);

	for (unsigned i = 0; i < 4; i++)
	{
		SGI_XTALK_SLOT(config, m_xio[i], xio_cards, (i == 3) ? "si" : nullptr);
		m_xio[i]->out_set_isr_cb().set([this] (u8 data) { m_heart->set_isr(data); });
		m_xio[i]->out_clr_isr_cb().set([this] (u8 data) { m_heart->clear_isr(data); });
	}

	pci_root_device &pci(PCI_ROOT(config, "pci"));
	pci.set_hostless();

	SGI_BRIDGE(config, m_bridge, 0, 15, m_maincpu, pci);
	m_bridge->set_nic_tag(bridge_nic);
	m_bridge->out_set_isr_cb().set([this] (u8 data) { m_heart->set_isr(data); });
	m_bridge->out_clr_isr_cb().set([this] (u8 data) { m_heart->clear_isr(data); });

	// internal SCSI bus, with three drive bays using ID 1 to 3
	nscsi_bus_device &scsi0(NSCSI_BUS(config, "scsi0"));
	NSCSI_CONNECTOR(config, "scsi0:1", default_scsi_devices, "harddisk");
	NSCSI_CONNECTOR(config, "scsi0:2", default_scsi_devices, nullptr);
	NSCSI_CONNECTOR(config, "scsi0:3", default_scsi_devices, nullptr);

	// external SCSI bus
	nscsi_bus_device &scsi1(NSCSI_BUS(config, "scsi1"));
	for (unsigned i = 1; i < 8; i++)
	{
		nscsi_connector &connector(NSCSI_CONNECTOR(config, util::string_format("scsi1:%u", i).c_str()));
		default_scsi_devices(connector);
		connector.option_add("cdrom_sgi", NSCSI_CDROM_SGI);
		if (i == 4)
			connector.set_default_option("cdrom_sgi");
	}

	ISP1040(config, m_scsi[0]);
	m_scsi[0]->set_bridge(m_bridge, 0);
	m_scsi[0]->out_int_cb().set(m_bridge, FUNC(sgi_bridge_device::int_w<0>));
	scsi0.set_external_device(0, m_scsi[0]);

	ISP1040(config, m_scsi[1]);
	m_scsi[1]->set_bridge(m_bridge, 1);
	m_scsi[1]->out_int_cb().set(m_bridge, FUNC(sgi_bridge_device::int_w<1>));
	scsi1.set_external_device(0, m_scsi[1]);

	SGI_IOC3(config, m_ioc3, 66'000'000, m_bridge, 2);
	m_ioc3->set_nic_tag(ioc3_nic);
	m_ioc3->out_enet_int_cb().set(m_bridge, FUNC(sgi_bridge_device::int_w<2>));
	m_ioc3->out_sio_int_cb().set(m_bridge, FUNC(sgi_bridge_device::int_w<4>));
	m_ioc3->out_gpio_cb<0>().set([this] (int state) { m_led[0] = state; });
	m_ioc3->out_gpio_cb<1>().set([this] (int state) { m_led[1] = state; });
	m_ioc3->in_gpio_cb<2>().set_constant(1); // Octane, not Octane2

	// the PROM keeps its persistent data in the second device
	SHARP_LH28F016SU_16BIT(config, m_flash[0]);
	SHARP_LH28F016SU_16BIT(config, m_flash[1]);

	DS1687(config, m_rtc, 32'768);
	m_ioc3->out_bytebus_cb<1>().set([this] (u8 data) { m_rtc->address_w(data); });
	m_ioc3->in_bytebus_cb<2>().set([this] () { return m_rtc->data_r(); });
	m_ioc3->out_bytebus_cb<2>().set([this] (u8 data) { m_rtc->data_w(data); });
}

ROM_START(octane)
	ROM_REGION16_BE(0x200000, "flash0", ROMREGION_ERASEFF)
	ROM_LOAD("ip30prom.rev4.9.bin", 0x000000, 0x100000, CRC(10bafb52) SHA1(de250875c608add63749d3f9fb81a82cb58c3586))
ROM_END

} // anonymous namespace


//    YEAR  NAME    PARENT  COMPAT  MACHINE  INPUT   CLASS         INIT        COMPANY                 FULLNAME                                 FLAGS
COMP( 1997, octane, 0,      0,      octane,  octane, octane_state, empty_init, "Silicon Graphics Inc", "Octane (Version 6.5 Rev 4.9 05/22/03)", MACHINE_NOT_WORKING | MACHINE_NO_SOUND )
