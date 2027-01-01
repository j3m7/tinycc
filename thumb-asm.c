/*
 *  Thumb-2 instructions for the TCC assembler
 *
 *  Copyright (c) 2026 Julio Martinez
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/* Part of arm-asm.c, in place of the instructions of ARM.

   An instruction is one line in the table insns[]: its name, its form, which
   says how the operands are read and which encoder of thumb-enc.c gets them,
   and what the form needs besides. To add one, add a line; a new form also
   needs a case in asm_insn().

   The syntax is the "unified" one. Instructions have 32 bits wherever they
   can, with or without ".w".

   Known limit: "b" to a numbered label further down ("b 1f") is left to the
   linker, as a jump to a name that isn't marked as Thumb. GNU ld refuses that;
   ours takes it. A conditional branch, or "b" upwards, is right for both. */

enum {
    I_CONST,  /* no operand, 'op' is the instruction */
    I_IMM,    /* #n, added to 'op' */
    I_DP,     /* rd, {rn,} operand */
    I_MOV,    /* rd, operand */
    I_TEST,   /* rn, operand */
    I_ADDW,   /* rd, rn, #n */
    I_MOVW,   /* rd, #n */
    I_SHIFT,  /* rd, {rn,} rs or #n */
    I_MUL,    /* rd, {rn,} rm */
    I_DIV,    /* rd, {rn,} rm */
    I_MLA,    /* rd, rn, rm, ra */
    I_MULL,   /* rdlo, rdhi, rn, rm */
    I_SMM,    /* rd, rn, rm{, ra} */
    I_EXTEND, /* rd, rm */
    I_BFX,    /* rd, rn, #lsb, #width */
    I_BFI,    /* rd, rn, #lsb, #width */
    I_BFC,    /* rd, #lsb, #width */
    I_CLZ,    /* rd, rm */
    I_RBIT,
    I_MEM,    /* rt, address */
    I_MEMD,   /* rt, rt2, [rn, #n] */
    I_MEMM,   /* rn{!}, {registers} */
    I_PUSH,   /* {registers} */
    I_LDREX,  /* rt, [rn, #n] */
    I_STREX,  /* rd, rt, [rn, #n] */
    I_LDREXB, /* rt, [rn] */
    I_STREXB, /* rd, rt, [rn] */
    I_B,      /* label */
    I_BX,     /* rm */
    I_VMEM,   /* sd or dd, [rn, #n] */
    I_VMEMM,  /* rn{!}, {registers} */
    I_VPUSH,  /* {registers} */
    I_VOP,    /* sd, {sn,} sm */
    I_VUN,    /* sd, sm */
    I_VCMP,   /* sd, sm or #0 */
    I_VMOV,   /* between s, d and core registers */
    I_VMRS,   /* rt or apsr_nzcv, fpscr */
    I_CDP,    /* p<n>, #op, crd, crn, crm, #op2 */
    I_MCRR    /* p<n>, #op, rt, rt2, crm */
};

#define CAN_S 0x100 /* the form can set the flags: "s" after the name */

