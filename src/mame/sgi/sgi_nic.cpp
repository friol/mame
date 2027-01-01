// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI Number-In-a-Can

    High-level emulation of the Dallas 1-Wire ("MicroLAN") bus master
    present in several SGI chips (HEART, BRIDGE, IOC3, HUB), together with
    the add-only memories identifying the boards connected to the bus.

    The control register triggers one time slot per write

      write  19:10  pulse width in microseconds
              9:2   sample delay in microseconds
      read      1   done
                0   sampled data

    TODO:
    - none of the parts are dumped, contents are made up
    - time slots complete immediately

**********************************************************************/

#include "emu.h"
#include "sgi_nic.h"

#define LOG_CMD  (1U << 1)

#define VERBOSE  (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(SGI_NIC, sgi_nic_device, "sgi_nic", "SGI Number-In-a-Can")

sgi_nic_device::sgi_nic_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, SGI_NIC, tag, owner, clock)
{
}

void sgi_nic_device::device_start()
{
	m_active = make_unique_clear<bool []>(m_part.size() + 1);

	save_pointer(NAME(m_active), m_part.size() + 1);
	save_item(NAME(m_data));
	save_item(NAME(m_state));
	save_item(NAME(m_shift));
	save_item(NAME(m_count));
	save_item(NAME(m_phase));
	save_item(NAME(m_command));
	save_item(NAME(m_address));
	save_item(NAME(m_crc));
	save_item(NAME(m_position));
}

void sgi_nic_device::device_reset()
{
	m_data = 1;
	m_state = IDLE;
	m_shift = 0;
	m_count = 0;
	m_phase = 0;
	m_command = 0;
	m_address = 0;
	m_crc = 0;
	m_position = 0;
}

static u8 crc8_update(u8 crc, u8 data)
{
	for (unsigned i = 0; i < 8; i++)
	{
		bool const feedback = BIT(crc ^ data, 0);

		crc >>= 1;
		if (feedback)
			crc ^= 0x8c;
		data >>= 1;
	}

	return crc;
}

static u16 crc16_update(u16 crc, u8 data)
{
	crc ^= data;
	for (unsigned i = 0; i < 8; i++)
		crc = BIT(crc, 0) ? (crc >> 1) ^ 0xa001 : crc >> 1;

	return crc;
}

u8 sgi_nic_device::crc8(u8 const *data, unsigned length)
{
	u8 crc = 0;
	while (length--)
		crc = crc8_update(crc, *data++);

	return crc;
}

sgi_nic_device::part &sgi_nic_device::add(u8 family, u64 serial)
{
	part &p = m_part.emplace_back();

	p.rom[0] = family;
	for (unsigned i = 0; i < 6; i++)
		p.rom[i + 1] = serial >> (i * 8);
	p.rom[7] = crc8(p.rom, 7);

	return p;
}

// serial number only (DS2401)
void sgi_nic_device::add_serial(u64 serial)
{
	add(0x01, serial);
}

// DS2505 holding manufacturing data in the first two pages
void sgi_nic_device::add_part(u64 serial, std::string_view part_number, std::string_view name, std::string_view board_serial, std::string_view revision)
{
	part &p = add(0x0b, serial);

	p.data.assign(2048, 0xff);
	p.status.assign(0x140, 0xff);

	auto const text = [&p] (unsigned offset, unsigned length, std::string_view value)
	{
		for (unsigned i = 0; i < length; i++)
			p.data[offset + i] = (i < value.length()) ? value[i] : ' ';
	};

	// page 0: format, serial number and first part of the part number
	p.data[0x00] = 0x01;
	text(0x01, 10, board_serial);
	text(0x0b, 19, part_number);

	// page 1: last part of the part number, revision, group, capability, variety and name
	text(0x20, 6, (part_number.length() > 19) ? part_number.substr(19) : std::string_view());
	text(0x26, 4, revision);
	std::fill_n(&p.data[0x2a], 6, 0x00);
	text(0x30, 14, name);

	// each page ends with an inverted crc16
	for (unsigned page = 0; page < 0x40; page += 0x20)
	{
		u16 crc = 0;
		for (unsigned i = 0; i < 30; i++)
			crc = crc16_update(crc, p.data[page + i]);
		crc = ~crc;
		p.data[page + 30] = u8(crc);
		p.data[page + 31] = crc >> 8;
	}
}

