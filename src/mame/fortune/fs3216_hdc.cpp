// license:BSD-3-Clause
// copyright-holders:friol
/****************************************************************************

    Fortune Systems 32:16 hard disk controller (high-level emulation)

    This is a Western Digital WD1001-CLB board: a WD1001 made to fit the
    Fortune Common Logic Board bus, with an 8X305 processor and DMA. Up to
    four ST-506 drives can be attached.

    The register layout was worked out from the boot ROM on the board and
    from the disk driver in the FOR:PRO kernel. All registers are 16 bits
    wide.

        offset  read                    write
        0                               write precomp cylinder / 4, vector
        2       -, current sector       sector count, first sector
        4                               SDH (as WD1001)
        6                               cylinder
        8                               DMA address, high word
        a                               DMA address, low word
        c       status, error           command

    The error byte is that of the WD1001. The status byte is not:

        7   error
        6   drive ready
        5   write fault
        4   seek complete
        3   data request
        2   corrected data

    The commands are those of the WD1001, with bit 3 of the read command
    apparently selecting DMA and bit 2 selecting multiple sectors.

    TODO:
    - low-level emulation using the 8X305 program
    - bad block marks and the interleave table when formatting

****************************************************************************/

#include "emu.h"
#include "fs3216_hdc.h"

#define VERBOSE 0
#include "logmacro.h"


DEFINE_DEVICE_TYPE(FS3216_HDC, fs3216_hdc_device, "fs3216_hdc", "Fortune Systems WD1001-CLB Hard Disk Controller (HLE)")


namespace {

enum : u8
{
	STATUS_ERR = 0x80,
	STATUS_RDY = 0x40,
	STATUS_SC  = 0x10,

	ERROR_ABORT = 0x04,
	ERROR_IDNF  = 0x10,
	ERROR_DATA  = 0x40
};

} // anonymous namespace


fs3216_hdc_device::fs3216_hdc_device(machine_config const &mconfig, char const *tag, device_t *owner, u32 clock)
	: device_t(mconfig, FS3216_HDC, tag, owner, clock)
	, m_hdd(*this, "%u", 0U)
	, m_dma(*this, finder_base::DUMMY_TAG, -1)
	, m_irq_cb(*this)
	, m_timer(nullptr)
	, m_vector(0)
	, m_precomp(0)
	, m_count(0)
	, m_sector(0)
	, m_sdh(0)
	, m_cylinder(0)
	, m_dma_address(0)
	, m_command(0)
	, m_error(0)
{
}

void fs3216_hdc_device::device_add_mconfig(machine_config &config)
{
	for (auto &hdd : m_hdd)
		HARDDISK(config, hdd, 0);
}

void fs3216_hdc_device::map(address_map &map)
{
	map(0x0, 0x1).w(FUNC(fs3216_hdc_device::vector_w));
	map(0x2, 0x3).rw(FUNC(fs3216_hdc_device::sector_r), FUNC(fs3216_hdc_device::sector_w));
	map(0x4, 0x5).w(FUNC(fs3216_hdc_device::sdh_w));
	map(0x6, 0x7).w(FUNC(fs3216_hdc_device::cylinder_w));
	map(0x8, 0xb).w(FUNC(fs3216_hdc_device::dma_address_w));
	map(0xc, 0xd).r(FUNC(fs3216_hdc_device::status_r));
	map(0xd, 0xd).w(FUNC(fs3216_hdc_device::command_w));
}

void fs3216_hdc_device::device_start()
{
	m_timer = timer_alloc(FUNC(fs3216_hdc_device::process), this);

	save_item(NAME(m_vector));
	save_item(NAME(m_precomp));
	save_item(NAME(m_count));
	save_item(NAME(m_sector));
	save_item(NAME(m_sdh));
	save_item(NAME(m_cylinder));
	save_item(NAME(m_dma_address));
	save_item(NAME(m_command));
	save_item(NAME(m_error));
}

void fs3216_hdc_device::device_reset()
{
	m_timer->adjust(attotime::never);
	m_command = 0;
	m_error = 0;
	m_irq_cb(0);
}

void fs3216_hdc_device::vector_w(offs_t offset, u16 data, u16 mem_mask)
{
	if (ACCESSING_BITS_0_7)
		m_vector = data & 0xff;
	if (ACCESSING_BITS_8_15)
		m_precomp = data >> 8;
}

u16 fs3216_hdc_device::sector_r()
{
	return (m_count << 8) | m_sector;
}

void fs3216_hdc_device::sector_w(offs_t offset, u16 data, u16 mem_mask)
{
	if (ACCESSING_BITS_0_7)
		m_sector = data & 0xff;
	if (ACCESSING_BITS_8_15)
		m_count = data >> 8;
}