static const struct insn {
    const char *name;
    unsigned short form;
    uint32_t op;
} insns[] = {
    { "nop", I_CONST, T2_NOP_W },
    { "dmb", I_CONST, T2(0xf3bf, 0x8f5f) },
    { "dsb", I_CONST, T2(0xf3bf, 0x8f4f) },
    { "isb", I_CONST, T2(0xf3bf, 0x8f6f) },
    { "clrex", I_CONST, T2(0xf3bf, 0x8f2f) },
    { "wfe", I_CONST, T2(0xf3af, 0x8002) },
    { "sev", I_CONST, T2(0xf3af, 0x8004) },
    { "svc", I_IMM, 0xdf00 },
    { "udf", I_IMM, 0xde00 },
    { "bkpt", I_IMM, 0xbe00 },

    { "and", I_DP | CAN_S, T2_AND },
    { "bic", I_DP | CAN_S, T2_BIC },
    { "orr", I_DP | CAN_S, T2_ORR },
    { "orn", I_DP | CAN_S, T2_ORN },
    { "eor", I_DP | CAN_S, T2_EOR },
    { "add", I_DP | CAN_S, T2_ADD },
    { "adc", I_DP | CAN_S, T2_ADC },
    { "sbc", I_DP | CAN_S, T2_SBC },
    { "sub", I_DP | CAN_S, T2_SUB },
    { "rsb", I_DP | CAN_S, T2_RSB },
    { "mov", I_MOV | CAN_S, T2_ORR },
    { "mvn", I_MOV | CAN_S, T2_ORN },
    { "tst", I_TEST, T2_AND },
    { "teq", I_TEST, T2_EOR },
    { "cmn", I_TEST, T2_ADD },
    { "cmp", I_TEST, T2_SUB },
    { "addw", I_ADDW, 0 },
    { "subw", I_ADDW, 1 },
    { "movw", I_MOVW, 0 },
    { "movt", I_MOVW, 1 },
    { "lsl", I_SHIFT | CAN_S, T2_LSL },
    { "lsr", I_SHIFT | CAN_S, T2_LSR },
    { "asr", I_SHIFT | CAN_S, T2_ASR },
    { "ror", I_SHIFT | CAN_S, T2_ROR },

    { "mul", I_MUL, 0 },
    { "sdiv", I_DIV, 0 },
    { "udiv", I_DIV, 1 },
    { "mla", I_MLA, 0 },
    { "mls", I_MLA, 1 },
    { "smull", I_MULL, 0 },
    { "umull", I_MULL, 1 },
    { "smlal", I_MULL, 2 },
    { "umlal", I_MULL, 3 },
    { "smmla", I_SMM, 0 },
    { "smmlar", I_SMM, 1 },
    { "smmls", I_SMM, 2 },
    { "smmlsr", I_SMM, 3 },
    { "smmul", I_SMM, 4 },
    { "smmulr", I_SMM, 5 },
    { "sxtb", I_EXTEND, 1 },
    { "sxth", I_EXTEND, 0 },
    { "uxtb", I_EXTEND, 3 },
    { "uxth", I_EXTEND, 2 },
    { "sbfx", I_BFX, 0 },
    { "ubfx", I_BFX, 1 },
    { "bfi", I_BFI, 0 },
    { "bfc", I_BFC, 0 },
    { "clz", I_CLZ, 0 },
    { "rbit", I_RBIT, 0 },

    { "ldr", I_MEM, T2_LDR },
    { "ldrb", I_MEM, T2_LDRB },
    { "ldrh", I_MEM, T2_LDRH },
    { "ldrsb", I_MEM, T2_LDRSB },
    { "ldrsh", I_MEM, T2_LDRSH },
    { "str", I_MEM, T2_STR },
    { "strb", I_MEM, T2_STRB },
    { "strh", I_MEM, T2_STRH },
    { "ldrd", I_MEMD, 1 },
    { "strd", I_MEMD, 0 },
    { "ldm", I_MEMM, 1 },
    { "ldmia", I_MEMM, 1 },
    { "ldmdb", I_MEMM, 3 },
    { "stm", I_MEMM, 0 },
    { "stmia", I_MEMM, 0 },
    { "stmdb", I_MEMM, 2 },
    { "push", I_PUSH, 0 },
    { "pop", I_PUSH, 1 },
    { "ldrex", I_LDREX, 0 },
    { "strex", I_STREX, 0 },
    { "ldrexb", I_LDREXB, 0 },
    { "strexb", I_STREXB, 0 },
    { "ldrexh", I_LDREXB, 1 },
    { "strexh", I_STREXB, 1 },

    { "b", I_B, 0 },
    { "bl", I_B, 1 },
    { "bx", I_BX, 0 },
    { "blx", I_BX, 1 },

    { "vldr", I_VMEM, 1 },
    { "vstr", I_VMEM, 0 },
    { "vldm", I_VMEMM, 1 },
    { "vldmia", I_VMEMM, 1 },
    { "vldmdb", I_VMEMM, 3 },
    { "vstm", I_VMEMM, 0 },
    { "vstmia", I_VMEMM, 0 },
    { "vstmdb", I_VMEMM, 2 },
    { "vpush", I_VPUSH, 0 },
    { "vpop", I_VPUSH, 1 },
    { "vadd.f32", I_VOP, T2_VADD },
    { "vsub.f32", I_VOP, T2_VSUB },
    { "vmul.f32", I_VOP, T2_VMUL },
    { "vnmul.f32", I_VOP, T2_VNMUL },
    { "vdiv.f32", I_VOP, T2_VDIV },
    { "vmov.f32", I_VUN, T2_VMOV },
    { "vabs.f32", I_VUN, T2_VABS },
    { "vneg.f32", I_VUN, T2_VNEG },
    { "vsqrt.f32", I_VUN, T2_VSQRT },
    { "vcvt.f32.u32", I_VUN, T2_VCVT_F_U },
    { "vcvt.f32.s32", I_VUN, T2_VCVT_F_S },
    { "vcvt.u32.f32", I_VUN, T2_VCVT_U_F },
    { "vcvt.s32.f32", I_VUN, T2_VCVT_S_F },
    { "vcmp.f32", I_VCMP, T2_VCMP },
    { "vcmpe.f32", I_VCMP, T2_VCMPE },
    { "vmov", I_VMOV, 0 },
    { "vmrs", I_VMRS, 0 },

    { "cdp", I_CDP, 0 },
    { "mcrr", I_MCRR, 0 },
    { "mrrc", I_MCRR, 1 },
    { "mrrc2", I_MCRR, 3 },
};

