// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti P6060 floppy controller (FLOA/FLOB), one per disk of the
    FLODIS unit

    No documentation of the controller is known; its behaviour is deduced
    from the boot ROM and the drive interface described in the FLODIS manual.
    The two disks of a FLODIS share one head carriage (SEDIA only picks the
    head), and the firmware seeks the second disk counting from the track the
    first one left, so both controllers keep the same cylinder.

    - Selection answers on level 3 with type 01 (ready).
    - Commands (ECO): a byte with 0x80 enters read mode and stops a seek;
      0x40 sets seek mode with 0x08 = forward; 0x10 starts stepping.
    - Each step reports type 08 status 02; reaching track 00 reports 46.
    - In read mode the index reports type 08 status 01, and each record
      raises level 1 for every byte: ID (7 bytes), data mark, 128 data
      bytes, CRC (2) and one end request.  The CPU sends the expected ID
      bytes; the controller compares them unless COM C7 switched the
      comparison off (COM C8 switches it on).  After the data mark the
      type read on level 1 has bit 0 set on a mismatch, and the record is
      abandoned.  A record read in full reports type 08 status 00.

    FM byte time at 250 kbit/s is 32 us; one revolution at 360 rpm.

***************************************************************************/

#include "emu.h"
#include "p6060_fdc.h"

#define LOG_EV   (1U << 1)
#define LOG_CMD  (1U << 2)
#define LOG_REC  (1U << 3)
#define VERBOSE (LOG_EV | LOG_CMD | LOG_REC)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(P6060_FDC, p6060_fdc_device, "p6060_fdc", "Olivetti P6060 floppy controller")

p6060_fdc_device::p6060_fdc_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: device_t(mconfig, P6060_FDC, tag, owner, clock)
	, device_image_interface(mconfig, *this)
	, m_level1_cb(*this)
	, m_level3_cb(*this)
	, m_loaded(false)
{
}

void p6060_fdc_device::device_start()
{
	m_byte_timer = timer_alloc(FUNC(p6060_fdc_device::byte_tick), this);
	m_step_timer = timer_alloc(FUNC(p6060_fdc_device::step_tick), this);
	m_ready_timer = timer_alloc(FUNC(p6060_fdc_device::ready_tick), this);
	m_cyl = 3;
	m_dirty = false;
	save_item(NAME(m_write));
	save_item(NAME(m_write_req));

	save_item(NAME(m_cyl));
	save_item(NAME(m_dir_fwd));
	save_item(NAME(m_stepping));
	save_item(NAME(m_step_armed));
	save_item(NAME(m_read_mode));
	save_item(NAME(m_sectors_done));
	save_item(NAME(m_settle));
	save_item(NAME(m_seek_done));
	save_item(NAME(m_interlock));
	save_item(NAME(m_cmds_since_sel));
	save_item(NAME(m_fw_mode));
	save_item(NAME(m_last_sel));
	save_item(NAME(m_after_end));
	save_item(NAME(m_last_cmd));
	save_item(NAME(m_selected));
	save_item(NAME(m_pos));
	save_item(NAME(m_rec_byte));
	save_item(NAME(m_rec_sector));
	save_item(NAME(m_rec_buf));
	save_item(NAME(m_rec_len));
	save_item(NAME(m_compare));
	save_item(NAME(m_mismatch));
	save_item(NAME(m_cur));
	save_item(NAME(m_ev_valid));
	save_item(NAME(m_ev_name));
	save_item(NAME(m_ev_type));
	save_item(NAME(m_ev_data));
}

void p6060_fdc_device::device_reset()
{
	m_dir_fwd = false;
	m_stepping = false;
	m_step_armed = false;
	m_read_mode = false;
	m_write_req = false;
	m_write = false;
	m_verify_req = false;
	m_verify = false;
	m_sectors_done = 0;
	m_settle = false;
	m_seek_done = false;
	m_interlock = false;
	m_cmds_since_sel = -1;
	m_fw_mode = false;
	m_last_sel = attotime::zero;
	m_after_end = false;
	m_last_cmd = 0;
	m_selected = false;
	m_pos = 0;
	m_rec_byte = -1;
	m_rec_sector = 0;
	m_rec_len = 0;
	m_compare = true;
	m_mismatch = false;
	m_cur = 0;
	m_ev_valid = false;
	m_ev_name = m_ev_type = m_ev_data = 0;
	m_ev_queue.clear();
	m_byte_timer->adjust(attotime::never);
	m_step_timer->adjust(attotime::never);
	m_ready_timer->adjust(attotime::never);
	m_level3_cb(CLEAR_LINE);
}

// ---------------------------------------------------------------- image

