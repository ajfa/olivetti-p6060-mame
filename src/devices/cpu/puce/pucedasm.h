// license:BSD-3-Clause
// copyright-holders:ajfa
/***************************************************************************

    Olivetti PUCE (P6060 TTL processor) microcode disassembler

***************************************************************************/

#ifndef MAME_CPU_PUCE_PUCEDASM_H
#define MAME_CPU_PUCE_PUCEDASM_H

#pragma once

class puce_disassembler : public util::disasm_interface
{
public:
	puce_disassembler() = default;
	virtual ~puce_disassembler() = default;

	virtual u32 opcode_alignment() const override { return 1; }
	virtual offs_t disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params) override;

	// operand field kinds
	enum : u8 { O_NONE, O_A, O_B, O_L, O_M, O_C, O_D };

	struct op_info
	{
		u8 opcode;
		char ykey;      // '*' any y, otherwise the hex digit y must equal
		const char *name;
		u8 xkind;
		u8 ykind;
	};

	static const op_info *find(u8 opcode, u8 y);

private:
	static const op_info s_ops[];
};

#endif // MAME_CPU_PUCE_PUCEDASM_H