static const char conds[][3] = { /* by number; hs is cs, lo is cc */
    "eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "hs", "lo"
};

/* the number of a condition, or -1 */
static int asm_cond(const char *s)
{
    int i;
    for (i = 0; i < countof(conds); i++)
        if (!strcmp(s, conds[i]))
            return i < 14 ? i : i - 12;
    return -1;
}

/* the instructions that an "it" speaks about: how many come, and their
   conditions, the next one in the lowest four bits */
static int it_left, it_conds;

/* called where assembler text ends, and before data */
ST_FUNC void asm_it_end(void)
{
    int left = it_left;
    it_left = 0;
    if (left)
        tcc_error("an it block without all its instructions");
}

static const struct insn *asm_find(const char *name, int len, const char *tail, int *s)
{
    const struct insn *in;
    int pass, n;

    for (pass = 0; pass < 2; pass++) {
        n = len - pass;
        if (pass && (len < 2 || name[len - 1] != 's'))
            break;
        for (in = insns; in < insns + countof(insns); in++)
            if (!strncmp(in->name, name, n) && !strcmp(in->name + n, tail)
                && (!pass || in->form & CAN_S)) {
                *s = pass;
                return in;
            }
    }
    return NULL;
}

/******************************************************/
/* operands */

static void asm_comma(void)
{
    skip(',');
}

static int asm_reg(void)
{
    int r = asm_parse_regvar(tok);
    if (r < 0)
        expect("register");
    next();
    return r;
}

/* s0 to s31, or 32 + the number of d0 to d15; -1 when there is none */
static int asm_vreg_if(void)
{
    const char *p;
    char *end;
    int n;

    if (tok < TOK_IDENT)
        return -1;
    p = get_tok_str(tok, NULL);
    if ((*p != 's' && *p != 'd') || !isnum(p[1]))
        return -1;
    n = strtoul(p + 1, &end, 10);
    if (*end || n > (*p == 's' ? 31 : 15))
        return -1;
    next();
    return *p == 's' ? n : 32 + n;
}

static int asm_sreg(void)
{
    int r = asm_vreg_if();
    if (r < 0 || r > 31)
        expect("register s0 to s31");
    return r;
}

/* a coprocessor, p0 to p15, or a register of one, c0 to c15 */
static int asm_cop(int letter)
{
    const char *p = tok >= TOK_IDENT ? get_tok_str(tok, NULL) : "";
    char *end;
    int n;

    if (*p != letter || !isnum(p[1]) || (n = strtoul(p + 1, &end, 10), *end) || (unsigned)n > 15)
        expect(letter == 'p' ? "coprocessor p0 to p15" : "coprocessor register c0 to c15");
    next();
    return n;
}

/* a number, "#" before it or not */
static int asm_const(void)
{
    ExprValue e;
    if (tok == '#' || tok == '$')
        next();
    asm_expr(tcc_state, &e);
    if (e.sym)
        expect("constant");
    return e.v;
}

/* {r0, r2-r4} as bits */
static unsigned asm_reg_list(void)
{
    unsigned list = 0;
    int a, b;

    skip('{');
    for (;;) {
        a = b = asm_reg();
        if (tok == '-')
            next(), b = asm_reg();
        if (b < a)
            expect("registers in ascending order");
        for (; a <= b; a++)
            list |= 1u << a;
        if (tok != ',')
            break;
        next();
    }
    skip('}');
    return list;
}

