// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    QLogic ISP1040B Fast! SCSI processor (high level emulation)

**********************************************************************/

#ifndef MAME_SGI_ISP1040_H
#define MAME_SGI_ISP1040_H

#pragma once

#include "bridge.h"

#include "machine/nscsi_bus.h"
#include "machine/pci.h"

#include <deque>

class isp1040_device
	: public pci_device
	, public nscsi_device_interface
{
public:
	isp1040_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	auto out_int_cb() { return m_int_cb.bind(); }

	template <typename T> void set_bridge(T &&tag, unsigned slot)
	{
		m_bridge.set_tag(std::forward<T>(tag));
		m_slot = slot;
	}

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual void config_map(address_map &map) override ATTR_COLD;

	virtual void scsi_ctrl_changed() override;

private:
	enum scsi_state : u8
	{
		IDLE,
		BUS_RESET,
		ARBITRATE,
		SELECT,
		SELECT_WAIT,
		TRANSFER,   // waiting for REQ
		ACKNOWLEDGE, // waiting for REQ to be released
		COMPLETE,
	};

	struct segment { u64 address; u32 length; };

	struct request
	{
		u32 handle;
		u8 target;
		u8 lun;
		u16 flags;
		u8 cdb[44];
		u8 cdb_length;
		u32 total;
		std::vector<segment> segments;
	};

	void map(address_map &map) ATTR_COLD;

	u16 reg_r(offs_t offset);
	void reg_w(offs_t offset, u16 data, u16 mem_mask);

	void soft_reset();
	void risc_start();
	void host_command(u16 data);
	void mailbox_command();
	void mailbox_complete(u16 status);
	void async_event(u16 event);
	void update_int();
	u16 ram_checksum() const;

	void queue_run();
	void queue_entry(u8 const (&entry)[64]);
	void queue_status(request const &r, u16 completion, u16 state);
	void response_post();
	void queue_write(u8 const (&entry)[64]);

	TIMER_CALLBACK_MEMBER(mailbox_timer);
	TIMER_CALLBACK_MEMBER(scsi_timer);
	void scsi_start();
	void scsi_step(int nsec);
	void scsi_transfer();
	void scsi_done(bool selected);
	u8 data_out_byte();
	void data_in_byte(u8 data);

	required_device<sgi_bridge_device> m_bridge;
	devcb_write_line m_int_cb;

	emu_timer *m_mailbox_timer;
	emu_timer *m_scsi_timer;

	unsigned m_slot;

	std::unique_ptr<u16[]> m_ram;

	u16 m_reg[0x80];
	u16 m_mailbox_in[8];
	u16 m_mailbox_out[8];
	u16 m_control;
	u16 m_semaphore;
	bool m_risc_int;
	bool m_risc_paused;
	bool m_running;
	bool m_response_pending;

	u64 m_request_base;
	u64 m_response_base;
	u16 m_request_count;
	u16 m_response_count;
	u16 m_request_out;
	u16 m_response_in;

	u8 m_initiator_id;
	u16 m_retry[2];
	u16 m_selection_timeout;
	u16 m_param[8]; // miscellaneous parameters
	u16 m_target_param[16][2];

	// current command
	std::deque<request> m_queue;
	request m_current;
	scsi_state m_state;
	u8 m_cdb_position;
	unsigned m_segment;
	u32 m_segment_offset;
	u32 m_transferred;
	u8 m_message_position;
	u8 m_message_skip;
	u8 m_status;
	bool m_got_status;
	bool m_sense;
	u8 m_sense_data[32];
	u8 m_sense_length;
	u8 m_first_status;
	u32 m_first_transferred;
	u32 m_overrun;
};

DECLARE_DEVICE_TYPE(ISP1040, isp1040_device)

#endif // MAME_SGI_ISP1040_H