bool p6060_fdc_device::parse_imd(const std::vector<u8> &f)
{
	size_t p = 0;
	while (p < f.size() && f[p] != 0x1a)
		p++;
	p++;
	m_imd_header.assign(f.begin(), f.begin() + std::min(p, f.size()));
	m_imd_mode.assign(TRACKS, 0x00);
	while (p + 5 <= f.size())
	{
		const u8 mode = f[p], cyl = f[p + 1], head = f[p + 2], nsec = f[p + 3], sizecode = f[p + 4];
		if (cyl < TRACKS)
			m_imd_mode[cyl] = mode;
		p += 5;
		const u8 *smap = &f[p];
		p += nsec;
		if (head & 0x80)
			p += nsec;
		if (head & 0x40)
			p += nsec;
		const int size = 128 << sizecode;
		for (int i = 0; i < nsec; i++)
		{
			if (p >= f.size())
				return false;
			const u8 t = f[p++];
			if (t == 0)
				continue;
			const int s = smap[i];
			const bool fill = (t == 2 || t == 4 || t == 6 || t == 8);
			if (cyl < TRACKS && (head & 0x0f) == 0 && s >= 1 && s <= SECTORS && size == SECSIZE)
			{
				u8 *d = &m_img[(cyl * SECTORS + s - 1) * SECSIZE];
				if (fill)
					std::fill_n(d, SECSIZE, f[p]);
				else if (p + SECSIZE <= f.size())
					std::copy_n(&f[p], SECSIZE, d);
			}
			p += fill ? 1 : size;
		}
	}
	return true;
}

std::pair<std::error_condition, std::string> p6060_fdc_device::call_load()
{
	std::vector<u8> f(length());
	if (fread(f.data(), f.size()) != f.size())
		return std::make_pair(image_error::UNSPECIFIED, std::string("read error"));
	m_img.assign(TRACKS * SECTORS * SECSIZE, 0xe5);
	m_imd_header.clear();
	m_dirty = false;
	if (is_filetype("imd"))
	{
		if (!parse_imd(f))
			return std::make_pair(image_error::INVALIDIMAGE, std::string("bad IMD file"));
	}
	else
		std::copy_n(f.begin(), std::min(f.size(), m_img.size()), m_img.begin());
	m_loaded = true;
	return std::make_pair(std::error_condition(), std::string());
}

// Written sectors go back to the file when the image is unloaded: an IMD is
// rewritten with every sector uncompressed, so it never gets shorter.
void p6060_fdc_device::save_image()
{
	if (!m_dirty || is_readonly())
		return;
	std::vector<u8> out;
	if (!m_imd_header.empty())
	{
		out = m_imd_header;
		for (int cyl = 0; cyl < TRACKS; cyl++)
		{
			out.insert(out.end(), { m_imd_mode[cyl], u8(cyl), 0x00, u8(SECTORS), 0x00 });
			for (int s = 1; s <= SECTORS; s++)
				out.push_back(s);
			for (int s = 0; s < SECTORS; s++)
			{
				out.push_back(0x01);
				const u8 *d = &m_img[(cyl * SECTORS + s) * SECSIZE];
				out.insert(out.end(), d, d + SECSIZE);
			}
		}
	}
	else
		out = m_img;
	fseek(0, SEEK_SET);
	fwrite(out.data(), out.size());
	m_dirty = false;
}

void p6060_fdc_device::call_unload()
{
	save_image();
	m_loaded = false;
	m_img.clear();
}

// ---------------------------------------------------------------- events

void p6060_fdc_device::post_event(u8 type, u8 status)
{
	if (type != 0x01 && type != 0x03)
		m_interlock = false;
	m_ev_queue.push_back({ type, status });
	if (!m_ev_valid)
		next_event();
}

void p6060_fdc_device::next_event()
{
	if (m_ev_queue.empty())
	{
		m_ev_valid = false;
		return;
	}
	m_ev_valid = true;
	m_ev_name = 0x60;
	m_ev_type = m_ev_queue.front()[0];
	m_ev_data = m_ev_queue.front()[1];
	m_ev_queue.erase(m_ev_queue.begin());
	LOGMASKED(LOG_EV, "%.6f event type %02X status %02X (cyl %d pos %d)\n", machine().time().as_double(), m_ev_type, m_ev_data, m_cyl, m_pos);
	m_level3_cb(ASSERT_LINE);
}

// ---------------------------------------------------------------- CPU side

void p6060_fdc_device::select()
{
	if (!m_selected)
	{
		m_selected = true;
		m_pos = 0;
		m_byte_timer->adjust(attotime::from_usec(32), 0, attotime::from_usec(32));
	}
	// The firmware selects twice in a row and sends its commands after the
	// second selection; those commands are acknowledged with type 03.  The
	// boot ROM always sends commands after a single selection.
	const attotime now = machine().time();
	// measured: phase 2 follows phase 1 by 110-200 us; WAIT polls every ~620 us
	const bool quick = (now - m_last_sel) < attotime::from_usec(400);
	m_last_sel = now;
	if (m_cmds_since_sel == 0 && quick && !m_stepping && !m_seek_done)
	{
		m_interlock = true;
		m_fw_mode = true;
	}
	m_cmds_since_sel = 0;
	m_ready_timer->adjust(attotime::zero);
}

