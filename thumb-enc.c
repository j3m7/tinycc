/*
 *  Thumb-2 instructions of the ARMv8-M main line, for the ARM generator and assembler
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

/* One function per form of instruction. It returns the instruction, the first
   halfword in the upper 16 bits, or T2_NO when the form has no encoding for
   these operands or the architecture calls it unpredictable. The caller then
   takes another form or stops; nothing here guesses. An instruction below
   0x10000 has 16 bits. Only those are made here that have no 32 bit form;
   t2_narrow(), at the end, makes the others of the 32 bit ones.

   tests/thumb-enc-test.sh compares every form with the GNU assembler. */

#define T2_NO 0u /* a 32 bit instruction starts with 0xe800 or more */
#define T2(a, b) ((uint32_t)(a) << 16 | (uint32_t)(b))

/* r0 to r12 and lr: what nearly every operand can be */
#define T2_REG(r) ((unsigned)(r) <= 12 || (r) == 14)
#define T2_SP 13
#define T2_LR 14
#define T2_PC 15

/* data processing; with rd = 15 and s = 1, AND, EOR, ADD and SUB are TST, TEQ,
   CMN and CMP; with rn = 15, ORR and ORN are MOV and MVN */
enum t2_op {
    T2_AND = 0, T2_BIC, T2_ORR, T2_ORN, T2_EOR,
    T2_ADD = 8, T2_ADC = 10, T2_SBC, T2_SUB = 13, T2_RSB
};
enum t2_shift { T2_LSL, T2_LSR, T2_ASR, T2_ROR };

/* loads and stores: size in the low two bits */
enum t2_mem {
    T2_STRB = 0, T2_STRH = 1, T2_STR = 2,
    T2_LDRB = 4, T2_LDRH = 5, T2_LDR = 6,
    T2_LDRSB = 12, T2_LDRSH = 13
};

/* 'c' as the 12 bits i:imm3:imm8 of a "modified immediate", or -1 */
static int t2_const(uint32_t c)
{
    uint32_t b = c & 0xff;
    int rot;

    if (c == b)
        return c;
    if (c == (b | b << 16))
        return 0x100 | b;
    if (c == b * 0x01010101u)
        return 0x300 | b;
    b = c >> 8 & 0xff;
    if (c == (b << 8 | b << 24))
        return 0x200 | b;
    /* 1bcdefgh rotated right by 8 to 31 */
    for (rot = 8; rot < 32; rot++) {
        b = c << rot | c >> (32 - rot);
        if (b >= 0x80 && b <= 0xff)
            return rot << 7 | (b & 0x7f);
    }
    return -1;
}

static int t2_dp_regs(int op, int s, int rd, int rn)
{
    if (rd == T2_PC) { /* a test */
        if (!s || !(op == T2_AND || op == T2_EOR || op == T2_ADD || op == T2_SUB))
            return 0;
        return T2_REG(rn) || (rn == T2_SP && (op == T2_ADD || op == T2_SUB));
    }
    if (rn == T2_PC) /* a move */
        return (op == T2_ORR || op == T2_ORN) && T2_REG(rd);
    if (rn == T2_SP)
        return (op == T2_ADD || op == T2_SUB) && (T2_REG(rd) || rd == T2_SP);
    return T2_REG(rd) && T2_REG(rn);
}

static uint32_t t2_dp_imm(int op, int s, int rd, int rn, uint32_t c)
{
    int i = t2_const(c);
    if (i < 0 || !t2_dp_regs(op, s, rd, rn))
        return T2_NO;
    return T2(0xf000 | (i >> 11) << 10 | op << 5 | s << 4 | rn,
              (i >> 8 & 7) << 12 | rd << 8 | (i & 0xff));
}

/* the second operand is rm shifted: LSL by 0 to 31, LSR and ASR by 1 to 32,
   ROR by 1 to 31 */
