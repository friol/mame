// license:BSD-3-Clause
// copyright-holders:

#ifndef MAME_MACHINE_SIS5595_H
#define MAME_MACHINE_SIS5595_H

#pragma once

#include "machine/8042kbdc.h"
#include "sis950_lpc.h"


class sis5595_lpc_device : public sis950_lpc_device
{
public:
	template <typename T, typename U> sis5595_lpc_device(
			const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock,
			T &&cpu_tag, U &&flash_tag, uint32_t flash_size)
		: sis5595_lpc_device(mconfig, tag, owner, clock)
	{
		set_ids(0x10390008, 0x01, 0x060100, 0x00);
		set_multifunction_device(true);
		m_host_cpu.set_tag(std::forward<T>(cpu_tag));
		m_flash_rom.set_tag(std::forward<U>(flash_tag));
		m_flash_mask = flash_size - 1;
	}

	sis5595_lpc_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;

	virtual void map_extra(uint64_t memory_window_start, uint64_t memory_window_end, uint64_t memory_offset, address_space *memory_space,
						   uint64_t io_window_start, uint64_t io_window_end, uint64_t io_offset, address_space *io_space) override;

	virtual void config_map(address_map &map) override ATTR_COLD;

private:
	required_device<kbdc8042_device> m_kbdc;

	uint32_t m_flash_mask;
	uint8_t m_apc_regs[6];
	bool m_kbdc_sysflag;
	bool m_kbdc_write_command;
	uint8_t m_regs[0xc0];

	uint8_t regs_r(offs_t offset);
	void regs_w(offs_t offset, uint8_t data);
	void bios_ctrl_w(uint8_t data);
	void isa_ctrl_w(uint8_t data);
	void segments_w(uint8_t data);
	void acpi_base_w(offs_t offset, uint8_t data);
	uint8_t rtc_apc_data_r();
	void rtc_apc_data_w(uint8_t data);
	uint8_t kbdc_status_r();
	void kbdc_command_w(uint8_t data);
	void kbdc_data_w(uint8_t data);

	template <uint32_t Base> void flash_map(address_map &map) ATTR_COLD;
};


class sis5595_pmu_device : public pci_device
{
public:
	sis5595_pmu_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void config_map(address_map &map) override ATTR_COLD;

private:
	uint8_t m_regs[0xc0];

	uint8_t regs_r(offs_t offset);
	void regs_w(offs_t offset, uint8_t data);
};

DECLARE_DEVICE_TYPE(SIS5595_LPC, sis5595_lpc_device)
DECLARE_DEVICE_TYPE(SIS5595_PMU, sis5595_pmu_device)

#endif // MAME_MACHINE_SIS5595_H
