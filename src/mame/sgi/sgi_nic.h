// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI Number-In-a-Can

**********************************************************************/

#ifndef MAME_SGI_SGI_NIC_H
#define MAME_SGI_SGI_NIC_H

#pragma once

#include <string_view>
#include <vector>

class sgi_nic_device : public device_t
{
public:
	sgi_nic_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	// 1-Wire bus participants, call during machine configuration
	void add_serial(u64 serial);
	void add_part(u64 serial, std::string_view part_number, std::string_view name, std::string_view board_serial, std::string_view revision);
	void add_eaddr(u64 serial, u64 eaddr);

	// microlan control register
	u32 read();
	void write(u32 data);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	struct part
	{
		u8 rom[8];
		std::vector<u8> data;
		std::vector<u8> status;
	};

	enum state : u8
	{
		IDLE,
		ROM_COMMAND,
		ROM_READ,
		ROM_MATCH,
		ROM_SEARCH,
		MEM_COMMAND,
		MEM_ADDRESS,
		MEM_READ,
	};

	int slot(int data);
	bool rom_bit(part const &p, unsigned bit) const { return BIT(p.rom[bit >> 3], bit & 7); }
	static u8 crc8(u8 const *data, unsigned length);
	part &add(u8 family, u64 serial);
	u8 mem_byte();

	std::vector<part> m_part;
	std::unique_ptr<bool []> m_active;

	u8 m_data;
	u8 m_state;
	u8 m_shift;
	u8 m_count;
	u8 m_phase;
	u8 m_command;
	u16 m_address;
	u8 m_crc;
	u32 m_position;
};

DECLARE_DEVICE_TYPE(SGI_NIC, sgi_nic_device)

#endif // MAME_SGI_SGI_NIC_H
