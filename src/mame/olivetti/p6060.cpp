// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti P6060 (1975)

    TTL processor PUCE on two boards, microcode loaded from the system
    floppy into firmware RAM, 32-character display, 96-key keyboard,
    console with lamps, thermal printer, 8" FM floppy (77x26x128).

    Word map (16-bit words):
      0000-7fff  RAM (system software and user area, byte-addressed by the
                 interpreted code)
      8000-87ff  boot ROM
      8800-bfff  firmware RAM

***************************************************************************/

#include "emu.h"
#include "cpu/puce/puce.h"
#include "p6060_fdc.h"

#include "imagedev/printer.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"
#include "sound/beep.h"

#include <deque>

#define LOG_IO (1U << 1)
#define VERBOSE (LOG_IO)
#include "logmacro.h"

namespace {

class p6060_state : public driver_device
{
public:
	p6060_state(const machine_config &mconfig, device_type type, const char *tag)
		: driver_device(mconfig, type, tag)
		, m_maincpu(*this, "maincpu")
		, m_fdc(*this, "fdc%u", 0U)
		, m_screen(*this, "screen")
		, m_printer(*this, "printer")
		, m_beep(*this, "beep")
		, m_keys(*this, "KEY%u", 0U)
		, m_mod(*this, "MOD")
		, m_console(*this, "CONSOLE")
		, m_wheel(*this, "WHEEL")
		, m_lamp_out(*this, "lamp%u", 0U)
		, m_fwram(*this, "fwram")
	{ }

	void p6060(machine_config &config) ATTR_COLD;

	static constexpr feature_type imperfect_features() { return feature::SOUND; }   // buzzer tone not documented

private:
	required_device<puce_device> m_maincpu;
	// two drives on one controller bus: selection E0 (boot drive) and 60;
	// the firmware turns CCW device C1 into E0 and C0 into 60 (AA0B-AA12)
	required_device_array<p6060_fdc_device, 2> m_fdc;
	static constexpr u8 FDC_SEL[2] = { 0xe0, 0x60 };
	required_device<screen_device> m_screen;
	required_device<printer_image_device> m_printer;
	required_device<beep_device> m_beep;
	emu_timer *m_beep_timer = nullptr;
	TIMER_CALLBACK_MEMBER(beep_off) { m_beep->set_state(0); }

	static constexpr int DISP_COLS = 224;    // 32 characters x (5 dots + 2 spacing)
	static constexpr int PAPER_Y = 68;

	u8 m_sel = 0;
	u8 m_conn = 0;
	bool m_goino_pending = false;   // periodic GOINO interrupt not yet taken
	bool m_soft_pending = false;    // COM C1 not yet taken
	bool m_key_pending = false;     // GOINO key interrupt not yet taken
	bool m_l3_named = false;        // ENTL read a name during this level 3 activation
	u8 m_goino_type = 0;
	u8 m_key_cur = 0;            // type of the GOINO interrupt last taken
	int m_goino_in = -1;            // byte the GOINO answers to the last DEA
	static constexpr int KEY_ROWS = 5;
	required_ioport_array<KEY_ROWS> m_keys;
	required_ioport m_mod;
	required_ioport m_console;
	required_ioport m_wheel;
	u8 m_console_prev = 0;
	u16 m_key_prev[KEY_ROWS] = { };
	emu_timer *m_scan_timer = nullptr;
	TIMER_CALLBACK_MEMBER(key_scan);
	std::deque<u16> m_keyq;          // key codes; KEY_PAUSE waits a second
	emu_timer *m_key_timer = nullptr;
	TIMER_CALLBACK_MEMBER(key_tick);
	static constexpr u16 KEY_PAUSE = 0x100;
	static constexpr u16 KEY_SPECIAL = 0x200;   // sent as GOINO type 60 instead of 10
	static constexpr u16 KEY_CONSOLE = 0x400;   // console key: GOINO type 30, read with DEA 85 (a476)
	u8 key_type(u16 k) const { return (k & KEY_CONSOLE) ? 0x30 : (k & KEY_SPECIAL) ? 0x60 : m_key_type; }
	bool key_type_pending() const { return m_goino_type == m_key_type || m_goino_type == 0x60 || m_goino_type == 0x30; }
	void key_post(u16 code);
	u8 m_key_type = 0x10;           // GOINO interrupt type of a key
	bool m_fdc_l3[2] = { };         // floppy drive level 3 lines

	void update_l3();
	template <int N> void fdc_l3_w(int state) { m_fdc_l3[N] = state; update_l3(); }
	// device on the bus: the selected one, or the one whose interrupt was taken
	p6060_fdc_device *conn_fdc() { return m_conn == FDC_SEL[0] ? m_fdc[0].target() : m_conn == FDC_SEL[1] ? m_fdc[1].target() : nullptr; }
	// drive doing the current transfer (level 1, COM C7/C8): the last one
	// selected or whose interrupt was taken; level 4 meanwhile selects 00
	int m_act = 0;
	int pending_fdc() const { return m_fdc[0]->event_pending() ? 0 : m_fdc[1]->event_pending() ? 1 : -1; }
	u8 m_disp[DISP_COLS] = { };
	bool m_goino_irq_on = false;
	emu_timer *m_goino_timer = nullptr;
	TIMER_CALLBACK_MEMBER(goino_tick);
	u16 m_lamps = 0;
	u16 m_lamps_latched = 0;
	output_finder<16> m_lamp_out;   // console lamps, numbered from the left
	int m_lamp_bits = 0;
	attotime m_kbd_ready_since;
	static constexpr int LAMP_KBD_READY = 8;   // steady: waiting for the keyboard, blinking: busy
	static constexpr int LAMP_BUZZER = 13;     // set by INIO X'40' (firmware a456-a45b)

