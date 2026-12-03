// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti PUCE (P6060 TTL processor) microcode disassembler

    Microinstructions are one 16-bit word: an 8-bit opcode and two 4-bit
    register fields x (bits 7-4) and y (bits 3-0).  Mnemonics follow the
    reverse engineering by D. Thierbach (github.com/dthierbach/olivetti-p6060).

***************************************************************************/

#include "emu.h"
#include "pucedasm.h"

const puce_disassembler::op_info puce_disassembler::s_ops[] =
{
	{ 0x82, '*', "AMIM",  O_M, O_A },
	{ 0x83, 'F', "TADI",  O_A, O_NONE },
	{ 0x85, 'F', "ICA",   O_A, O_NONE },
	{ 0x86, '*', "ADD",   O_A, O_B },
	{ 0x87, '*', "ORB",   O_A, O_B },
	{ 0x88, '*', "AMIP",  O_M, O_A },
	{ 0x89, '*', "BMI",   O_M, O_B },
	{ 0x8a, '*', "BMIM",  O_M, O_B },
	{ 0x8b, 'F', "ROTA",  O_A, O_NONE },
	{ 0x8c, '*', "BMIP",  O_M, O_B },
	{ 0x8d, '8', "EMI",   O_M, O_NONE },
	{ 0x8e, 'F', "VRA",   O_A, O_NONE },
	{ 0x90, '0', "MEI",   O_M, O_NONE },
	{ 0x91, '*', "MAI",   O_M, O_A },
	{ 0x92, '*', "MAIM",  O_M, O_A },
	{ 0x93, 'F', "TBDI",  O_B, O_NONE },
	{ 0x94, '0', "MEIP",  O_M, O_NONE },
	{ 0x95, 'F', "ICB",   O_B, O_NONE },
	{ 0x96, '*', "ADDA",  O_A, O_B },
	{ 0x97, '*', "AND",   O_A, O_B },
	{ 0x98, '*', "MAIP",  O_M, O_A },
	{ 0x99, '*', "MBI",   O_M, O_B },
	{ 0x9a, '*', "MBIM",  O_M, O_B },
	{ 0x9b, 'F', "ROTB",  O_B, O_NONE },
	{ 0x9c, '*', "MBIP",  O_M, O_B },
	{ 0x9d, '0', "MEIM",  O_M, O_NONE },
	{ 0x9e, 'F', "VRB",   O_B, O_NONE },
	{ 0xa1, '8', "EMIM",  O_M, O_NONE },
	{ 0xa2, '8', "EMIP",  O_M, O_NONE },
	{ 0xa3, 'F', "SDIA",  O_A, O_NONE },
	{ 0xa5, 'F', "ICL",   O_L, O_NONE },
	{ 0xa6, '*', "ADDB",  O_A, O_B },
	{ 0xa7, '*', "ANDA",  O_A, O_B },
	{ 0xa8, '*', "AMI",   O_M, O_A },
	{ 0xa9, '8', "EDB",   O_B, O_NONE },
	{ 0xaa, '0', "ENTL",  O_L, O_NONE },
	{ 0xab, 'F', "AZAM",  O_A, O_NONE },
	{ 0xad, 'F', "EDC",   O_L, O_NONE },
	{ 0xae, 'F', "DCA",   O_A, O_NONE },
	{ 0xb1, '4', "ESE",   O_M, O_NONE },
	{ 0xb2, 'F', "ETIB",  O_B, O_NONE },
	{ 0xb3, 'F', "SDIB",  O_B, O_NONE },
	{ 0xb4, '2', "ECO",   O_M, O_NONE },
	{ 0xb6, '*', "SOT",   O_A, O_B },
	{ 0xb7, '*', "ANDB",  O_A, O_B },
	{ 0xb8, '8', "EDA",   O_A, O_NONE },
	{ 0xb9, '0', "ENUA",  O_A, O_NONE },
	{ 0xba, '*', "SAB",   O_A, O_B },
	{ 0xbb, 'F', "AZAP",  O_A, O_NONE },
	{ 0xbc, '*', "SLL",   O_L, O_L },
	{ 0xbd, '0', "COM",   O_C, O_NONE },
	{ 0xbe, 'F', "DCB",   O_B, O_NONE },
	{ 0xc3, '0', "SHDA",  O_A, O_NONE },
	{ 0xc3, '1', "SLDA",  O_A, O_NONE },
	{ 0xc4, '0', "SHSA",  O_A, O_NONE },
	{ 0xc4, '1', "SLSA",  O_A, O_NONE },
	{ 0xc5, 'F', "TDIA",  O_A, O_NONE },
	{ 0xc6, '*', "SOTA",  O_A, O_B },
	{ 0xc7, '*', "ORE",   O_A, O_B },
	{ 0xc8, '*', "REDI",  O_D, O_NONE },
	{ 0xc9, '*', "SEDI",  O_D, O_NONE },
	{ 0xca, '0', "TCCA",  O_A, O_NONE },
	{ 0xcb, 'F', "AZBM",  O_B, O_NONE },
	{ 0xd1, '*', "MLI",   O_M, O_L },
	{ 0xd3, '0', "SHDB",  O_B, O_NONE },
	{ 0xd3, '1', "SLDB",  O_B, O_NONE },
	{ 0xd4, '0', "SHSB",  O_B, O_NONE },
	{ 0xd4, '1', "SLSB",  O_B, O_NONE },
	{ 0xd5, 'F', "TDIB",  O_B, O_NONE },
	{ 0xd6, '*', "SOTB",  O_A, O_B },
	{ 0xd7, '*', "OREA",  O_A, O_B },
	{ 0xd8, '*', "TAB",   O_A, O_B },
	{ 0xd9, '*', "TABP",  O_A, O_B },
	{ 0xda, '1', "TDMA",  O_A, O_NONE },
	{ 0xdb, 'F', "AZBP",  O_B, O_NONE },
	{ 0xdd, '*', "MLIM",  O_M, O_L },
	{ 0xde, '*', "MLIP",  O_M, O_L },
	{ 0xe0, '8', "ESI",   O_M, O_NONE },
	{ 0xe1, '*', "LMI",   O_M, O_L },
	{ 0xe2, '*', "LPMIP", O_M, O_L },
	{ 0xe5, 'F', "DCL",   O_L, O_NONE },
	{ 0xe6, '*', "OR",    O_A, O_B },
	{ 0xe7, '*', "OREB",  O_A, O_B },
	{ 0xe8, '*', "TABM",  O_A, O_B },
	{ 0xe9, '*', "TBA",   O_A, O_B },
	{ 0xea, '2', "TDPA",  O_A, O_NONE },
	{ 0xeb, '8', "ESIP",  O_M, O_NONE },
	{ 0xec, '8', "ESIM",  O_M, O_NONE },
	{ 0xed, '*', "LMIM",  O_M, O_L },
	{ 0xee, '*', "LMIP",  O_M, O_L },
	{ 0xf1, '0', "SEI",   O_M, O_NONE },
	{ 0xf5, 'F', "VRL",   O_L, O_NONE },
	{ 0xf6, '*', "ORA",   O_A, O_B },
	{ 0xf7, '0', "SEIP",  O_M, O_NONE },
	{ 0xf8, '*', "TBAP",  O_A, O_B },
	{ 0xf9, '*', "TBAM",  O_A, O_B },
	{ 0xfa, '*', "TABC",  O_A, O_B },
	{ 0xfb, '8', "DEA",   O_L, O_NONE },
	{ 0xfc, '0', "DAE",   O_L, O_NONE },
	{ 0xfc, '2', "CAE",   O_L, O_NONE },
	{ 0xfd, '0', "SEIM",  O_M, O_NONE },
	{ 0x00, 0, nullptr, 0, 0 }
};

