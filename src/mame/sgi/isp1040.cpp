// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    QLogic ISP1040B Fast! SCSI processor

    The chip contains a proprietary 16-bit RISC processor which executes
    firmware loaded by the host. The firmware interface (mailbox commands
    and request/response queues) is emulated here instead of the processor;
    the downloaded firmware is stored and checked but not executed.

    Sources:
    - Linux drivers/scsi/qla1280.h
    - IP30 PROM

    TODO:
    - SXP and RISC processor registers, DMA channel registers
    - configuration EEPROM
    - disconnection, tagged queuing, synchronous and wide transfers
    - abort commands
    - save states while a command is in progress

**********************************************************************/

#include "emu.h"
#include "isp1040.h"

#include "multibyte.h"

#define LOG_REG   (1U << 1)
#define LOG_MBOX  (1U << 2)
#define LOG_QUEUE (1U << 3)
#define LOG_SCSI  (1U << 4)

#define VERBOSE   (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(ISP1040, isp1040_device, "isp1040", "QLogic ISP1040B SCSI")

enum isp_reg : unsigned
{
	ISP_ID_L      = 0x00 >> 1,
	ISP_ID_H      = 0x02 >> 1,
	ISP_CFG0      = 0x04 >> 1,
	ISP_CFG1      = 0x06 >> 1,
	ISP_ICTRL     = 0x08 >> 1,
	ISP_ISTATUS   = 0x0a >> 1,
	ISP_SEMAPHORE = 0x0c >> 1,
	ISP_NVRAM     = 0x0e >> 1,
	ISP_CDMA_CTRL = 0x22 >> 1,
	ISP_DDMA_CTRL = 0x42 >> 1,
	ISP_MAILBOX0  = 0x70 >> 1,
	ISP_MAILBOX7  = 0x7e >> 1,
	ISP_HOST_CMD  = 0xc0 >> 1,
};

static constexpr u16 CFG0_1040B    = 0x0005; // hardware revision

static constexpr u16 ICTRL_RESET   = 0x0001;
static constexpr u16 ICTRL_EN_INT  = 0x0002;
static constexpr u16 ICTRL_EN_RISC = 0x0004;

static constexpr u16 ISTATUS_PCI   = 0x0002;
static constexpr u16 ISTATUS_RISC  = 0x0004;

static constexpr u16 HOST_CMD_HOST_INT = 0x0080;
static constexpr u16 HOST_CMD_PAUSED   = 0x0020;

// completion status
enum : u16
{
	CS_COMPLETE   = 0x0000,
	CS_INCOMPLETE = 0x0001,
	CS_RESET      = 0x0004,
	CS_OVERRUN    = 0x0007,
	CS_UNDERRUN   = 0x0015,
};
// state flags
enum : u16
{
	SF_GOT_BUS       = 0x0100,
	SF_GOT_TARGET    = 0x0200,
	SF_SENT_CDB      = 0x0400,
	SF_TRANSFERRED   = 0x0800,
	SF_GOT_STATUS    = 0x1000,
	SF_GOT_SENSE     = 0x2000,
	SF_COMPLETE      = 0x4000,
};

static constexpr u16 TP_AUTO_SENSE = 0x0400;

isp1040_device::isp1040_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: pci_device(mconfig, ISP1040, tag, owner, clock)
	, nscsi_device_interface(mconfig, *this)
	, m_bridge(*this, finder_base::DUMMY_TAG)
	, m_int_cb(*this)
	, m_slot(0)
{
	set_ids(0x10771020, 0x05, 0x010000, 0);
}

