// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    National Semiconductor NS405 disassembler

***************************************************************************/

#ifndef MAME_CPU_NS405_NS405D_H
#define MAME_CPU_NS405_NS405D_H

#pragma once

class ns405_disassembler : public util::disasm_interface
{
public:
	ns405_disassembler() = default;
	virtual ~ns405_disassembler() = default;

	virtual u32 opcode_alignment() const override;
	virtual u32 interface_flags() const override;
	virtual u32 page_address_bits() const override;
	virtual offs_t disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params) override;

private:
	static const char *const s_mnemonics[256];
};

#endif // MAME_CPU_NS405_NS405D_H
