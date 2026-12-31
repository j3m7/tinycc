/* thumb-enc-test.c: every form of ../thumb-enc.c, once as text for the GNU
   assembler and once as our bytes. See thumb-enc-test.sh.

   thumb-enc-test s code.s code.bin    what we encode, both ways
   thumb-enc-test no refused.s         what we refuse: the assembler must, too
   thumb-enc-test self                 constants and branches by themselves */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../thumb-enc.c"

static FILE *text, *code;
static int refused;     /* write what has no encoding, not what has one */
static unsigned long count;

static const char *const reg[] = {"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
                                  "r8", "r9", "r10", "r11", "r12", "sp", "lr", "pc"};
static const char *const cond[] = {"eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc",
                                   "hi", "ls", "ge", "lt", "gt", "le"};

static void form(uint32_t x, const char *fmt, ...)
{
    va_list ap;
    if ((x == T2_NO) != refused)
        return;
    count++;
    va_start(ap, fmt);
    vfprintf(text, fmt, ap);
    va_end(ap);
    putc('\n', text);
    if (refused)
        return;
    if (x >= 0x10000) {
        putc(x >> 16 & 0xff, code);
        putc(x >> 24, code);
    }
    putc(x & 0xff, code);
    putc(x >> 8 & 0xff, code);
}

/* every register with every other one, and constants with a few registers */
static const uint32_t some[] = {0, 1, 255, 256, 257, 0x3fc, 0x101, 0xff00ff, 0xff00ff00, 0xabababab, 0x7f800000,
                                0x80000000, 0xff000000, 0x1fe0, 0x1ff, 0xffffffff, 0xfffffffe, 0x12345678};
#define N(a) (int)(sizeof(a) / sizeof *(a))