void isp1040_device::device_start()
{
	pci_device::device_start();

	add_map(0x100, M_IO, FUNC(isp1040_device::map));
	add_map(0x1000, M_MEM, FUNC(isp1040_device::map));
	intr_pin = 1;

	m_ram = make_unique_clear<u16[]>(0x10000);
	m_mailbox_timer = timer_alloc(FUNC(isp1040_device::mailbox_timer), this);
	m_scsi_timer = timer_alloc(FUNC(isp1040_device::scsi_timer), this);

	m_state = IDLE;
	m_risc_int = false;

	save_pointer(NAME(m_ram), 0x10000);
	save_item(NAME(m_reg));
	save_item(NAME(m_mailbox_in));
	save_item(NAME(m_mailbox_out));
	save_item(NAME(m_control));
	save_item(NAME(m_semaphore));
	save_item(NAME(m_risc_int));
	save_item(NAME(m_risc_paused));
	save_item(NAME(m_running));
	save_item(NAME(m_response_pending));
	save_item(NAME(m_request_base));
	save_item(NAME(m_response_base));
	save_item(NAME(m_request_count));
	save_item(NAME(m_response_count));
	save_item(NAME(m_request_out));
	save_item(NAME(m_response_in));
	save_item(NAME(m_initiator_id));
	save_item(NAME(m_retry));
	save_item(NAME(m_selection_timeout));
	save_item(NAME(m_param));
	save_item(NAME(m_target_param));
}

void isp1040_device::device_reset()
{
	pci_device::device_reset();

	soft_reset();
}

void isp1040_device::config_map(address_map &map)
{
	pci_device::config_map(map);

	// latency timer is writable
	map(0x0c, 0x0f).lrw32(
			NAME([this] () { return m_reg[0x7f] << 8; }),
			NAME([this] (u32 data) { m_reg[0x7f] = u8(data >> 8); }));
}

void isp1040_device::map(address_map &map)
{
	map(0x00, 0xff).rw(FUNC(isp1040_device::reg_r), FUNC(isp1040_device::reg_w));
}

void isp1040_device::soft_reset()
{
	u16 const latency = m_reg[0x7f];
	std::fill(std::begin(m_reg), std::end(m_reg), 0);
	m_reg[0x7f] = latency;

	std::fill(std::begin(m_mailbox_in), std::end(m_mailbox_in), 0);
	std::fill(std::begin(m_param), std::end(m_param), 0);
	std::fill_n(&m_target_param[0][0], std::size(m_target_param) * 2, 0);

	m_control = 0;
	m_semaphore = 0;
	m_risc_int = false;
	m_risc_paused = false;
	m_running = false;
	m_response_pending = false;
	m_request_base = m_response_base = 0;
	m_request_count = m_response_count = 0;
	m_request_out = m_response_in = 0;
	m_initiator_id = 7;
	m_retry[0] = m_retry[1] = 0;
	m_selection_timeout = 250;

	m_queue.clear();
	m_state = IDLE;
	m_mailbox_timer->enable(false);
	m_scsi_timer->enable(false);
	m_scsi_bus->data_w(m_scsi_refid, 0);
	m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_ALL);

	risc_start();
	update_int();
}

// product identification presented by the ROM firmware
void isp1040_device::risc_start()
{
	static constexpr u16 id[] = { 0x0000, 0x4953, 0x5020, 0x2020, 0x0001, 0, 0, 0 };

	std::copy(std::begin(id), std::end(id), std::begin(m_mailbox_out));
	m_running = false;
}

void isp1040_device::update_int()
{
	m_int_cb((m_risc_int && (m_control & ICTRL_EN_INT) && (m_control & ICTRL_EN_RISC)) ? 1 : 0);
}

u16 isp1040_device::reg_r(offs_t offset)
{
	u16 data;

	switch (offset)
	{
	case ISP_ID_L: data = 0x1077; break;
	case ISP_ID_H: data = 0x1020; break;
	case ISP_CFG0: data = CFG0_1040B; break;
	case ISP_ICTRL: data = m_control; break;
	case ISP_ISTATUS:
		data = m_risc_int ? (ISTATUS_RISC | ((m_control & ICTRL_EN_INT) ? ISTATUS_PCI : 0)) : 0;
		break;
	case ISP_SEMAPHORE: data = m_semaphore; break;
	case ISP_HOST_CMD:
		data = (m_risc_paused ? HOST_CMD_PAUSED : 0) | (m_mailbox_timer->enabled() ? HOST_CMD_HOST_INT : 0);
		break;
	default:
		if (offset >= ISP_MAILBOX0 && offset <= ISP_MAILBOX7)
			data = m_mailbox_out[offset - ISP_MAILBOX0];
		else
			data = m_reg[offset];
		break;
	}

	if (!machine().side_effects_disabled())
		LOGMASKED(LOG_REG, "reg_r 0x%02x data 0x%04x (%s)\n", offset << 1, data, machine().describe_context());

	return data;
}

