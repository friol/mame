// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Terak "QX" single density floppy disk controller

    Up to four 8" drives, IBM 3740 format (FM, 77 tracks of 26 sectors of
    128 bytes).  No schematics or register description are available; the
    interface below is what the boot ROM and the RT-11 QX.SYS handler use.

    177000  control/status
        0       go (write only)
        1-3     function: 0 none, 1 delay, 2 step in, 3 step out, 4 read ID,
                5 read sector, 6 write sector, 7 write deleted sector
        4       head load
        6       interrupt enable (vector 250)
        7       done
        8-9     drive select (write only)
        9       track 0 (read only)
        10      deleted data mark read
        11      write protected
        12      data CRC error
        14      ID or data address mark not found
        15      any error, or the selected drive is not ready

    177002  data
        Read ID leaves the track number (low byte) and sector number (high
        byte) here.  Read and write sector use it as a port to a 64-word
        buffer, whose pointer is reset by any write to the control register.
        The data of a sector stays readable until the next read ID; the mini-
        Unix driver writes the control register before reading it.

    Read and write sector act on the ID field found by the preceding read ID.
    Bit 13, probably late data, is never set.  The meanings of bits 10, 12 and
    14 follow the Terak support of the bk-emulator project and agree with how
    the drivers test them.

    The function times are guesses.  QX.SYS waits two
    delays between read ID commands, so two of them must be shorter than a
    sector, and it waits 25 after loading the head.

***************************************************************************/

#include "emu.h"
#include "terak_qx.h"

#include "imagedev/floppy.h"
#include "machine/fdc_pll.h"
#include "machine/pdp11.h"
#include "machine/z80daisy.h"

#include "formats/imd_dsk.h"

#include "hashing.h"

#define LOG_REGS    (1U << 1)

//#define VERBOSE (LOG_GENERAL | LOG_REGS)
#include "logmacro.h"

#define LOGREGS(...)    LOGMASKED(LOG_REGS, __VA_ARGS__)


namespace {

class terak_qx_device : public device_t, public device_qbus_card_interface
{
public:
	terak_qx_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock);

protected:
	// device_t implementation
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;
	virtual void device_add_mconfig(machine_config &config) override ATTR_COLD;

	// device_qbus_card_interface implementation
	virtual int z80daisy_irq_state() override;
	virtual int z80daisy_irq_ack() override;

private:
	static constexpr uint16_t QXCSR_GO       = 0000001;
	static constexpr uint16_t QXCSR_FUNCTION = 0000016;
	static constexpr uint16_t QXCSR_HDLOAD   = 0000020;
	static constexpr uint16_t QXCSR_IE       = 0000100;
	static constexpr uint16_t QXCSR_DONE     = 0000200;
	static constexpr uint16_t QXCSR_TRK0     = 0001000;
	static constexpr uint16_t QXCSR_DELETED  = 0002000;
	static constexpr uint16_t QXCSR_WP       = 0004000;
	static constexpr uint16_t QXCSR_CRC      = 0010000;
	static constexpr uint16_t QXCSR_RNF      = 0040000;
	static constexpr uint16_t QXCSR_ERR      = 0100000;
	static constexpr uint16_t QXCSR_RW       = QXCSR_FUNCTION | QXCSR_HDLOAD | QXCSR_IE;

	enum { FN_NONE, FN_DELAY, FN_STEP_IN, FN_STEP_OUT, FN_READ_ID, FN_READ, FN_WRITE, FN_WRITE_DELETED };

	// raw FM address marks (data and clock bits)
	static constexpr uint16_t MARK_ID = 0xf57e;
	static constexpr uint16_t MARK_DATA = 0xf56f;
	static constexpr uint16_t MARK_DELETED = 0xf56a;

	static constexpr int SECTOR_SIZE = 128;

	required_device_array<floppy_connector, 4> m_connectors;

	bool m_installed;
	int m_irq;

	uint16_t m_csr;
	uint16_t m_data;
	uint16_t m_status;              // result of the command in progress
	uint16_t m_buffer[SECTOR_SIZE / 2];
	uint8_t m_pointer;
	bool m_buffer_read;             // data register reads come from the buffer
	uint8_t m_unit;
	uint16_t m_id;                  // last ID field read
	attotime m_id_end;              // when it passed under the head

	emu_timer *m_timer;
	fdc_pll_t m_pll;

