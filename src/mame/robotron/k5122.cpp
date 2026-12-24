// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    Robotron K5122 AFS floppy disk controller (K1520 bus)

    There is no controller chip, only two U855 (Z80 PIO), a data separator,
    shift registers and address mark detection in PROMs.  Everything else is
    done by software.

    Data is transferred by the second CPU of the K2526 board.  When the controller
    is active and the data PIO is not ready (a byte has to be transferred) it
    pulls /BUSRQ, this suspends the main CPU and lets the second one run.
    This is also the case before the first access to the data PIO, software
    uses it to start the second CPU.

    I/O ports (offsets):
    0-3 control PIO, 4-7 data PIO, 8 drive select

    Control PIO port A (output)
    0  /WE   write enable
    1  MK    read: 0 = detect MFM A1, 1 = detect FM marks or MFM C2
             write: 1 = write MFM A1 or FM marks (with missing clocks)
    2  /SS   0 = side 1; also resets the drive's fault latch
    3  /STR  0 = controller active
    4  MK1   read: 1 = read all ones, write: 0 = FM data, 1 = MFM or marks
    5  SD    step direction, 1 = towards the center
       MR    reset the mark detected flip-flop
    6  /HL   head load
    7  /ST   step
    /ASTB    index pulse

    Control PIO port B
    0  /RDY  in
    1  MKE   in   mark detected
    2  /HF   out  0 = 8" MFM, 1 = 5" MFM or 8" FM
    3  PRE   out  write precompensation
    4  /FA   in   controller fault (data overrun)
    5  /WP   in
    6  /FW   in   drive write fault
    7  /T0   in

    Data PIO port A = data to write, port B = data read

    Drive select latch: bits 4-7 = /select, bits 0-3 = /lock

    References:
    - K5122 service schematics
    - CP/A BIOS sources

    TODO:
    - fault conditions
    - write precompensation is ignored
    - it is not clear if /lock is also the motor signal of the 5.25" drives;
      select is used here

****************************************************************************/

#include "emu.h"
#include "k5122.h"

#include "formats/hxchfe_dsk.h"

//#define VERBOSE 1
#include "logmacro.h"


DEFINE_DEVICE_TYPE(K5122, k5122_device, "k5122", "Robotron K5122 AFS")


static void k5122_floppies(device_slot_interface &device)
{
	device.option_add("k560010", FLOPPY_525_SSDD); // 40 tracks, single sided
	device.option_add("k560020", FLOPPY_525_SSQD); // 80 tracks, single sided
	device.option_add("k5601", FLOPPY_525_QD);     // 80 tracks, double sided
	device.option_add("525dd", FLOPPY_525_DD);     // 40 tracks, double sided
}

static void k5122_formats(format_registration &fr)
{
	fr.add_mfm_containers();
	fr.add(FLOPPY_HFE_FORMAT);
}

k5122_device::k5122_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: device_t(mconfig, K5122, tag, owner, clock)
	, m_out_int_cb(*this)
	, m_out_busrq_cb(*this)
	, m_pio_control(*this, "pio_control")
	, m_pio_data(*this, "pio_data")
	, m_connector(*this, "%u", 0U)
	, m_floppy(nullptr)
	, m_byte_timer(nullptr)
{
}

void k5122_device::map(address_map &map)
{
	map(0x00, 0x03).rw(m_pio_control, FUNC(z80pio_device::read_alt), FUNC(z80pio_device::write_alt));
	map(0x04, 0x07).rw(m_pio_data, FUNC(z80pio_device::read_alt), FUNC(z80pio_device::write_alt));
	map(0x08, 0x08).w(FUNC(k5122_device::select_w));
}