// DS2502 holding an ethernet address
void sgi_nic_device::add_eaddr(u64 serial, u64 eaddr)
{
	part &p = add(0x09, serial);

	p.data.assign(128, 0xff);
	p.status.assign(8, 0xff);

	// length, project number, address (least significant byte first), inverted crc16
	u8 const project[] = { 0x0a, 0x29, 0x11, 0x00, 0x00 };
	std::copy(std::begin(project), std::end(project), p.data.begin());
	for (unsigned i = 0; i < 6; i++)
		p.data[5 + i] = eaddr >> (i * 8);

	u16 crc = 0;
	for (unsigned i = 0; i < 11; i++)
		crc = crc16_update(crc, p.data[i]);
	crc = ~crc;
	p.data[11] = u8(crc);
	p.data[12] = crc >> 8;
}

// line level presented by the active parts for one time slot
int sgi_nic_device::slot(int data)
{
	int result = 1;

	switch (m_state)
	{
	case ROM_COMMAND:
	case MEM_COMMAND:
	case MEM_ADDRESS:
		m_shift = (m_shift >> 1) | (data << 7);
		if (++m_count < 8)
			break;

		m_count = 0;
		if (m_state == ROM_COMMAND)
		{
			switch (m_shift)
			{
			case 0x0f: // read rom (compatible)
			case 0x33: // read rom
				m_state = ROM_READ;
				break;
			case 0x55: // match rom
				m_state = ROM_MATCH;
				break;
			case 0xcc: // skip rom
				m_state = MEM_COMMAND;
				break;
			case 0xf0: // search rom
				m_state = ROM_SEARCH;
				m_phase = 0;
				break;
			default:
				logerror("unknown rom command 0x%02x (%s)\n", m_shift, machine().describe_context());
				m_state = IDLE;
				break;
			}
		}
		else if (m_state == MEM_COMMAND)
		{
			LOGMASKED(LOG_CMD, "memory command 0x%02x (%s)\n", m_shift, machine().describe_context());
			m_command = m_shift;
			m_crc = crc8_update(0, m_shift);
			m_phase = 0;
			m_state = MEM_ADDRESS;
		}
		else
		{
			m_crc = crc8_update(m_crc, m_shift);
			if (!m_phase)
			{
				m_address = m_shift;
				m_phase = 1;
			}
			else
			{
				m_address |= u16(m_shift) << 8;
				LOGMASKED(LOG_CMD, "memory address 0x%04x (%s)\n", m_address, machine().describe_context());
				m_position = 0;
				m_state = MEM_READ;
			}
		}
		break;

	case ROM_READ:
		for (unsigned i = 0; i < m_part.size(); i++)
			if (m_active[i])
				result &= rom_bit(m_part[i], m_count);
		if (++m_count == 64)
		{
			m_count = 0;
			m_state = MEM_COMMAND;
		}
		break;

	case ROM_MATCH:
		for (unsigned i = 0; i < m_part.size(); i++)
			if (rom_bit(m_part[i], m_count) != data)
				m_active[i] = false;
		if (++m_count == 64)
		{
			m_count = 0;
			m_state = MEM_COMMAND;
		}
		break;

	case ROM_SEARCH:
		// each bit is sent true and complemented, then the master selects the branch
		for (unsigned i = 0; i < m_part.size(); i++)
		{
			if (!m_active[i])
				continue;

			bool const bit = rom_bit(m_part[i], m_count);
			if (m_phase < 2)
				result &= bit ^ m_phase;
			else if (bit != data)
				m_active[i] = false;
		}
		if (++m_phase == 3)
		{
			m_phase = 0;
			if (++m_count == 64)
			{
				m_count = 0;
				m_state = MEM_COMMAND;
			}
		}
		break;

	case MEM_READ:
		if (!m_count)
			m_shift = mem_byte();
		result = BIT(m_shift, m_count);
		m_count = (m_count + 1) & 7;
		break;

	default:
		break;
	}

	return result;
}