	static void floppy_formats(format_registration &fr);

	uint16_t read(offs_t offset);
	void write(offs_t offset, uint16_t data);

	TIMER_CALLBACK_MEMBER(command_done);

	static attotime byte_time(int count) { return attotime::from_usec(32 * count); }
	floppy_image_device *drive() { return m_connectors[m_unit]->get_device(); }

	void execute_command(int function);
	uint16_t find_mark(floppy_image_device *floppy, attotime &tm, const attotime &limit, uint16_t mark, uint16_t mark2);
	bool read_bytes(floppy_image_device *floppy, attotime &tm, uint8_t *dest, int count);
	bool find_id(floppy_image_device *floppy, attotime &tm, bool match);
	attotime read_sector(floppy_image_device *floppy);
	attotime write_sector(floppy_image_device *floppy, bool deleted);
};


terak_qx_device::terak_qx_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: device_t(mconfig, TERAK_QX, tag, owner, clock)
	, device_qbus_card_interface(mconfig, *this)
	, m_connectors(*this, "%u", 0U)
	, m_installed(false)
	, m_irq(CLEAR_LINE)
{
}

void terak_qx_device::device_start()
{
	m_timer = timer_alloc(FUNC(terak_qx_device::command_done), this);

	m_csr = QXCSR_DONE;
	m_data = 0;
	m_status = 0;
	std::fill(std::begin(m_buffer), std::end(m_buffer), 0);
	m_pointer = 0;
	m_buffer_read = false;
	m_unit = 0;
	m_id = 0;
	m_id_end = attotime::zero;

	save_item(NAME(m_installed));
	save_item(NAME(m_irq));
	save_item(NAME(m_csr));
	save_item(NAME(m_data));
	save_item(NAME(m_status));
	save_item(NAME(m_buffer));
	save_item(NAME(m_pointer));
	save_item(NAME(m_buffer_read));
	save_item(NAME(m_unit));
	save_item(NAME(m_id));
	save_item(NAME(m_id_end));
}

void terak_qx_device::device_reset()
{
	if (!m_installed)
	{
		m_bus->install_device(0177000, 0177003,
				read16sm_delegate(*this, FUNC(terak_qx_device::read)),
				write16sm_delegate(*this, FUNC(terak_qx_device::write)));
		m_installed = true;
	}

	m_timer->adjust(attotime::never);
	m_csr = QXCSR_DONE;
	m_irq = CLEAR_LINE;
	m_buffer_read = false;
	m_pointer = 0;

	// 8" drive motors run continuously
	for (auto &connector : m_connectors)
		if (connector->get_device())
			connector->get_device()->mon_w(0);
}

void terak_qx_device::floppy_formats(format_registration &fr)
{
	fr.add_fm_containers();
	fr.add(FLOPPY_IMD_FORMAT);
}

static void qx_floppies(device_slot_interface &device)
{
	device.option_add("8sssd", FLOPPY_8_SSSD);
}

void terak_qx_device::device_add_mconfig(machine_config &config)
{
	FLOPPY_CONNECTOR(config, m_connectors[0], qx_floppies, "8sssd", terak_qx_device::floppy_formats);
	FLOPPY_CONNECTOR(config, m_connectors[1], qx_floppies, "8sssd", terak_qx_device::floppy_formats);
	FLOPPY_CONNECTOR(config, m_connectors[2], qx_floppies, nullptr, terak_qx_device::floppy_formats);
	FLOPPY_CONNECTOR(config, m_connectors[3], qx_floppies, nullptr, terak_qx_device::floppy_formats);
}

int terak_qx_device::z80daisy_irq_state()
{
	return (m_irq == ASSERT_LINE) ? Z80_DAISY_INT : 0;
}

int terak_qx_device::z80daisy_irq_ack()
{
	if (m_irq != ASSERT_LINE)
		return -1;

	m_irq = CLEAR_LINE;
	return 0250;
}

uint16_t terak_qx_device::read(offs_t offset)
{
	uint16_t data;

	if (offset == 0)
	{
		data = m_csr;
		floppy_image_device *const floppy = drive();
		if (floppy && !floppy->trk00_r())
			data |= QXCSR_TRK0;
		// the drivers test for this right after selecting a drive
		if (!floppy || !floppy->exists())
			data |= QXCSR_ERR;
	}
	else if (m_buffer_read)
	{
		data = m_buffer[m_pointer];
		if (!machine().side_effects_disabled())
			m_pointer = (m_pointer + 1) % std::size(m_buffer);
	}
	else
	{
		data = m_data;
	}

	return data;
}