/* {s0, s1} or {d8-d15}: the first one, and their number in *n */
static int asm_vreg_list(int *n)
{
    int a, b, first = -1, last = 0;

    skip('{');
    for (;;) {
        a = b = asm_vreg_if();
        if (tok == '-')
            next(), b = asm_vreg_if();
        if (a < 0 || b < a || (a ^ b) & 32 || (first >= 0 && a != last + 1))
            expect("floating point registers, one after the other");
        if (first < 0)
            first = a;
        last = b;
        if (tok != ',')
            break;
        next();
    }
    skip('}');
    *n = last - first + 1;
    return first;
}

/* {, lsl #n}: the kind of shift */
static int asm_shift(int *n)
{
    static const char names[][4] = { "lsl", "lsr", "asr", "ror" };
    const char *p;
    int i;

    *n = 0;
    if (tok != ',')
        return T2_LSL;
    next();
    p = tok >= TOK_IDENT ? get_tok_str(tok, NULL) : "";
    for (i = 0; i < 4 && strcmp(p, names[i]); i++)
        ;
    if (i == 4)
        expect("shift");
    next();
    *n = asm_const();
    return i;
}

/* [rn] or [rn, #n] */
static int asm_address(int *off)
{
    int rn;

    skip('[');
    rn = asm_reg();
    *off = 0;
    if (tok == ',')
        next(), *off = asm_const();
    skip(']');
    return rn;
}

/* the last operand of a data processing instruction: #n, or rm and a shift.
   For #n that has no encoding the opposite instruction is tried, as every
   assembler does. */
static uint32_t asm_op2(int op, int s, int rd, int rn)
{
    int rm, type, n;
    uint32_t c, x;

    if ((rm = asm_parse_regvar(tok)) >= 0) {
        next();
        type = asm_shift(&n);
        return t2_dp_reg(op, s, rd, rn, rm, type, n);
    }
    c = asm_const();
    if (op == T2_RSB)
        return t2_dp_imm(op, s, rd, rn, c);
    x = op_const(op, s, rd, rn, c);
    if (x == T2_NO && op == T2_ORR && rn == T2_PC && !s && c < 0x10000)
        x = t2_movw(0, rd, c);
    return x;
}

static uint32_t asm_mem(int op)
{
    int rt = asm_reg(), rn, rm, n;
    ExprValue e;

    asm_comma();
    if (tok != '[') {
        /* a label nearby */
        if (tok == '=')
            tcc_error("'=' isn't supported: use movw and movt, or a word of data");
        asm_expr(tcc_state, &e);
        if (op != T2_LDR || !e.sym || !elfsym(e.sym)
            || elfsym(e.sym)->st_shndx != cur_text_section->sh_num)
            tcc_error("no label for ldr that is defined before it in this section");
        return t2_ldr_pc(rt, elfsym(e.sym)->st_value + e.v - ((ind + 4) & ~3));
    }
    next();
    rn = asm_reg();
    n = 0;
    if (tok == ',') {
        next();
        if ((rm = asm_parse_regvar(tok)) >= 0) {
            next();
            if (asm_shift(&n) != T2_LSL)
                return T2_NO;
            skip(']');
            return t2_mem_idx(op, rt, rn, rm, n);
        }
        n = asm_const();
        skip(']');
        if (tok == '!') {
            next();
            return t2_mem_wb(op, 1, rt, rn, n);
        }
        return t2_mem_imm(op, rt, rn, n);
    }
    skip(']');
    if (tok == ',') {
        next();
        return t2_mem_wb(op, 0, rt, rn, asm_const());
    }
    return t2_mem_imm(op, rt, rn, 0);
}

/* b, b<cond> and bl to a label; 'cond' is 14 for always */
static uint32_t asm_branch(int link, int cond)
{
    ExprValue e;
    ElfSym *esym;
    int off = -4;

    asm_expr(tcc_state, &e);
    if (!e.sym)
        expect("label");
    /* The linker has the word on a name for other files too: a weak one can be
       replaced. */
    esym = elfsym(e.sym);
    if (esym && esym->st_shndx == cur_text_section->sh_num
        && (ELFW(ST_BIND)(esym->st_info) == STB_LOCAL
            || (e.v && ELFW(ST_BIND)(esym->st_info) != STB_WEAK)))
        off = (int)(esym->st_value & ~1) + (int)e.v - (ind + 4);
    else {
        if (e.v)
            tcc_error("a label in another place must be without an offset");
        greloc(cur_text_section, e.sym, ind,
               link ? R_ARM_THM_PC22 : cond < 14 ? R_ARM_THM_JUMP19 : R_ARM_THM_JUMP24);
        sym_inside(e.sym);
    }
    return cond < 14 ? t2_bcc(cond, off) : t2_b(link, off);
}