void isp1040_device::reg_w(offs_t offset, u16 data, u16 mem_mask)
{
	LOGMASKED(LOG_REG, "reg_w 0x%02x data 0x%04x (%s)\n", offset << 1, data, machine().describe_context());

	switch (offset)
	{
	case ISP_ID_L:
	case ISP_ID_H:
	case ISP_CFG0:
	case ISP_ISTATUS:
		break;
	case ISP_ICTRL:
		if (data & ICTRL_RESET)
			soft_reset();
		m_control = data & ~ICTRL_RESET;
		update_int();
		break;
	case ISP_SEMAPHORE:
		m_semaphore = data & 1;
		response_post();
		break;
	case ISP_CDMA_CTRL:
	case ISP_DDMA_CTRL:
		break;
	case ISP_HOST_CMD:
		host_command(data);
		break;
	default:
		if (offset >= ISP_MAILBOX0 && offset <= ISP_MAILBOX7)
		{
			unsigned const mailbox = offset - ISP_MAILBOX0;

			m_mailbox_in[mailbox] = data;

			// the firmware polls for changes of the request queue pointer
			if (mailbox == 4 && m_request_count)
				queue_run();
		}
		else
			COMBINE_DATA(&m_reg[offset]);
		break;
	}
}

void isp1040_device::host_command(u16 data)
{
	switch (data >> 12)
	{
	case 0x1: // reset risc
		m_mailbox_timer->enable(false);
		m_queue.clear();
		risc_start();
		break;
	case 0x2: // pause risc
		m_risc_paused = true;
		break;
	case 0x3: // release risc
		m_risc_paused = false;
		break;
	case 0x5: // set host interrupt
		m_mailbox_timer->adjust(attotime::from_usec(5));
		break;
	case 0x6: // clear host interrupt
		m_mailbox_timer->enable(false);
		break;
	case 0x7: // clear risc interrupt
		m_risc_int = false;
		update_int();
		response_post();
		break;
	case 0x9: // disable bios
		break;
	default:
		LOG("unknown host command 0x%04x (%s)\n", data, machine().describe_context());
		break;
	}
}

u16 isp1040_device::ram_checksum() const
{
	// the third word of the firmware contains the length
	u16 const start = m_mailbox_in[1];
	u16 const length = m_ram[u16(start + 3)];

	u16 sum = 0;
	for (unsigned i = 0; i < length; i++)
		sum += m_ram[u16(start + i)];

	return sum;
}

TIMER_CALLBACK_MEMBER(isp1040_device::mailbox_timer)
{
	mailbox_command();
}

void isp1040_device::mailbox_complete(u16 status)
{
	LOGMASKED(LOG_MBOX, "mailbox status %04x %04x %04x %04x %04x %04x\n",
			status, m_mailbox_out[1], m_mailbox_out[2], m_mailbox_out[3], m_mailbox_out[4], m_mailbox_out[5]);

	m_mailbox_out[0] = status;
	m_semaphore = 1;
	m_risc_int = true;
	update_int();
}

void isp1040_device::async_event(u16 event)
{
	mailbox_complete(event);
}