const puce_disassembler::op_info *puce_disassembler::find(u8 opcode, u8 y)
{
	const op_info *any = nullptr;
	for (const op_info *o = s_ops; o->name; o++)
	{
		if (o->opcode != opcode)
			continue;
		if (o->ykey == '*')
			any = o;
		else if ((o->ykey <= '9' ? o->ykey - '0' : o->ykey - 'A' + 10) == y)
			return o;
	}
	return any;
}

static void put_operand(std::ostream &stream, u8 kind, u8 r)
{
	switch (kind)
	{
	case puce_disassembler::O_A: util::stream_format(stream, "A%d", r); break;
	case puce_disassembler::O_B: util::stream_format(stream, "B%d", r); break;
	case puce_disassembler::O_L: util::stream_format(stream, "L%d", r); break;
	case puce_disassembler::O_M: util::stream_format(stream, r >= 12 ? "A%d" : "M%d", r); break;
	case puce_disassembler::O_C: util::stream_format(stream, "C%d", r); break;
	default: break;
	}
}

offs_t puce_disassembler::disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params)
{
	const u16 w = opcodes.r16(pc);
	const u8 op = w >> 8;
	const u8 x = (w >> 4) & 0x0f;
	const u8 y = w & 0x0f;
	const u8 imm = w & 0xff;
	offs_t flags = SUPPORTED;

	if (op < 0x20)
		util::stream_format(stream, "SAI   %04X", (pc & 0xe000) | (w & 0x1fff));
	else if (op < 0x30)
		util::stream_format(stream, "AMD   A%d,[%02X]", op & 0x0f, imm);
	else if (op < 0x40)
		util::stream_format(stream, "MAD   A%d,[%02X]", op & 0x0f, imm);
	else if (op < 0x50)
		util::stream_format(stream, "SADE  %X,%04X", op & 0x0f, (pc & 0xff00) | imm);
	else if (op < 0x60)
		util::stream_format(stream, "CRTB  B%d,%02X", op & 0x0f, imm);
	else if (op < 0x70)
		util::stream_format(stream, "SAD%d  D%d,%04X", op & 1, (op >> 1) & 7, (pc & 0xff00) | imm);
	else if (op < 0x80)
		util::stream_format(stream, "CRTA  A%d,%02X", op & 0x0f, imm);
	else if (op == 0xa0)
		util::stream_format(stream, "ICD%d  D%d,L%d", x & 1, x >> 1, y);
	else if (const op_info *o = find(op, y))
	{
		util::stream_format(stream, "%-5s ", o->name);
		if (o->xkind == O_D)
			util::stream_format(stream, "%02X", imm);
		else
		{
			put_operand(stream, o->xkind, x);
			if (o->ykind != O_NONE)
			{
				stream << ',';
				put_operand(stream, o->ykind, y);
			}
		}
	}
	else
		util::stream_format(stream, "DW    %04X", w);

	return 1 | flags;
}
