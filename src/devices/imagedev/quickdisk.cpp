// license:BSD-3-Clause
// copyright-holders:friol
/*********************************************************************

    quickdisk.cpp

    Mitsumi Quick Disk drive (2.8" disks)

    Each side of a disk holds a single spiral track, always read or
    written from its beginning: there are no sectors to seek to.  When
    the motor starts the head returns to the start of the spiral, then
    the drive is ready for as long as the head is over the data area.

    This is a floppy drive with a single track, where a "revolution"
    is a whole pass over the spiral.  An image holds one side.

    Times are those measured on a Sharp MZ-1F11, see
    https://www.sharpmz.net/qdinside.htm

    TODO:
    - the real mechanism completes its cycle even if the motor signal
      is removed before the end

*********************************************************************/

#include "emu.h"
#include "quickdisk.h"

#include "formats/flopimg.h"


DEFINE_DEVICE_TYPE(QUICKDISK, quickdisk_image_device, "quickdisk_image", "Mitsumi Quick Disk")


namespace {

constexpr double DATA_AREA_SECONDS = 5.52;
constexpr int HEAD_RETURN_MSEC = 1940;

} // anonymous namespace


quickdisk_image_device::quickdisk_image_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock) :
	floppy_image_device(mconfig, QUICKDISK, tag, owner, clock)
{
	// the longest MFM interval is about 20us at 101.6 kbit/s
	m_amplifier_freakout_time = m_amplifier_freakout_delay = attotime::from_usec(50);
}

quickdisk_image_device::~quickdisk_image_device()
{
}

void quickdisk_image_device::setup_characteristics()
{
	m_form_factor = floppy_image::FF_28;
	m_tracks = 1;
	m_sides = 1;
	set_rpm(60 / DATA_AREA_SECONDS);

	add_variant(floppy_image::SSDD);
}

void quickdisk_image_device::device_start()
{
	floppy_image_device::device_start();

	m_head_timer = timer_alloc(FUNC(quickdisk_image_device::head_moved), this);

	save_item(NAME(m_motor));
}

void quickdisk_image_device::device_reset()
{
	stop();
	floppy_image_device::device_reset();
	m_motor = 1;
}

void quickdisk_image_device::device_post_load()
{
	// a pending write belongs to the session before the load; hosts must start it again
	m_writing = false;
	m_write_transition_times.clear();
	cache_clear();
}

std::pair<std::error_condition, std::string> quickdisk_image_device::call_load()
{
	stop();
	auto const result = floppy_image_device::call_load();
	if (!result.first && !m_motor)
		return_head();
	return result;
}

std::pair<std::error_condition, std::string> quickdisk_image_device::call_create(int format_type, util::option_resolution *format_options)
{
	stop();
	auto const result = floppy_image_device::call_create(format_type, format_options);
	if (!result.first)
	{
		// leave a valid image even if nothing is ever written
		m_image->set_form_variant(floppy_image::FF_28, floppy_image::SSDD);
		m_image_dirty = true;
		if (!m_motor)
			return_head();
	}
	return result;
}

void quickdisk_image_device::call_unload()
{
	stop();
	floppy_image_device::call_unload();
}

void quickdisk_image_device::mon_w(int state)
{
	if (state == m_motor)
		return;

	m_motor = state;
	if (m_motor)
		stop();
	else if (m_image)
		return_head();
}

void quickdisk_image_device::return_head()
{
	m_head_timer->adjust(attotime::from_msec(HEAD_RETURN_MSEC), 1);
}

// also saves the changes to the image
void quickdisk_image_device::stop()
{
	m_head_timer->adjust(attotime::never);
	if (!m_mon)
	{
		write_end(machine().time());
		floppy_image_device::mon_w(1);
	}
}

TIMER_CALLBACK_MEMBER(quickdisk_image_device::head_moved)
{
	if (param)
	{
		// start of the spiral
		m_stopped_position = 0;
		floppy_image_device::mon_w(0);
		m_ready_counter = 0; // not derived from the index pulses
		set_ready(false);
		m_head_timer->adjust(m_rev_time - attotime::from_msec(1), 0);
	}
	else
	{
		// end of the spiral: go back, as the motor is still on
		stop();
		return_head();
	}
}