void k5122_device::device_add_mconfig(machine_config &config)
{
	Z80PIO(config, m_pio_control, DERIVED_CLOCK(1, 1));
	m_pio_control->out_int_callback().set([this] (int state) { m_out_int_cb(state); });
	m_pio_control->out_pa_callback().set(FUNC(k5122_device::control_w));
	m_pio_control->in_pb_callback().set(FUNC(k5122_device::status_r));
	m_pio_control->out_pb_callback().set(FUNC(k5122_device::clock_w));

	Z80PIO(config, m_pio_data, DERIVED_CLOCK(1, 1));
	m_pio_data->out_int_callback().set([this] (int state) { m_out_int_cb(state); });
	m_pio_data->out_pa_callback().set(FUNC(k5122_device::write_data_w));
	m_pio_data->out_ardy_callback().set(FUNC(k5122_device::ardy_w));
	m_pio_data->in_pb_callback().set(FUNC(k5122_device::read_data_r));
	m_pio_data->out_brdy_callback().set(FUNC(k5122_device::brdy_w));

	FLOPPY_CONNECTOR(config, m_connector[0], k5122_floppies, "k5601", k5122_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_connector[1], k5122_floppies, "k5601", k5122_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_connector[2], k5122_floppies, nullptr, k5122_formats).enable_sound(true);
	FLOPPY_CONNECTOR(config, m_connector[3], k5122_floppies, nullptr, k5122_formats).enable_sound(true);
}

void k5122_device::save_read_state(read_state &state, int index)
{
	save_item(NAME(state.pll.ctime), index);
	save_item(NAME(state.pll.period), index);
	save_item(NAME(state.pll.min_period), index);
	save_item(NAME(state.pll.max_period), index);
	save_item(NAME(state.pll.period_adjust_base), index);
	save_item(NAME(state.pll.phase_adjust), index);
	save_item(NAME(state.pll.freq_hist), index);
	save_item(NAME(state.shift), index);
	save_item(NAME(state.count), index);
	save_item(NAME(state.mark), index);
}

void k5122_device::device_start()
{
	m_byte_timer = timer_alloc(FUNC(k5122_device::byte_tick), this);

	m_select = 0xff;
	m_control = 0xff;
	m_clock_select = 0xff;
	m_read_data = 0xff;
	m_next_data = 0xff;
	m_write_data = 0;
	m_write_shift = 0;
	m_write_count = 0;
	m_last_bit = false;
	m_byte_pending = false;
	m_writing = false;
	m_ardy = false;
	m_brdy = false;
	m_busrq = false;

	m_cur.pll.set_clock(cell_period());
	m_cur.pll.reset(attotime::zero);
	m_checkpoint = m_cur;

	for (auto &connector : m_connector)
		if (connector->get_device())
			connector->get_device()->setup_index_pulse_cb(floppy_image_device::index_pulse_cb(&k5122_device::index_w, this));

	save_read_state(m_cur, 0);
	save_read_state(m_checkpoint, 1);
	save_item(NAME(m_select));
	save_item(NAME(m_control));
	save_item(NAME(m_clock_select));
	save_item(NAME(m_read_data));
	save_item(NAME(m_next_data));
	save_item(NAME(m_write_data));
	save_item(NAME(m_write_shift));
	save_item(NAME(m_write_count));
	save_item(NAME(m_last_bit));
	save_item(NAME(m_byte_pending));
	save_item(NAME(m_writing));
	save_item(NAME(m_ardy));
	save_item(NAME(m_brdy));
	save_item(NAME(m_busrq));
}

void k5122_device::device_post_load()
{
	m_floppy = nullptr;
	for (int i = 0; i < 4; i++)
		if (!BIT(m_select, 4 + i) && m_connector[i]->get_device())
			m_floppy = m_connector[i]->get_device();
}

void k5122_device::device_reset()
{
	// the PIO ports float high until they are programmed
	control_w(0xff);
	clock_w(0xff);
	select_w(0xff);
	update_busrq();
}


//**************************************************************************
//  DRIVE INTERFACE
//**************************************************************************

