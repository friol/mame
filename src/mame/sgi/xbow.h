// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI XBOW (crossbow) crosstalk crossbar

**********************************************************************/

#ifndef MAME_SGI_XBOW_H
#define MAME_SGI_XBOW_H

#pragma once

class sgi_xbow_device : public device_t
{
public:
	sgi_xbow_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	// configure widgets present on ports 8 to 15
	void set_present(unsigned widget) { m_present |= 1U << (widget & 7); }

	void map(address_map &map) ATTR_COLD;

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	u32 widget_r(offs_t offset);
	void widget_w(offs_t offset, u32 data, u32 mem_mask);
	u32 link_r(offs_t offset);
	void link_w(offs_t offset, u32 data, u32 mem_mask);

	u8 m_present;

	u32 m_widget[32];
	u32 m_link[8][8];
};

DECLARE_DEVICE_TYPE(SGI_XBOW, sgi_xbow_device)

#endif // MAME_SGI_XBOW_H