static uint32_t t2_dp_reg(int op, int s, int rd, int rn, int rm, int type, int n)
{
    if (n < (type != T2_LSL) || n > (type == T2_LSR || type == T2_ASR ? 32 : 31))
        return T2_NO;
    if (op == T2_ORR && rn == T2_PC && !s && type == T2_LSL && !n
        && (rd == T2_SP || rm == T2_SP)) {
        /* mov to or from sp */
        if (!T2_REG(rd == T2_SP ? rm : rd))
            return T2_NO;
    } else if (!t2_dp_regs(op, s, rd, rn) || !T2_REG(rm)
               || (rd == T2_SP && (type != T2_LSL || n > 3)))
        return T2_NO;
    n &= 31;
    return T2(0xea00 | op << 5 | s << 4 | rn,
              (n >> 2) << 12 | rd << 8 | (n & 3) << 6 | type << 4 | rm);
}

/* add or sub with any constant from 0 to 4095; never sets the flags */
static uint32_t t2_addw(int sub, int rd, int rn, uint32_t c)
{
    if (c > 4095 || !(T2_REG(rn) || rn == T2_SP)
        || !(T2_REG(rd) || (rd == T2_SP && rn == T2_SP)))
        return T2_NO;
    return T2((sub ? 0xf2a0 : 0xf200) | (c >> 11) << 10 | rn,
              (c >> 8 & 7) << 12 | rd << 8 | (c & 0xff));
}

/* the lower half of rd, clearing the upper one, or only the upper half */
static uint32_t t2_movw(int top, int rd, uint32_t c)
{
    if (c > 0xffff || !T2_REG(rd))
        return T2_NO;
    return T2((top ? 0xf2c0 : 0xf240) | (c >> 11 & 1) << 10 | c >> 12,
              (c >> 8 & 7) << 12 | rd << 8 | (c & 0xff));
}

static uint32_t t2_shift_reg(int type, int s, int rd, int rn, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rn) || !T2_REG(rm))
        return T2_NO;
    return T2(0xfa00 | type << 5 | s << 4 | rn, 0xf000 | rd << 8 | rm);
}

/* rd = rn * rm */
static uint32_t t2_mul(int rd, int rn, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rn) || !T2_REG(rm))
        return T2_NO;
    return T2(0xfb00 | rn, 0xf000 | rd << 8 | rm);
}

/* rd = ra + rn * rm, or ra - rn * rm */
static uint32_t t2_mla(int sub, int rd, int rn, int rm, int ra)
{
    if (!T2_REG(rd) || !T2_REG(rn) || !T2_REG(rm) || !T2_REG(ra))
        return T2_NO;
    return T2(0xfb00 | rn, ra << 12 | rd << 8 | (sub ? 0x10 : 0) | rm);
}

/* The upper word of (ra << 32) + rn * rm, or - rn * rm, of signed numbers, rounded or not */
static uint32_t t2_smmla(int sub, int round, int rd, int rn, int rm, int ra)
{
    if (!T2_REG(rd) || !T2_REG(rn) || !T2_REG(rm) || !T2_REG(ra))
        return T2_NO;
    return T2((sub ? 0xfb60 : 0xfb50) | rn, ra << 12 | rd << 8 | (round ? 0x10 : 0) | rm);
}

/* the upper word of rn * rm */
static uint32_t t2_smmul(int round, int rd, int rn, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rn) || !T2_REG(rm))
        return T2_NO;
    return T2(0xfb50 | rn, 0xf000 | rd << 8 | (round ? 0x10 : 0) | rm);
}

/* hi:lo = rn * rm, or hi:lo += rn * rm */
static uint32_t t2_mull(int is_unsigned, int add, int lo, int hi, int rn, int rm)
{
    if (!T2_REG(lo) || !T2_REG(hi) || !T2_REG(rn) || !T2_REG(rm) || lo == hi)
        return T2_NO;
    return T2(0xfb80 | (is_unsigned ? 0x20 : 0) | (add ? 0x40 : 0) | rn,
              lo << 12 | hi << 8 | rm);
}

static uint32_t t2_div(int is_unsigned, int rd, int rn, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rn) || !T2_REG(rm))
        return T2_NO;
    return T2((is_unsigned ? 0xfbb0 : 0xfb90) | rn, 0xf0f0 | rd << 8 | rm);
}