void k5122_device::select_w(uint8_t data)
{
	LOG("%s: select %02x\n", machine().describe_context(), data);
	sync();

	m_select = data;
	m_floppy = nullptr;
	for (int i = 0; i < 4; i++)
	{
		floppy_image_device *const floppy = m_connector[i]->get_device();
		if (floppy)
		{
			bool const selected = !BIT(data, 4 + i);
			floppy->mon_w(!selected);
			if (selected)
				m_floppy = floppy;
		}
	}
	if (m_floppy)
	{
		m_floppy->ss_w(!BIT(m_control, 2));
		m_floppy->dir_w(!BIT(m_control, 5));
		m_floppy->stp_w(BIT(m_control, 7));
	}

	schedule();
}

void k5122_device::index_w(floppy_image_device *floppy, int state)
{
	if (floppy != m_floppy)
		return;

	// The interrupt is caused by the strobe alone, software does not have to
	// write to the port again.  Our PIO only accepts a strobe when it is ready.
	if (state)
		m_pio_control->data_a_write(m_control);
	m_pio_control->strobe_a(!state);
}

uint8_t k5122_device::status_r()
{
	uint8_t data = 0x5c;

	data |= (!m_floppy || m_floppy->ready_r()) ? 0x01 : 0;
	data |= m_cur.mark ? 0x02 : 0;
	data |= (!m_floppy || !m_floppy->wpt_r()) ? 0x20 : 0;
	data |= (!m_floppy || m_floppy->trk00_r()) ? 0x80 : 0;

	return data;
}

void k5122_device::clock_w(uint8_t data)
{
	if (BIT(m_clock_select ^ data, 2))
	{
		sync();
		m_clock_select = data;
		m_cur.pll.set_clock(cell_period());
		schedule();
	}
	m_clock_select = data;
}

void k5122_device::control_w(uint8_t data)
{
	if (data == m_control)
		return;

	LOG("%s: control %02x\n", machine().describe_context(), data);
	sync();

	attotime const now = machine().time();
	bool const was_active = active();
	m_control = data;

	if (m_floppy)
	{
		m_floppy->ss_w(!BIT(data, 2));
		m_floppy->dir_w(!BIT(data, 5));
		m_floppy->stp_w(BIT(data, 7));
	}

	if (m_writing && !write_enabled())
	{
		m_cur.pll.stop_writing(write_floppy(), now);
		m_writing = false;
		m_cur.pll.set_clock(cell_period());
		m_cur.pll.read_reset(now);
		m_cur.count = 0;
	}
	else if (!m_writing && write_enabled())
	{
		m_writing = true;
		m_last_bit = false;
		m_cur.pll.set_clock(cell_period());
		m_cur.pll.read_reset(now);
		m_cur.pll.start_writing(now, write_floppy());
		write_load();
	}
	else if (active() && !was_active)
	{
		m_cur.pll.set_clock(cell_period());
		m_cur.pll.read_reset(now);
		m_cur.shift = 0;
		m_cur.count = 0;
	}

	if (BIT(data, 5))
		m_cur.mark = false;

	schedule();
	update_busrq();
}


//**************************************************************************
//  BUS REQUEST
//**************************************************************************

void k5122_device::update_busrq()
{
	bool const state = active() && !(write_enabled() ? m_ardy : m_brdy);
	if (m_busrq != state)
	{
		m_busrq = state;
		m_out_busrq_cb(state);
	}
}

void k5122_device::ardy_w(int state)
{
	m_ardy = state;
	update_busrq();
}

void k5122_device::brdy_w(int state)
{
	m_brdy = state;
	update_busrq();
}


//**************************************************************************
//  DATA SEPARATOR
//**************************************************************************

attotime k5122_device::cell_period() const
{
	return attotime::from_nsec(BIT(m_clock_select, 2) ? 2000 : 1000);
}

floppy_image_device *k5122_device::write_floppy() const
{
	return (m_floppy && !m_floppy->wpt_r()) ? m_floppy : nullptr;
}

