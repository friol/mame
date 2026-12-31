// license:BSD-3-Clause
// copyright-holders:friol
#ifndef MAME_FORTUNE_FS3216_HDC_H
#define MAME_FORTUNE_FS3216_HDC_H

#pragma once

#include "imagedev/harddriv.h"


class fs3216_hdc_device : public device_t
{
public:
	fs3216_hdc_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock = 0);

	template <typename T> void set_dma_space(T &&tag, int spacenum) { m_dma.set_tag(std::forward<T>(tag), spacenum); }
	auto irq_callback() { return m_irq_cb.bind(); }

	void map(address_map &map) ATTR_COLD;

	u8 vector_r() const { return m_vector; }
	bool present() const; // the board is considered not installed if there are no disks

protected:
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	static constexpr unsigned SECTOR_SIZE = 512;

	void vector_w(offs_t offset, u16 data, u16 mem_mask);
	u16 sector_r();
	void sector_w(offs_t offset, u16 data, u16 mem_mask);
	void sdh_w(offs_t offset, u16 data, u16 mem_mask);
	void cylinder_w(offs_t offset, u16 data, u16 mem_mask);
	void dma_address_w(offs_t offset, u16 data, u16 mem_mask);
	u16 status_r();
	void command_w(u8 data);

	harddisk_image_device *selected_drive();
	bool lba(u32 &result);
	bool transfer_sector();
	void format_track();
	void finish(u8 error);
	TIMER_CALLBACK_MEMBER(process);

	required_device_array<harddisk_image_device, 4> m_hdd;
	required_address_space m_dma;
	devcb_write_line m_irq_cb;

	emu_timer *m_timer;

	u8 m_vector;
	u8 m_precomp;
	u8 m_count;
	u8 m_sector;
	u8 m_sdh;
	u16 m_cylinder;
	u32 m_dma_address;
	u8 m_command;
	u8 m_error;
};

DECLARE_DEVICE_TYPE(FS3216_HDC, fs3216_hdc_device)

#endif // MAME_FORTUNE_FS3216_HDC_H