static void data_processing(void)
{
    static const struct { int op; const char *name, *test; } ops[] = {
        {T2_AND, "and", "tst"}, {T2_BIC, "bic"}, {T2_ORR, "orr"}, {T2_ORN, "orn"}, {T2_EOR, "eor", "teq"},
        {T2_ADD, "add", "cmn"}, {T2_ADC, "adc"}, {T2_SBC, "sbc"}, {T2_SUB, "sub", "cmp"}, {T2_RSB, "rsb"}};
    static const char *const types[] = {"lsl", "lsr", "asr", "ror"};
    int o, s, d, n, m, t, k, i;

    for (o = 0; o < N(ops); o++)
        for (s = 0; s < 2; s++)
            for (d = 0; d < 15; d++)
                for (n = 0; n < 15; n++) {
                    const char *w = s ? "s.w" : ".w";
                    if (ops[o].op == T2_ORN)
                        w = s ? "s" : "";
                    for (k = 0; k < N(some); k++)
                        if (!refused || t2_const(some[k]) < 0) {
                            /* add and sub without .w may take the 12 bit form */
                            form(t2_dp_imm(ops[o].op, s, d, n, some[k]), "%s%s %s, %s, #%u",
                                 ops[o].name, w, reg[d], reg[n], some[k]);
                        }
                    for (m = 0; m < 15; m++) {
                        form(t2_dp_reg(ops[o].op, s, d, n, m, T2_LSL, 0), "%s%s %s, %s, %s",
                             ops[o].name, w, reg[d], reg[n], reg[m]);
                        form(t2_dp_reg(ops[o].op, s, d, n, m, T2_ROR, 7), "%s%s %s, %s, %s, ror #7",
                             ops[o].name, w, reg[d], reg[n], reg[m]);
                    }
                }
    /* every constant, every shift */
    for (o = 0; o < N(ops); o++)
        for (i = 0; i < 4096; i++) {
            uint32_t b = i & 0xff, c;
            c = i < 0x100 ? b : i < 0x200 ? b | b << 16 : i < 0x300 ? b << 8 | b << 24 : i < 0x400 ? b * 0x01010101u
                : (0x80u | (i & 0x7f)) >> (i >> 7) | (0x80u | (i & 0x7f)) << (32 - (i >> 7));
            form(t2_dp_imm(ops[o].op, 1, 5, 10, c), ops[o].op == T2_ORN ? "%ss r5, r10, #%u" : "%ss.w r5, r10, #%u",
                 ops[o].name, c);
            if (o == 0) {
                form(t2_dp_imm(T2_ORR, 0, 9, T2_PC, c), "mov.w r9, #%u", c);
                form(t2_dp_imm(T2_ORN, 0, 9, T2_PC, c), "mvn.w r9, #%u", c);
                form(t2_dp_imm(T2_SUB, 1, T2_PC, 9, c), "cmp.w r9, #%u", c);
                form(t2_dp_imm(T2_ADD, 1, T2_PC, 9, c), "cmn.w r9, #%u", c);
            }
        }
    for (o = 0; o < N(ops); o++)
        for (t = 0; t < 4; t++)
            for (i = 0; i <= 33; i++)
                if (i || t == T2_LSL)
                    form(t2_dp_reg(ops[o].op, 0, 3, 11, 6, t, i),
                         ops[o].op == T2_ORN ? "%s r3, r11, r6, %s #%d" : "%s.w r3, r11, r6, %s #%d",
                         ops[o].name, types[t], i);
    for (t = 0; t < 4; t++)
        for (s = 0; s < 2; s++)
            for (d = 0; d < 15; d++)
                for (m = 0; m < 15; m++) {
                    for (i = 1; i <= 33; i++)
                        if (d < 2 || m < 2 || i == 9)
                            form(t2_dp_reg(T2_ORR, s, d, T2_PC, m, t, i), "%s%s.w %s, %s, #%d",
                                 types[t], s ? "s" : "", reg[d], reg[m], i);
                    if (t == T2_LSL) {
                        form(t2_dp_reg(T2_ORR, s, d, T2_PC, m, t, 0), "mov%s.w %s, %s", s ? "s" : "", reg[d], reg[m]);
                        form(t2_dp_reg(T2_ORN, s, d, T2_PC, m, t, 0), "mvn%s.w %s, %s", s ? "s" : "", reg[d], reg[m]);
                    }
                    for (n = 0; n < 15; n++)
                        form(t2_shift_reg(t, s, d, n, m), "%s%s.w %s, %s, %s", types[t], s ? "s" : "",
                             reg[d], reg[n], reg[m]);
                }
    /* the tests */
    for (o = 0; o < N(ops); o++)
        if (ops[o].test)
            for (n = 0; n < 15; n++) {
                for (k = 0; k < N(some); k++)
                    form(t2_dp_imm(ops[o].op, 1, T2_PC, n, some[k]), "%s.w %s, #%u", ops[o].test, reg[n], some[k]);
                for (m = 0; m < 15; m++)
                    for (i = 0; i < 32; i += 31)
                        form(t2_dp_reg(ops[o].op, 1, T2_PC, n, m, T2_LSL, i), "%s.w %s, %s, lsl #%d",
                             ops[o].test, reg[n], reg[m], i);
            }
    /* sp with the shifts that it allows */
    for (d = 0; d < 15; d++)
        for (i = 0; i < 32; i++)
            for (s = 0; s < 2; s++) {
                form(t2_dp_reg(T2_ADD, s, d, T2_SP, 4, T2_LSL, i), "add%s.w %s, sp, r4, lsl #%d", s ? "s" : "", reg[d], i);
                form(t2_dp_reg(T2_SUB, s, d, T2_SP, 4, T2_LSL, i), "sub%s.w %s, sp, r4, lsl #%d", s ? "s" : "", reg[d], i);
            }
    for (d = 0; d < 15; d++)
        for (n = 0; n < 15; n++)
            for (i = 0; i <= 4096; i += d == 7 || n == 13 ? 1 : 585) {
                form(t2_addw(0, d, n, i), "addw %s, %s, #%d", reg[d], reg[n], i);
                form(t2_addw(1, d, n, i), "subw %s, %s, #%d", reg[d], reg[n], i);
            }
    for (d = 0; d < 15; d++)
        for (i = 0; i <= 0x10000; i += d == 8 ? 1 : 0x111) {
            form(t2_movw(0, d, i), "movw %s, #%d", reg[d], i);
            form(t2_movw(1, d, i), "movt %s, #%d", reg[d], i);
        }
}