void isp1040_device::mailbox_command()
{
	u16 const (&in)[8] = m_mailbox_in;
	u16 (&out)[8] = m_mailbox_out;

	LOGMASKED(LOG_MBOX, "mailbox command %04x %04x %04x %04x %04x %04x %04x %04x\n",
			in[0], in[1], in[2], in[3], in[4], in[5], in[6], in[7]);

	u16 const command = in[0];
	bool const a64 = command == 0x09 || command == 0x0a || command == 0x52 || command == 0x53;
	u64 const address = (a64 ? (u64(in[6]) << 48) | (u64(in[7]) << 32) : 0) | (u32(in[2]) << 16) | in[3];
	unsigned const target = BIT(in[1], 8, 4);

	switch (command)
	{
	case 0x00: // no operation
		break;

	case 0x01: // load ram
	case 0x09:
		for (unsigned i = 0; i < in[4]; i++)
		{
			u64 const a = address + i * 2;
			m_ram[u16(in[1] + i)] = m_bridge->dma_r(m_slot, a & ~u64(3)) >> (BIT(a, 1) * 16);
		}
		break;

	case 0x02: // execute firmware
		m_running = true;
		break;

	case 0x03: // dump ram
	case 0x0a:
		for (unsigned i = 0; i < in[4]; i++)
		{
			u64 const a = address + i * 2;
			unsigned const shift = BIT(a, 1) * 16;
			m_bridge->dma_w(m_slot, a & ~u64(3), u32(m_ram[u16(in[1] + i)]) << shift, 0xffffU << shift);
		}
		break;

	case 0x04: // write ram word
		m_ram[in[1]] = in[2];
		break;
	case 0x05: // read ram word
		out[2] = m_ram[in[1]];
		break;

	case 0x06: // mailbox register test
		std::copy(std::begin(in) + 1, std::end(in), std::begin(out) + 1);
		break;

	case 0x07: // verify checksum
		out[1] = out[2] = ram_checksum();
		LOGMASKED(LOG_MBOX, "firmware start %04x length %04x checksum %04x\n", in[1], m_ram[u16(in[1] + 3)], out[1]);
		if (out[1])
		{
			mailbox_complete(0x4003);
			return;
		}
		break;

	case 0x08: // about firmware
		out[1] = 4;
		out[2] = 66;
		out[3] = 0;
		break;

	case 0x10: // initialize request queue
	case 0x52:
		m_request_count = in[1];
		m_request_base = address;
		m_request_out = in[4];
		out[4] = in[4];
		break;
	case 0x11: // initialize response queue
	case 0x53:
		m_response_count = in[1];
		m_response_base = address;
		m_response_in = in[5];
		out[5] = in[5];
		break;

	case 0x12: // execute iocb
		{
			u8 entry[64];
			for (unsigned i = 0; i < 64; i += 4)
				put_u32le(&entry[i], m_bridge->dma_r(m_slot, address + i));
			queue_entry(entry);
		}
		break;

	case 0x14: // stop firmware
		m_running = false;
		break;

	case 0x15: // abort command
	case 0x16: // abort device
	case 0x17: // abort target
		break;

	case 0x18: // bus reset
		LOGMASKED(LOG_SCSI, "bus reset\n");
		m_queue.clear();
		m_scsi_bus->data_w(m_scsi_refid, 0);
		m_scsi_bus->ctrl_w(m_scsi_refid, S_RST, S_ALL);
		m_state = BUS_RESET;
		m_scsi_timer->adjust(attotime::from_usec(30));
		break;

	case 0x20: // get initiator scsi id
		out[1] = m_initiator_id;
		break;
	case 0x21: // get selection timeout
		out[1] = m_selection_timeout;
		break;
	case 0x22: // get retry count
		out[1] = m_retry[0];
		out[2] = m_retry[1];
		break;
	case 0x23: // get tag age limit
	case 0x24: // get clock rate
	case 0x25: // get active negation state
	case 0x26: // get asynchronous data setup time
	case 0x27: // get bus parameters
		out[1] = m_param[command - 0x23];
		break;
	case 0x28: // get target parameters
		out[2] = m_target_param[target][0];
		out[3] = m_target_param[target][1];
		break;

	case 0x30: // set initiator scsi id
		m_initiator_id = in[1] & 0xf;
		break;
	case 0x31: // set selection timeout
		m_selection_timeout = in[1];
		break;
	case 0x32: // set retry count
		m_retry[0] = in[1];
		m_retry[1] = in[2];
		break;
	case 0x33: // set tag age limit
	case 0x34: // set clock rate
	case 0x35: // set active negation state
	case 0x36: // set asynchronous data setup time
	case 0x37: // set bus parameters
		m_param[command - 0x33] = in[1];
		break;
	case 0x38: // set target parameters
		m_target_param[target][0] = in[2];
		m_target_param[target][1] = in[3];
		break;
	case 0x39: // set device queue parameters
	case 0x3a: // set reset delay
	case 0x45: // set system parameter
	case 0x4a: // set firmware features
	case 0x5a: // set data overrun recovery
		break;

	default:
		logerror("unknown mailbox command 0x%04x (%s)\n", command, machine().describe_context());
		mailbox_complete(0x4001);
		return;
	}

	mailbox_complete(0x4000);
}

/*
 * Request queue entries are 64 bytes. A command is followed by as many
 * continuation entries as required to describe the data segments.
 */
