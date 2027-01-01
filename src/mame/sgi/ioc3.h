// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI IOC3 I/O controller

**********************************************************************/

#ifndef MAME_SGI_IOC3_H
#define MAME_SGI_IOC3_H

#pragma once

#include "bridge.h"
#include "sgi_nic.h"

#include "bus/pc_kbd/pc_kbdc.h"
#include "machine/ins8250.h"
#include "machine/pci.h"

#include "dinetwork.h"

#include <deque>
#include <vector>

class sgi_ioc3_device
	: public pci_device
	, public device_network_interface
{
public:
	template <typename T>
	sgi_ioc3_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock, T &&bridge_tag, unsigned slot)
		: sgi_ioc3_device(mconfig, tag, owner, clock)
	{
		m_bridge.set_tag(std::forward<T>(bridge_tag));
		m_slot = slot;
	}
	sgi_ioc3_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	// ethernet and super I/O interrupts are separate
	auto out_enet_int_cb() { return m_enet_int_cb.bind(); }
	auto out_sio_int_cb() { return m_sio_int_cb.bind(); }

	// general purpose I/O pins 0 to 8
	template <unsigned Pin> auto in_gpio_cb() { return m_gpio_in_cb[Pin].bind(); }
	template <unsigned Pin> auto out_gpio_cb() { return m_gpio_out_cb[Pin].bind(); }

	// byte bus device selects
	template <unsigned Select> auto in_bytebus_cb() { return m_bytebus_in_cb[Select].bind(); }
	template <unsigned Select> auto out_bytebus_cb() { return m_bytebus_out_cb[Select].bind(); }

	template <typename T> void set_nic_tag(T &&tag) { m_nic.set_tag(std::forward<T>(tag)); }

protected:
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void config_map(address_map &map) override ATTR_COLD;

	// device_network_interface overrides
	virtual void send_complete_cb(int result) override;
	virtual int recv_start_cb(u8 *buf, int length) override;
	virtual void recv_complete_cb(int result) override;

private:
	void mem_map(address_map &map) ATTR_COLD;

	u32 reg_r(offs_t offset);
	void reg_w(offs_t offset, u32 data, u32 mem_mask);
	u32 ssram_r(offs_t offset);
	void ssram_w(offs_t offset, u32 data, u32 mem_mask);
	template <unsigned Port> u8 uart_r(offs_t offset);
	template <unsigned Port> void uart_w(offs_t offset, u8 data);
	template <unsigned Select> u8 bytebus_r(offs_t offset);
	template <unsigned Select> void bytebus_w(offs_t offset, u8 data);
	u8 sio_r(offs_t offset);
	void sio_w(offs_t offset, u8 data);

	template <unsigned Port> void uart_int_w(int state);
	void update_sio_int();
	void update_gpio();

	// serial DMA
	TIMER_CALLBACK_MEMBER(serial_dma);
	void serial_reset(unsigned port);
	u32 serial_ring_mask() const { return BIT(m_reg[0xb4 >> 2], 0) ? 0xff8 : 0x3f8; }
	u64 serial_ring(unsigned port, bool rx) const;

	// PS/2 ports
	struct ps2_port
	{
		emu_timer *timer;
		u32 rx;
		u8 rx_count;
		u16 shift;
		u8 bits;
		u8 state;
		u8 clock;
		u8 data;
	};
	enum ps2_state : u8 { PS2_IDLE, PS2_RX, PS2_TX_REQUEST, PS2_TX };
	template <unsigned Port> void ps2_clock_w(int state);
	template <unsigned Port> void ps2_data_w(int state);
	TIMER_CALLBACK_MEMBER(ps2_timer);
	void ps2_write(unsigned port, u8 data);
	void ps2_lines(unsigned port);
	void ps2_receive(unsigned port, u8 data, bool error);

	// ethernet
	void enet_reset();
	void enet_transmit();
	void enet_receive();
	void enet_int();
	u16 phy_r(unsigned phy, unsigned reg);
	void phy_w(unsigned phy, unsigned reg, u16 data);

	required_device<sgi_bridge_device> m_bridge;
	optional_device<sgi_nic_device> m_nic;
	required_device_array<ns16550_device, 2> m_uart; // a, b
	required_device_array<pc_kbdc_device, 2> m_ps2;  // keyboard, mouse

	devcb_write_line m_enet_int_cb;
	devcb_write_line m_sio_int_cb;
	devcb_read_line::array<9> m_gpio_in_cb;
	devcb_write_line::array<9> m_gpio_out_cb;
	devcb_read8::array<4> m_bytebus_in_cb;
	devcb_write8::array<4> m_bytebus_out_cb;

	emu_timer *m_serial_timer;

	unsigned m_slot;

	u32 m_reg[0x154 / 4];
	u32 m_sio_ir;
	u32 m_sio_ie;
	u32 m_gpcr;
	u16 m_gpdr;
	u8 m_sio_reg[0x170];
	std::unique_ptr<u32[]> m_ssram;

	ps2_port m_port[2];
	bool m_rx_armed[2];

	u16 m_phy_bmcr;
	u16 m_phy_anar;
	std::unique_ptr<u8[]> m_tx_buf;
	bool m_tx_busy;
	bool m_tx_intr;
	std::deque<std::vector<u8>> m_rx_queue;
	u32 m_rx_size;
	u32 m_rx_count;
};

DECLARE_DEVICE_TYPE(SGI_IOC3, sgi_ioc3_device)

#endif // MAME_SGI_IOC3_H