static void multiply_and_bits(void)
{
    int d, n, m, a, i, u, w;

    for (d = 0; d < 15; d++)
        for (n = 0; n < 15; n++) {
            for (m = 0; m < 15; m++) {
                form(t2_mul(d, n, m), "mul.w %s, %s, %s", reg[d], reg[n], reg[m]);
                form(t2_div(0, d, n, m), "sdiv %s, %s, %s", reg[d], reg[n], reg[m]);
                form(t2_div(1, d, n, m), "udiv %s, %s, %s", reg[d], reg[n], reg[m]);
                for (u = 0; u < 2; u++)
                    form(t2_smmul(u, d, n, m), "smmul%s %s, %s, %s", u ? "r" : "", reg[d], reg[n], reg[m]);
                for (a = 0; a < 15; a++) {
                    form(t2_mla(0, d, n, m, a), "mla %s, %s, %s, %s", reg[d], reg[n], reg[m], reg[a]);
                    form(t2_mla(1, d, n, m, a), "mls %s, %s, %s, %s", reg[d], reg[n], reg[m], reg[a]);
                    for (u = 0; u < 4; u++)
                        form(t2_smmla(u >> 1, u & 1, d, n, m, a), "smml%c%s %s, %s, %s, %s", "as"[u >> 1], u & 1 ? "r" : "", reg[d], reg[n], reg[m], reg[a]);
                    for (u = 0; u < 2; u++) {
                        form(t2_mull(u, 0, d, n, m, a), "%cmull %s, %s, %s, %s", "su"[u], reg[d], reg[n], reg[m], reg[a]);
                        form(t2_mull(u, 1, d, n, m, a), "%cmlal %s, %s, %s, %s", "su"[u], reg[d], reg[n], reg[m], reg[a]);
                    }
                }
            }
            for (u = 0; u < 2; u++) {
                form(t2_extend(u, 0, d, n), "%cxth.w %s, %s", "su"[u], reg[d], reg[n]);
                form(t2_extend(u, 1, d, n), "%cxtb.w %s, %s", "su"[u], reg[d], reg[n]);
            }
            form(t2_clz(d, n), "clz %s, %s", reg[d], reg[n]);
            form(t2_rbit(d, n), "rbit %s, %s", reg[d], reg[n]);
            for (i = 0; i < 32; i++)
                for (w = 1; w <= 33; w++)
                    if ((d == 3 && n == 9) || (i == 5 && w == 11)) {
                        form(t2_bfx(0, d, n, i, w), "sbfx %s, %s, #%d, #%d", reg[d], reg[n], i, w);
                        form(t2_bfx(1, d, n, i, w), "ubfx %s, %s, #%d, #%d", reg[d], reg[n], i, w);
                        form(t2_bfi(d, n, i, w), "bfi %s, %s, #%d, #%d", reg[d], reg[n], i, w);
                        form(t2_bfi(d, T2_PC, i, w), "bfc %s, #%d, #%d", reg[d], i, w);
                    }
        }
}