	void goino_w(u16 data);

	// thermal printer, run by the GOINO: FFxx starts a line; on every tick
	// (F4) the head prints the 7 dot columns the firmware left in RAM at the
	// byte [03] points to (5 of the character, 2 of spacing; the first tick
	// after FFxx finds the buffer still empty); F1 ends the line, each F2
	// moves the paper one dot row (10 per line), F3 ends the feed
	static constexpr int PAPER_COLS = 80 * 7;
	static constexpr int PAPER_ROWS = 130;
	u8 m_paper[PAPER_ROWS][PAPER_COLS] = { };
	bool m_prn_line = false;
	bool m_prn_skip = false;
	bool m_prn_nl = false;
	bool m_prn_feed = false;
	bool m_prn_plot = false;        // the line comes from the plotter image
	int m_prn_x = 0;
	int m_prn_steps = 0;
	std::string m_prn_text;
	void printer_w(u8 cmd);
	u8 ram_byte(u16 a) { const u16 w = m_maincpu->space(AS_PROGRAM).read_word(a >> 1); return BIT(a, 0) ? (w & 0xff) : (w >> 8); }
	char printer_char(const u8 *cols);
	u32 screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

	void mem_map(address_map &map) ATTR_COLD;

	void sel_w(u8 data);
	void cmd_w(offs_t offset, u16 data);
	void data_w(offs_t offset, u16 data);
	u8 data_r();
	u8 name_r();
	u8 type_r();
	void com_w(u8 data);
	void ecof_w(int state);
	u8 con_r();
	void con_w(u16 data);

	u16 absent_r(offs_t offset);
	void absent_w(offs_t offset, u16 data);
	void probe_w(offs_t offset, u16 data);
	void fwram_w(offs_t offset, u16 data, u16 mem_mask);
	required_shared_ptr<u16> m_fwram;