void fs3216_hdc_device::sdh_w(offs_t offset, u16 data, u16 mem_mask)
{
	if (ACCESSING_BITS_0_7)
		m_sdh = data & 0xff;
}

void fs3216_hdc_device::cylinder_w(offs_t offset, u16 data, u16 mem_mask)
{
	COMBINE_DATA(&m_cylinder);
}

void fs3216_hdc_device::dma_address_w(offs_t offset, u16 data, u16 mem_mask)
{
	unsigned const shift = BIT(offset, 0) ? 0 : 16;
	m_dma_address = (m_dma_address & ~(u32(mem_mask) << shift)) | (u32(data & mem_mask) << shift);
}

u16 fs3216_hdc_device::status_r()
{
	u8 status = 0;
	if (selected_drive()->exists())
		status |= STATUS_RDY | STATUS_SC;
	if (m_error)
		status |= STATUS_ERR;

	if (!machine().side_effects_disabled())
		m_irq_cb(0);

	return (status << 8) | m_error;
}

bool fs3216_hdc_device::present() const
{
	for (auto &hdd : m_hdd)
	{
		if (hdd->exists())
			return true;
	}
	return false;
}

void fs3216_hdc_device::command_w(u8 data)
{
	LOG("%s: command %02x sdh %02x cylinder %u sector %u count %u address %06x\n", machine().describe_context(),
			data, m_sdh, m_cylinder, m_sector, m_count, m_dma_address);

	m_irq_cb(0);
	m_command = data;
	m_error = 0;

	// nominal seek and rotational delay
	m_timer->adjust(attotime::from_msec(4));
}

harddisk_image_device *fs3216_hdc_device::selected_drive()
{
	return m_hdd[BIT(m_sdh, 3, 2)];
}

bool fs3216_hdc_device::lba(u32 &result)
{
	hard_disk_file::info const &info = selected_drive()->get_info();
	unsigned const head = BIT(m_sdh, 0, 3);
	if (m_cylinder >= info.cylinders || head >= info.heads || m_sector >= info.sectors)
		return false;

	result = (m_cylinder * info.heads + head) * info.sectors + m_sector;
	return true;
}

bool fs3216_hdc_device::transfer_sector()
{
	u32 block;
	if (selected_drive()->get_info().sectorbytes != SECTOR_SIZE || !lba(block))
	{
		finish(ERROR_IDNF);
		return false;
	}

	u8 buffer[SECTOR_SIZE];
	if (BIT(m_command, 4))
	{
		for (unsigned i = 0; i < SECTOR_SIZE; i++)
			buffer[i] = m_dma->read_byte(m_dma_address + i);
		if (!selected_drive()->write(block, buffer))
		{
			finish(ERROR_ABORT);
			return false;
		}
	}
	else
	{
		if (!selected_drive()->read(block, buffer))
		{
			finish(ERROR_DATA);
			return false;
		}
		for (unsigned i = 0; i < SECTOR_SIZE; i++)
			m_dma->write_byte(m_dma_address + i, buffer[i]);
	}
	return true;
}

void fs3216_hdc_device::format_track()
{
	u8 buffer[SECTOR_SIZE];
	std::fill(std::begin(buffer), std::end(buffer), 0xe5);

	unsigned const sectors = selected_drive()->get_info().sectors;
	for (m_sector = 0; m_sector < sectors; m_sector++)
	{
		u32 block;
		if (!lba(block))
			return finish(ERROR_IDNF);
		if (!selected_drive()->write(block, buffer))
			return finish(ERROR_ABORT);
	}
	finish(0);
}

void fs3216_hdc_device::finish(u8 error)
{
	if (error)
		LOG("command %02x failed with error %02x\n", m_command, error);
	m_error = error;
	m_irq_cb(1);
}

TIMER_CALLBACK_MEMBER(fs3216_hdc_device::process)
{
	if (!selected_drive()->exists())
	{
		finish(ERROR_ABORT);
		return;
	}

	switch (m_command & 0xf0)
	{
	case 0x10: // restore
		m_cylinder = 0;
		finish(0);
		break;

	case 0x20: // read
	case 0x30: // write
		if (transfer_sector())
		{
			m_dma_address += SECTOR_SIZE;
			if (BIT(m_command, 2) && --m_count)
			{
				m_sector++;
				m_timer->adjust(attotime::from_usec(980)); // one sector at 3600 rpm
			}
			else
				finish(0);
		}
		break;

	case 0x50: // format
		format_track();
		break;

	case 0x70: // seek
		finish(m_cylinder < selected_drive()->get_info().cylinders ? 0 : ERROR_IDNF);
		break;

	default:
		logerror("unknown command %02x\n", m_command);
		finish(ERROR_ABORT);
		break;
	}
}
