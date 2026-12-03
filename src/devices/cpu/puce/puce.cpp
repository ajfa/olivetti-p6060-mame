// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti PUCE microprogrammed TTL processor (P6060)

    Sources: US patents 4032895 and 3987420 (Olivetti), the P6060 boot ROM
    and D. Thierbach's reverse engineering of the microcode.

    - 16 A and 16 B registers of 8 bits; Ln = Bn:An (B is the high byte).
    - Memory is 64K words of 16 bits.  Word accesses use word addresses;
      byte accesses use byte addresses (word = addr >> 1, even = high byte).
    - Four priority levels, each fetching through its own long register:
      level 4 L0, level 3 L1, level 2 L13, level 1 L12.  Fetch increments
      the register.  COM C0 ends the current level.
    - Reset starts level 3 at 8000.
    - DI holds eight indicators: D0 carry, D1 zero.

***************************************************************************/

#include "emu.h"
#include "puce.h"
#include "pucedasm.h"

#define LOG_COM (1U << 1)
#define VERBOSE 0
#include "logmacro.h"

DEFINE_DEVICE_TYPE(PUCE, puce_device, "puce", "Olivetti PUCE")

puce_device::puce_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: cpu_device(mconfig, PUCE, tag, owner, clock)
	, m_program_config("program", ENDIANNESS_BIG, 16, 16, -1)
	, m_sel_cb(*this)
	, m_cmd_cb(*this)
	, m_data_out_cb(*this)
	, m_data_in_cb(*this, 0xff)
	, m_name_cb(*this, 0xff)
	, m_type_cb(*this, 0xff)
	, m_com_cb(*this)
	, m_ecof_cb(*this)
	, m_con_r_cb(*this, 0xff)
	, m_con_w_cb(*this)
	, m_ext_cb(*this, 0)
{
}

device_memory_interface::space_config_vector puce_device::memory_space_config() const
{
	return space_config_vector { std::make_pair(AS_PROGRAM, &m_program_config) };
}

std::unique_ptr<util::disasm_interface> puce_device::create_disassembler()
{
	return std::make_unique<puce_disassembler>();
}

void puce_device::device_start()
{
	space(AS_PROGRAM).specific(m_program);

	std::fill(std::begin(m_a), std::end(m_a), 0);
	std::fill(std::begin(m_b), std::end(m_b), 0);
	m_di = 0;
	m_level = 3;
	m_req = 0;
	m_line = 0;
	m_ppc = 0;

	save_item(NAME(m_a));
	save_item(NAME(m_b));
	save_item(NAME(m_di));
	save_item(NAME(m_level));
	save_item(NAME(m_req));
	save_item(NAME(m_line));
	save_item(NAME(m_ppc));

	state_add(STATE_GENPC, "GENPC", m_ppc).noshow();
	state_add(STATE_GENPCBASE, "CURPC", m_ppc).noshow();
	state_add(0, "LEV", m_level);
	state_add(1, "REQ", m_req);
	state_add(2, "DI", m_di);
	for (int i = 0; i < 16; i++)
	{
		state_add(10 + i, string_format("A%d", i).c_str(), m_a[i]);
		state_add(30 + i, string_format("B%d", i).c_str(), m_b[i]);
	}

	set_icountptr(m_icount);
}

void puce_device::state_string_export(const device_state_entry &entry, std::string &str) const
{
}

void puce_device::device_reset()
{
	m_level = 3;
	m_req = 1 << 3;
	m_di = 0;
	set_l(1, 0x8000);
	m_ppc = 0x8000;
}

// Level 1 and 2 requests are latched (the floppy pulses level 1 for each
// byte). Level 3 requests follow the line: every level 3 source holds it until
// its interrupt is taken, and a request that was withdrawn before the CPU
// could take it must not survive (a floppy ready event dropped by the restart
// after CONFIGURE would otherwise break the boot ROM self test at 8089-8091).
// m_req keeps the latched ones: the software request COM C1 and request().
void puce_device::execute_set_input(int inputnum, int state)
{
	if (inputnum < LEVEL1 || inputnum > LEVEL3)
		return;
	if (state != CLEAR_LINE)
	{
		if (inputnum != LEVEL3)
			m_req |= 1 << inputnum;
		m_line |= 1 << inputnum;
	}
	else
		m_line &= ~(1 << inputnum);
}