// next byte in the stream returned by the active part for the current memory command
u8 sgi_nic_device::mem_byte()
{
	for (unsigned i = 0; i < m_part.size(); i++)
	{
		if (!m_active[i])
			continue;

		part const &p = m_part[i];
		bool const ds2502 = p.rom[0] == 0x09;
		u32 position = m_position++;

		switch (m_command)
		{
		case 0xf0: // read memory
		case 0xaa: // read status
			{
				std::vector<u8> const &source = (m_command == 0xf0) ? p.data : p.status;

				// the DS2505 follows every eight bytes of status with an inverted crc16
				if (!ds2502 && m_command == 0xaa)
				{
					u32 const base = (m_address & ~7) + (position / 10) * 8;

					position %= 10;
					if (base + 8 > source.size())
						break;
					if (position < 8)
						return source[base + position];

					u16 crc = 0;
					if (base == (m_address & ~7))
					{
						crc = crc16_update(crc, m_command);
						crc = crc16_update(crc, u8(m_address));
						crc = crc16_update(crc, m_address >> 8);
					}
					for (unsigned j = 0; j < 8; j++)
						crc = crc16_update(crc, source[base + j]);
					crc = ~crc;
					return crc >> ((position - 8) * 8);
				}

				// the DS2502 first confirms the command and address
				if (ds2502 && !position--)
					return m_crc;

				u32 const offset = m_address + position;
				if (offset < source.size())
					return source[offset];

				if (ds2502 && offset == source.size())
				{
					u8 crc = 0;
					for (u32 j = m_address; j < source.size(); j++)
						crc = crc8_update(crc, source[j]);
					return crc;
				}
			}
			break;

		case 0xc3: // read data and generate crc
			if (ds2502 && !position--)
				return m_crc;
			else
			{
				u32 const page = (m_address & ~0x1f) + (position / 33) * 32;
				if (position % 33 < 32)
				{
					if (page + (position % 33) < p.data.size())
						return p.data[page + (position % 33)];
				}
				else if (page + 32 <= p.data.size())
					return crc8(&p.data[page], 32);
			}
			break;

		case 0xa5: // extended read memory
			if (!ds2502)
			{
				// redirection byte, inverted crc16, page data, inverted crc16
				u32 const page = (m_address & ~0x1f) + (position / 37) * 32;
				u8 const redirect = 0xff;

				position %= 37;
				if (page + 32 > p.data.size())
					break;

				if (position == 0)
					return redirect;
				else if (position < 3)
				{
					u16 crc = 0;
					if (page == (m_address & ~0x1f))
					{
						crc = crc16_update(crc, m_command);
						crc = crc16_update(crc, u8(m_address));
						crc = crc16_update(crc, m_address >> 8);
					}
					crc = ~crc16_update(crc, redirect);
					return crc >> ((position - 1) * 8);
				}
				else if (position < 35)
					return p.data[page + position - 3];
				else
				{
					u16 crc = 0;
					for (unsigned j = 0; j < 32; j++)
						crc = crc16_update(crc, p.data[page + j]);
					crc = ~crc;
					return crc >> ((position - 35) * 8);
				}
			}
			break;

		default:
			logerror("unknown memory command 0x%02x (%s)\n", m_command, machine().describe_context());
			break;
		}
	}

	return 0xff;
}

u32 sgi_nic_device::read()
{
	return 0x2 | m_data;
}

void sgi_nic_device::write(u32 data)
{
	unsigned const pulse = BIT(data, 10, 10);

	if (!pulse)
		return;

	if (pulse >= 400)
	{
		// reset, parts respond by pulling the line low
		std::fill_n(m_active.get(), m_part.size(), true);

		m_data = m_part.empty();
		m_state = ROM_COMMAND;
		m_count = 0;
	}
	else
		// a short pulse writes one, or starts a read slot
		m_data = slot(pulse < 20 ? 1 : 0) & (pulse < 20 ? 1 : 0);
}