/* sxth, uxth, sxtb and uxtb */
static uint32_t t2_extend(int is_unsigned, int byte, int rd, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rm))
        return T2_NO;
    return T2(0xfa0f | (is_unsigned ? 0x10 : 0) | (byte ? 0x40 : 0),
              0xf080 | rd << 8 | rm);
}

/* 'width' bits of rn from bit 'lsb' on */
static uint32_t t2_bfx(int is_unsigned, int rd, int rn, int lsb, int width)
{
    if (!T2_REG(rd) || !T2_REG(rn) || lsb < 0 || width < 1 || lsb + width > 32)
        return T2_NO;
    return T2((is_unsigned ? 0xf3c0 : 0xf340) | rn,
              (lsb >> 2) << 12 | rd << 8 | (lsb & 3) << 6 | (width - 1));
}

/* the low bits of rn into rd at bit 'lsb'; rn = 15 puts zeros there */
static uint32_t t2_bfi(int rd, int rn, int lsb, int width)
{
    if (!T2_REG(rd) || !(T2_REG(rn) || rn == T2_PC)
        || lsb < 0 || width < 1 || lsb + width > 32)
        return T2_NO;
    return T2(0xf360 | rn,
              (lsb >> 2) << 12 | rd << 8 | (lsb & 3) << 6 | (lsb + width - 1));
}

static uint32_t t2_clz(int rd, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rm))
        return T2_NO;
    return T2(0xfab0 | rm, 0xf080 | rd << 8 | rm);
}

static uint32_t t2_rbit(int rd, int rm)
{
    if (!T2_REG(rd) || !T2_REG(rm))
        return T2_NO;
    return T2(0xfa90 | rm, 0xf0a0 | rd << 8 | rm);
}

static int t2_mem_reg(int op, int rt)
{
    return T2_REG(rt) || ((op & 3) == 2 && rt == T2_SP) || (op == T2_LDR && rt == T2_PC);
}

static uint32_t t2_mem_first(int op, int rn)
{
    return 0xf800 | (op & 8) << 5 | (op & 3) << 5 | (op & 4) << 2 | rn;
}

/* [rn, #off], off from -255 to 4095 */
static uint32_t t2_mem_imm(int op, int rt, int rn, int off)
{
    if (!t2_mem_reg(op, rt) || (unsigned)rn > T2_SP + 1 || off < -255 || off > 4095)
        return T2_NO;
    if (off >= 0)
        return T2(t2_mem_first(op, rn) | 0x80, rt << 12 | off);
    return T2(t2_mem_first(op, rn), rt << 12 | 0xc00 | -off);
}

/* [rn, #off]! or [rn], #off: rn is changed by off, from -255 to 255 */
static uint32_t t2_mem_wb(int op, int before, int rt, int rn, int off)
{
    if (!t2_mem_reg(op, rt) || (unsigned)rn > T2_SP + 1 || rt == rn || off < -255 || off > 255)
        return T2_NO;
    return T2(t2_mem_first(op, rn), rt << 12 | 0x900 | (before ? 0x400 : 0)
              | (off >= 0 ? 0x200 | off : -off));
}

/* [rn, rm, lsl #n], n from 0 to 3 */
static uint32_t t2_mem_idx(int op, int rt, int rn, int rm, int n)
{
    if (!t2_mem_reg(op, rt) || (unsigned)rn > T2_SP + 1 || !T2_REG(rm) || (n & ~3))
        return T2_NO;
    return T2(t2_mem_first(op, rn), rt << 12 | n << 4 | rm);
}

/* ldr rt, [pc, #off]: off counts from the instruction's address + 4, rounded
   down to a multiple of 4 */
static uint32_t t2_ldr_pc(int rt, int off)
{
    if (!t2_mem_reg(T2_LDR, rt) || off < -4095 || off > 4095)
        return T2_NO;
    return T2(off < 0 ? 0xf85f : 0xf8df, rt << 12 | (off < 0 ? -off : off));
}