static uint32_t asm_vmov(void)
{
    int d = asm_vreg_if(), m, r, r2;

    if (d < 0) { /* from s or d to core registers */
        r = asm_reg();
        asm_comma();
        if ((m = asm_vreg_if()) >= 0)
            return m < 32 ? t2_vmov_core(1, m, r) : T2_NO;
        r2 = asm_reg();
        asm_comma();
        m = asm_vreg_if();
        return m >= 32 ? t2_vmov_core2(1, m - 32, r, r2) : T2_NO;
    }
    asm_comma();
    if ((m = asm_vreg_if()) >= 0)
        return d < 32 && m < 32 ? t2_vun(T2_VMOV, d, m) : T2_NO;
    r = asm_reg();
    if (d < 32)
        return t2_vmov_core(0, d, r);
    asm_comma();
    return t2_vmov_core2(0, d - 32, r, asm_reg());
}

/******************************************************/

/* reads the operands and gives the instruction */
static uint32_t asm_insn(const struct insn *in, int s, int cond)
{
    int op = in->op, a, b, c, d, e;

    switch (in->form & 0xff) {
    case I_CONST:
        if (tok >= TOK_IDENT) /* the kind of barrier */
            if (!strcmp(get_tok_str(tok, NULL), "sy") || !strcmp(get_tok_str(tok, NULL), "ish"))
                if (op == T2(0xf3bf, 0x8f5f) || op == T2(0xf3bf, 0x8f4f)) {
                    c = get_tok_str(tok, NULL)[0] == 's' ? 0xf : 0xb;
                    next();
                    return (in->op & ~0xfu) | c;
                }
        return in->op;
    case I_IMM:
        a = asm_const();
        return (unsigned)a > 255 ? T2_NO : in->op + a;
    case I_DP:
        a = b = asm_reg();
        asm_comma();
        if ((c = asm_parse_regvar(tok)) >= 0) {
            next();
            if (tok != ',')
                return op == T2_ADD && !s && c == T2_PC ? t2_add_pc(a)
                                                        : t2_dp_reg(op, s, a, a, c, T2_LSL, 0);
            /* "rd, rm, shift" isn't valid: this is rn */
            b = c;
            asm_comma();
        }
        /* (the encoder takes these as a test or a move) */
        if (a == T2_PC || b == T2_PC)
            return T2_NO;
        return asm_op2(op, s, a, b);
    case I_MOV:
        a = asm_reg();
        asm_comma();
        if (tok != '#' && a == T2_PC && !s && op == T2_ORR)
            return t2_mov_pc(asm_reg());
        return asm_op2(op, s, a, T2_PC);
    case I_TEST:
        a = asm_reg();
        asm_comma();
        return asm_op2(op, 1, T2_PC, a);
    case I_ADDW:
        a = asm_reg();
        asm_comma();
        b = asm_reg();
        asm_comma();
        return t2_addw(op, a, b, asm_const());
    case I_MOVW:
        a = asm_reg();
        asm_comma();
        c = asm_const();
        return (unsigned)c > 0xffff ? T2_NO : t2_movw(op, a, c);
    case I_SHIFT:
        a = b = asm_reg();
        asm_comma();
        if ((c = asm_parse_regvar(tok)) >= 0) {
            next();
            if (tok != ',')
                return t2_shift_reg(op, s, a, a, c);
            b = c;
            asm_comma();
            if ((c = asm_parse_regvar(tok)) >= 0) {
                next();
                return t2_shift_reg(op, s, a, b, c);
            }
        }
        c = asm_const();
        return t2_dp_reg(T2_ORR, s, a, T2_PC, b, c ? op : T2_LSL, c);
    case I_MUL:
    case I_DIV:
        a = b = asm_reg();
        asm_comma();
        c = asm_reg();
        if (tok == ',')
            next(), b = c, c = asm_reg();
        return (in->form & 0xff) == I_MUL ? t2_mul(a, b, c) : t2_div(op, a, b, c);
    case I_MLA:
    case I_MULL:
        a = asm_reg();
        asm_comma();
        b = asm_reg();
        asm_comma();
        c = asm_reg();
        asm_comma();
        d = asm_reg();
        if ((in->form & 0xff) == I_MLA)
            return t2_mla(op, a, b, c, d);
        return t2_mull(op & 1, op >> 1, a, b, c, d);
    case I_SMM:
        a = asm_reg();
        asm_comma();
        b = asm_reg();
        asm_comma();
        c = asm_reg();
        if (op & 4)
            return t2_smmul(op & 1, a, b, c);
        asm_comma();
        return t2_smmla(op >> 1, op & 1, a, b, c, asm_reg());
    case I_EXTEND:
        a = asm_reg();
        asm_comma();
        return t2_extend(op >> 1, op & 1, a, asm_reg());
    case I_BFX:
    case I_BFI:
    case I_BFC:
        a = asm_reg();
        asm_comma();
        b = T2_PC;
        if ((in->form & 0xff) != I_BFC) {
            b = asm_reg();
            if (b == T2_PC)
                return T2_NO;
            asm_comma();
        }
        c = asm_const();
        asm_comma();
        d = asm_const();
        return (in->form & 0xff) == I_BFX ? t2_bfx(op, a, b, c, d) : t2_bfi(a, b, c, d);
    case I_CLZ:
    case I_RBIT:
        a = asm_reg();
        asm_comma();
        b = asm_reg();
        return (in->form & 0xff) == I_CLZ ? t2_clz(a, b) : t2_rbit(a, b);
    case I_MEM:
        return asm_mem(op);
    case I_MEMD:
        a = asm_reg();
        asm_comma();
        b = asm_reg();
        asm_comma();
        d = asm_address(&c);
        return t2_memd(op, a, b, d, c);
    case I_MEMM:
        a = asm_reg();
        b = tok == '!';
        if (b)
            next();
        asm_comma();
        return t2_memm(op & 1, op >> 1, b, a, asm_reg_list());
    case I_PUSH:
        c = asm_reg_list();
        if (c & (c - 1))
            return t2_memm(op, !op, 1, T2_SP, c);
        for (a = 0; c >> a != 1; a++)
            ;
        return op ? t2_mem_wb(T2_LDR, 0, a, T2_SP, 4) : t2_mem_wb(T2_STR, 1, a, T2_SP, -4);
    case I_LDREX:
    case I_LDREXB:
        a = asm_reg();
        asm_comma();
        b = asm_address(&c);
        if ((in->form & 0xff) == I_LDREX)
            return t2_ldrex(a, b, c);
        return c ? T2_NO : t2_ldrexb(op, a, b);
    case I_STREX:
    case I_STREXB:
        a = asm_reg();
        asm_comma();
        b = asm_reg();
        asm_comma();
        d = asm_address(&c);
        if ((in->form & 0xff) == I_STREX)
            return t2_strex(a, b, d, c);
        return c ? T2_NO : t2_strexb(op, a, b, d);
    case I_B:
        return asm_branch(op, cond);
    case I_BX:
        return t2_bx(op, asm_reg());
    case I_VMEM:
        a = asm_vreg_if();
        if (a < 0)
            expect("floating point register");
        asm_comma();
        b = asm_address(&c);
        return t2_vmem(op, a >> 5, a & 31, b, c);
    case I_VMEMM:
        a = asm_reg();
        b = tok == '!';
        if (b)
            next();
        asm_comma();
        c = asm_vreg_list(&d);
        return t2_vmemm(op & 1, op >> 1, b, c >> 5, a, c & 31, d);
    case I_VPUSH:
        c = asm_vreg_list(&d);
        return t2_vpush(op, c >> 5, c & 31, d);
    case I_VOP:
        a = b = asm_sreg();
        asm_comma();
        c = asm_sreg();
        if (tok == ',')
            next(), b = c, c = asm_sreg();
        return t2_vop(op, a, b, c);
    case I_VUN:
        a = asm_sreg();
        asm_comma();
        return t2_vun(op, a, asm_sreg());
    case I_VCMP:
        a = asm_sreg();
        asm_comma();
        if ((b = asm_vreg_if()) >= 0)
            return b < 32 ? t2_vun(op, a, b) : T2_NO;
        return asm_const() ? T2_NO : t2_vcmp0(op == T2_VCMPE, a);
    case I_VMOV:
        return asm_vmov();
    case I_VMRS:
        a = T2_PC;
        if (tok >= TOK_IDENT && strcasecmp(get_tok_str(tok, NULL), "apsr_nzcv"))
            a = asm_reg();
        else
            next();
        asm_comma();
        if (tok < TOK_IDENT || strcasecmp(get_tok_str(tok, NULL), "fpscr"))
            expect("fpscr");
        next();
        return a == T2_PC ? T2_VMRS : T2_REG(a) ? (T2_VMRS & ~0xf000u) | a << 12 : T2_NO;
    case I_CDP:
    case I_MCRR:
        a = asm_cop('p');
        asm_comma();
        b = asm_const();
        asm_comma();
        if ((in->form & 0xff) == I_MCRR) {
            c = asm_reg();
            asm_comma();
            d = asm_reg();
            asm_comma();
            return t2_mcrr(op & 1, op >> 1, a, b, c, d, asm_cop('c'));
        }
        c = asm_cop('c');
        asm_comma();
        d = asm_cop('c');
        asm_comma();
        e = asm_cop('c');
        asm_comma();
        return t2_cdp(a, b, c, d, e, asm_const());
    }
    return T2_NO;
}