static void memory(void)
{
    static const struct { int op; const char *name; } ops[] = {
        {T2_STRB, "strb"}, {T2_STRH, "strh"}, {T2_STR, "str"}, {T2_LDRB, "ldrb"}, {T2_LDRH, "ldrh"}, {T2_LDR, "ldr"},
        {T2_LDRSB, "ldrsb"}, {T2_LDRSH, "ldrsh"}};
    int o, t, n, m, i, w, d;
    unsigned list;

    for (o = 0; o < N(ops); o++)
        for (t = 0; t < 16; t++)
            for (n = 0; n < 15; n++) {
                int all = (t == 4 && n == 10) || (t == 0 && n == 13);
                for (i = -256; i <= 4096; i += all ? 1 : 170)
                    form(t2_mem_imm(ops[o].op, t, n, i), "%s.w %s, [%s, #%d]", ops[o].name, reg[t], reg[n], i);
                for (i = -256; i <= 256; i += all ? 1 : 64) {
                    form(t2_mem_wb(ops[o].op, 1, t, n, i), "%s %s, [%s, #%d]!", ops[o].name, reg[t], reg[n], i);
                    form(t2_mem_wb(ops[o].op, 0, t, n, i), "%s %s, [%s], #%d", ops[o].name, reg[t], reg[n], i);
                }
                for (m = 0; m < 15; m++)
                    for (i = 0; i <= 4; i++)
                        form(t2_mem_idx(ops[o].op, t, n, m, i), "%s.w %s, [%s, %s, lsl #%d]", ops[o].name,
                             reg[t], reg[n], reg[m], i);
            }
    for (t = 0; t < 16; t++)
        for (i = -4096; i <= 4096; i += t == 6 ? 1 : 64)
            form(t2_ldr_pc(t, i), "ldr.w %s, [pc, #%d]", reg[t], i);
    for (t = 0; t < 15; t++)
        for (d = 0; d < 15; d++)
            for (n = 0; n < 15; n++)
                for (i = -1024; i <= 1024; i += t == 2 && d == 3 && n == 7 ? 1 : 256) {
                    form(t2_memd(1, t, d, n, i), "ldrd %s, %s, [%s, #%d]", reg[t], reg[d], reg[n], i);
                    form(t2_memd(0, t, d, n, i), "strd %s, %s, [%s, #%d]", reg[t], reg[d], reg[n], i);
                }
    for (list = 1; list < 0x10000; list++)
        for (o = 0; o < 4; o++)
            for (w = 0; w < 2; w++)
                for (n = 0; n < 15; n++) {
                    /* every list with sp!, and some with the others */
                    char regs[80] = "";
                    if (refused || (n == 13 && w) ? 0 : list % 61 != (unsigned)n)
                        continue;
                    if (refused && (list % 509 || !(list & (list - 1))))
                        continue; /* of one register the assembler makes ldr and str */
                    for (i = 0; i < 16; i++)
                        if (list >> i & 1)
                            sprintf(regs + strlen(regs), "%s%s", *regs ? "," : "", reg[i]);
                    form(t2_memm(o & 1, o >> 1, w, n, list), "%s%s.w %s%s, {%s}", o & 1 ? "ldm" : "stm",
                         o >> 1 ? "db" : "ia", reg[n], w ? "!" : "", regs);
                }
    for (t = 0; t < 15; t++)
        for (n = 0; n < 15; n++)
            for (i = 0; i <= 1024; i += t == 1 && n == 2 ? 1 : 256) {
                form(t2_ldrex(t, n, i), "ldrex %s, [%s, #%d]", reg[t], reg[n], i);
                for (d = 0; d < 15; d++)
                    form(t2_strex(d, t, n, i), "strex %s, %s, [%s, #%d]", reg[d], reg[t], reg[n], i);
            }
}