	virtual void machine_start() override ATTR_COLD;
};

void p6060_state::mem_map(address_map &map)
{
	map(0x0000, 0x7fff).ram();
	map(0x8000, 0x87ff).rom().region("maincpu", 0).w(FUNC(p6060_state::probe_w));
	map(0x8800, 0xbfff).readonly().share(m_fwram).w(FUNC(p6060_state::fwram_w));
	map(0xc000, 0xffff).rw(FUNC(p6060_state::absent_r), FUNC(p6060_state::absent_w));
}

// A missing memory module does not answer and raises a level 3 request:
// the boot ROM probe sets D3 and its level 3 code (807d) then resumes
// level 4 at 80a8, which records the first empty address.
u16 p6060_state::absent_r(offs_t offset)
{
	if (!machine().side_effects_disabled())
		m_maincpu->request(puce_device::LEVEL3);
	return 0xffff;
}

void p6060_state::absent_w(offs_t offset, u16 data)
{
	m_maincpu->request(puce_device::LEVEL3);
}

// The boot ROM probe (8098-80a0) holds DI bit 3 while it writes a bank; the
// ROM and the firmware RAM are not user memory, so they answer like a missing
// module and the user memory ends at word 8000 (64K bytes).
void p6060_state::probe_w(offs_t offset, u16 data)
{
	if (BIT(m_maincpu->di(), 3))
		m_maincpu->request(puce_device::LEVEL3);
}

void p6060_state::fwram_w(offs_t offset, u16 data, u16 mem_mask)
{
	if (BIT(m_maincpu->di(), 3))
		m_maincpu->request(puce_device::LEVEL3);
	else
		COMBINE_DATA(&m_fwram[offset]);
}

void p6060_state::sel_w(u8 data)
{
	LOGMASKED(LOG_IO, "%04X L%d: sel %02X\n", m_maincpu->ppc(), m_maincpu->level(), data);
	m_sel = data;
	m_conn = data;
	for (int i = 0; i < 2; i++)
		if (data == FDC_SEL[i])
		{
			m_act = i;
			m_fdc[i]->select();
		}
}

void p6060_state::cmd_w(offs_t offset, u16 data)
{
	LOGMASKED(LOG_IO, "%04X L%d: cmd%s %0*X (sel %02X)\n", m_maincpu->ppc(), m_maincpu->level(), offset ? ".W" : ".B", offset ? 4 : 2, data, m_sel);
	if (conn_fdc() && !offset)
		conn_fdc()->command(data);
}

void p6060_state::data_w(offs_t offset, u16 data)
{
	if (m_maincpu->level() == 1 && !offset)
	{
		m_fdc[m_act]->data_out(data);
		return;
	}
	if (conn_fdc() && !offset)
	{
		conn_fdc()->control_out(data);
		return;
	}
	if (m_conn == 0x00 && !offset)
	{
		// GOINO request byte (DEA); 85 reads the key code (firmware A476)
		LOGMASKED(LOG_IO, "%04X L%d: GOINO byte %02X\n", m_maincpu->ppc(), m_maincpu->level(), data);
		// 90 reads the printer status, bit 4 = busy with a line or its paper
		// feed (firmware be08-be10; INIO then answers busy and the system waits),
		// and in the low nibble the console decimal wheel (INIO 6x, be7a-be7d):
		// 0-13 decimals, 14 ST, 15 Flt
		if (data == 0x90)
			m_goino_in = ((m_prn_line || m_prn_feed) ? 0x10 : 0x00) | (m_wheel->read() & 0x0f);
		else if ((data == 0x85 || data == 0xa0) && key_type_pending())
		{
			m_goino_in = m_key_cur;
			m_goino_type = 0x00;
			if (!m_keyq.empty())
				m_key_timer->adjust(attotime::from_msec(100));
		}
		return;
	}
	if (offset && (data >> 8) >= 0xf0)
	{
		// GOINO control words; the firmware initializer sends F4-FE (1084-1094)
		// and the manual says it enables the GOINO interrupts there. Each tick
		// is one interrupt: the next one follows the F4 the firmware sends from
		// the tick handler (a402), so a CPU restarted by CONFIGURE gets no tick
		// until its own initializer runs (the boot ROM self test needs level 4
		// to reach 8091 undisturbed)
		if ((data >> 8) != 0xf1 && (data >> 8) != 0xf3 && (data >> 8) != 0xf4)
			LOGMASKED(LOG_IO, "%04X L%d: GOINO %04X\n", m_maincpu->ppc(), m_maincpu->level(), data);
		printer_w(data >> 8);
		if (!m_goino_irq_on || ((data >> 8) == 0xf4 && !m_goino_timer->enabled()))
		{
			m_goino_irq_on = true;
			m_goino_timer->adjust(attotime::from_msec(10));
		}
		return;
	}
	if (offset && m_sel == 0x00 && ((data >> 8) == 0x20 || (data >> 8) == 0x40))
	{
		goino_w(data);
		return;
	}
	LOGMASKED(LOG_IO, "%04X L%d: data%s %0*X (sel %02X)\n", m_maincpu->ppc(), m_maincpu->level(), offset ? ".W" : ".B", offset ? 4 : 2, data, m_sel);
}

// GOINO, the internal peripheral controller, takes data words whose high
// byte selects the function:
//   20xx  one display column (bits 0-6 the 5x7 matrix, bit 7 the pointer);
//         the 224 columns form a shift register (firmware 0450-048e)
//   40xx  one console lamp bit (bit 0), shifted into a 16-bit register
//         (boot ROM 81c0-81d8)
// periodic GOINO interrupt (keyboard scan); the firmware level 3 handler
// (name 00, type 00 -> A126 -> A402) also wakes a waiting program (A404)
TIMER_CALLBACK_MEMBER(p6060_state::goino_tick)
{
	m_goino_pending = true;
	update_l3();
}

void p6060_state::key_post(u16 code)
{
	m_keyq.push_back(code);
	if (m_keyq.size() == 1 && !m_key_pending && !key_type_pending())
		m_key_timer->adjust(attotime::zero);
}

TIMER_CALLBACK_MEMBER(p6060_state::key_tick)
{
	if (m_keyq.empty() || m_key_pending)
		return;
	if (m_keyq.front() == KEY_PAUSE)
	{
		m_keyq.pop_front();
		m_key_timer->adjust(attotime::from_seconds(1));
		return;
	}
	// like a typist, wait until the keyboard lamp is steadily on: the system
	// keeps one key and loses keys typed while it is busy (lamp blinking)
	if (!(m_keyq.front() & KEY_CONSOLE) && (!BIT(m_lamps_latched, LAMP_KBD_READY) || machine().time() - m_kbd_ready_since < attotime::from_msec(150)))
	{
		m_key_timer->adjust(attotime::from_msec(20));
		return;
	}
	m_key_pending = true;
	update_l3();
}

// character whose 5 columns match, from the font the firmware prints with
// (RAM byte 0a00 + code, columns 82 bytes apart; firmware a42e-a444)
char p6060_state::printer_char(const u8 *cols)
{
	bool blank = true;
	for (int k = 0; k < 5; k++)
		if (cols[k])
			blank = false;
	if (blank)
		return ' ';
	for (int c = 0x21; c < 0x80; c++)
	{
		int k = 0;
		while (k < 5 && ram_byte(0x0a00 + c + k * 0x82) == cols[k])
			k++;
		if (k == 5)
			return char(c);
	}
	return '?';
}

void p6060_state::printer_w(u8 cmd)
{
	switch (cmd)
	{
	case 0xff:
		m_prn_line = true;
		m_prn_skip = true;
		m_prn_x = 0;
		m_prn_plot = false;
		m_prn_text.clear();
		break;
	case 0xf4:
		if (m_prn_line)
		{
			if (m_prn_skip)
			{
				m_prn_skip = false;
				break;
			}
			// RAM word 1 (bytes 2-3) addresses the 7 dot columns and the printer
			// advances it past them, like a channel: for text the firmware
			// points it back at the character it built in page zero before each
			// group (a42b), for the plotter (OPTIONS PLO) it lets it run along a
			// row of the image in user memory (a412-a42a)
			const u16 p = (ram_byte(2) << 8) | ram_byte(3);
			u8 cols[7];
			for (int k = 0; k < 7; k++)
				cols[k] = ram_byte(p + k);
			m_maincpu->space(AS_PROGRAM).write_word(1, p + 7);
			if (p >= 0x100)
				m_prn_plot = true;
			for (int k = 0; k < 7 && m_prn_x < PAPER_COLS; k++, m_prn_x++)
				for (int r = 0; r < 8; r++)
					m_paper[PAPER_ROWS - 8 + r][m_prn_x] = BIT(cols[k], r);
			m_prn_text += printer_char(cols + 1);
		}
		break;
	case 0xf1:
		if (m_prn_line)
		{
			m_prn_line = false;
			m_prn_feed = true;
			// drawings only go to the paper on screen, not to the text output
			if (m_prn_plot)
				break;
			while (!m_prn_text.empty() && m_prn_text.back() == ' ')
				m_prn_text.pop_back();
			for (char c : m_prn_text)
				m_printer->output(c);
			m_prn_nl = true;
		}
		break;
	case 0xf2:
		std::copy_n(&m_paper[1][0], (PAPER_ROWS - 1) * PAPER_COLS, &m_paper[0][0]);
		std::fill_n(&m_paper[PAPER_ROWS - 1][0], PAPER_COLS, 0);
		m_prn_steps++;
		break;
	case 0xf3:
		{
			int n = m_prn_plot ? 0 : (m_prn_steps + 5) / 10;
			if (m_prn_nl && !n)
				n = 1;
			while (n--)
				m_printer->output(0x0a);
			m_prn_nl = false;
			m_prn_feed = false;
			m_prn_steps = 0;
		}
		break;
	}
}

void p6060_state::goino_w(u16 data)
{
	switch (data >> 8)
	{
	case 0x20:
		std::copy(std::begin(m_disp) + 1, std::end(m_disp), std::begin(m_disp));
		m_disp[DISP_COLS - 1] = data & 0xff;
		break;
	case 0x40:
		m_lamps = (m_lamps >> 1) | (BIT(data, 0) << 15);
		// the firmware shifts all 16 lamps each time; latch complete updates
		if (++m_lamp_bits == 16)
		{
			m_lamp_bits = 0;
			if (BIT(m_lamps ^ m_lamps_latched, LAMP_KBD_READY))
				m_kbd_ready_since = machine().time();
			// the buzzer bit stays set until the next lamp refresh; the
			// cicalino gives a short beep when it comes on
			if (BIT(m_lamps, LAMP_BUZZER) && !BIT(m_lamps_latched, LAMP_BUZZER))
			{
				m_beep->set_state(1);
				m_beep_timer->adjust(attotime::from_msec(150));
			}
			m_lamps_latched = m_lamps;
			for (int i = 0; i < 16; i++)
				m_lamp_out[i] = BIT(m_lamps, i);
		}
		break;
	}
}

u32 p6060_state::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	bitmap.fill(rgb_t(0x10, 0x08, 0x04), cliprect);
	const rgb_t on(0xff, 0x80, 0x20), off(0x30, 0x18, 0x0c);
	for (int c = 0; c < DISP_COLS; c++)
		for (int r = 0; r < 8; r++)
		{
			const int x0 = 8 + c * 3, y0 = 8 + r * 4 + (r == 7 ? 2 : 0);
			const rgb_t col = BIT(m_disp[c], r) ? on : off;
			for (int y = y0; y < y0 + 3; y++)
				for (int x = x0; x < x0 + 2; x++)
					if (cliprect.contains(x, y))
						bitmap.pix(y, x) = col;
		}
	const rgb_t lon(0xff, 0xe0, 0x60), loff(0x40, 0x38, 0x20);
	for (int i = 0; i < 16; i++)
		for (int y = 52; y < 60; y++)
			for (int x = 8 + i * 20; x < 8 + i * 20 + 12; x++)
				if (cliprect.contains(x, y))
					bitmap.pix(y, x) = BIT(m_lamps_latched, i) ? lon : loff;
	// the printer paper under the console, one pixel per dot
	const rgb_t paper(0xe8, 0xe4, 0xd8), dot(0x20, 0x20, 0x48);
	const int px = (16 + DISP_COLS * 3 - PAPER_COLS) / 2;
	for (int r = 0; r < PAPER_ROWS; r++)
		for (int c = 0; c < PAPER_COLS; c++)
			if (cliprect.contains(px + c, PAPER_Y + r))
				bitmap.pix(PAPER_Y + r, px + c) = m_paper[r][c] ? dot : paper;
	return 0;
}