/* ldrd and strd rt, rt2, [rn, #off]: multiples of 4 from -1020 to 1020 */
static uint32_t t2_memd(int load, int rt, int rt2, int rn, int off)
{
    if (!T2_REG(rt) || !T2_REG(rt2) || (load && rt == rt2) || (unsigned)rn > T2_SP + 1
        || (off & 3) || off < -1020 || off > 1020)
        return T2_NO;
    return T2(0xe940 | (load ? 0x10 : 0) | (off >= 0 ? 0x80 : 0) | rn,
              rt << 12 | rt2 << 8 | (off < 0 ? -off : off) >> 2);
}

/* ldm and stm of two registers or more; 'down' is the db form */
static uint32_t t2_memm(int load, int down, int wb, int rn, unsigned list)
{
    if ((unsigned)rn > T2_SP + 1 || (list & 1 << T2_SP) || list > 0xffff
        || !(list & (list - 1)) || (wb && (list >> rn & 1))
        || (load ? list >> T2_LR == 3 : list >> T2_PC))
        return T2_NO;
    return T2((down ? 0xe900 : 0xe880) | (wb ? 0x20 : 0) | (load ? 0x10 : 0) | rn, list);
}

/* for compare and swap */
static uint32_t t2_ldrex(int rt, int rn, int off)
{
    if (!T2_REG(rt) || (unsigned)rn > T2_SP + 1 || (off & 3) || (unsigned)off > 1020)
        return T2_NO;
    return T2(0xe850 | rn, rt << 12 | 0xf00 | off >> 2);
}

static uint32_t t2_strex(int rd, int rt, int rn, int off)
{
    if (!T2_REG(rd) || !T2_REG(rt) || (unsigned)rn > T2_SP + 1 || rd == rn || rd == rt
        || (off & 3) || (unsigned)off > 1020)
        return T2_NO;
    return T2(0xe840 | rn, rt << 12 | rd << 8 | off >> 2);
}

/* of a byte or a halfword */
static uint32_t t2_ldrexb(int half, int rt, int rn)
{
    if (!T2_REG(rt) || (unsigned)rn > T2_SP + 1)
        return T2_NO;
    return T2(0xe8d0 | rn, rt << 12 | (half ? 0xf5f : 0xf4f));
}

static uint32_t t2_strexb(int half, int rd, int rt, int rn)
{
    if (!T2_REG(rd) || !T2_REG(rt) || (unsigned)rn > T2_SP + 1 || rd == rn || rd == rt)
        return T2_NO;
    return T2(0xe8c0 | rn, rt << 12 | (half ? 0xf50 : 0xf40) | rd);
}

#define T2_DMB T2(0xf3bf, 0x8f5f)
#define T2_NOP_W T2(0xf3af, 0x8000)

/* branches: 'off' counts from the instruction's address + 4 */

/* b.w, or bl: 16 MB */
static uint32_t t2_b(int link, int off)
{
    uint32_t u = off, s = u >> 31;
    if ((off & 1) || off < -(1 << 24) || off >= 1 << 24)
        return T2_NO;
    return T2(0xf000 | s << 10 | (u >> 12 & 0x3ff),
              (link ? 0xd000 : 0x9000) | ((u >> 23 ^ s ^ 1) & 1) << 13
              | ((u >> 22 ^ s ^ 1) & 1) << 11 | (u >> 1 & 0x7ff));
}

/* b<cond>.w: 1 MB */
static uint32_t t2_bcc(int cond, int off)
{
    uint32_t u = off, s = u >> 31;
    if ((unsigned)cond > 13 || (off & 1) || off < -(1 << 20) || off >= 1 << 20)
        return T2_NO;
    return T2(0xf000 | s << 10 | cond << 6 | (u >> 12 & 0x3f),
              0x8000 | (u >> 18 & 1) << 13 | (u >> 19 & 1) << 11 | (u >> 1 & 0x7ff));
}

/* cbz rn, or cbnz, to its address + 4 + off: 16 bits, forward only ("CBNZ, CBZ"
   in the Armv8-M manual) */