static void branches(void)
{
    int c, i, m, k;

    for (i = -(1 << 24) - 2; i <= 1 << 24; i += 32766) {
        form(t2_b(0, i), "b.w .%+d", i + 4);
        form(t2_b(1, i), "bl .%+d", i + 4);
    }
    for (i = 2; i < 1 << 24; i <<= 1)
        for (k = -2; k <= 2; k += 2) {
            form(t2_b(1, i + k), "bl .%+d", i + k + 4);
            form(t2_b(1, k - i), "bl .%+d", k - i + 4);
            form(t2_b(0, k - i), "b.w .%+d", k - i + 4);
        }
    for (c = 0; c < 14; c++) {
        for (i = -(1 << 20) - 2; i <= 1 << 20; i += c == 3 ? 254 : 65534)
            form(t2_bcc(c, i), "b%s.w .%+d", cond[c], i + 4);
        for (m = 0; m < 4; m++)
            for (k = 0; k < 1 << m; k++) {
                char more[4] = "";
                for (i = m; i-- > 0; )
                    more[m - 1 - i] = k >> i & 1 ? 't' : 'e';
                more[m] = 0;
                form(t2_it(c, m, k), "it%s %s", more, cond[c]);
                for (i = 0; i <= m; i++) {
                    int yes = !i || (k >> (m - i) & 1);
                    if (!refused)
                        form(T2_NOP, "nop%s.n", cond[yes ? c : c ^ 1]);
                }
            }
    }
    for (m = 0; m < 13; m++)
        for (i = -4; i <= 132; i++) {
            form(t2_cbz(0, m, i), "cbz %s, .%+d", reg[m], i + 4);
            form(t2_cbz(1, m, i), "cbnz %s, .%+d", reg[m], i + 4);
        }
    for (m = 0; m < 15; m++) {
        if (refused && m == T2_SP)
            continue; /* the assembler takes sp; the architecture advises against it */
        form(t2_bx(0, m), "bx %s", reg[m]);
        form(t2_bx(1, m), "blx %s", reg[m]);
        form(t2_add_pc(m), "add %s, pc", reg[m]);
        form(t2_mov_pc(m), "mov pc, %s", reg[m]);
    }
    for (i = 0; i <= 256; i++)
        form(t2_svc(i), "svc #%d", i);
    if (!refused) {
        form(T2_NOP, "nop.n");
        form(T2_NOP_W, "nop.w");
        form(T2_DMB, "dmb sy");
    }
}

static void floats(void)
{
    static const struct { int op; const char *name; } un[] = {
        {T2_VMOV, "vmov.f32"}, {T2_VABS, "vabs.f32"}, {T2_VNEG, "vneg.f32"}, {T2_VSQRT, "vsqrt.f32"},
        {T2_VCMP, "vcmp.f32"}, {T2_VCMPE, "vcmpe.f32"}, {T2_VCVT_F_U, "vcvt.f32.u32"}, {T2_VCVT_F_S, "vcvt.f32.s32"},
        {T2_VCVT_U_F, "vcvt.u32.f32"}, {T2_VCVT_S_F, "vcvt.s32.f32"}};
    static const char *const op[] = {"vadd.f32", "vsub.f32", "vmul.f32", "vnmul.f32", "vdiv.f32"};
    int o, d, n, m, i, dbl;

    for (d = 0; d <= 32; d++)
        for (n = 0; n <= 32; n++) {
            for (o = 0; o < N(un); o++)
                form(t2_vun(un[o].op, d, n), "%s s%d, s%d", un[o].name, d, n);
            for (o = 0; o < N(op); o++)
                for (m = 0; m <= 32; m++)
                    form(t2_vop(o, d, n, m), "%s s%d, s%d, s%d", op[o], d, n, m);
        }
    for (d = 0; d <= 32; d++) {
        form(t2_vcmp0(0, d), "vcmp.f32 s%d, #0.0", d);
        form(t2_vcmp0(1, d), "vcmpe.f32 s%d, #0.0", d);
        for (n = 0; n < 15; n++) {
            form(t2_vmov_core(0, d, n), "vmov s%d, %s", d, reg[n]);
            form(t2_vmov_core(1, d, n), "vmov %s, s%d", reg[n], d);
            for (m = 0; m < 15; m++)
                if (d < 16) {
                    form(t2_vmov_core2(0, d, n, m), "vmov d%d, %s, %s", d, reg[n], reg[m]);
                    form(t2_vmov_core2(1, d, n, m), "vmov %s, %s, d%d", reg[n], reg[m], d);
                }
        }
        for (dbl = 0; dbl < 2; dbl++) {
            if (dbl && d > 15)
                continue;
            for (n = 0; n < 15; n++)
                for (i = -1024; i <= 1024; i += d == 9 && n == 11 ? 1 : 128) {
                    form(t2_vmem(1, dbl, d, n, i), "vldr %c%d, [%s, #%d]", "sd"[dbl], d, reg[n], i);
                    form(t2_vmem(0, dbl, d, n, i), "vstr %c%d, [%s, #%d]", "sd"[dbl], d, reg[n], i);
                }
            for (n = 1; d + n <= (dbl ? 16 : 32); n++) {
                char last[8] = "";
                if (n > 1)
                    sprintf(last, "-%c%d", "sd"[dbl], d + n - 1);
                form(t2_vpush(0, dbl, d, n), "vpush {%c%d%s}", "sd"[dbl], d, last);
                form(t2_vpush(1, dbl, d, n), "vpop {%c%d%s}", "sd"[dbl], d, last);
            }
        }
    }
    if (!refused)
        form(T2_VMRS, "vmrs APSR_nzcv, fpscr");
}