u8 p6060_state::data_r()
{
	if (m_conn == 0x00 && m_goino_in >= 0 && m_maincpu->level() != 1)
	{
		const u8 v = m_goino_in;
		if (!machine().side_effects_disabled())
			m_goino_in = -1;
		return v;
	}
	if (m_maincpu->level() == 1)
		return m_fdc[m_act]->data_in();
	// the device whose interrupt was taken (ENTL) or that is selected answers;
	// after COM C3 the boot ROM self test expects data == type == 00 (8033)
	p6060_fdc_device *const fdc = conn_fdc();
	return (fdc && fdc->event_pending()) ? fdc->status_in() : 0x00;
}

u8 p6060_state::name_r()
{
	if (!machine().side_effects_disabled() && m_maincpu->level() == 3)
		m_l3_named = true;
	// Level 3 sources and the names ENTL returns for them: the floppy
	// controller (60), the GOINO (00) and a software request COM C1 (02;
	// the firmware dispatches it by the function code in B2, A116-A11A)
	const int f = pending_fdc();
	if (f >= 0)
	{
		// taking the interrupt connects the device that raised it
		if (!machine().side_effects_disabled())
		{
			m_conn = FDC_SEL[f];
			m_act = f;
		}
		return m_fdc[f]->name_in();
	}
	if (m_key_pending)
	{
		if (!machine().side_effects_disabled())
		{
			m_key_pending = false;
			m_key_cur = m_keyq.front() & 0xff;
			m_goino_type = key_type(m_keyq.front());
			m_keyq.pop_front();
			m_conn = 0x00;
			update_l3();
		}
		return 0x00;
	}
	if (m_goino_pending)
	{
		if (!machine().side_effects_disabled())
		{
			m_goino_pending = false;
			m_goino_type = 0x00;
			m_conn = 0x00;
			update_l3();
		}
		return 0x00;
	}
	if (m_soft_pending)
	{
		if (!machine().side_effects_disabled())
		{
			m_soft_pending = false;
			update_l3();
		}
		return 0x02;
	}
	return 0x00;
}

u8 p6060_state::type_r()
{
	if (m_maincpu->level() == 1)
		return m_fdc[m_act]->type_in(1);
	if (p6060_fdc_device *const fdc = conn_fdc())
		return fdc->event_pending() ? fdc->type_in(m_maincpu->level()) : 0x00;
	// GOINO: 00 periodic tick, 10 key (firmware A10C -> A000 -> A126 -> A02x)
	return m_conn == 0x00 ? m_goino_type : 0x00;
}