void terak_qx_device::write(offs_t offset, uint16_t data)
{
	LOGREGS("%s: W %06o <- %06o\n", machine().describe_context(), 0177000 + (offset << 1), data);

	if (offset)
	{
		m_buffer[m_pointer] = data;
		m_pointer = (m_pointer + 1) % std::size(m_buffer);
		return;
	}

	const uint16_t old = m_csr;
	m_csr = (m_csr & ~QXCSR_RW) | (data & QXCSR_RW);
	m_unit = BIT(data, 8, 2);
	m_pointer = 0;

	if (!(data & QXCSR_IE))
		m_irq = CLEAR_LINE;

	if (data & QXCSR_GO)
	{
		m_csr &= ~(QXCSR_DONE | QXCSR_DELETED | QXCSR_CRC | QXCSR_WP | QXCSR_RNF | QXCSR_ERR);
		m_irq = CLEAR_LINE;
		execute_command(BIT(data, 1, 3));
	}
	else if (!(old & QXCSR_IE))
	{
		raise_virq(m_bus->birq4_w, m_csr & QXCSR_DONE ? m_csr : 0, QXCSR_IE, m_irq);
	}
}

void terak_qx_device::execute_command(int function)
{
	floppy_image_device *const floppy = drive();
	const attotime now = machine().time();
	attotime end = now + attotime::from_usec(20);

	m_status = 0;

	if (function == FN_NONE)
	{
	}
	else if (function == FN_DELAY)
	{
		end = now + attotime::from_usec(1500);
	}
	else if (!floppy || !floppy->exists())
	{
		m_status = QXCSR_RNF;
		end = now + attotime::from_msec(10);
	}
	else
	{
		switch (function)
		{
		case FN_STEP_IN:
		case FN_STEP_OUT:
			floppy->dir_w(function == FN_STEP_OUT);
			floppy->stp_w(1);
			floppy->stp_w(0);
			floppy->stp_w(1);
			end = now + attotime::from_msec(4);
			break;

		case FN_READ_ID:
			{
				attotime tm = now;
				if (find_id(floppy, tm, false))
					m_id_end = tm;
				else
					m_status = QXCSR_RNF;
				end = tm;
			}
			break;

		case FN_READ:
			end = read_sector(floppy);
			break;

		case FN_WRITE:
		case FN_WRITE_DELETED:
			if (floppy->wpt_r())
				m_status = QXCSR_WP;
			else
				end = write_sector(floppy, function == FN_WRITE_DELETED);
			break;
		}
	}

	m_timer->adjust(end - now, function);
}

TIMER_CALLBACK_MEMBER(terak_qx_device::command_done)
{
	if (param == FN_READ_ID)
	{
		m_data = m_id;
		m_buffer_read = false;
	}
	else if (param == FN_READ)
		m_buffer_read = true;

	m_csr |= QXCSR_DONE | m_status;
	if (m_status)
		m_csr |= QXCSR_ERR;

	raise_virq(m_bus->birq4_w, m_csr, QXCSR_IE, m_irq);
}

// advance until one of two address marks has passed under the head
uint16_t terak_qx_device::find_mark(floppy_image_device *floppy, attotime &tm, const attotime &limit, uint16_t mark, uint16_t mark2)
{
	uint16_t shift = 0;

	while (true)
	{
		const int bit = m_pll.get_next_bit(tm, floppy, limit);
		if (bit < 0)
			return 0;
		shift = (shift << 1) | bit;
		if (shift == mark || shift == mark2)
			return shift;
	}
}

bool terak_qx_device::read_bytes(floppy_image_device *floppy, attotime &tm, uint8_t *dest, int count)
{
	while (count--)
	{
		uint16_t shift = 0;
		for (int i = 0; i < 16; i++)
		{
			const int bit = m_pll.get_next_bit(tm, floppy, attotime::never);
			if (bit < 0)
				return false;
			shift = (shift << 1) | bit;
		}
		*dest++ = bitswap<8>(shift, 14, 12, 10, 8, 6, 4, 2, 0);
	}
	return true;
}