TIMER_CALLBACK_MEMBER(p6060_fdc_device::ready_tick)
{
	// while a seek is in progress the controller answers busy (status 20):
	// the firmware selects again later, the ROM restarts (828e)
	post_event(0x01, !m_loaded ? 0x10 : (m_stepping || m_seek_done) ? 0x20 : 0x00);
}

void p6060_fdc_device::command(u8 data)
{
	LOGMASKED(LOG_CMD, "command %02X (cyl %d)\n", data, m_cyl);
	// after the A0 exchange the firmware expects its command bytes to be
	// acknowledged with type 03 (level 3 A17D resumes level 4 at AAC6)
	if (m_cmds_since_sel >= 0)
		m_cmds_since_sel++;
	if (data == 0x00 && m_after_end)
	{
		// the CPU closes a finished operation
		m_after_end = false;
		return;
	}
	if (m_interlock)
	{
		// queued now, taken after the firmware's level 3 handler has sent all
		// its command bytes
		m_interlock = false;
		post_event(0x03, 0x00);
	}
	if (data & 0x80)
	{
		// stop seeking and load the head; until the transfer starts the
		// passing sector marks are reported (the ROM counts the settling)
		m_seek_done = false;
		m_stepping = false;
		m_step_timer->adjust(attotime::never);
		if (!m_read_mode)
			m_settle = true;
		m_write_req = BIT(data, 0);   // 81 writes; 82 verifies (the CPU sends the data and the controller compares)
		m_verify_req = BIT(data, 1);
		m_last_cmd = data;
		return;
	}
	if (data == 0x00 && m_read_mode && m_sectors_done)
	{
		// end of a run of sectors: report the operation finished (type 04)
		m_read_mode = false;
		m_write = false;
		m_verify = false;
		m_settle = false;
		m_rec_byte = -1;
		m_sectors_done = 0;
		m_last_cmd = data;
		m_after_end = true;
		post_event(0x04, 0x00);
		return;
	}
	if (data == 0x00 && (m_last_cmd & 0x80))
	{
		// 80 00: start the transfer
		m_settle = false;
		m_read_mode = true;
		m_write = m_write_req;
		m_verify = m_verify_req;
		m_sectors_done = 0;
		m_last_cmd = data;
		return;
	}
	if (data == 0x00 && m_seek_done)
	{
		// a lone 00 after reaching track 00 ends a restore (firmware A1BE)
		m_seek_done = false;
		m_last_cmd = data;
		m_after_end = true;
		post_event(0x04, 0x00);
		return;
	}
	m_seek_done = false;
	m_last_cmd = data;
	if (data & 0x40)
	{
		m_read_mode = false;
		m_settle = false;
		m_rec_byte = -1;
		m_dir_fwd = BIT(data, 3);
	}
	if (data & 0x10)
	{
		m_dir_fwd = BIT(data, 3);
		m_stepping = true;
		// The real drive steps every 5 ms (FLODIS oscillator), but the boot
		// ROM allows only ~256 loops of level 4 for a whole restore, from any
		// track. So each step here follows the end of the level 3 activation
		// that took the previous step event: the firmware sends its stop
		// command from that handler and sees it arrive before the next step.
		m_step_armed = false;
		m_step_timer->adjust(attotime::from_usec(100));
	}
}

TIMER_CALLBACK_MEMBER(p6060_fdc_device::step_tick)
{
	if (!m_stepping)
		return;
	if (m_dir_fwd)
	{
		if (m_cyl < TRACKS - 1)
			m_cyl++;
		post_event(0x08, 0x02);
	}
	else
	{
		if (m_cyl > 0)
			m_cyl--;
		if (m_cyl == 0)
		{
			m_stepping = false;
			m_step_timer->adjust(attotime::never);
			m_seek_done = true;
			post_event(0x08, 0x46);   // step done + track 00 (firmware A1AF needs bit 1)
		}
		else
			post_event(0x08, 0x02);
	}
	if (m_twin)
		m_twin->m_cyl = m_cyl;
}

// the CPU ended a level 3 activation (COM C0)
void p6060_fdc_device::level_end()
{
	if (m_step_armed)
	{
		m_step_armed = false;
		if (m_stepping)
			m_step_timer->adjust(attotime::from_usec(5));
	}
}