void p6060_state::com_w(u8 data)
{
	if (data == 0)
	{
		// end of a level 3 activation that never read a name with ENTL (the
		// boot ROM entered by the restart after CONFIGURE): its held software
		// and GOINO requests end with it
		if (m_maincpu->level() == 3)
		{
			if (!m_l3_named)
			{
				LOGMASKED(LOG_IO, "%04X L3 unnamed COM C0: soft %d goino %d key %d fdc %d %d\n", m_maincpu->ppc(), m_soft_pending, m_goino_pending, m_key_pending, m_fdc_l3[0], m_fdc_l3[1]);
				m_soft_pending = false;
				m_goino_pending = false;
				for (auto &fdc : m_fdc)
					fdc->com(3);
				// the boot ROM entry (8000-8002) restarts the machine: the GOINO
				// ticks again only once the firmware initializer enables it
				if (m_maincpu->ppc() == 0x8002)
				{
					m_goino_irq_on = false;
					m_goino_timer->adjust(attotime::never);
				}
				update_l3();
			}
			m_l3_named = false;
			for (auto &fdc : m_fdc)
				fdc->level_end();
			// a software request not yet named survives the end of the level
			// that took another source
			if (m_soft_pending)
				m_maincpu->request(puce_device::LEVEL3);
		}
		return;
	}
	if (data != 4 && data != 7 && data != 8)
		LOGMASKED(LOG_IO, "%04X L%d: COM C%d\n", m_maincpu->ppc(), m_maincpu->level(), data);
	if (data == 1)
	{
		m_soft_pending = true;
		update_l3();
		return;
	}
	if (data == 3)
	{
		// peripheral reset: also drops the pending level 3 requests and stops
		// the GOINO tick until the firmware enables it again (a restart after
		// CONFIGURE goes through the boot ROM, whose level 3 never takes them)
		for (auto &fdc : m_fdc)
			fdc->com(data);
		m_soft_pending = false;
		m_goino_pending = false;
		m_key_pending = false;
		m_goino_irq_on = false;
		m_goino_timer->adjust(attotime::never);
		m_goino_type = 0x00;
		m_goino_in = -1;
		m_conn = 0x00;
		m_prn_line = m_prn_skip = m_prn_feed = m_prn_nl = m_prn_plot = false;
		m_prn_steps = 0;
		update_l3();
		return;
	}
	// ECOT acknowledges the interrupt of the device taken by ENTL: the GOINO
	// tick runs the same code (A122) and must not swallow a floppy event
	if (data == 4)
	{
		if (p6060_fdc_device *const fdc = conn_fdc())
			fdc->com(data);
		return;
	}
	m_fdc[m_act]->com(data);
}

// every level 3 source holds the line until its interrupt is taken
void p6060_state::update_l3()
{
	m_maincpu->set_input_line(puce_device::LEVEL3, (m_fdc_l3[0] || m_fdc_l3[1] || m_key_pending || m_goino_pending) ? ASSERT_LINE : CLEAR_LINE);
}

void p6060_state::ecof_w(int state)
{
	if (state)
		LOGMASKED(LOG_IO, "%04X L%d: ECOF\n", m_maincpu->ppc(), m_maincpu->level());
}

u8 p6060_state::con_r()
{
	LOGMASKED(LOG_IO, "%04X L%d: console in\n", m_maincpu->ppc(), m_maincpu->level());
	return 0x00;
}

void p6060_state::con_w(u16 data)
{
	LOGMASKED(LOG_IO, "%04X L%d: console out %04X\n", m_maincpu->ppc(), m_maincpu->level(), data);
}

void p6060_state::machine_start()
{
	m_fdc[0]->set_twin(m_fdc[1]);
	m_fdc[1]->set_twin(m_fdc[0]);
	save_item(NAME(m_sel));
	save_item(NAME(m_conn));
	save_item(NAME(m_disp));
	save_item(NAME(m_lamps));
	save_item(NAME(m_goino_irq_on));
	save_item(NAME(m_goino_pending));
	save_item(NAME(m_soft_pending));
	save_item(NAME(m_fdc_l3));
	save_item(NAME(m_act));
	m_goino_timer = timer_alloc(FUNC(p6060_state::goino_tick), this);
	m_key_timer = timer_alloc(FUNC(p6060_state::key_tick), this);
	save_item(NAME(m_key_pending));
	save_item(NAME(m_l3_named));
	save_item(NAME(m_goino_type));
	save_item(NAME(m_goino_in));
	save_item(NAME(m_key_cur));
	save_item(NAME(m_lamps_latched));
	save_item(NAME(m_lamp_bits));
	save_item(NAME(m_kbd_ready_since));
	save_item(NAME(m_key_prev));
	save_item(NAME(m_console_prev));
	save_item(NAME(m_paper));
	save_item(NAME(m_prn_line));
	save_item(NAME(m_prn_skip));
	save_item(NAME(m_prn_nl));
	save_item(NAME(m_prn_feed));
	save_item(NAME(m_prn_plot));
	save_item(NAME(m_prn_x));
	save_item(NAME(m_prn_steps));
	m_beep_timer = timer_alloc(FUNC(p6060_state::beep_off), this);
	m_scan_timer = timer_alloc(FUNC(p6060_state::key_scan), this);
	m_scan_timer->adjust(attotime::from_msec(5), 0, attotime::from_msec(5));

}

