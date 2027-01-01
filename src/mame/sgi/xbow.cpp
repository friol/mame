// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI XBOW (crossbow) crosstalk crossbar

    The crossbar itself is widget 0, and has eight ports numbered from 8
    to 15. On IP30, HEART is widget 8, the base I/O BRIDGE is widget 15,
    and the remaining ports go to the XIO slots.

    Sources:
    - Linux arch/mips/include/asm/xtalk/xwidget.h
    - OpenBSD sys/arch/sgi/xbow/xbow.c
    - IP30 PROM

    TODO:
    - error reporting
    - bandwidth allocation has no effect

**********************************************************************/

#include "emu.h"
#include "xbow.h"

#define LOG_REG  (1U << 1)

#define VERBOSE  (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(SGI_XBOW, sgi_xbow_device, "sgi_xbow", "SGI XBOW")

static constexpr u32 LINK_STATUS_ALIVE = 0x8000'0000;
static constexpr u32 AUX_PRESENT       = 0x0000'0020;

sgi_xbow_device::sgi_xbow_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, SGI_XBOW, tag, owner, clock)
	, m_present(0)
{
}

void sgi_xbow_device::device_start()
{
	save_item(NAME(m_widget));
	save_item(NAME(m_link));
}

void sgi_xbow_device::device_reset()
{
	std::fill(std::begin(m_widget), std::end(m_widget), 0);
	for (auto &link : m_link)
		std::fill(std::begin(link), std::end(link), 0);
}

void sgi_xbow_device::map(address_map &map)
{
	map(0x000, 0x0ff).rw(FUNC(sgi_xbow_device::widget_r), FUNC(sgi_xbow_device::widget_w));
	map(0x100, 0x2ff).rw(FUNC(sgi_xbow_device::link_r), FUNC(sgi_xbow_device::link_w));
}

// only the least significant word of the 64 bit registers is populated
u32 sgi_xbow_device::widget_r(offs_t offset)
{
	if (!BIT(offset, 0))
		return 0;

	switch (offset >> 1)
	{
	case 0x00: return 0x4000'0001; // revision 4 (1.3), part 0x0000, manufacturer 0
	default:   return m_widget[offset >> 1];
	}
}

void sgi_xbow_device::widget_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_REG, "widget_w 0x%02x data 0x%08x (%s)\n", offset << 2, data, machine().describe_context());

	if (BIT(offset, 0))
		COMBINE_DATA(&m_widget[offset >> 1]);
}

u32 sgi_xbow_device::link_r(offs_t offset)
{
	if (!BIT(offset, 0))
		return 0;

	unsigned const port = offset >> 4;

	switch (BIT(offset, 1, 3))
	{
	case 2: // status
	case 5: // status, clear on read
		return BIT(m_present, port) ? LINK_STATUS_ALIVE : 0;
	case 7: // auxiliary status
		return BIT(m_present, port) ? AUX_PRESENT : 0;
	default:
		return m_link[port][BIT(offset, 1, 3)];
	}
}

void sgi_xbow_device::link_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_REG, "link_w 0x%03x data 0x%08x (%s)\n", 0x100 + (offset << 2), data, machine().describe_context());

	if (BIT(offset, 0))
		COMBINE_DATA(&m_link[offset >> 4][BIT(offset, 1, 3)]);
}
