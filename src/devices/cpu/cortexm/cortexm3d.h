// license:BSD-3-Clause
// copyright-holders:friol
/*****************************************************************************

    ARM Cortex-M3 disassembler

*****************************************************************************/

#ifndef MAME_CPU_CORTEXM_CORTEXM3D_H
#define MAME_CPU_CORTEXM_CORTEXM3D_H

#pragma once

class cortexm3_disassembler : public util::disasm_interface
{
public:
	virtual u32 opcode_alignment() const override { return 2; }
	virtual offs_t disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params) override;
};

#endif // MAME_CPU_CORTEXM_CORTEXM3D_H
