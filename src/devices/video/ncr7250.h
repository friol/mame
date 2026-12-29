// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    NCR 7250 CRT Controller

***************************************************************************/

#ifndef MAME_VIDEO_NCR7250_H
#define MAME_VIDEO_NCR7250_H

#pragma once

class ncr7250_device : public device_t, public device_video_interface
{
public:
	ncr7250_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	// mask options; the defaults are those of the standard part
	ncr7250_device &set_columns(unsigned htotal, unsigned columns) { m_htotal = htotal; m_columns = columns; return *this; }
	ncr7250_device &set_rows(unsigned rows, unsigned cell_height, unsigned underline) { m_rows = rows; m_cell_height = cell_height; m_underline = underline; return *this; }
	ncr7250_device &set_vtotal(unsigned vtotal_60hz, unsigned vtotal_50hz) { m_vtotal[0] = vtotal_60hz; m_vtotal[1] = vtotal_50hz; return *this; }

	// character set, nine dots per line (the default is the standard set)
	ncr7250_device &set_charset(const u16 (*charset)[12]) { m_charset = charset; return *this; }

	// field attribute codes are those from 80 on that match 80 under the mask;
	// the other values are the bits that select each function, 0 if missing
	ncr7250_device &set_field_functions(u8 mask, u8 reverse, u8 highlight, u8 blank, u8 blink, u8 underline, u8 graphics)
	{
		m_field_mask = mask;
		m_field_reverse = reverse;
		m_field_highlight = highlight;
		m_field_blank = blank;
		m_field_blink = blink;
		m_field_underline = underline;
		m_field_graphics = graphics;
		return *this;
	}

	void write(offs_t offset, u8 data);
	u8 read(offs_t offset);

	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	static constexpr unsigned CELL_WIDTH = 9;

	enum : u8
	{
		SF_DOUBLE_SPACE = 0x01,
		SF_BLANK        = 0x02,
		SF_CURSOR_OFF   = 0x04,
		SF_REVERSE      = 0x08,
		SF_CHOP         = 0x10,
		SF_SPLIT        = 0x20,
		SF_LINE_GFX     = 0x40,
		SF_FORMAT1      = 0x80
	};

	static const u16 s_standard_charset[256][12];

	void update_timing();

	unsigned m_htotal, m_columns, m_rows, m_cell_height, m_underline;
	unsigned m_vtotal[2];
	const u16 (*m_charset)[12];
	u8 m_field_mask;
	u8 m_field_reverse, m_field_highlight, m_field_blank, m_field_blink, m_field_underline, m_field_graphics;

	std::unique_ptr<u8[]> m_vram;
	u16 m_cursor;
	u16 m_top;
	u16 m_split_addr;
	u8 m_split_row;
	u8 m_function;
	u16 m_addr;
};

DECLARE_DEVICE_TYPE(NCR7250, ncr7250_device)

#endif // MAME_VIDEO_NCR7250_H