void puce_device::select_level()
{
	const u8 req = m_req | (m_line & (1 << LEVEL3));
	m_level = 4;
	for (int n = 1; n <= 3; n++)
		if (BIT(req, n))
		{
			m_level = n;
			m_req |= 1 << n;   // a level taken runs until its COM C0
			break;
		}
}

u8 puce_device::rbyte(u16 addr)
{
	const u16 w = m_program.read_word(addr >> 1);
	return BIT(addr, 0) ? (w & 0xff) : (w >> 8);
}

void puce_device::wbyte(u16 addr, u8 data)
{
	if (BIT(addr, 0))
		m_program.write_word(addr >> 1, data, 0x00ff);
	else
		m_program.write_word(addr >> 1, u16(data) << 8, 0xff00);
}

// address held in pointer register r; the register is updated before the data
// register is read (measured by the boot ROM self test at 8055-806e)
u16 puce_device::mptr(int r, int step)
{
	if (r >= 12)
	{
		const u16 a = m_a[r];
		m_a[r] += step;
		return a;
	}
	const u16 a = l(r);
	set_l(r, a + step);
	return a;
}

// ADD and SOT (a + ~b) set D0 to the carry, D1 on a zero result and D2 to the
// carry out of the low nibble: the decimal adders in the boot ROM (8436-843f,
// 84d5-84ec with the 66 bias, 84ed-84f1) and the firmware (add1-add4) test D2
// right after the add to correct each digit
u8 puce_device::add8(u8 a, u8 b, int cin)
{
	const u16 r = u16(a) + b + cin;
	set_d(0, BIT(r, 8));
	set_d(2, ((a & 0x0f) + (b & 0x0f) + cin) > 0x0f);
	zero8(r & 0xff);
	return r & 0xff;
}

void puce_device::execute_run()
{
	while (m_icount > 0)
	{
		select_level();
		const u16 addr = lpc();
		m_ppc = addr;
		debugger_instruction_hook(addr);
		set_lpc(addr + 1);
		const u16 w = m_program.read_word(addr);
		execute_one(w);
		m_icount--;
	}
}

void puce_device::execute_one(u16 w)
{
	const u8 op = w >> 8;
	const u8 imm = w & 0xff;
	const int x = (w >> 4) & 0x0f;
	const int y = w & 0x0f;

	switch (op >> 4)
	{
	case 0x0: case 0x1: // SAI
		set_lpc((lpc() & 0xe000) | (w & 0x1fff));
		return;
	case 0x2: // AMD
		wbyte(imm, m_a[op & 0x0f]);
		return;
	case 0x3: // MAD
		m_a[op & 0x0f] = rbyte(imm);
		return;
	case 0x4: // SADE
		if (m_ext_cb[op & 0x0f]())
			set_lpc((lpc() & 0xff00) | imm);
		return;
	case 0x5: // CRTB
		m_b[op & 0x0f] = imm;
		return;
	case 0x6: // SAD0/SAD1
		if (d((op >> 1) & 7) == BIT(op, 0))
			set_lpc((lpc() & 0xff00) | imm);
		return;
	case 0x7: // CRTA
		m_a[op & 0x0f] = imm;
		return;
	default:
		execute_table(op, x, y, w);
		return;
	}
}

