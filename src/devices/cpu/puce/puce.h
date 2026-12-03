// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti PUCE microprogrammed TTL processor (P6060)

***************************************************************************/

#ifndef MAME_CPU_PUCE_PUCE_H
#define MAME_CPU_PUCE_PUCE_H

#pragma once

class puce_device : public cpu_device
{
public:
	// request lines for priority levels 1..3 (level 4 always runs)
	enum { LEVEL1 = 1, LEVEL2 = 2, LEVEL3 = 3 };

	puce_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock);

	auto sel_cb() { return m_sel_cb.bind(); }           // ESE: peripheral selection byte
	auto cmd_cb() { return m_cmd_cb.bind(); }           // ECO/CAE: command (offset 0 byte, 1 word)
	auto data_out_cb() { return m_data_out_cb.bind(); } // MEI/DAE/SEI/DEA: data out (offset 0 byte, 1 word)
	auto data_in_cb() { return m_data_in_cb.bind(); }   // EDA/EDB/EMI: data in
	auto name_cb() { return m_name_cb.bind(); }         // ENTL/ENUA: requesting peripheral name
	auto type_cb() { return m_type_cb.bind(); }         // ENTL/ETIB: peripheral status (type)
	auto com_cb() { return m_com_cb.bind(); }           // COM x (x >= 2)
	auto ecof_cb() { return m_ecof_cb.bind(); }         // EDC reached zero: end of exchange
	auto con_r_cb() { return m_con_r_cb.bind(); }       // TCCA/TDMA/TDPA: console
	auto con_w_cb() { return m_con_w_cb.bind(); }       // TABC: console output (A << 8 | B)
	template <unsigned N> auto ext_cb() { return m_ext_cb[N].bind(); }        // SADE: external condition y

	u8 level() const { return m_level; }
	u8 di() const { return m_di; }
	void request(int level) { m_req |= 1 << level; }    // taken before the next instruction
	u16 ppc() const { return m_ppc; }

protected:
	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u32 execute_min_cycles() const noexcept override { return 1; }
	virtual u32 execute_max_cycles() const noexcept override { return 1; }
	virtual void execute_run() override;
	virtual void execute_set_input(int inputnum, int state) override;

	virtual space_config_vector memory_space_config() const override;
	virtual void state_string_export(const device_state_entry &entry, std::string &str) const override;
	virtual std::unique_ptr<util::disasm_interface> create_disassembler() override;

private:
	address_space_config m_program_config;
	memory_access<16, 1, -1, ENDIANNESS_BIG>::specific m_program;

	devcb_write8 m_sel_cb;
	devcb_write16 m_cmd_cb;
	devcb_write16 m_data_out_cb;
	devcb_read8 m_data_in_cb;
	devcb_read8 m_name_cb;
	devcb_read8 m_type_cb;
	devcb_write8 m_com_cb;
	devcb_write_line m_ecof_cb;
	devcb_read8 m_con_r_cb;
	devcb_write16 m_con_w_cb;
	devcb_read_line::array<16> m_ext_cb;

	u8 m_a[16];
	u8 m_b[16];
	u8 m_di;
	u8 m_level;
	u8 m_req;          // bit n = level n request latched
	u8 m_line;         // bit n = level n request line held by a peripheral
	u16 m_ppc;         // address of the instruction being executed
	int m_icount;

	static constexpr u8 s_pc_reg[5] = { 0, 12, 13, 1, 0 };

	u16 l(int r) const { return (u16(m_b[r]) << 8) | m_a[r]; }
	void set_l(int r, u16 v) { m_a[r] = v & 0xff; m_b[r] = v >> 8; }
	// levels 1 and 2 count in A12/A13 inside fixed pages 81xx/82xx (the
	// boot ROM sets A12 := 0c to enter its level 1 loop at 810c)
	u16 lpc() const { return m_level <= 2 ? (0x8000 | (m_level << 8) | m_a[s_pc_reg[m_level]]) : l(s_pc_reg[m_level]); }
	void set_lpc(u16 v) { if (m_level <= 2) m_a[s_pc_reg[m_level]] = v & 0xff; else set_l(s_pc_reg[m_level], v); }

	u8 rbyte(u16 addr);
	void wbyte(u16 addr, u8 data);
	u16 rword(u16 addr) { return m_program.read_word(addr); }
	void wword(u16 addr, u16 data) { m_program.write_word(addr, data); }

	u16 mptr(int r, int step);            // pointer register x (step 0, +1, -1)
	bool is_long_ptr(int r) const { return r < 12; }

	void set_d(int bit, bool v) { if (v) m_di |= 1 << bit; else m_di &= ~(1 << bit); }
	bool d(int bit) const { return BIT(m_di, bit); }
	u8 add8(u8 a, u8 b, int cin);
	void zero8(u8 v) { set_d(1, v == 0); }

	void select_level();
	void execute_one(u16 w);
	void execute_table(u8 op, int x, int y, u16 w);
};

DECLARE_DEVICE_TYPE(PUCE, puce_device)

#endif // MAME_CPU_PUCE_PUCE_H