// P6060 code of each keyboard bit (KEY0 bit 0 first): unshifted, shifted
static constexpr u8 KEY_CODES[80][2] = {
	{ 0x31, 0x21 },   // 1 !
	{ 0x32, 0x40 },   // 2 @
	{ 0x33, 0x23 },   // 3 #
	{ 0x34, 0x24 },   // 4 $
	{ 0x35, 0x25 },   // 5 %
	{ 0x36, 0x5e },   // 6 ^
	{ 0x37, 0x26 },   // 7 &
	{ 0x38, 0x2a },   // 8 *
	{ 0x39, 0x28 },   // 9 (
	{ 0x30, 0x29 },   // 0 )
	{ 0x2d, 0x5f },   // - _
	{ 0x3d, 0x2b },   // = +
	{ 0x41, 0x41 },   // A
	{ 0x42, 0x42 },   // B
	{ 0x43, 0x43 },   // C
	{ 0x44, 0x44 },   // D
	{ 0x45, 0x45 },   // E
	{ 0x46, 0x46 },   // F
	{ 0x47, 0x47 },   // G
	{ 0x48, 0x48 },   // H
	{ 0x49, 0x49 },   // I
	{ 0x4a, 0x4a },   // J
	{ 0x4b, 0x4b },   // K
	{ 0x4c, 0x4c },   // L
	{ 0x4d, 0x4d },   // M
	{ 0x4e, 0x4e },   // N
	{ 0x4f, 0x4f },   // O
	{ 0x50, 0x50 },   // P
	{ 0x51, 0x51 },   // Q
	{ 0x52, 0x52 },   // R
	{ 0x53, 0x53 },   // S
	{ 0x54, 0x54 },   // T
	{ 0x55, 0x55 },   // U
	{ 0x56, 0x56 },   // V
	{ 0x57, 0x57 },   // W
	{ 0x58, 0x58 },   // X
	{ 0x59, 0x59 },   // Y
	{ 0x5a, 0x5a },   // Z
	{ 0x5b, 0x5b },   // [
	{ 0x5d, 0x5d },   // ]
	{ 0x5c, 0x5c },   // backslash
	{ 0x3b, 0x3a },   // ; :
	{ 0x27, 0x22 },   // ' "
	{ 0x2c, 0x3c },   // , <
	{ 0x2e, 0x3e },   // . >
	{ 0x2f, 0x3f },   // / ?
	{ 0x20, 0x20 },   // Space
	{ 0x8e, 0x8e },   // END OF LINE
	{ 0x82, 0x82 },   // CHAR DELETE
	{ 0x88, 0x88 },   // Cursor Left
	{ 0x8a, 0x8a },   // Cursor Right
	{ 0x86, 0x86 },   // CLEAR
	{ 0xf0, 0xf0 },   // LIST
	{ 0xf1, 0xf1 },   // OLD
	{ 0xf2, 0xf2 },   // AUTO#
	{ 0xf3, 0xf3 },   // SAVE
	{ 0xf4, 0xf4 },   // RUN
	{ 0xf5, 0xf5 },   // DELETE LINE
	{ 0xf6, 0xf6 },   // NEW
	{ 0xf7, 0xf7 },   // FETCH
	{ 0x90, 0x90 },   // F1
	{ 0x91, 0x91 },   // F2
	{ 0x92, 0x92 },   // F3
	{ 0x93, 0x93 },   // F4
	{ 0x94, 0x94 },   // F5
	{ 0x95, 0x95 },   // F6
	{ 0x96, 0x96 },   // F7
	{ 0x97, 0x97 },   // F8
	{ 0x98, 0x98 },   // F9
	{ 0x99, 0x99 },   // F10
	{ 0x9a, 0x9a },   // F11
	{ 0x9b, 0x9b },   // F12
	{ 0x9c, 0x9c },   // F13
	{ 0x9d, 0x9d },   // F14
	{ 0x9e, 0x9e },   // F15
	{ 0x9f, 0x9f },   // F16
	{ 0x00, 0x00 },
	{ 0x00, 0x00 },
	{ 0x00, 0x00 },
	{ 0x00, 0x00 },
};

// keyboard: each P6060 key is a port bit, scanned every 5 ms; a new press
// joins the key queue (the GOINO hands one key at a time to the firmware)
TIMER_CALLBACK_MEMBER(p6060_state::key_scan)
{
	const bool shift = m_mod->read() & 1;
	// console keys 80-86 (BREAK, STEP and CONTINUE act on a running program)
	const u8 con = m_console->read();
	for (int b = 0; b < 8; b++)
		if (BIT(con & ~m_console_prev, b) && m_keyq.size() < 64)
			key_post(KEY_CONSOLE | (0x80 + b));
	m_console_prev = con;
	for (int r = 0; r < KEY_ROWS; r++)
	{
		const u16 v = m_keys[r]->read();
		const u16 pressed = v & ~m_key_prev[r];
		m_key_prev[r] = v;
		for (int b = 0; b < 16; b++)
			if (BIT(pressed, b) && m_keyq.size() < 64)
				if (const u8 code = KEY_CODES[r * 16 + b][shift ? 1 : 0])
					key_post(code);
	}
}

