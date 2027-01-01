// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI crosstalk (XIO) slots

**********************************************************************/

#ifndef MAME_SGI_XTALK_H
#define MAME_SGI_XTALK_H

#pragma once

class device_xtalk_interface;

class sgi_xtalk_slot_device : public device_t, public device_single_card_slot_interface<device_xtalk_interface>
{
public:
	template <typename T>
	sgi_xtalk_slot_device(const machine_config &mconfig, const char *tag, device_t *owner, T &&options, const char *default_option)
		: sgi_xtalk_slot_device(mconfig, tag, owner)
	{
		option_reset();
		options(*this);
		set_default_option(default_option);
		set_fixed(false);
	}
	sgi_xtalk_slot_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	// interrupt packets sent to the host widget, the data is the vector
	auto out_set_isr_cb() { return m_set_isr_cb.bind(); }
	auto out_clr_isr_cb() { return m_clr_isr_cb.bind(); }

	bool present() const { return get_card_device() != nullptr; }

	// install the 16MiB widget window
	void install(address_space &space, offs_t base) ATTR_COLD;

	void set_isr(u8 vector) { m_set_isr_cb(vector); }
	void clr_isr(u8 vector) { m_clr_isr_cb(vector); }

protected:
	virtual void device_start() override ATTR_COLD;

private:
	devcb_write8 m_set_isr_cb;
	devcb_write8 m_clr_isr_cb;
};

class device_xtalk_interface : public device_interface
{
public:
	virtual void xtalk_install(address_space &space, offs_t base) = 0;

protected:
	device_xtalk_interface(const machine_config &mconfig, device_t &device);

	sgi_xtalk_slot_device *m_xtalk;
};

DECLARE_DEVICE_TYPE(SGI_XTALK_SLOT, sgi_xtalk_slot_device)

#endif // MAME_SGI_XTALK_H