void puce_device::execute_table(u8 op, int x, int y, u16 w)
{
	u8 t;
	u16 a;

	switch (op)
	{
	case 0xa0: // ICDd Dn,Ly
		if (d(x >> 1) == BIT(x, 0))
			set_l(y, l(y) + 1);
		break;

	// byte stores
	case 0x88: a = mptr(x, 1); wbyte(a, m_a[y]); break;   // AMIP
	case 0x82: a = mptr(x, -1); wbyte(a, m_a[y]); break;  // AMIM
	case 0xa8: a = mptr(x, 0); wbyte(a, m_a[y]); break;   // AMI
	case 0x89: a = mptr(x, 0); wbyte(a, m_b[y]); break;   // BMI
	case 0x8a: a = mptr(x, -1); wbyte(a, m_b[y]); break;  // BMIM
	case 0x8c: a = mptr(x, 1); wbyte(a, m_b[y]); break;   // BMIP

	// byte loads
	case 0x91: a = mptr(x, 0); m_a[y] = rbyte(a); break;  // MAI
	case 0x92: a = mptr(x, -1); m_a[y] = rbyte(a); break; // MAIM
	case 0x98: a = mptr(x, 1); m_a[y] = rbyte(a); break;  // MAIP
	case 0x99: a = mptr(x, 0); m_b[y] = rbyte(a); break;  // MBI
	case 0x9a: a = mptr(x, -1); m_b[y] = rbyte(a); break; // MBIM
	case 0x9c: a = mptr(x, 1); m_b[y] = rbyte(a); break;  // MBIP

	// word loads and stores
	case 0xd1: a = mptr(x, 0); set_l(y, rword(a)); break;          // MLI
	case 0xdd: a = mptr(x, -1); set_l(y, rword(a)); break;         // MLIM
	case 0xde: a = mptr(x, 1); set_l(y, rword(a)); break;          // MLIP
	case 0xe1: a = mptr(x, 0); wword(a, l(y)); break;              // LMI
	case 0xed: a = mptr(x, -1); wword(a, l(y)); break;             // LMIM
	case 0xee: a = mptr(x, 1); wword(a, l(y)); break;              // LMIP
	case 0xe2: a = mptr(x, 1); wword(a, l(y) + 1); break;          // LPMIP

	// channel transfers with memory
	case 0x90: a = mptr(x, 0); m_data_out_cb(0, rbyte(a)); break;  // MEI
	case 0x94: a = mptr(x, 1); m_data_out_cb(0, rbyte(a)); break;  // MEIP
	case 0x9d: a = mptr(x, -1); m_data_out_cb(0, rbyte(a)); break; // MEIM
	case 0x8d: a = mptr(x, 0); wbyte(a, m_data_in_cb()); break;    // EMI
	case 0xa2: a = mptr(x, 1); wbyte(a, m_data_in_cb()); break;    // EMIP
	case 0xa1: a = mptr(x, -1); wbyte(a, m_data_in_cb()); break;   // EMIM
	case 0xf1: a = mptr(x, 0); m_data_out_cb(1, rword(a)); break;  // SEI
	case 0xf7: a = mptr(x, 1); m_data_out_cb(1, rword(a)); break;  // SEIP
	case 0xfd: a = mptr(x, -1); m_data_out_cb(1, rword(a)); break; // SEIM
	case 0xe0: case 0xeb: case 0xec: // ESI/ESIP/ESIM
		a = mptr(x, op == 0xeb ? 1 : op == 0xec ? -1 : 0);
		wword(a, (u16(m_type_cb()) << 8) | m_data_in_cb());
		break;
	case 0xb1: a = mptr(x, 0); m_sel_cb(rbyte(a)); break;          // ESE
	case 0xb4: a = mptr(x, 0); m_cmd_cb(0, rbyte(a)); break;       // ECO

	// channel transfers with registers
	case 0xb8: m_a[x] = m_data_in_cb(); break;                     // EDA
	case 0xa9: m_b[x] = m_data_in_cb(); break;                     // EDB
	case 0xaa: m_a[x] = m_name_cb(); m_b[x] = m_type_cb(); break;  // ENTL
	case 0xb9: m_a[x] = m_name_cb(); break;                        // ENUA
	case 0xb2: m_b[x] = m_type_cb(); break;                        // ETIB
	case 0xfc: // DAE / CAE
		if (y == 2)
			m_cmd_cb(1, l(x));
		else
			m_data_out_cb(1, l(x));
		break;
	case 0xfb: // DEA
		m_data_out_cb(0, m_b[x]);
		m_a[x] = m_data_in_cb();
		break;
	case 0xad: // EDC: decrement 12-bit count, end of exchange at zero
		a = l(x);
		a = (a & 0xf000) | ((a - 1) & 0x0fff);
		set_l(x, a);
		set_d(1, (a & 0x0fff) == 0);
		if ((a & 0x0fff) == 0)
		{
			m_ecof_cb(ASSERT_LINE);
			m_ecof_cb(CLEAR_LINE);
		}
		break;

	// console
	case 0xca: m_a[x] = m_con_r_cb(); break;                       // TCCA
	case 0xda: m_a[x] = m_con_r_cb() & 0x0f; break;                // TDMA
	case 0xea: m_a[x] = m_con_r_cb() >> 4; break;                  // TDPA
	case 0xfa: m_con_w_cb((u16(m_a[x]) << 8) | m_b[y]); break;     // TABC

	// indicators
	case 0x83: m_di = m_a[x]; break;                               // TADI
	case 0x93: m_di = m_b[x]; break;                               // TBDI
	case 0xc5: m_a[x] = m_di; break;                               // TDIA
	case 0xd5: m_b[x] = m_di; break;                               // TDIB
	case 0xa3: t = m_a[x]; m_a[x] = m_di; m_di = t; break;         // SDIA
	case 0xb3: t = m_b[x]; m_b[x] = m_di; m_di = t; break;         // SDIB
	case 0xc8: m_di &= ~(w & 0xff); break;                         // REDI
	case 0xc9: m_di |= w & 0xff; break;                            // SEDI

	// moves
	case 0xd8: m_b[y] = m_a[x]; break;                             // TAB
	case 0xe9: m_a[x] = m_b[y]; break;                             // TBA
	case 0xba: t = m_a[x]; m_a[x] = m_b[y]; m_b[y] = t; break;     // SAB
	case 0xbc: // SLL: exchange with the bytes crossed (ROM pre-swaps with SAB at 81fa)
		a = l(x);
		set_l(x, swapendian_int16(l(y)));
		set_l(y, swapendian_int16(a));
		break;
	case 0xe8: m_b[y] = (m_b[y] & 0xf0) | (m_a[x] & 0x0f); break;  // TABM
	case 0xd9: m_b[y] = (m_b[y] & 0x0f) | (m_a[x] & 0xf0); break;  // TABP
	case 0xf9: m_a[x] = (m_a[x] & 0xf0) | (m_b[y] & 0x0f); break;  // TBAM
	case 0xf8: m_a[x] = (m_a[x] & 0x0f) | (m_b[y] & 0xf0); break;  // TBAP
	case 0xab: m_a[x] &= 0xf0; break;                              // AZAM
	case 0xbb: m_a[x] &= 0x0f; break;                              // AZAP
	case 0xcb: m_b[x] &= 0xf0; break;                              // AZBM
	case 0xdb: m_b[x] &= 0x0f; break;                              // AZBP
	case 0x8b: m_a[x] = (m_a[x] << 4) | (m_a[x] >> 4); break;      // ROTA
	case 0x9b: m_b[x] = (m_b[x] << 4) | (m_b[x] >> 4); break;      // ROTB

	// arithmetic
	case 0x86: add8(m_a[x], m_b[y], d(0)); break;                  // ADD
	case 0x96: m_a[x] = add8(m_a[x], m_b[y], d(0)); break;         // ADDA
	case 0xa6: m_b[y] = add8(m_a[x], m_b[y], d(0)); break;         // ADDB
	case 0xb6: add8(m_a[x], ~m_b[y], d(0)); break;                 // SOT
	case 0xc6: m_a[x] = add8(m_a[x], ~m_b[y], d(0)); break;        // SOTA
	case 0xd6: m_b[y] = add8(m_a[x], ~m_b[y], d(0)); break;        // SOTB
	// decrements set D1 only (firmware MLH path 867f-b3aa keeps the odd-address
	// bit in D0 across DCA); increments leave the indicators alone (patent
	// US3987420 table D lists DCA, not ICA, among the indicator writers, and
	// the firmware tests the D1 of an AND across ICB at b873-b87a)
	case 0x85: m_a[x]++; break;                                    // ICA
	case 0x95: m_b[x]++; break;                                    // ICB
	case 0xae: m_a[x]--; zero8(m_a[x]); break;                     // DCA
	case 0xbe: m_b[x]--; zero8(m_b[x]); break;                     // DCB
	case 0xa5: set_l(x, l(x) + 1); break;                          // ICL
	case 0xe5: a = l(x) - 1; set_l(x, a); set_d(1, a == 0); break;                               // DCL

	// logic
	// AND keeps D0: AM (firmware ba1e-ba27) tests the sign of the second
	// operand with AND between the byte loop and the carry into the extension
	case 0x97: zero8(m_a[x] & m_b[y]); break;                      // AND
	case 0xa7: m_a[x] &= m_b[y]; zero8(m_a[x]); break;             // ANDA
	case 0xb7: m_b[y] &= m_a[x]; zero8(m_b[y]); break;             // ANDB
	case 0xe6: zero8(m_a[x] | m_b[y]); break;                      // OR
	case 0xf6: m_a[x] |= m_b[y]; zero8(m_a[x]); break;             // ORA
	case 0x87: m_b[y] |= m_a[x]; zero8(m_b[y]); break;             // ORB
	case 0xc7: zero8(m_a[x] ^ m_b[y]); break;                      // ORE
	case 0xd7: m_a[x] ^= m_b[y]; zero8(m_a[x]); break;             // OREA
	case 0xe7: m_b[y] ^= m_a[x]; zero8(m_b[y]); break;             // OREB
	case 0x8e: zero8(m_a[x]); break;                               // VRA
	case 0x9e: zero8(m_b[x]); break;                               // VRB
	case 0xf5: set_d(1, l(x) == 0); break;                         // VRL

	// shifts: y=0 shifts in 0, y=1 shifts in D0; the bit shifted out goes to D0
	// and D1 is left alone: the firmware 8x8 multiply (adbf-adcb) tests the
	// count of DCA across SHSB/SLSA, and the initializer 1056-1059 across SLSB
	case 0xc4: t = m_a[x]; m_a[x] = (t << 1) | (y ? d(0) : 0); set_d(0, BIT(t, 7)); break; // SHSA/SLSA
	case 0xd4: t = m_b[x]; m_b[x] = (t << 1) | (y ? d(0) : 0); set_d(0, BIT(t, 7)); break; // SHSB/SLSB
	case 0xc3: t = m_a[x]; m_a[x] = (t >> 1) | (y && d(0) ? 0x80 : 0); set_d(0, BIT(t, 0)); break; // SHDA/SLDA
	case 0xd3: t = m_b[x]; m_b[x] = (t >> 1) | (y && d(0) ? 0x80 : 0); set_d(0, BIT(t, 0)); break; // SHDB/SLDB

	case 0xbd: // COM x
		if (x == 0)
		{
			if (m_level < 4)
				m_req &= ~(1 << m_level) | (m_line & ~(1 << LEVEL3));  // a held level 1-2 line requests again
			m_com_cb(0);   // the machine may drop or renew requests of this level
		}
		else if (x == 1)
		{
			// software request for level 3; the machine is told too, since
			// the request is identified by the name read with ENTL
			m_req |= 1 << 3;
			m_com_cb(1);
		}
		else
		{
			LOGMASKED(LOG_COM, "%04X: COM C%d\n", m_ppc, x);
			m_com_cb(x);
		}
		break;

	case 0x80: // data word executed by the firmware restart (A9BE): no operation
		break;

	default:
		logerror("%04X: unknown microinstruction %04X (level %d)\n", m_ppc, w, m_level);
		break;
	}
}