void p6060_fdc_device::com(int c)
{
	switch (c)
	{
	case 4: // ECOT: the level 3 event was taken
		if (m_ev_valid)
		{
			if (m_stepping && m_ev_type == 0x08 && m_ev_data == 0x02)
				m_step_armed = true;
			m_level3_cb(CLEAR_LINE);
			next_event();
		}
		break;
	case 7: m_compare = false; break;
	case 8: m_compare = true; break;
	case 3: // peripheral reset
		device_reset();
		break;
	}
}

u8 p6060_fdc_device::type_in(int level) const
{
	if (level == 1)
		return m_mismatch ? 0x01 : 0x00;
	return m_ev_type;
}

void p6060_fdc_device::control_out(u8 data)
{
	LOGMASKED(LOG_CMD, "control byte %02X\n", data);
}

void p6060_fdc_device::data_out(u8 data)
{
	if (m_rec_byte < 0)
		return;
	// writing: after the ID and the data mark the CPU sends the data field
	if (m_write && m_rec_byte >= 8 && m_rec_byte < 8 + SECSIZE)
	{
		if (!m_mismatch)
		{
			m_img[(m_cyl * SECTORS + m_rec_sector) * SECSIZE + m_rec_byte - 8] = data;
			m_dirty = true;
		}
		return;
	}
	if (m_compare && data != m_cur)
	{
		if (!m_mismatch)
			LOGMASKED(LOG_REC, "sector %d byte %d: expected %02X found %02X\n", m_rec_sector + 1, m_rec_byte, data, m_cur);
		m_mismatch = true;
	}
}

u8 p6060_fdc_device::data_in()
{
	return m_cur;
}

// ---------------------------------------------------------------- rotation

u16 p6060_fdc_device::crc16(const u8 *p, int len)
{
	u16 crc = 0xffff;
	for (int i = 0; i < len; i++)
	{
		crc ^= u16(p[i]) << 8;
		for (int b = 0; b < 8; b++)
			crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
	}
	return crc;
}

void p6060_fdc_device::start_record(int sector)
{
	u8 *r = m_rec_buf;
	r[0] = 0xfe;
	r[1] = m_cyl;
	r[2] = 0;
	r[3] = sector + 1;
	r[4] = 0;
	u16 crc = crc16(r, 5);
	r[5] = crc >> 8;
	r[6] = crc & 0xff;
	r[7] = 0xfb;
	const u8 *d = &m_img[(m_cyl * SECTORS + sector) * SECSIZE];
	std::copy_n(d, SECSIZE, &r[8]);
	crc = crc16(&r[7], 1 + SECSIZE);
	r[8 + SECSIZE] = crc >> 8;
	r[9 + SECSIZE] = crc & 0xff;
	// after the CRC a read gives one more request (boot ROM), a write or verify two:
	// with fewer the CPU falls behind on the next sector of a multi-sector transfer
	m_rec_len = 10 + SECSIZE + ((m_write || m_verify) ? 2 : 1);
	m_rec_sector = sector;
	m_rec_byte = 0;
	m_mismatch = false;
	m_compare = true;
}

TIMER_CALLBACK_MEMBER(p6060_fdc_device::byte_tick)
{
	m_pos = (m_pos + 1) % TRACK_BYTES;
	if (m_settle)
	{
		const int r = m_pos - SECTOR_START;
		if (r >= 0 && (r % SECTOR_PITCH) == 0 && r / SECTOR_PITCH < SECTORS)
			post_event(0x08, 0x02);
		return;
	}
	if (!m_read_mode)
		return;

	if (m_pos == 0)
		post_event(0x08, 0x01);

	if (!m_loaded)
		return;

	const int rel = m_pos - SECTOR_START;
	if (rel >= 0 && (rel % SECTOR_PITCH) == 0 && rel / SECTOR_PITCH < SECTORS)
	{
		start_record(rel / SECTOR_PITCH);
	}
	else if (m_rec_byte >= 0)
	{
		if (m_rec_byte == 7 && m_mismatch)
		{
			m_rec_byte = -1;   // the CPU gave up on this record
			return;
		}
		m_rec_byte++;
		if (m_rec_byte >= m_rec_len)
		{
			m_rec_byte = -1;
			return;
		}
	}
	else
		return;

	// byte 7 (the data mark) comes after the 11-byte gap following the ID
	m_cur = m_rec_byte < m_rec_len - 1 ? m_rec_buf[m_rec_byte] : 0x00;
	m_level1_cb(ASSERT_LINE);
	m_level1_cb(CLEAR_LINE);

	// The sector is reported together with its last data byte: level 3 has
	// to count it before level 4 sees the transfer end and reads the count
	// of remaining sectors (boot ROM 8366-839b).
	if (m_rec_byte == 7 + SECSIZE)
	{
		m_sectors_done++;
		LOGMASKED(LOG_REC, "sector %d.%d %s\n", m_cyl, m_rec_sector + 1, m_write ? "written" : "read");
		post_event(0x08, 0x00);
	}
}