static uint32_t t2_cbz(int nonzero, int rn, int off)
{
    if (rn > 7 || (off & 1) || off < 0 || off > 126)
        return T2_NO;
    return 0xb100 | nonzero << 11 | (off >> 6 & 1) << 9 | (off >> 1 & 31) << 3 | rn;
}

/* what a branch of the forms above adds to its address + 4 */
static int t2_branch_off(uint32_t x)
{
    uint32_t s = x >> 26 & 1, j1 = x >> 13 & 1, j2 = x >> 11 & 1, u;
    if (x & 0x1000)
        u = -s << 24 | (j1 ^ s ^ 1) << 23 | (j2 ^ s ^ 1) << 22 | (x >> 16 & 0x3ff) << 12;
    else
        u = -s << 20 | j2 << 19 | j1 << 18 | (x >> 16 & 0x3f) << 12;
    return u | (x & 0x7ff) << 1;
}

/* 16 bits */

static uint32_t t2_bx(int link, int rm)
{
    if (!T2_REG(rm))
        return T2_NO;
    return (link ? 0x4780 : 0x4700) | rm << 3;
}

/* add rd, pc: the instruction's address + 4 */
static uint32_t t2_add_pc(int rd)
{
    return T2_REG(rd) ? 0x4478 | (rd & 8) << 4 | (rd & 7) : T2_NO;
}

/* mov pc, rm: a jump that doesn't look at the lowest bit */
static uint32_t t2_mov_pc(int rm)
{
    return T2_REG(rm) ? 0x4687 | rm << 3 : T2_NO;
}

/* it: 'then' has a bit for each of the up to three further instructions, the
   lowest for the last one, 1 for a "then" and 0 for an "else" */
static uint32_t t2_it(int cond, int more, int then)
{
    int i, mask = 0;
    if ((unsigned)cond > 13 || (unsigned)more > 3 || (then & ~((1 << more) - 1)))
        return T2_NO;
    for (i = more; i-- > 0; )
        mask = mask << 1 | (((then >> i) ^ cond ^ 1) & 1);
    return 0xbf00 | cond << 4 | (mask << 1 | 1) << (3 - more);
}

static uint32_t t2_svc(unsigned n)
{
    return n > 255 ? T2_NO : 0xdf00 | n;
}

#define T2_NOP 0xbf00

/* floating point: s0 to s31, d0 to d15. The Cortex-M33 calculates with single
   precision only; it loads, stores and moves both. */

#define T2_VD(r) ((r) & 1) << 6    /* a single register as destination: */
#define T2_VD2(r) ((r) >> 1) << 12 /* the first and the second halfword */

static uint32_t t2_vmem(int load, int dbl, int r, int rn, int off)
{
    if ((unsigned)r > (dbl ? 15 : 31) || (unsigned)rn > T2_SP + 1
        || (off & 3) || off < -1020 || off > 1020)
        return T2_NO;
    return T2(0xed00 | (load ? 0x10 : 0) | (off >= 0 ? 0x80 : 0) | (dbl ? 0 : T2_VD(r)) | rn,
              (dbl ? r << 12 | 0xb00 : T2_VD2(r) | 0xa00) | (off < 0 ? -off : off) >> 2);
}

/* vldm and vstm of n registers from r on; 'down' is the db form, which needs
   the write back */
static uint32_t t2_vmemm(int load, int down, int wb, int dbl, int rn, int r, int n)
{
    if (r < 0 || n < 1 || n > (dbl ? 16 : 32) || r + n > (dbl ? 16 : 32)
        || (unsigned)rn > T2_SP || (down && !wb))
        return T2_NO;
    return T2((down ? 0xed00 : 0xec80) | (wb ? 0x20 : 0) | (load ? 0x10 : 0)
              | (dbl ? 0 : T2_VD(r)) | rn,
              dbl ? r << 12 | 0xb00 | n << 1 : T2_VD2(r) | 0xa00 | n);
}

static uint32_t t2_vpush(int pop, int dbl, int r, int n)
{
    return t2_vmemm(pop, !pop, 1, dbl, T2_SP, r, n);
}

