// license:BSD-3-Clause
// copyright-holders:friol
/***************************************************************************

    National Semiconductor NS405 disassembler

***************************************************************************/

#include "emu.h"
#include "ns405d.h"

// %i = immediate data, %p = address within page, %a = address within bank
const char *const ns405_disassembler::s_mnemonics[256] =
{
	"nop",            "mov  ucr,a",     "mov  baud,a",    "add  a,#%i",     "jmp  %a",        "en   xi",        "jntf %p",        "dec  a",
	"decl r0",        "decl r1",        "dec  curs",      nullptr,          "mov  endd,a",    "mov  begd,a",    "mov  srow,a",    nullptr,
	"inc  @r0",       "inc  @r1",       "jb0  %p",        "addc a,#%i",     "call %a",        "dis  xi",        "jtf  %p",        "inc  a",
	"inc  r0",        "inc  r1",        "inc  r2",        "inc  r3",        "inc  r4",        "inc  r5",        "inc  r6",        "inc  r7",
	"xch  a,@r0",     "xch  a,@r1",     "mov  psr,a",     "mov  a,#%i",     "jmp  %a",        "en   ii",        nullptr,          "clr  a",
	"xch  a,r0",      "xch  a,r1",      "xch  a,r2",      "xch  a,r3",      "xch  a,r4",      "xch  a,r5",      "xch  a,r6",      "xch  a,r7",
	"xchd a,@r0",     "xchd a,@r1",     "jb1  %p",        "mov  umx,a",     "call %a",        "dis  ii",        nullptr,          "cpl  a",
	"incl r0",        "incl r1",        "inc  curs",      nullptr,          "mov  al0,a",     "mov  al1,a",     "mov  a,vpen",    "mov  a,hpen",
	"orl  a,@r0",     "orl  a,@r1",     "mov  a,t",       "orl  a,#%i",     "jmp  %a",        "mov  vcr,a",     nullptr,          "swap a",
	"orl  a,r0",      "orl  a,r1",      "orl  a,r2",      "orl  a,r3",      "orl  a,r4",      "orl  a,r5",      "orl  a,r6",      "orl  a,r7",
	"anl  a,@r0",     "anl  a,@r1",     "jb2  %p",        "anl  a,#%i",     "call %a",        "mov  scr,a",     nullptr,          "da   a",
	"anl  a,r0",      "anl  a,r1",      "anl  a,r2",      "anl  a,r3",      "anl  a,r4",      "anl  a,r5",      "anl  a,r6",      "anl  a,r7",
	"add  a,@r0",     "add  a,@r1",     "mov  t,a",       "orl  port,#%i",  "jmp  %a",        "stop t",         "jnf1 %p",        "rrc  a",
	"add  a,r0",      "add  a,r1",      "add  a,r2",      "add  a,r3",      "add  a,r4",      "add  a,r5",      "add  a,r6",      "add  a,r7",
	"addc a,@r0",     "addc a,@r1",     "jb3  %p",        "anl  port,#%i",  "call %a",        "strt t",         "jf1  %p",        "rr   a",
	"addc a,r0",      "addc a,r1",      "addc a,r2",      "addc a,r3",      "addc a,r4",      "addc a,r5",      "addc a,r6",      "addc a,r7",
	"movx @r0,a",     "movx @r1,a",     "mov  mask,a",    "ret",            "jmp  %a",        "clr  f0",        "jnf0 %p",        "mov  tcp,a",
	"movl r0,a",      "movl r1,a",      "mov  home,a",    "mov  curs,a",    "mov  a,intr",    "movx @curs,a",   nullptr,          nullptr,
	"movx a,@r0",     "movx a,@r1",     "jb4  %p",        "retr",           "call %a",        "cpl  f0",        "jf0  %p",        "clr  c",
	"movl a,r0",      "movl a,r1",      "mov  a,home",    "mov  a,curs",    "mov  a,stat",    "movx a,@curs",   nullptr,          nullptr,
	"mov  @r0,a",     "mov  @r1,a",     "mov  vint,a",    "jmpp @a",        "jmp  %a",        "clr  f1",        "jnxi %p",        "cpl  c",
	"mov  r0,a",      "mov  r1,a",      "mov  r2,a",      "mov  r3,a",      "mov  r4,a",      "mov  r5,a",      "mov  r6,a",      "mov  r7,a",
	"mov  @r0,#%i",   "mov  @r1,#%i",   "jb5  %p",        "movp a,@a",      "call %a",        "cpl  f1",        "jxi  %p",        "mov  @tcp,a",
	"mov  r0,#%i",    "mov  r1,#%i",    "mov  r2,#%i",    "mov  r3,#%i",    "mov  r4,#%i",    "mov  r5,#%i",    "mov  r6,#%i",    "mov  r7,#%i",
	"out  xmtr",      "out  port",      "mov  hacc,a",    "sel  rb0",       "jmp  %a",        "sel  mb0",       "jz   %p",        "mov  a,psw",
	"dec  r0",        "dec  r1",        "dec  r2",        "dec  r3",        "dec  r4",        "dec  r5",        "dec  r6",        "dec  r7",
	"xrl  a,@r0",     "xrl  a,@r1",     "jb6  %p",        "xrl  a,#%i",     "call %a",        "sel  mb1",       "jnz  %p",        "mov  psw,a",
	"xrl  a,r0",      "xrl  a,r1",      "xrl  a,r2",      "xrl  a,r3",      "xrl  a,r4",      "xrl  a,r5",      "xrl  a,r6",      "xrl  a,r7",
	"in   rcvr",      "in   port",      "mov  a,hacc",    "sel  rb1",       "jmp  %a",        "sel  mb2",       "jnc  %p",        "rl   a",
	"djnz r0,%p",     "djnz r1,%p",     "djnz r2,%p",     "djnz r3,%p",     "djnz r4,%p",     "djnz r5,%p",     "djnz r6,%p",     "djnz r7,%p",
	"mov  a,@r0",     "mov  a,@r1",     "jb7  %p",        "movp3 a,@a",     "call %a",        "sel  mb3",       "jc   %p",        "rlc  a",
	"mov  a,r0",      "mov  a,r1",      "mov  a,r2",      "mov  a,r3",      "mov  a,r4",      "mov  a,r5",      "mov  a,r6",      "mov  a,r7",
};