void isp1040_device::queue_run()
{
	u16 const request_in = m_mailbox_in[4];

	for (unsigned i = 0; m_request_out != request_in && i < m_request_count; i++)
	{
		u8 entry[64];
		for (unsigned j = 0; j < 64; j += 4)
			put_u32le(&entry[j], m_bridge->dma_r(m_slot, m_request_base + m_request_out * 64 + j));

		if (++m_request_out >= m_request_count)
			m_request_out = 0;

		queue_entry(entry);
	}

	m_mailbox_out[4] = m_request_out;
	scsi_start();
}

void isp1040_device::queue_entry(u8 const (&entry)[64])
{
	auto const segments = [&entry] (request &r, unsigned offset, unsigned count, bool a64)
	{
		unsigned const remaining = r.total - r.segments.size();
		for (count = std::min(count, remaining); count; count--)
		{
			segment s;
			s.address = get_u32le(&entry[offset]);
			offset += 4;
			if (a64)
			{
				s.address |= u64(get_u32le(&entry[offset])) << 32;
				offset += 4;
			}
			s.length = get_u32le(&entry[offset]);
			offset += 4;
			r.segments.push_back(s);
		}
	};

	LOGMASKED(LOG_QUEUE, "entry type %d count %d\n", entry[0], entry[1]);

	switch (entry[0])
	{
	case 1: // command
	case 5: // extended command
	case 9: // command with 64-bit addresses
		{
			request r{};

			r.handle = get_u32le(&entry[4]);
			r.lun = entry[8] & 7;
			r.target = entry[9] & 0xf;
			r.flags = get_u16le(&entry[12]);
			r.total = get_u16le(&entry[18]);
			r.cdb_length = std::min<unsigned>(get_u16le(&entry[10]), (entry[0] == 5) ? 44 : 12);
			std::copy_n(&entry[20], r.cdb_length, r.cdb);

			if (entry[0] == 1)
				segments(r, 32, 4, false);
			else if (entry[0] == 9)
				segments(r, 40, 2, true);

			LOGMASKED(LOG_QUEUE, "command target %d lun %d cdb %02x %02x %02x %02x %02x %02x length %d flags %04x segments %d (0x%x, %d)\n",
					r.target, r.lun, r.cdb[0], r.cdb[1], r.cdb[2], r.cdb[3], r.cdb[4], r.cdb[5], r.cdb_length, r.flags, r.total,
					r.segments.empty() ? 0 : r.segments[0].address, r.segments.empty() ? 0 : r.segments[0].length);

			m_queue.push_back(std::move(r));
		}
		break;

	case 2: // continuation
		if (!m_queue.empty())
			segments(m_queue.back(), 8, 7, false);
		break;
	case 10: // continuation with 64-bit addresses
		if (!m_queue.empty())
			segments(m_queue.back(), 4, 5, true);
		break;

	case 4: // marker
		break;

	default:
		logerror("unknown request entry type %d\n", entry[0]);
		break;
	}
}

void isp1040_device::queue_write(u8 const (&entry)[64])
{
	if (!m_response_count)
		return;

	for (unsigned i = 0; i < 64; i += 4)
		m_bridge->dma_w(m_slot, m_response_base + m_response_in * 64 + i, get_u32le(&entry[i]));

	if (++m_response_in >= m_response_count)
		m_response_in = 0;

	m_response_pending = true;
	response_post();
}

// the queue pointer is not updated until the host is finished with the previous interrupt or mailbox status
void isp1040_device::response_post()
{
	if (m_response_pending && !m_semaphore && !m_risc_int)
	{
		m_response_pending = false;
		m_mailbox_out[5] = m_response_in;
		m_risc_int = true;
		update_int();
	}
}

void isp1040_device::queue_status(request const &r, u16 completion, u16 state)
{
	u8 entry[64] = {};

	u32 total = 0;
	for (segment const &s : r.segments)
		total += s.length;

	entry[0] = 3;
	entry[1] = 1;
	put_u32le(&entry[4], r.handle);
	put_u16le(&entry[8], m_first_status);
	put_u16le(&entry[10], completion);
	put_u16le(&entry[12], state);
	if (state & SF_GOT_SENSE)
	{
		put_u16le(&entry[18], m_sense_length);
		std::copy(std::begin(m_sense_data), std::end(m_sense_data), &entry[32]);
	}
	put_u32le(&entry[20], total - m_first_transferred);

	LOGMASKED(LOG_QUEUE, "status handle 0x%08x completion %02x state %04x scsi status %02x residual %d\n",
			r.handle, completion, state, m_first_status, total - m_first_transferred);

	queue_write(entry);
}