// find an ID field with a good CRC, either any or the one last read
bool terak_qx_device::find_id(floppy_image_device *floppy, attotime &tm, bool match)
{
	const attotime limit = tm + attotime::from_msec(350); // two revolutions

	m_pll.reset(tm);
	m_pll.set_clock(attotime::from_hz(500000));

	while (find_mark(floppy, tm, limit, MARK_ID, MARK_ID))
	{
		uint8_t id[7] = { 0xfe };
		if (!read_bytes(floppy, tm, &id[1], 6))
			break;
		if (util::crc16_creator::simple(id, sizeof(id)))
			continue;

		const uint16_t found = id[1] | (id[3] << 8);
		if (!match || found == m_id)
		{
			m_id = found;
			return true;
		}
	}
	return false;
}

attotime terak_qx_device::read_sector(floppy_image_device *floppy)
{
	attotime tm = machine().time();

	// carry on from the ID field if it has only just passed, otherwise wait for it to come around
	if (tm <= m_id_end + byte_time(16))
	{
		tm = m_id_end;
		m_pll.reset(tm);
		m_pll.set_clock(attotime::from_hz(500000));
	}
	else if (!find_id(floppy, tm, true))
	{
		m_status = QXCSR_RNF;
		return tm;
	}

	uint8_t sector[1 + SECTOR_SIZE + 2];
	const uint16_t mark = find_mark(floppy, tm, tm + byte_time(40), MARK_DATA, MARK_DELETED);
	if (!mark)
	{
		m_status = QXCSR_RNF;
		return tm;
	}
	sector[0] = (mark == MARK_DELETED) ? 0xf8 : 0xfb;

	if (!read_bytes(floppy, tm, &sector[1], SECTOR_SIZE + 2))
		m_status = QXCSR_RNF;
	else if (util::crc16_creator::simple(sector, sizeof(sector)))
		m_status = QXCSR_CRC;
	else if (mark == MARK_DELETED)
		m_status = QXCSR_DELETED;

	for (int i = 0; i < SECTOR_SIZE / 2; i++)
		m_buffer[i] = sector[1 + 2 * i] | (sector[2 + 2 * i] << 8);

	return std::max(tm, machine().time());
}

attotime terak_qx_device::write_sector(floppy_image_device *floppy, bool deleted)
{
	attotime tm = machine().time();

	if (tm > m_id_end + byte_time(16) && !find_id(floppy, tm, true))
	{
		m_status = QXCSR_RNF;
		return tm;
	}
	else if (tm < m_id_end + byte_time(16))
	{
		tm = m_id_end;
	}

	// the gap after the ID field is left alone
	tm = std::max(tm + byte_time(11), machine().time());

	// sync, data address mark, data, CRC and one byte of gap
	uint8_t data[1 + SECTOR_SIZE + 2];
	data[0] = deleted ? 0xf8 : 0xfb;
	for (int i = 0; i < SECTOR_SIZE / 2; i++)
	{
		data[1 + 2 * i] = m_buffer[i] & 0xff;
		data[2 + 2 * i] = m_buffer[i] >> 8;
	}
	const uint16_t crc = util::crc16_creator::simple(data, 1 + SECTOR_SIZE);
	data[1 + SECTOR_SIZE] = crc >> 8;
	data[2 + SECTOR_SIZE] = crc & 0xff;

	m_pll.reset(tm);
	m_pll.set_clock(attotime::from_hz(500000));
	m_pll.start_writing(tm, floppy);

	const auto write_raw = [this, floppy, &tm] (uint16_t raw)
	{
		for (int i = 15; i >= 0; i--)
			m_pll.write_next_bit(BIT(raw, i), tm, floppy, attotime::never);
		m_pll.commit(floppy, tm);
	};
	const auto fm = [] (uint8_t byte)
	{
		uint16_t raw = 0xaaaa;
		for (int i = 0; i < 8; i++)
			raw |= BIT(byte, i) << (2 * i);
		return raw;
	};

	for (int i = 0; i < 6; i++)
		write_raw(fm(0x00));
	write_raw(deleted ? MARK_DELETED : MARK_DATA);
	for (int i = 1; i < int(sizeof(data)); i++)
		write_raw(fm(data[i]));
	write_raw(fm(0xff));
	m_pll.stop_writing(floppy, tm);

	return tm;
}

} // anonymous namespace


DEFINE_DEVICE_TYPE_PRIVATE(TERAK_QX, device_qbus_card_interface, terak_qx_device, "terak_qx", "Terak QX floppy disk controller")
