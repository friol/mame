// license:BSD-3-Clause
// copyright-holders:friol
/*********************************************************************

    quickdisk.h

    Mitsumi Quick Disk drive (2.8" disks)

*********************************************************************/

#ifndef MAME_IMAGEDEV_QUICKDISK_H
#define MAME_IMAGEDEV_QUICKDISK_H

#pragma once

#include "floppy.h"


class quickdisk_image_device : public floppy_image_device
{
public:
	quickdisk_image_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);
	virtual ~quickdisk_image_device();

	virtual std::pair<std::error_condition, std::string> call_load() override;
	virtual std::pair<std::error_condition, std::string> call_create(int format_type, util::option_resolution *format_options) override;
	virtual void call_unload() override;
	virtual const char *image_interface() const noexcept override { return "quickdisk"; }

	// active low like the other drives: ready_r() is 0 while the head is over the data area
	virtual void mon_w(int state) override;

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual void device_post_load() override;
	virtual void setup_characteristics() override;

private:
	TIMER_CALLBACK_MEMBER(head_moved);
	void return_head();
	void stop();

	emu_timer *m_head_timer = nullptr;
	int m_motor = 1;
};


DECLARE_DEVICE_TYPE(QUICKDISK, quickdisk_image_device)

#endif // MAME_IMAGEDEV_QUICKDISK_H