void isp1040_device::scsi_step(int nsec)
{
	m_scsi_timer->adjust(attotime::from_nsec(nsec));
}

void isp1040_device::scsi_start()
{
	if (m_state != IDLE || m_queue.empty())
		return;

	m_current = std::move(m_queue.front());
	m_queue.pop_front();
	m_sense = false;
	m_first_status = 0;
	m_first_transferred = 0;
	m_overrun = 0;

	m_state = ARBITRATE;
	scsi_step(1000);
}

u8 isp1040_device::data_out_byte()
{
	while (m_segment < m_current.segments.size() && m_segment_offset >= m_current.segments[m_segment].length)
	{
		m_segment++;
		m_segment_offset = 0;
	}
	if (m_segment >= m_current.segments.size())
	{
		m_overrun++;
		return 0;
	}

	u64 const address = m_current.segments[m_segment].address + m_segment_offset++;
	m_transferred++;

	return m_bridge->dma_r(m_slot, address & ~u64(3)) >> ((address & 3) * 8);
}

void isp1040_device::data_in_byte(u8 data)
{
	if (m_sense)
	{
		if (m_sense_length < std::size(m_sense_data))
			m_sense_data[m_sense_length++] = data;
		return;
	}

	while (m_segment < m_current.segments.size() && m_segment_offset >= m_current.segments[m_segment].length)
	{
		m_segment++;
		m_segment_offset = 0;
	}
	if (m_segment >= m_current.segments.size())
	{
		m_overrun++;
		return;
	}

	u64 const address = m_current.segments[m_segment].address + m_segment_offset++;
	unsigned const shift = (address & 3) * 8;
	m_transferred++;

	m_bridge->dma_w(m_slot, address & ~u64(3), u32(data) << shift, 0xffU << shift);
}

void isp1040_device::scsi_ctrl_changed()
{
	u32 const ctrl = m_scsi_bus->ctrl_r();

	switch (m_state)
	{
	case SELECT_WAIT:
		if (ctrl & S_BSY)
			scsi_step(100);
		break;
	case TRANSFER:
		if ((ctrl & S_REQ) || !(ctrl & S_BSY))
			scsi_step(25);
		break;
	case ACKNOWLEDGE:
		if (!(ctrl & S_REQ))
			scsi_step(25);
		break;
	default:
		break;
	}
}

TIMER_CALLBACK_MEMBER(isp1040_device::scsi_timer)
{
	u32 const ctrl = m_scsi_bus->ctrl_r();

	switch (m_state)
	{
	case IDLE:
		break;

	case BUS_RESET:
		m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_RST);
		m_state = IDLE;
		scsi_start();
		break;

	case ARBITRATE:
		if (ctrl & (S_BSY | S_SEL))
		{
			// bus is busy, try again later
			scsi_step(10000);
			break;
		}

		m_scsi_bus->data_w(m_scsi_refid, 1U << m_initiator_id);
		m_scsi_bus->ctrl_w(m_scsi_refid, S_BSY, S_BSY);
		m_state = SELECT;
		scsi_step(2400);
		break;

	case SELECT:
		m_scsi_bus->ctrl_w(m_scsi_refid, S_SEL | S_ATN, S_SEL | S_ATN);
		m_scsi_bus->data_w(m_scsi_refid, (1U << m_initiator_id) | (1U << m_current.target));
		m_scsi_bus->ctrl_wait(m_scsi_refid, S_BSY, S_BSY);
		m_state = SELECT_WAIT;
		m_scsi_timer->adjust(attotime::from_msec(m_selection_timeout ? m_selection_timeout : 250));
		m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_BSY);
		break;

	case SELECT_WAIT:
		if (!(ctrl & S_BSY) || m_current.target == m_initiator_id)
		{
			LOGMASKED(LOG_SCSI, "selection timeout target %d\n", m_current.target);
			m_scsi_bus->data_w(m_scsi_refid, 0);
			m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_ALL);
			scsi_done(false);
			break;
		}

		m_cdb_position = 0;
		m_segment = 0;
		m_segment_offset = 0;
		m_transferred = 0;
		m_message_position = 0;
		m_message_skip = 0;
		m_status = 0;
		m_got_status = false;

		m_state = TRANSFER;
		m_scsi_bus->ctrl_wait(m_scsi_refid, S_REQ | S_BSY, S_REQ | S_BSY);
		m_scsi_bus->data_w(m_scsi_refid, 0);
		m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_SEL);
		scsi_ctrl_changed();
		break;

	case TRANSFER:
		if (!(ctrl & S_BSY))
			scsi_done(true);
		else if (ctrl & S_REQ)
			scsi_transfer();
		break;

	case ACKNOWLEDGE:
		if (ctrl & S_REQ)
			break;
		m_state = TRANSFER;
		m_scsi_bus->data_w(m_scsi_refid, 0);
		m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_ACK);
		scsi_ctrl_changed();
		break;

	default:
		break;
	}
}