static INPUT_PORTS_START(p6060)
	PORT_START("KEY0")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("1 !") PORT_CODE(KEYCODE_1) PORT_CHAR('1') PORT_CHAR('!')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("2 @") PORT_CODE(KEYCODE_2) PORT_CHAR('2') PORT_CHAR('@')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("3 #") PORT_CODE(KEYCODE_3) PORT_CHAR('3') PORT_CHAR('#')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("4 $") PORT_CODE(KEYCODE_4) PORT_CHAR('4') PORT_CHAR('$')
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("5 %") PORT_CODE(KEYCODE_5) PORT_CHAR('5') PORT_CHAR('%')
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("6 ^") PORT_CODE(KEYCODE_6) PORT_CHAR('6') PORT_CHAR('^')
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("7 &") PORT_CODE(KEYCODE_7) PORT_CHAR('7') PORT_CHAR('&')
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("8 *") PORT_CODE(KEYCODE_8) PORT_CHAR('8') PORT_CHAR('*')
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("9 (") PORT_CODE(KEYCODE_9) PORT_CHAR('9') PORT_CHAR('(')
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("0 )") PORT_CODE(KEYCODE_0) PORT_CHAR('0') PORT_CHAR(')')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("- _") PORT_CODE(KEYCODE_MINUS) PORT_CHAR('-') PORT_CHAR('_')
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("= +") PORT_CODE(KEYCODE_EQUALS) PORT_CHAR('=') PORT_CHAR('+')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("A") PORT_CODE(KEYCODE_A) PORT_CHAR('a') PORT_CHAR('A')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("B") PORT_CODE(KEYCODE_B) PORT_CHAR('b') PORT_CHAR('B')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("C") PORT_CODE(KEYCODE_C) PORT_CHAR('c') PORT_CHAR('C')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("D") PORT_CODE(KEYCODE_D) PORT_CHAR('d') PORT_CHAR('D')
	PORT_START("KEY1")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("E") PORT_CODE(KEYCODE_E) PORT_CHAR('e') PORT_CHAR('E')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F") PORT_CODE(KEYCODE_F) PORT_CHAR('f') PORT_CHAR('F')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("G") PORT_CODE(KEYCODE_G) PORT_CHAR('g') PORT_CHAR('G')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("H") PORT_CODE(KEYCODE_H) PORT_CHAR('h') PORT_CHAR('H')
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("I") PORT_CODE(KEYCODE_I) PORT_CHAR('i') PORT_CHAR('I')
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("J") PORT_CODE(KEYCODE_J) PORT_CHAR('j') PORT_CHAR('J')
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("K") PORT_CODE(KEYCODE_K) PORT_CHAR('k') PORT_CHAR('K')
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("L") PORT_CODE(KEYCODE_L) PORT_CHAR('l') PORT_CHAR('L')
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("M") PORT_CODE(KEYCODE_M) PORT_CHAR('m') PORT_CHAR('M')
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("N") PORT_CODE(KEYCODE_N) PORT_CHAR('n') PORT_CHAR('N')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("O") PORT_CODE(KEYCODE_O) PORT_CHAR('o') PORT_CHAR('O')
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("P") PORT_CODE(KEYCODE_P) PORT_CHAR('p') PORT_CHAR('P')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Q") PORT_CODE(KEYCODE_Q) PORT_CHAR('q') PORT_CHAR('Q')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("R") PORT_CODE(KEYCODE_R) PORT_CHAR('r') PORT_CHAR('R')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("S") PORT_CODE(KEYCODE_S) PORT_CHAR('s') PORT_CHAR('S')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("T") PORT_CODE(KEYCODE_T) PORT_CHAR('t') PORT_CHAR('T')
	PORT_START("KEY2")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("U") PORT_CODE(KEYCODE_U) PORT_CHAR('u') PORT_CHAR('U')
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("V") PORT_CODE(KEYCODE_V) PORT_CHAR('v') PORT_CHAR('V')
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("W") PORT_CODE(KEYCODE_W) PORT_CHAR('w') PORT_CHAR('W')
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("X") PORT_CODE(KEYCODE_X) PORT_CHAR('x') PORT_CHAR('X')
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Y") PORT_CODE(KEYCODE_Y) PORT_CHAR('y') PORT_CHAR('Y')
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Z") PORT_CODE(KEYCODE_Z) PORT_CHAR('z') PORT_CHAR('Z')
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("[") PORT_CODE(KEYCODE_OPENBRACE) PORT_CHAR('[')
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("]") PORT_CODE(KEYCODE_CLOSEBRACE) PORT_CHAR(']')
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("\\") PORT_CODE(KEYCODE_BACKSLASH) PORT_CHAR('\\')
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("; :") PORT_CODE(KEYCODE_COLON) PORT_CHAR(';') PORT_CHAR(':')
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("' \"") PORT_CODE(KEYCODE_QUOTE) PORT_CHAR('\'') PORT_CHAR('"')
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME(", <") PORT_CODE(KEYCODE_COMMA) PORT_CHAR(',') PORT_CHAR('<')
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME(". >") PORT_CODE(KEYCODE_STOP) PORT_CHAR('.') PORT_CHAR('>')
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("/ ?") PORT_CODE(KEYCODE_SLASH) PORT_CHAR('/') PORT_CHAR('?')
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Space") PORT_CODE(KEYCODE_SPACE) PORT_CHAR(' ')
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("END OF LINE") PORT_CODE(KEYCODE_ENTER) PORT_CODE(KEYCODE_ENTER_PAD) PORT_CHAR(13)
	PORT_START("KEY3")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("CHAR DELETE") PORT_CODE(KEYCODE_BACKSPACE) PORT_CHAR(8)
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Cursor Left") PORT_CODE(KEYCODE_LEFT) PORT_CHAR(UCHAR_MAMEKEY(LEFT))
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Cursor Right") PORT_CODE(KEYCODE_RIGHT) PORT_CHAR(UCHAR_MAMEKEY(RIGHT))
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("CLEAR") PORT_CODE(KEYCODE_ESC) PORT_CHAR(UCHAR_MAMEKEY(ESC))
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("LIST")
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("OLD")
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("AUTO#")
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("SAVE")
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("RUN")
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("DELETE LINE")
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("NEW")
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("FETCH")
	PORT_BIT(0x1000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F1") PORT_CODE(KEYCODE_F1)
	PORT_BIT(0x2000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F2") PORT_CODE(KEYCODE_F2)
	PORT_BIT(0x4000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F3") PORT_CODE(KEYCODE_F3)
	PORT_BIT(0x8000, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F4") PORT_CODE(KEYCODE_F4)
	PORT_START("KEY4")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F5") PORT_CODE(KEYCODE_F5)
	PORT_BIT(0x0002, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F6") PORT_CODE(KEYCODE_F6)
	PORT_BIT(0x0004, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F7") PORT_CODE(KEYCODE_F7)
	PORT_BIT(0x0008, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F8") PORT_CODE(KEYCODE_F8)
	PORT_BIT(0x0010, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F9") PORT_CODE(KEYCODE_F9)
	PORT_BIT(0x0020, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F10") PORT_CODE(KEYCODE_F10)
	PORT_BIT(0x0040, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F11") PORT_CODE(KEYCODE_F11)
	PORT_BIT(0x0080, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F12") PORT_CODE(KEYCODE_F12)
	PORT_BIT(0x0100, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F13")
	PORT_BIT(0x0200, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F14")
	PORT_BIT(0x0400, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F15")
	PORT_BIT(0x0800, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("F16")
	PORT_START("CONSOLE")
	PORT_BIT(0x01, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console NO PRINT") PORT_CODE(KEYCODE_DEL)
	PORT_BIT(0x02, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console PRINT ALL") PORT_CODE(KEYCODE_INSERT)
	PORT_BIT(0x04, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console STEP") PORT_CODE(KEYCODE_PGDN)
	PORT_BIT(0x08, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console TRACE") PORT_CODE(KEYCODE_END)
	PORT_BIT(0x10, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console CONTINUE") PORT_CODE(KEYCODE_PGUP)
	PORT_BIT(0x20, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console BREAK") PORT_CODE(KEYCODE_PAUSE)
	PORT_BIT(0x40, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Console CALCULATOR MODE") PORT_CODE(KEYCODE_HOME)
	PORT_BIT(0x80, IP_ACTIVE_HIGH, IPT_UNUSED)

	PORT_START("WHEEL")
	PORT_CONFNAME(0x0f, 0x0e, "Decimal indicator")
	PORT_CONFSETTING(0x00, "0")
	PORT_CONFSETTING(0x01, "1")
	PORT_CONFSETTING(0x02, "2")
	PORT_CONFSETTING(0x03, "3")
	PORT_CONFSETTING(0x04, "4")
	PORT_CONFSETTING(0x05, "5")
	PORT_CONFSETTING(0x06, "6")
	PORT_CONFSETTING(0x07, "7")
	PORT_CONFSETTING(0x08, "8")
	PORT_CONFSETTING(0x09, "9")
	PORT_CONFSETTING(0x0a, "10")
	PORT_CONFSETTING(0x0b, "11")
	PORT_CONFSETTING(0x0c, "12")
	PORT_CONFSETTING(0x0d, "13")
	PORT_CONFSETTING(0x0e, "ST")
	PORT_CONFSETTING(0x0f, "Flt")

	PORT_START("MOD")
	PORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Shift") PORT_CODE(KEYCODE_LSHIFT) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1)
INPUT_PORTS_END

void p6060_state::p6060(machine_config &config)
{
	PUCE(config, m_maincpu, 1'000'000);
	m_maincpu->set_addrmap(AS_PROGRAM, &p6060_state::mem_map);
	m_maincpu->sel_cb().set(FUNC(p6060_state::sel_w));
	m_maincpu->cmd_cb().set(FUNC(p6060_state::cmd_w));
	m_maincpu->data_out_cb().set(FUNC(p6060_state::data_w));
	m_maincpu->data_in_cb().set(FUNC(p6060_state::data_r));
	m_maincpu->name_cb().set(FUNC(p6060_state::name_r));
	m_maincpu->type_cb().set(FUNC(p6060_state::type_r));
	m_maincpu->com_cb().set(FUNC(p6060_state::com_w));
	m_maincpu->ecof_cb().set(FUNC(p6060_state::ecof_w));
	m_maincpu->con_r_cb().set(FUNC(p6060_state::con_r));
	m_maincpu->con_w_cb().set(FUNC(p6060_state::con_w));

	SCREEN(config, m_screen, SCREEN_TYPE_RASTER);
	m_screen->set_refresh_hz(50);
	m_screen->set_size(16 + DISP_COLS * 3, PAPER_Y + PAPER_ROWS + 8);
	m_screen->set_visarea_full();
	m_screen->set_screen_update(FUNC(p6060_state::screen_update));

	for (int i = 0; i < 2; i++)
	{
		P6060_FDC(config, m_fdc[i]);
		m_fdc[i]->level1_cb().set_inputline(m_maincpu, puce_device::LEVEL1);
	}
	PRINTER(config, m_printer, 0);

	SPEAKER(config, "mono").front_center();
	BEEP(config, m_beep, 2000).add_route(ALL_OUTPUTS, "mono", 0.25);

	m_fdc[0]->level3_cb().set(FUNC(p6060_state::fdc_l3_w<0>));
	m_fdc[1]->level3_cb().set(FUNC(p6060_state::fdc_l3_w<1>));
}

ROM_START(p6060)
	ROM_REGION16_BE(0x1000, "maincpu", 0)
	ROM_LOAD("romca.bin", 0x0000, 0x1000, CRC(9caca305) SHA1(63a68b4787f33bef156f05c6b50269357d0d3c2f))
ROM_END

} // anonymous namespace

//    YEAR  NAME   PARENT  COMPAT  MACHINE  INPUT  CLASS        INIT        COMPANY     FULLNAME  FLAGS
COMP( 1975, p6060, 0,      0,      p6060,   p6060, p6060_state, empty_init, "Olivetti", "P6060",  0 )
