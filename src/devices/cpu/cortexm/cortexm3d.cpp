// license:BSD-3-Clause
// copyright-holders:friol
/*****************************************************************************

    ARM Cortex-M3 disassembler

    Covers most 16-bit encodings and the 32-bit branches.  Other 32-bit
    instructions are shown as raw halfwords.

*****************************************************************************/

#include "emu.h"
#include "cortexm3d.h"

offs_t cortexm3_disassembler::disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params)
{
	static char const *const regs[16] = { "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "sp", "lr", "pc" };
	static char const *const conds[16] = { "eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "", "" };
	static char const *const alu[16] = { "ands", "eors", "lsls", "lsrs", "asrs", "adcs", "sbcs", "rors", "tst", "rsbs", "cmp", "cmn", "orrs", "muls", "bics", "mvns" };
	static char const *const regoffs[8] = { "str", "strh", "strb", "ldrsb", "ldr", "ldrh", "ldrb", "ldrsh" };

	u16 const op = opcodes.r16(pc);

	if ((op & 0xf800) >= 0xe800)
	{
		u16 const hw2 = opcodes.r16(pc + 2);
		if ((op & 0xf800) == 0xf000 && (hw2 & 0x9000) == 0x9000)
		{
			u32 const s = BIT(op, 10);
			u32 const imm = (s << 24) | ((BIT(hw2, 13) ^ s ^ 1) << 23) | ((BIT(hw2, 11) ^ s ^ 1) << 22) | ((op & 0x3ff) << 12) | ((hw2 & 0x7ff) << 1);
			util::stream_format(stream, "%-7s $%08x", BIT(hw2, 14) ? "bl" : "b.w", pc + 4 + util::sext(imm, 25));
			return 4 | SUPPORTED | (BIT(hw2, 14) ? STEP_OVER : 0);
		}
		util::stream_format(stream, "dw      $%04x,$%04x", op, hw2);
		return 4 | SUPPORTED;
	}

	auto const rd = regs[op & 7];
	auto const rn = regs[BIT(op, 3, 3)];
	auto const rm = regs[BIT(op, 6, 3)];
	auto const rt = regs[BIT(op, 8, 3)];
	u32 const imm8 = op & 0xff;
	u32 const imm5 = BIT(op, 6, 5);
	u32 flags = 0;

	auto const reglist = [&stream] (char const *name, u16 list)
	{
		util::stream_format(stream, "%-7s {", name);
		bool first = true;
		for (unsigned i = 0; i < 16; i++)
			if (BIT(list, i))
			{
				util::stream_format(stream, "%s%s", first ? "" : ",", regs[i]);
				first = false;
			}
		stream << '}';
	};

	switch (op >> 11)
	{
	case 0x00: util::stream_format(stream, "lsls    %s,%s,#%u", rd, rn, imm5); break;
	case 0x01: util::stream_format(stream, "lsrs    %s,%s,#%u", rd, rn, imm5 ? imm5 : 32); break;
	case 0x02: util::stream_format(stream, "asrs    %s,%s,#%u", rd, rn, imm5 ? imm5 : 32); break;
	case 0x03: util::stream_format(stream, "%-7s %s,%s,%s%s", BIT(op, 9) ? "subs" : "adds", rd, rn, BIT(op, 10) ? "#" : "r", BIT(op, 6, 3)); break;
	case 0x04: util::stream_format(stream, "movs    %s,#$%02x", rt, imm8); break;
	case 0x05: util::stream_format(stream, "cmp     %s,#$%02x", rt, imm8); break;
	case 0x06: util::stream_format(stream, "adds    %s,#$%02x", rt, imm8); break;
	case 0x07: util::stream_format(stream, "subs    %s,#$%02x", rt, imm8); break;
	case 0x08:
		if (!BIT(op, 10))
			util::stream_format(stream, "%-7s %s,%s", alu[BIT(op, 6, 4)], rd, rn);
		else
		{
			auto const d = regs[(op & 7) | (BIT(op, 7) << 3)];
			auto const m = regs[BIT(op, 3, 4)];
			switch (BIT(op, 8, 2))
			{
			case 0: util::stream_format(stream, "add     %s,%s", d, m); break;
			case 1: util::stream_format(stream, "cmp     %s,%s", d, m); break;
			case 2: util::stream_format(stream, "mov     %s,%s", d, m); break;
			default:
				util::stream_format(stream, "%-7s %s", BIT(op, 7) ? "blx" : "bx", m);
				flags = BIT(op, 7) ? STEP_OVER : (BIT(op, 3, 4) == 14) ? STEP_OUT : 0;
				break;
			}
		}
		break;
	case 0x09: util::stream_format(stream, "ldr     %s,[$%08x]", rt, ((pc + 4) & ~3) + (imm8 << 2)); break;
	case 0x0a: case 0x0b: util::stream_format(stream, "%-7s %s,[%s,%s]", regoffs[BIT(op, 9, 3)], rd, rn, rm); break;
	case 0x0c: util::stream_format(stream, "str     %s,[%s,#$%x]", rd, rn, imm5 << 2); break;
	case 0x0d: util::stream_format(stream, "ldr     %s,[%s,#$%x]", rd, rn, imm5 << 2); break;
	case 0x0e: util::stream_format(stream, "strb    %s,[%s,#$%x]", rd, rn, imm5); break;
	case 0x0f: util::stream_format(stream, "ldrb    %s,[%s,#$%x]", rd, rn, imm5); break;
	case 0x10: util::stream_format(stream, "strh    %s,[%s,#$%x]", rd, rn, imm5 << 1); break;
	case 0x11: util::stream_format(stream, "ldrh    %s,[%s,#$%x]", rd, rn, imm5 << 1); break;
	case 0x12: util::stream_format(stream, "str     %s,[sp,#$%x]", rt, imm8 << 2); break;
	case 0x13: util::stream_format(stream, "ldr     %s,[sp,#$%x]", rt, imm8 << 2); break;
	case 0x14: util::stream_format(stream, "adr     %s,$%08x", rt, ((pc + 4) & ~3) + (imm8 << 2)); break;
	case 0x15: util::stream_format(stream, "add     %s,sp,#$%x", rt, imm8 << 2); break;

	case 0x16: case 0x17:
		if ((op & 0xf500) == 0xb100)
			util::stream_format(stream, "%-7s %s,$%08x", BIT(op, 11) ? "cbnz" : "cbz", rd, pc + 4 + ((BIT(op, 9) << 6) | (BIT(op, 3, 5) << 1)));
		else if ((op & 0xff00) == 0xb000)
			util::stream_format(stream, "%-7s sp,#$%x", BIT(op, 7) ? "sub" : "add", (op & 0x7f) << 2);
		else if ((op & 0xfe00) == 0xb400)
			reglist("push", imm8 | (BIT(op, 8) << 14));
		else if ((op & 0xfe00) == 0xbc00)
		{
			reglist("pop", imm8 | (BIT(op, 8) << 15));
			flags = BIT(op, 8) ? STEP_OUT : 0;
		}
		else if ((op & 0xff00) == 0xbf00 && (op & 0x0f))
			util::stream_format(stream, "it      %s", conds[BIT(op, 4, 4)]);
		else if (op == 0xbf00)
			stream << "nop";
		else if (op == 0xbf30)
			stream << "wfi";
		else
			util::stream_format(stream, "dw      $%04x", op);
		break;

	case 0x18: reglist("stmia", imm8); break;
	case 0x19: reglist("ldmia", imm8); break;

	case 0x1a: case 0x1b:
		if (BIT(op, 8, 4) == 15)
		{
			util::stream_format(stream, "svc     #$%02x", imm8);
			flags = STEP_OVER;
		}
		else if (BIT(op, 8, 4) == 14)
			util::stream_format(stream, "udf     #$%02x", imm8);
		else
		{
			util::stream_format(stream, "b%-6s $%08x", conds[BIT(op, 8, 4)], pc + 4 + (s32(s8(imm8)) << 1));
			flags = STEP_COND;
		}
		break;

	default:
		util::stream_format(stream, "b       $%08x", pc + 4 + (util::sext(op & 0x7ff, 11) << 1));
		break;
	}

	return 2 | SUPPORTED | flags;
}
