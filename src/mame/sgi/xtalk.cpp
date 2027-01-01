// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI crosstalk (XIO) slots

**********************************************************************/

#include "emu.h"
#include "xtalk.h"

DEFINE_DEVICE_TYPE(SGI_XTALK_SLOT, sgi_xtalk_slot_device, "sgi_xtalk_slot", "SGI XIO slot")

sgi_xtalk_slot_device::sgi_xtalk_slot_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, SGI_XTALK_SLOT, tag, owner, clock)
	, device_single_card_slot_interface<device_xtalk_interface>(mconfig, *this)
	, m_set_isr_cb(*this)
	, m_clr_isr_cb(*this)
{
}

void sgi_xtalk_slot_device::device_start()
{
}

void sgi_xtalk_slot_device::install(address_space &space, offs_t base)
{
	device_xtalk_interface *const card = get_card_device();

	if (card)
		card->xtalk_install(space, base);
}

device_xtalk_interface::device_xtalk_interface(const machine_config &mconfig, device_t &device)
	: device_interface(device, "xtalk")
	, m_xtalk(dynamic_cast<sgi_xtalk_slot_device *>(device.owner()))
{
}