void isp1040_device::scsi_transfer()
{
	static constexpr u8 sense_cdb[] = { 0x03, 0x00, 0x00, 0x00, 0x20, 0x00 };

	u8 const input = m_scsi_bus->data_r();

	switch (m_scsi_bus->ctrl_r() & S_PHASE_MASK)
	{
	case S_PHASE_MSG_OUT:
		// identify without disconnect privilege
		m_scsi_bus->ctrl_w(m_scsi_refid, 0, S_ATN);
		m_scsi_bus->data_w(m_scsi_refid, m_message_position++ ? SM_NO_OPERATION : (0x80 | m_current.lun));
		break;

	case S_PHASE_COMMAND:
		{
			u8 data = 0;
			if (m_sense)
				data = (m_cdb_position == 1) ? (m_current.lun << 5) : (m_cdb_position < std::size(sense_cdb)) ? sense_cdb[m_cdb_position] : 0;
			else if (m_cdb_position < m_current.cdb_length)
				data = m_current.cdb[m_cdb_position];
			m_cdb_position++;
			m_scsi_bus->data_w(m_scsi_refid, data);
		}
		break;

	case S_PHASE_DATA_OUT:
		m_scsi_bus->data_w(m_scsi_refid, data_out_byte());
		break;

	case S_PHASE_DATA_IN:
		data_in_byte(input);
		break;

	case S_PHASE_STATUS:
		m_status = input;
		m_got_status = true;
		break;

	case S_PHASE_MSG_IN:
		LOGMASKED(LOG_SCSI, "message in 0x%02x\n", input);
		break;
	}

	m_state = ACKNOWLEDGE;
	m_scsi_bus->ctrl_wait(m_scsi_refid, S_REQ | S_BSY, S_REQ | S_BSY);
	m_scsi_bus->ctrl_w(m_scsi_refid, S_ACK, S_ACK);
	scsi_ctrl_changed();
}

void isp1040_device::scsi_done(bool selected)
{
	m_state = IDLE;

	u16 state = SF_GOT_BUS;
	u16 completion = CS_INCOMPLETE;

	if (!m_sense)
	{
		m_first_status = selected ? m_status : 0;
		m_first_transferred = selected ? m_transferred : 0;

		if (selected && m_got_status && m_status == 0x02 && (m_target_param[m_current.target][0] & TP_AUTO_SENSE))
		{
			// automatic request sense
			m_sense = true;
			m_sense_length = 0;
			std::fill(std::begin(m_sense_data), std::end(m_sense_data), 0);

			m_state = ARBITRATE;
			scsi_step(1000);
			return;
		}
	}

	if (selected)
	{
		state |= SF_GOT_TARGET | SF_SENT_CDB;
		if (m_first_transferred)
			state |= SF_TRANSFERRED;
		if (m_sense && m_sense_length)
			state |= SF_GOT_SENSE;
		if (m_got_status || m_sense)
		{
			u32 total = 0;
			for (segment const &s : m_current.segments)
				total += s.length;

			state |= SF_GOT_STATUS | SF_COMPLETE;
			completion = m_overrun ? CS_OVERRUN : (m_first_transferred < total) ? CS_UNDERRUN : CS_COMPLETE;
		}
	}

	queue_status(m_current, completion, state);
	scsi_start();
}
