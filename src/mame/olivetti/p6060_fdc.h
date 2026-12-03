// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti P6060 floppy controller (FLOA/FLOB), one per disk of the FLODIS unit

***************************************************************************/

#ifndef MAME_OLIVETTI_P6060_FDC_H
#define MAME_OLIVETTI_P6060_FDC_H

#pragma once

#include <vector>

class p6060_fdc_device : public device_t, public device_image_interface
{
public:
	p6060_fdc_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock = 0);

	auto level1_cb() { return m_level1_cb.bind(); }
	auto level3_cb() { return m_level3_cb.bind(); }

	// CPU side, called by the machine while this controller is involved
	void select();
	void command(u8 data);
	void data_out(u8 data);
	void control_out(u8 data);   // byte sent outside a transfer (DEA right after selection)
	u8 data_in();
	u8 status_in() const { return m_ev_data; }
	u8 type_in(int level) const;
	u8 name_in() const { return m_ev_name; }
	bool event_pending() const { return m_ev_valid; }
	void com(int c);
	void level_end();
	// the FLODIS unit carries both disks under one head carriage
	void set_twin(p6060_fdc_device *twin) { m_twin = twin; }

	// image interface
	virtual bool is_readable()  const noexcept override { return true; }
	virtual bool is_writeable() const noexcept override { return true; }
	virtual bool is_creatable() const noexcept override { return false; }
	virtual bool is_reset_on_load() const noexcept override { return false; }
	virtual const char *file_extensions() const noexcept override { return "imd,img"; }
	virtual const char *image_type_name() const noexcept override { return "floppydisk"; }
	virtual const char *image_brief_type_name() const noexcept override { return "flop"; }
	virtual std::pair<std::error_condition, std::string> call_load() override;
	virtual void call_unload() override;

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:
	static constexpr int TRACKS = 77, SECTORS = 26, SECSIZE = 128;
	static constexpr int TRACK_BYTES = 5208;
	static constexpr int SECTOR_START = 146, SECTOR_PITCH = 194;

	devcb_write_line m_level1_cb;
	devcb_write_line m_level3_cb;

	emu_timer *m_byte_timer;
	emu_timer *m_step_timer;
	emu_timer *m_ready_timer;

	std::vector<u8> m_img;
	bool m_loaded;

	p6060_fdc_device *m_twin = nullptr;

	// head and mode
	int m_cyl;
	bool m_dir_fwd;
	bool m_step_armed = false;
	bool m_stepping;
	bool m_read_mode;
	bool m_write_req;    // the last 8x command had bit 0 set (81: write)
	bool m_write;        // the running transfer writes the data field
	bool m_verify_req;
	bool m_verify;       // 82: the CPU sends the data field, the controller compares
	bool m_dirty;
	std::vector<u8> m_imd_header;     // IMD comment, kept for rewriting
	std::vector<u8> m_imd_mode;       // IMD mode byte of each track
	void save_image();
	int m_sectors_done;
	bool m_settle;
	bool m_seek_done;
	bool m_interlock;
	int m_cmds_since_sel;
	attotime m_last_sel;
	bool m_fw_mode;      // the firmware protocol (double selection) has been seen
	bool m_after_end;    // an end (type 04) was reported and not yet closed
	u8 m_last_cmd;
	bool m_selected;

	// rotation and record
	int m_pos;
	int m_rec_byte;      // index of the current byte within the record, -1 when idle
	int m_rec_sector;
	u8 m_rec_buf[7 + 1 + SECSIZE + 2];
	int m_rec_len;
	bool m_compare;
	bool m_mismatch;
	u8 m_cur;

	// level 3 event
	bool m_ev_valid;
	u8 m_ev_name, m_ev_type, m_ev_data;
	std::vector<std::array<u8, 2>> m_ev_queue;

	TIMER_CALLBACK_MEMBER(byte_tick);
	TIMER_CALLBACK_MEMBER(step_tick);
	TIMER_CALLBACK_MEMBER(ready_tick);

	void post_event(u8 type, u8 status);
	void next_event();
	void start_record(int sector);
	static u16 crc16(const u8 *p, int len);
	bool parse_imd(const std::vector<u8> &f);
};

DECLARE_DEVICE_TYPE(P6060_FDC, p6060_fdc_device)

#endif // MAME_OLIVETTI_P6060_FDC_H