static void coprocessors(void)
{
    static const char *const two[] = {"mcrr", "mrrc", "", "mrrc2"};
    int cp, op, r, r2, c, i;
    for (cp = 0; cp < 8; cp++)
        for (op = 0; op <= 16; op++) {
            for (r = 0; r < 15; r++)
                for (r2 = 0; r2 < 15; r2++)
                    for (i = 0; i < 4; i++)
                        if (i != 2)
                            form(t2_mcrr(i & 1, i >> 1, cp, op, r, r2, (r * 7 + r2 + op) % 16), "%s p%d, #%d, %s, %s, c%d",
                                 two[i], cp, op, reg[r], reg[r2], (r * 7 + r2 + op) % 16);
            for (c = 0; c < 16; c++)
                for (i = 0; i <= 8; i++)
                    form(t2_cdp(cp, op, c, c * 5 % 16, (c * 3 + i) % 16, i), "cdp p%d, #%d, c%d, c%d, c%d, #%d",
                         cp, op, c, c * 5 % 16, (c * 3 + i) % 16, i);
        }
}

/* what the assembler can't be asked in reasonable time */
static int self(void)
{
    uint32_t c, seen = 0;
    int i, bad = 0;

    /* each constant that has an encoding decodes to itself */
    c = 0;
    do {
        i = t2_const(c);
        if (i >= 0) {
            uint32_t b = i & 0xff, v;
            v = i < 0x100 ? b : i < 0x200 ? b | b << 16 : i < 0x300 ? b << 8 | b << 24 : i < 0x400 ? b * 0x01010101u
                : (0x80u | (i & 0x7f)) >> (i >> 7) | (0x80u | (i & 0x7f)) << (32 - (i >> 7));
            seen++;
            if (v != c)
                bad++, printf("constant %#x is %#x\n", c, v);
        }
    } while (++c);
    /* 256, three times 255 (0 is among the first), 24 rotations of 128 */
    if (seen != 256 + 3 * 255 + 24 * 128)
        bad++, printf("%u constants\n", seen);
    for (i = -(1 << 24); i < 1 << 24; i += 2) {
        if (t2_branch_off(t2_b(0, i)) != i || t2_branch_off(t2_b(1, i)) != i)
            bad++;
        if (i >= -(1 << 20) && i < 1 << 20 && t2_branch_off(t2_bcc(i & 13, i)) != i)
            bad++;
    }
    printf("%u constants, %d branches, %d wrong\n", seen, 1 << 24, bad);
    return bad != 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "self"))
        return self();
    if (argc < 3)
        return 2;
    refused = !strcmp(argv[1], "no");
    text = fopen(argv[2], "w");
    code = refused ? NULL : fopen(argv[3], "wb");
    if (!text || (!refused && !code))
        return 2;
    fputs(".syntax unified\n.arch armv8-m.main\n.arch_extension dsp\n.fpu fpv5-sp-d16\n.thumb\n", text);
    data_processing();
    multiply_and_bits();
    memory();
    branches();
    floats();
    coprocessors();
    printf("%lu instructions %s\n", count, refused ? "refused" : "encoded");
    return fclose(text) || (code && fclose(code));
}
