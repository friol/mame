// license:BSD-3-Clause
// copyright-holders:

#ifndef MAME_MACHINE_SIS5591_HOST_H
#define MAME_MACHINE_SIS5591_HOST_H

#pragma once

#include "pci.h"

#include <vector>


class sis5591_host_device : public pci_host_device
{
public:
	template <typename T> sis5591_host_device(
		const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock,
		T &&cpu_tag, int ram_size
	) : sis5591_host_device(mconfig, tag, owner, clock)
	{
		set_ids(0x10395591, 0x02, 0x060000, 0x00);
		set_multifunction_device(true);
		m_host_cpu.set_tag(std::forward<T>(cpu_tag));
		set_ram_size(ram_size);
	}

	sis5591_host_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock);

	void set_ram_size(int ram_size) { m_ram_size = ram_size; }

	void smi_act_w(int state);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual bool map_first() const override { return true; }

	virtual void map_extra(uint64_t memory_window_start, uint64_t memory_window_end, uint64_t memory_offset, address_space *memory_space,
						   uint64_t io_window_start, uint64_t io_window_end, uint64_t io_offset, address_space *io_space) override;

	virtual void config_map(address_map &map) override ATTR_COLD;

	virtual uint8_t capptr_r() override;

private:
	required_device<cpu_device> m_host_cpu;
	std::vector<uint32_t> m_ram;
	int m_ram_size;

	uint8_t m_regs[0xb0];
	uint8_t m_agp_command[4];
	uint32_t m_gfx_window;
	bool m_smiact;

	uint8_t regs_r(offs_t offset);
	void regs_w(offs_t offset, uint8_t data);
	void dram_type_w(offs_t offset, uint8_t data);
	uint8_t dram_status_r();
	void smram_w(uint8_t data);
	void shadow_w(offs_t offset, uint8_t data);

	uint32_t gfx_window_r();
	void gfx_window_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0);
	uint32_t agp_id_r();
	uint32_t agp_status_r();
	uint8_t agp_command_r(offs_t offset);
	void agp_command_w(offs_t offset, uint8_t data);

	void map_shadow(address_space *memory_space, offs_t start, offs_t end, bool read_enable, bool write_enable);
};


class sis5591_agp_device : public pci_bridge_device
{
public:
	sis5591_agp_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

protected:
	virtual void device_start() override ATTR_COLD;
};

DECLARE_DEVICE_TYPE(SIS5591_HOST, sis5591_host_device)
DECLARE_DEVICE_TYPE(SIS5591_AGP, sis5591_agp_device)

#endif // MAME_MACHINE_SIS5591_HOST_H
