// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI BRIDGE crosstalk to PCI bridge

**********************************************************************/

#ifndef MAME_SGI_BRIDGE_H
#define MAME_SGI_BRIDGE_H

#pragma once

#include "sgi_nic.h"

#include "machine/pci.h"

class sgi_bridge_device : public device_t
{
public:
	template <typename T, typename U>
	sgi_bridge_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock, u8 widget, T &&cpu_tag, U &&pci_tag)
		: sgi_bridge_device(mconfig, tag, owner, clock)
	{
		m_widget_id = widget;
		m_xio.set_tag(std::forward<T>(cpu_tag), 0);
		m_pci.set_tag(std::forward<U>(pci_tag));
	}
	sgi_bridge_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	auto out_set_isr_cb() { return m_set_isr_cb.bind(); }
	auto out_clr_isr_cb() { return m_clr_isr_cb.bind(); }

	template <typename T> void set_nic_tag(T &&tag) { m_nic.set_tag(std::forward<T>(tag)); }

	// widget registers and the small window
	void map(address_map &map) ATTR_COLD;
	// views of the PCI memory and I/O spaces in the large window
	void pci_mem_map(address_map &map) ATTR_COLD;
	void pci_io_map(address_map &map) ATTR_COLD;

	template <unsigned Line> void int_w(int state) { set_int(Line, state); }

	// PCI bus master access, including 64-bit (dual address cycle) addresses
	u32 dma_r(unsigned slot, u64 address, u32 mem_mask = ~u32(0));
	void dma_w(unsigned slot, u64 address, u32 data, u32 mem_mask = ~u32(0));

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	void set_int(unsigned line, int state);
	void update_int(u32 previous);

	u32 widget_r(offs_t offset);
	void widget_w(offs_t offset, u32 data, u32 mem_mask);
	u64 ate_r(offs_t offset);
	void ate_w(offs_t offset, u64 data, u64 mem_mask);
	u32 config_r(offs_t offset, u32 mem_mask);
	void config_w(offs_t offset, u32 data, u32 mem_mask);
	u32 config1_r(offs_t offset, u32 mem_mask);
	void config1_w(offs_t offset, u32 data, u32 mem_mask);
	template <unsigned Slot> u32 devio_r(offs_t offset, u32 mem_mask);
	template <unsigned Slot> void devio_w(offs_t offset, u32 data, u32 mem_mask);
	template <unsigned Space> u32 pci_r(offs_t offset, u32 mem_mask);
	template <unsigned Space> void pci_w(offs_t offset, u32 data, u32 mem_mask);

	bool dma_translate(unsigned slot, u64 &address, bool &swap);

	required_address_space m_xio;
	required_device<pci_root_device> m_pci;
	optional_device<sgi_nic_device> m_nic;

	devcb_write8 m_set_isr_cb;
	devcb_write8 m_clr_isr_cb;

	u8 m_widget_id;

	u32 m_reg[0x80];
	u32 m_isr;
	u8 m_int_line;
	u64 m_ate[128];
};

DECLARE_DEVICE_TYPE(SGI_BRIDGE, sgi_bridge_device)

#endif // MAME_SGI_BRIDGE_H