u32 ns405_disassembler::opcode_alignment() const
{
	return 1;
}

u32 ns405_disassembler::interface_flags() const
{
	return PAGED;
}

u32 ns405_disassembler::page_address_bits() const
{
	return 11;
}

offs_t ns405_disassembler::disassemble(std::ostream &stream, offs_t pc, const data_buffer &opcodes, const data_buffer &params)
{
	const u8 op = opcodes.r8(pc);
	const char *format = s_mnemonics[op];
	if (!format)
	{
		util::stream_format(stream, "illegal");
		return 1 | SUPPORTED;
	}

	const offs_t next = (pc & 0x1800) | ((pc + 1) & 0x7ff);
	offs_t length = 1;
	for (const char *p = format; *p; p++)
	{
		if (*p != '%')
		{
			stream << *p;
			continue;
		}

		const u8 arg = params.r8(next);
		length = 2;
		switch (*++p)
		{
		case 'i':
			util::stream_format(stream, "$%02X", arg);
			break;
		case 'p':
			util::stream_format(stream, "$%04X", (next & 0x1f00) | arg);
			break;
		case 'a':
			// the bank actually comes from the select flip-flops
			util::stream_format(stream, "$%04X", (pc & 0x1800) | (u16(op & 0xe0) << 3) | arg);
			break;
		}
	}

	if ((op & 0x1f) == 0x14)
		length |= STEP_OVER;
	else if (op == 0x83 || op == 0x93)
		length |= STEP_OUT;
	else if ((op & 0x1f) == 0x12 || (op & 0xf8) == 0xe8 || ((op & 0x0f) == 0x06))
		length |= STEP_COND;

	return length | SUPPORTED;
}