// returns true when a byte has been assembled
bool k5122_device::read_run(attotime const &limit)
{
	attotime tm;
	while (true)
	{
		int const bit = m_cur.pll.get_next_bit(tm, m_floppy, limit);
		if (bit < 0)
			return false;
		m_cur.shift = (m_cur.shift << 1) | bit;

		bool complete = false;
		if (BIT(m_control, 5) || m_cur.mark)
		{
			m_cur.count = (m_cur.count + 1) & 15;
			complete = !m_cur.count;
		}
		else
		{
			if (!BIT(m_control, 1))
				complete = m_cur.shift == 0x4489;
			else
				switch (m_cur.shift)
				{
				case 0xf57e: // FM FE
				case 0xf56f: // FM FB
				case 0xf56a: // FM F8
				case 0xf77a: // FM FC
				case 0x5224: // MFM C2
					complete = true;
					break;
				}
			if (complete)
			{
				m_cur.mark = true;
				m_cur.count = 0;
			}
		}

		if (complete)
		{
			m_next_data = BIT(m_control, 4) ? 0xff : bitswap<8>(m_cur.shift, 14, 12, 10, 8, 6, 4, 2, 0);
			return true;
		}
	}
}

void k5122_device::read_strobe()
{
	m_read_data = m_next_data;
	m_pio_data->strobe_b(0);
	m_pio_data->strobe_b(1);
}

void k5122_device::write_load()
{
	uint8_t const data = m_write_data;
	bool const mark = BIT(m_control, 1);
	bool const fm = !BIT(m_control, 4);

	uint8_t clock = 0xff;
	if (mark && (data == 0xfe || data == 0xfb || data == 0xf8))
		clock = 0xc7;
	else if (mark && data == 0xfc)
		clock = 0xd7;
	else if (!fm)
	{
		clock = ~(data | (data >> 1) | (m_last_bit ? 0x80 : 0x00));
		if (mark && data == 0xa1)
			clock = 0x0a;
		else if (mark && data == 0xc2)
			clock = 0x14;
	}

	m_write_shift = 0;
	for (int i = 7; i >= 0; i--)
		m_write_shift = (m_write_shift << 2) | (BIT(clock, i) << 1) | BIT(data, i);
	m_write_count = 16;
	m_last_bit = BIT(data, 0);

	m_pio_data->strobe_a(0);
	m_pio_data->strobe_a(1);
}

// bring the state up to the current time
void k5122_device::sync()
{
	if (!active())
		return;

	attotime const now = machine().time();
	if (m_writing)
	{
		attotime tm;
		while (m_write_count && !m_cur.pll.write_next_bit(BIT(m_write_shift, m_write_count - 1), tm, write_floppy(), now))
			m_write_count--;
		m_cur.pll.commit(write_floppy(), m_cur.pll.ctime);
	}
	else
	{
		m_cur = m_checkpoint;
		m_byte_pending = false;
		while (read_run(now))
			read_strobe();
		m_checkpoint = m_cur;
	}
}

// find out when something will happen
void k5122_device::schedule()
{
	if (!active())
	{
		m_byte_timer->adjust(attotime::never);
		return;
	}

	attotime const now = machine().time();
	attotime when;
	if (m_writing)
	{
		when = m_cur.pll.ctime + m_cur.pll.period * m_write_count;
	}
	else
	{
		attotime const limit = now + attotime::from_msec(1);
		m_checkpoint = m_cur;
		m_byte_pending = read_run(limit);
		when = m_byte_pending ? m_cur.pll.ctime : limit;
	}
	m_byte_timer->adjust(when > now ? when - now : attotime::zero);
}

TIMER_CALLBACK_MEMBER(k5122_device::byte_tick)
{
	if (m_writing)
	{
		attotime tm;
		while (m_write_count)
		{
			m_write_count--;
			m_cur.pll.write_next_bit(BIT(m_write_shift, m_write_count), tm, write_floppy(), attotime::never);
		}
		m_cur.pll.commit(write_floppy(), m_cur.pll.ctime);
		write_load();
	}
	else if (m_byte_pending)
	{
		m_byte_pending = false;
		read_strobe();
	}
	schedule();
}