/* Does the instruction go somewhere else? */
static int asm_jumps(const struct insn *in, uint32_t x)
{
    switch (in->form & 0xff) {
    case I_B:
    case I_BX:
        return 1;
    case I_MOV:
        return x == T2_NO ? 0 : x < 0x10000 ? (x & 0xff87) == 0x4687 : (x >> 8 & 15) == T2_PC;
    case I_MEM:
        return (in->op & T2_LDR) == T2_LDR && (x >> 12 & 15) == T2_PC;
    case I_MEMM:
        return in->op & 1 && x >> 15 & 1;
    case I_PUSH:
        return in->op && (x >> 24 == 0xf8 ? (x >> 12 & 15) == T2_PC : x >> 15 & 1);
    }
    return 0;
}

ST_FUNC void asm_opcode(TCCState *s1, int token)
{
    const struct insn *in;
    const char *name, *tail;
    char cc[3];
    int len, s = 0, cond = 14, i, c;
    uint32_t x;

    while (token == TOK_LINEFEED) {
        next();
        token = tok;
    }
    if (token == TOK_EOF)
        return;
    if (token < TOK_IDENT)
        expect("instruction");
    name = get_tok_str(token, NULL);
    tail = strchr(name, '.');
    if (!tail)
        tail = strchr(name, 0);
    len = tail - name;
    if (!strcmp(tail, ".w"))
        tail += 2;

    if (len >= 2 && len <= 5 && name[0] == 'i' && name[1] == 't'
        && strspn(name + 2, "te") == len - 2) {
        /* it<t or e...> cond */
        c = tok >= TOK_IDENT ? asm_cond(get_tok_str(tok, NULL)) : -1;
        if (c < 0)
            expect("condition");
        if (it_left)
            tcc_error("'%s' inside of an it block", name);
        next();
        it_conds = c;
        for (i = 2, x = 0; i < len; i++) {
            x = x << 1 | (name[i] == 't');
            it_conds |= (c ^ (name[i] == 'e')) << 4 * (i - 1);
        }
        emit(t2_it(c, len - 2, x));
        it_left = len - 1;
        return;
    }

    in = asm_find(name, len, tail, &s);
    if (!in && len > 2) {
        cc[0] = name[len - 2], cc[1] = name[len - 1], cc[2] = 0;
        cond = asm_cond(cc);
        if (cond >= 0)
            in = asm_find(name, len - 2, tail, &s);
    }
    if (!in)
        tcc_error("unknown instruction '%s'", name);
    if (it_left) {
        if (cond != (it_conds & 15))
            tcc_error("'%s' hasn't the condition that the it block gives it", name);
        if ((in->form & 0xff) == I_IMM && in->op == 0xbe00)
            tcc_error("'%s' can't have a condition", name);
        it_conds >>= 4;
        it_left--;
        cond = 14; /* "it" has said it */
    } else if (cond != 14 && (in->form != I_B || in->op))
        tcc_error("'%s' needs an it instruction before it", name);
    x = asm_insn(in, s, cond);
    if (x == T2_NO)
        tcc_error("'%s' has no form for these operands", name);
    if (it_left && asm_jumps(in, x)) /* (unpredictable, the manual says at IT) */
        tcc_error("'%s' has to be the last of its it block", name);
    emit(x);
}