enum t2_vop { T2_VADD, T2_VSUB, T2_VMUL, T2_VNMUL, T2_VDIV };
static uint32_t t2_vop(int op, int rd, int rn, int rm)
{
    if ((unsigned)rd > 31 || (unsigned)rn > 31 || (unsigned)rm > 31)
        return T2_NO;
    return T2((op == T2_VDIV ? 0xee80 : op >= T2_VMUL ? 0xee20 : 0xee30) | T2_VD(rd) | rn >> 1,
              T2_VD2(rd) | 0xa00 | (op == T2_VSUB || op == T2_VNMUL ? 0x40 : 0)
              | (rn & 1) << 7 | (rm & 1) << 5 | rm >> 1);
}

enum t2_vun {
    T2_VMOV = 0x04, T2_VABS = 0x0c, T2_VNEG = 0x14, T2_VSQRT = 0x1c, T2_VCMP = 0x44, T2_VCMPE = 0x4c,
    T2_VCVT_F_U = 0x84, T2_VCVT_F_S = 0x8c, T2_VCVT_U_F = 0xcc, T2_VCVT_S_F = 0xdc
};
static uint32_t t2_vun(int op, int rd, int rm)
{
    if ((unsigned)rd > 31 || (unsigned)rm > 31)
        return T2_NO;
    return T2(0xeeb0 | op >> 4 | T2_VD(rd),
              T2_VD2(rd) | 0xa00 | (op & 15) << 4 | (rm & 1) << 5 | rm >> 1);
}

/* vcmp or vcmpe with zero */
static uint32_t t2_vcmp0(int e, int rd)
{
    if ((unsigned)rd > 31)
        return T2_NO;
    return T2(0xeeb5 | T2_VD(rd), T2_VD2(rd) | (e ? 0xac0 : 0xa40));
}

#define T2_VMRS T2(0xeef1, 0xfa10) /* the flags of a vcmp to the processor's */

/* between r and s, or between r:r2 and d */
static uint32_t t2_vmov_core(int to_core, int s, int r)
{
    if ((unsigned)s > 31 || !T2_REG(r))
        return T2_NO;
    return T2((to_core ? 0xee10 : 0xee00) | s >> 1, r << 12 | 0xa10 | (s & 1) << 7);
}

static uint32_t t2_vmov_core2(int to_core, int d, int r, int r2)
{
    if ((unsigned)d > 15 || !T2_REG(r) || !T2_REG(r2) || (to_core && r == r2))
        return T2_NO;
    return T2((to_core ? 0xec50 : 0xec40) | r2, r << 12 | 0xb10 | d);
}

/* Coprocessors 0 to 7, which Armv8-M leaves to the chip's maker; 8 to 15 are
   the architecture's own (10 and 11 the floating point unit). */
static uint32_t t2_cdp(int cp, int op, int crd, int crn, int crm, int op2)
{
    if ((unsigned)cp > 7 || (unsigned)op > 15 || (unsigned)op2 > 7
        || (unsigned)crd > 15 || (unsigned)crn > 15 || (unsigned)crm > 15)
        return T2_NO;
    return T2(0xee00 | op << 4 | crn, crd << 12 | cp << 8 | op2 << 5 | crm);
}

/* two core registers to a coprocessor or from it; "2": mrrc2 */
static uint32_t t2_mcrr(int to_core, int two, int cp, int op, int r, int r2, int crm)
{
    if ((unsigned)cp > 7 || (unsigned)op > 15 || (unsigned)crm > 15
        || !T2_REG(r) || !T2_REG(r2) || (to_core && r == r2))
        return T2_NO;
    return T2((two ? 0xfc40 : 0xec40) | (to_core ? 0x10 : 0) | r2, r << 12 | cp << 8 | op << 4 | crm);
}

/* the value of a "modified immediate" i:imm3:imm8 */
static uint32_t t2_const_value(uint32_t x)
{
    uint32_t b = x & 0xff;
    switch (x >> 8 & 15) {
    case 0: return b;
    case 1: return b | b << 16;
    case 2: return b << 8 | b << 24;
    case 3: return b * 0x01010101u;
    }
    b = (x & 0x7f) | 0x80;
    return b >> (x >> 7 & 31) | b << (32 - (x >> 7 & 31));
}

/* the 16 bit number of a data processing instruction on two low registers */
static int t2_dp16(int op)
{
    switch (op) {
    case T2_AND: return 0;
    case T2_EOR: return 1;
    case T2_ADC: return 5;
    case T2_SBC: return 6;
    case T2_ORR: return 12;
    case T2_BIC: return 14;
    }
    return -1;
}

/* The 16 bit instruction that does the same as the 32 bit one x, or x. Most of
   the short ones set the flags, but not in an it block: 'it' says that this is
   in one, and 'flags' that nobody wants the flags. */
static uint32_t t2_narrow(uint32_t x, int it, int flags)
{
    uint32_t a = x >> 16, b = x & 0xffff, c;
    int rn = a & 15, rt = b >> 12, rd = b >> 8 & 15, rm = b & 15;
    int s = a >> 4 & 1, op = a >> 5 & 15, n;
    /* may an instruction that sets the flags outside of an it block stand here? */
    int can = it ? !s : s || flags;
#define LOW(r) ((r) < 8)

    switch (a & 0xfff0) {
    case 0xf8d0: case 0xf8c0: /* ldr, str rt, [rn, #c] */
        c = b & 0xfff;
        n = (a >> 4 & 1) << 11;
        if (c & 3 || !LOW(rt))
            return x;
        if (rn == T2_SP)
            return c > 1020 ? x : 0x9000 | n | rt << 8 | c >> 2;
        return c > 124 || !LOW(rn) ? x : 0x6000 | n | c << 4 | rn << 3 | rt;
    case 0xf8b0: case 0xf8a0: /* ldrh, strh */
        c = b & 0xfff;
        n = (a >> 4 & 1) << 11;
        return c & 1 || c > 62 || !LOW(rt) || !LOW(rn) ? x : 0x8000 | n | c << 5 | rn << 3 | rt;
    case 0xf890: case 0xf880: /* ldrb, strb */
        c = b & 0xfff;
        n = (a >> 4 & 1) << 11;
        return c > 31 || !LOW(rt) || !LOW(rn) ? x : 0x7000 | n | c << 6 | rn << 3 | rt;
    case 0xf840: /* str rt, [sp, #-4]! */
        return rn == T2_SP && LOW(rt) && (b & 0xfff) == 0xd04 ? 0xb400 | 1 << rt : x;
    case 0xf850: /* ldr rt, [sp], #4 */
        return rn == T2_SP && LOW(rt) && (b & 0xfff) == 0xb04 ? 0xbc00 | 1 << rt : x;
    case 0xfb00: /* mul rt=15, rd, rn, rm */
        if (b >> 4 != (0xf00 | rd << 4) || !LOW(rd) || !LOW(rn) || !LOW(rm) || !can)
            return x;
        return rd == rm ? 0x4340 | rn << 3 | rd : rd == rn ? 0x4340 | rm << 3 | rd : x;
    }
    if (a == 0xe92d && !(b & 0xbf00))
        return 0xb400 | (b >> T2_LR & 1) << 8 | (b & 0xff);
    if (a == 0xe8bd && !(b & 0x7f00))
        return 0xbc00 | (b >> T2_PC) << 8 | (b & 0xff);
    if ((b & 0xf0f0) == 0xf080 && LOW(rd) && LOW(rm))
        switch (a) {
        case 0xfa0f: return 0xb200 | rm << 3 | rd; /* sxth */
        case 0xfa4f: return 0xb240 | rm << 3 | rd;
        case 0xfa1f: return 0xb280 | rm << 3 | rd;
        case 0xfa5f: return 0xb2c0 | rm << 3 | rd;
        }

    if ((a & 0xfa00) == 0xf000 && !(b & 0x8000)) { /* with a constant */
        c = t2_const_value((a >> 10 & 1) << 11 | (b >> 12 & 7) << 8 | (b & 0xff));
        if (op == T2_SUB && rd == T2_PC) /* cmp */
            return LOW(rn) && c < 256 ? 0x2800 | rn << 8 | c : x;
        if (op == T2_ORR && rn == T2_PC && !(s && c & 0x80000000)) /* mov */
            return LOW(rd) && c < 256 && can ? 0x2000 | rd << 8 | c : x;
        if (op == T2_RSB && !c && LOW(rd) && LOW(rn) && can)
            return 0x4240 | rn << 3 | rd;
        if (op != T2_ADD && op != T2_SUB)
            return x;
        n = op == T2_SUB;
        if (rn == T2_SP && !s && !(c & 3)) {
            if (rd == T2_SP && c <= 508)
                return 0xb000 | n << 7 | c >> 2;
            if (LOW(rd) && c <= 1020 && !n)
                return 0xa800 | rd << 8 | c >> 2;
        }
        if (LOW(rd) && LOW(rn) && can) {
            if (c < 8)
                return 0x1c00 | n << 9 | c << 6 | rn << 3 | rd;
            if (rd == rn && c < 256)
                return 0x3000 | n << 11 | rd << 8 | c;
        }
        return x;
    }

    if ((a & 0xfe00) == 0xea00 && !(b & 0x8000)) { /* with a register */
        int type = b >> 4 & 3;
        n = (b >> 12 & 7) << 2 | (b >> 6 & 3);
        if (op == T2_ORR && rn == T2_PC) { /* mov, or a shift */
            if (type == T2_LSL && !n) {
                if (!s && rd != T2_PC && rm != T2_PC)
                    return 0x4600 | (rd & 8) << 4 | rm << 3 | (rd & 7);
                return x;
            }
            if (type == T2_ROR || !LOW(rd) || !LOW(rm) || !can)
                return x;
            return type << 11 | n << 6 | rm << 3 | rd;
        }
        if (type || n)
            return x;
        if (op == T2_ORN && rn == T2_PC)
            return LOW(rd) && LOW(rm) && can ? 0x43c0 | rm << 3 | rd : x;
        if (op == T2_SUB && rd == T2_PC) {
            if (LOW(rn) && LOW(rm))
                return 0x4280 | rm << 3 | rn;
            return rm == T2_PC || rm == T2_SP || rn == T2_SP ? x : 0x4500 | (rn & 8) << 4 | rm << 3 | (rn & 7);
        }
        if (op == T2_AND && rd == T2_PC)
            return LOW(rn) && LOW(rm) ? 0x4200 | rm << 3 | rn : x;
        if (op == T2_ADD || op == T2_SUB) {
            if (LOW(rd) && LOW(rn) && LOW(rm) && can)
                return 0x1800 | (op == T2_SUB) << 9 | rm << 6 | rn << 3 | rd;
            if (op == T2_ADD && !s && rd != T2_PC && rd != T2_SP && rn != T2_SP && rm != T2_SP) {
                if (rd == rn)
                    return 0x4400 | (rd & 8) << 4 | rm << 3 | (rd & 7);
                if (rd == rm)
                    return 0x4400 | (rd & 8) << 4 | rn << 3 | (rd & 7);
            }
            return x;
        }
        if (t2_dp16(op) < 0 || !LOW(rd) || !LOW(rn) || !LOW(rm) || !can)
            return x;
        if (rd == rn)
            return 0x4000 | t2_dp16(op) << 6 | rm << 3 | rd;
        if (rd == rm && op != T2_BIC && op != T2_SBC)
            return 0x4000 | t2_dp16(op) << 6 | rn << 3 | rd;
        return x;
    }
    if ((a & 0xff80) == 0xfa00 && (b & 0xf0f0) == 0xf000) { /* a shift by a register */
        int type = a >> 5 & 3;
        static const unsigned char no[] = { 2, 3, 4, 7 };
        return rd == rn && LOW(rd) && LOW(rm) && can ? 0x4000 | no[type] << 6 | rm << 3 | rd : x;
    }
    return x;
#undef LOW
}
