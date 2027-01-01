/*
 *  Thumb-2 code generator for TCC: ARMv8-M main line (Cortex-M33)
 *
 *  Copyright (c) 2003 Daniel Glöckner
 *  Copyright (c) 2012 Thomas Preud'homme
 *  Copyright (c) 2026 Julio Martinez
 *
 *  Made from arm-gen.c, which is based on i386-gen.c by Fabrice Bellard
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

/* What differs from arm-gen.c:

   - Every instruction comes from an encoder in thumb-enc.c and goes out by
     ot(), which stops when there is none for the operands.
   - Nearly all of them have 32 bits, so that a place left free for a jump or
     for the size of the frame always fits. 16 bits have only those that exist
     in no other form: it, bx, blx, add rd, pc and mov pc, rm.
   - sym_addr() alone makes the address of a symbol. It is relative to pc, so
     the code needs no relocation when a program is loaded. With -mfdpic code
     and data lie apart: r9 holds the address of the table at the start of the
     data near it, and all that isn't code or a plain constant goes by r9.
   - Calls pass floats in core registers (the "softfp" variant of AAPCS).
   - The FPU calculates with float only. A double lives in a register d0 to d7
     and is moved, loaded and stored by the FPU; its arithmetic is done by the
     run time functions of the ARM EABI.
   - fp is r7, lr is for addresses, r9 is never used for anything else. */

#ifdef TARGET_DEFS_ONLY

/* Local variables can live in r4, r5, r6, r8, r10 and r11: in this many of
   them. The first three have shorter instructions. r9 is never one. */
#ifndef NB_VAR_REGS
#define NB_VAR_REGS 6
#endif
/* the offset that such a variable has instead of one in the frame, and 4 more
   for each further register */
#define VAR_AT 0x40000000

/* number of registers for values, and those for variables */
#define NB_VALUE_REGS      13
#define NB_REGS            (NB_VALUE_REGS + NB_VAR_REGS)

/* The compiler counts places in a frame from the saved r7 and lr; r7 itself
   points this far below them. */
#define FP_TO 96

/* a register can belong to several classes. The classes must be
   sorted from more general to more precise (see gv2() code which does
   assumptions on it). */
#define RC_INT     0x0001 /* generic integer register */
#define RC_FLOAT   0x0002 /* generic float register */
#define RC_R0      0x0004
#define RC_R1      0x0008
#define RC_R2      0x0010
#define RC_R3      0x0020
#define RC_R12     0x0040
#define RC_F(x)    (0x0080 << (x))
#define RC_IRET    RC_R0  /* function return: integer register */
#define RC_IRE2    RC_R1  /* function return: second integer register */
#define RC_FRET    RC_F(0) /* function return: float register */

/* pretty names for the registers */
enum {
    TREG_R0 = 0,
    TREG_R1,
    TREG_R2,
    TREG_R3,
    TREG_R12,
    TREG_F0, /* d0, or s0 for a float; the next one is d1, or s2 */
    TREG_F7 = TREG_F0 + 7,
    TREG_VAR, /* the registers of variables: no value is ever computed in one */
    TREG_SP = TREG_VAR + NB_VAR_REGS,
    TREG_LR,
};

/* return registers for function */
#define REG_IRET TREG_R0 /* single word int return register */
#define REG_IRE2 TREG_R1 /* second word return register (for long long) */
#define REG_FRET TREG_F0 /* float return register */

#define TOK___divdi3 TOK___aeabi_ldivmod
#define TOK___moddi3 TOK___aeabi_ldivmod
#define TOK___udivdi3 TOK___aeabi_uldivmod
#define TOK___umoddi3 TOK___aeabi_uldivmod

/* defined if function parameters must be evaluated in reverse order */
#define INVERT_FUNC_PARAMS

/* pointer size, in bytes */
#define PTR_SIZE 4

/* Structures up to this size are copied in place, larger ones by memmove().
   Up to 16 bytes that is no longer than the call. With 32 this compiler gets
   0.2% larger and needs 11% fewer instructions; more than 32 brought nothing. */
#define TCC_TARGET_NATIVE_STRUCT_COPY
#define STRUCT_COPY_MAX 32
ST_FUNC void gen_struct_copy(int size);

/* long double size and alignment, in bytes */
#define LDOUBLE_SIZE  8
#define LDOUBLE_ALIGN 8
#define TCC_USING_DOUBLE_FOR_LDOUBLE 1

/* maximum alignment (for aligned attribute support) */
#define MAX_ALIGN     8
/* and the most that a variable on the stack can have */
#define MAX_STACK_ALIGN 8

#define CHAR_IS_UNSIGNED

#define ARM_SOFTFP_FLOAT 0
#define ARM_HARD_FLOAT 1

#define CONFIG_TCC_CPUVER 8

/******************************************************/
#else /* ! TARGET_DEFS_ONLY */
/******************************************************/
#define USING_GLOBALS
#include "tcc.h"
#include "thumb-enc.c"

ST_DATA const char * const target_machine_defs =
    "__arm__\0"
    "__arm\0"
    "arm\0"
    "__arm_elf__\0"
    "__arm_elf\0"
    "arm_elf\0"
    "__thumb__\0"
    "__thumb2__\0"
    "__ARM_ARCH 8\0"
    "__ARM_ARCH_8M_MAIN__\0"
    "__ARM_ARCH_PROFILE 77\0"
    "__ARM_ARCH_ISA_THUMB 2\0"
    "__ARM_FP 4\0"
    "__ARM_PCS\0"
    "__ARM_FEATURE_UNALIGNED\0"
    "__ARMEL__\0"
    "__ARM_EABI__\0"
    ;

ST_DATA const int reg_classes[NB_REGS] = {
    /* r0 */ RC_INT | RC_R0,
    /* r1 */ RC_INT | RC_R1,
    /* r2 */ RC_INT | RC_R2,
    /* r3 */ RC_INT | RC_R3,
    /* r12 */ RC_INT | RC_R12,
    /* d0/s0 */ RC_FLOAT | RC_F(0),
    /* d1/s2 */ RC_FLOAT | RC_F(1),
    /* d2/s4 */ RC_FLOAT | RC_F(2),
    /* d3/s6 */ RC_FLOAT | RC_F(3),
    /* d4/s8 */ RC_FLOAT | RC_F(4),
    /* d5/s10 */ RC_FLOAT | RC_F(5),
    /* d6/s12 */ RC_FLOAT | RC_F(6),
    /* d7/s14 */ RC_FLOAT | RC_F(7),
    /* the variables' have no class: get_reg() never gives one out */
};

/* r7 is the frame pointer, as usual in Thumb code: the short loads and stores
   reach r0 to r7 only, and up to 124 bytes above. So it points below the frame's
   middle: a place at x from there, as the compiler counts, is at FP_TO + x. */
#define FP 7
#define IP 12
#define BASE 9 /* of the module's data, with -mfdpic */

static int func_sub_sp_offset; /* where the frame's size is written later */
static int func_nb_saved;      /* registers with arguments, saved above fp */
static int func_keeps_base;    /* r9 is saved in the frame, and loaded again */
static int func_base_at;       /* where: below the saved registers of variables */
static int func_uses_fp;       /* something in the frame is read or written */
static int func_uses_lr;       /* there is a call in it, or lr has held something */
static int inc_end;            /* behind the last 'i++' of a variable in a register, */
static int inc_mov;            /* and where it copied the old value */
/* The last shift by 1 to 3 and the last sum for an address, as long as nothing
   stands behind them: an addition can have the shift in it, a load or store the
   sum. 'end' is 0 when there is none. */
static struct { int at, end, reg, from, n; } shifted;
static struct { int at, end, reg, base, index, c; } sum;
static CType float_type, double_type, func_float_type, func_double_type;

ST_FUNC void arm_init(struct TCCState *s)
{
    float_type.t = VT_FLOAT;
    double_type.t = VT_DOUBLE;
    func_float_type.t = VT_FUNC;
    func_float_type.ref = sym_push(SYM_FIELD, &float_type, FUNC_CDECL, FUNC_OLD);
    func_double_type.t = VT_FUNC;
    func_double_type.ref = sym_push(SYM_FIELD, &double_type, FUNC_CDECL, FUNC_OLD);
}

static int regmask(int r)
{
    r &= VT_VALMASK;
    if (r >= TREG_VAR && r != VT_CMP) /* a variable's, or not in one yet */
        return 0;
    if (r < 0 || r >= NB_REGS)
        tcc_error("compiler error! register %i is not valid", r);
    return reg_classes[r] & ~(RC_INT | RC_FLOAT);
}

static int two2mask(int a, int b)
{
    return regmask(a) | regmask(b);
}

/* the number of a core register */
static int intr(int r)
{
    if (r >= TREG_R0 && r <= TREG_R3)
        return r - TREG_R0;
    if (r == TREG_R12)
        return IP;
    if (r >= TREG_VAR && r < TREG_VAR + NB_VAR_REGS)
        return "\4\5\6\10\12\13"[r - TREG_VAR];
    if (r == TREG_SP)
        return T2_SP;
    if (r != TREG_LR)
        tcc_error("compiler error! register %i is no int register", r);
    return T2_LR;
}

/* the number of a register d; a float is in the lower half, s(2n) */
static int vfpr(int r)
{
    if (r < TREG_F0 || r > TREG_F7)
        tcc_error("compiler error! register %i is no vfp register", r);
    return r - TREG_F0;
}

/* The register (TREG_...) that a value on the stack is in because it is a
   variable's: the variable itself, read as a whole, or what was taken from it.
   -1 for any other. */
ST_FUNC int var_reg(SValue *sv)
{
    int v = sv->r & VT_VALMASK, bt = sv->type.t & VT_BTYPE;

    if (v >= TREG_VAR && v < TREG_VAR + NB_VAR_REGS)
        return sv->r & VT_LVAL ? -1 : v;
    if (v != VT_LOCAL || !(sv->r & VT_LVAL) || (int)sv->c.i < VAR_AT
        || (bt != VT_INT && bt != VT_PTR && bt != VT_FUNC) || sv->type.t & VT_BITFIELD)
        return -1;
    return TREG_VAR + ((int)sv->c.i - VAR_AT) / 4;
}

/******************************************************/
/* output */

static uint8_t *code_room(int size)
{
    if (!cur_text_section)
        tcc_error("compiler error! This happens f.ex. if the compiler\n"
                  "can't evaluate constant expressions outside of a function.");
    if (ind + size > cur_text_section->data_allocated)
        section_realloc(cur_text_section, ind + size);
    return cur_text_section->data + ind;
}

static void no_encoding(void)
{
    tcc_error("compiler error! no Thumb instruction for these operands");
}

/* writes a 32 bit instruction at 'pos', which is there already */
static void put_t2(int pos, uint32_t x)
{
    uint8_t *p = cur_text_section->data + pos;
    if (x < 0x10000)
        no_encoding();
    write16le(p, x >> 16);
    write16le(p + 2, x);
}

/* the next instruction */
/* Marks where instructions ($t) and data ($d) begin in a section with code
   (AAELF32 5.5.5) */
ST_FUNC void gen_map(int kind)
{
    Section *s = cur_text_section;
    if (s->map == kind || !(s->sh_flags & SHF_EXECINSTR))
        return;
    s->map = kind;
    put_elf_sym(symtab_section, ind, 0, ELFW(ST_INFO)(STB_LOCAL, STT_NOTYPE), 0,
                s->sh_num, kind == 't' ? "$t" : "$d");
}

static void emit(uint32_t x)
{
    if (nocode_wanted)
        return;
    gen_map('t');
    if (x == T2_NO)
        no_encoding();
    if (x < 0x10000) {
        write16le(code_room(2), x);
        ind += 2;
    } else {
        code_room(4);
        put_t2(ind, x);
        ind += 4;
    }
}

/* What became of the flags. Most short instructions set them, and stand only
   where nobody wants them. That is known by counting along here, and checked:
   who uses flags that such an instruction has overwritten stops the compiler. */
static enum { FLAGS_FREE, FLAGS_WANTED, FLAGS_USED } flags;
static int flags_lost, it_left_gen;

/* 'cmp rn, #0' and beq or bne right behind it can become cbz or cbnz, when the
   distance is known: short_jumps() does that. These don't set the flags, so a
   further use of the comparison takes the pair off the list again. */
static struct zero { int at, reg; } *zeros; /* where the jump is */
static int nb_zeros, zeros_room;
static int zero_end, zero_reg; /* behind the comparison that was just made */
static int zero_last; /* the last one of the list has the flags' comparison */

static void flags_free(void)
{
    if (!nocode_wanted)
        flags = FLAGS_FREE, flags_lost = 1;
}

static void flags_use(void)
{
    if (nocode_wanted)
        return;
    if (flags_lost)
        tcc_error("compiler error! the flags are lost");
    nb_zeros -= zero_last, zero_last = 0, zero_end = 0;
    flags = FLAGS_USED; /* and maybe by the next one too */
}

/* A comparison waits in the flags while other code is made, which is jumped
   over: at the jump (back = 0), and where it arrives (1). */
ST_FUNC void gen_flags(int back)
{
    if (back)
        flags = FLAGS_WANTED, flags_lost = 0;
    else
        flags_use();
}

/* The jumps of a function, and the place where its frame is made. All have 4
   bytes at first, as their targets aren't known; short_jumps() closes the gaps
   when the function is complete. */
#define IS_FRAME 15
static struct jump { int at, to, k; uint32_t frame; unsigned char cond, old, size, zero; } *jumps;
static int nb_jumps, jumps_room;
static int func_start, func_syms, func_relocs; /* where its own begin */
ST_DATA int func_fixed; /* its code can't be moved */

static struct jump *add_jump(int at, int to, int cond, int size)
{
    struct jump *j;
    if (nb_jumps == jumps_room)
        jumps = tcc_realloc(jumps, (jumps_room = jumps_room * 2 + 64) * sizeof *jumps);
    j = &jumps[nb_jumps++];
    j->at = at, j->to = to, j->cond = cond, j->old = size, j->size = 0, j->zero = 0;
    return j;
}

/* The last instruction, and what was known of the flags before it, as long as
   nothing comes behind it and nothing jumps there. 'end' is 0 when there is
   none. */
static struct { int at, end, flags, lost; uint32_t x; } last;

/* output an instruction, a short one if there is one */
static void ot(uint32_t x)
{
    uint32_t n, a = x >> 16;
    int op = a >> 5 & 15, dp, s, at = ind, in_it = it_left_gen, was = flags, lost = flags_lost;

    if (nocode_wanted || x == T2_NO) {
        emit(x);
        return;
    }
    dp = ((a & 0xfa00) == 0xf000 && !(x & 0x8000)) || (a & 0xfe00) == 0xea00;
    s = ((dp || ((a & 0xff80) == 0xfa00 && (a & 15) != 15)) && a >> 4 & 1) || x == T2_VMRS;
    if ((dp && (op == T2_ADC || op == T2_SBC)) || ((x & ~0xffu) == 0xbf00 && x & 15))
        flags_use();
    else if (flags == FLAGS_USED && !it_left_gen)
        flags = FLAGS_FREE;

    n = t2_narrow(x, it_left_gen > 0, flags == FLAGS_FREE);
    if (s)
        flags = FLAGS_WANTED, flags_lost = 0, zero_last = 0;
    else if (n != x && !it_left_gen && t2_narrow(x, 0, 0) == x)
        flags_lost = 1;
    emit(n);

    if (it_left_gen)
        it_left_gen--;
    else if ((x & ~0xffu) == 0xbf00 && x & 15)
        for (it_left_gen = 4; !(x & 1); x >>= 1)
            it_left_gen--;
    last.at = at, last.end = in_it ? 0 : ind, last.flags = was, last.lost = lost, last.x = x;
}

/* Instruction x with rd in the place of rt, if rt is all that it changes (beside
   the flags) and not read for having a part of it kept. 0 for any other. */
static uint32_t with_result(uint32_t x, int rt, int rd)
{
    uint32_t a = x >> 16;
    int at = 8;

    if (((a & 0xfa00) == 0xf000 && !(x & 0x8000)) || (a & 0xfe00) == 0xea00) {
        /* an operation with two registers or a constant */
    } else if ((a & 0xfa00) == 0xf200 && !(x & 0x8000)) {
        a &= 0xfbf0;
        if (a != 0xf200 && a != 0xf2a0 && a != 0xf340 && a != 0xf3c0)
            return 0; /* not addw, subw, sbfx, ubfx */
    } else if ((a & 0xff80) == 0xfa00 && (x & 0xf000) == 0xf000) {
        /* a shift by a register, or an extension */
    } else if ((a & 0xfff0) == 0xfb00 || (a & 0xffd0) == 0xfb90) {
        /* mul, mla, mls; sdiv, udiv */
    } else if ((a & 0xfe10) == 0xf810 && (a & 0x60) != 0x60) {
        if ((a & 0xf) == T2_PC || (!(a & 0x80) && (x & 0xfc0) && (x & 0xf00) != 0xc00))
            return 0; /* a load from the code, or one that changes its base */
        at = 12;
    } else
        return 0;
    return (x >> at & 15) == (uint32_t)rt ? (x & ~(15u << at)) | (uint32_t)rd << at : 0;
}

static int used_once(int r);

/* The value on top goes to the register of a variable, v (TREG_...). If the last
   instruction made it and nothing else wants it from where it is, that one puts
   it there itself. */
ST_FUNC int gen_direct(int v)
{
    uint32_t x;

    if (nocode_wanted || last.end != ind || !ind || vtop->r > TREG_R12 || vtop->r2 < VT_CONST
        || !used_once(vtop->r) || !(x = with_result(last.x, intr(vtop->r), intr(v))))
        return 0;
    ind = last.at;
    flags = last.flags, flags_lost = last.lost;
    ot(x);
    gen_place();
    vtop->r = v;
    return 1;
}

/* the same, and 0 when there is none */
static int ot_if(uint32_t x)
{
    if (x == T2_NO)
        return 0;
    ot(x);
    return 1;
}

/* a word in the code: data ('d'), or in the place of an instruction that is
   made later ('t') */
static void o32(int kind, uint32_t x)
{
    if (nocode_wanted)
        return;
    gen_map(kind);
    write32le(code_room(4), x);
    ind += 4;
}

/******************************************************/
/* constants, addresses, memory: here registers have their real numbers */

static void mov(int rd, int rm)
{
    if (rd != rm)
        ot(t2_dp_reg(T2_ORR, 0, rd, T2_PC, rm, T2_LSL, 0));
}

static void load_const(int rd, uint32_t c)
{
    if (ot_if(t2_dp_imm(T2_ORR, 0, rd, T2_PC, c)) || ot_if(t2_dp_imm(T2_ORN, 0, rd, T2_PC, ~c)))
        return;
    ot(t2_movw(0, rd, c & 0xffff));
    if (c >> 16)
        ot(t2_movw(1, rd, c >> 16));
}

/* rd = rn + c; doesn't set the flags and changes no other register */
static void add_const(int rd, int rn, int c)
{
    int sub = c < 0, op = sub ? T2_SUB : T2_ADD, k;
    uint32_t u = sub ? -(uint32_t)c : (uint32_t)c;

    if (!u) {
        mov(rd, rn);
        return;
    }
    if (ot_if(t2_dp_imm(op, 0, rd, rn, u)) || ot_if(t2_addw(sub, rd, rn, u)))
        return;
    if (rd != rn && rd != T2_SP) {
        load_const(rd, c);
        ot(t2_dp_reg(T2_ADD, 0, rd, rn, rd, T2_LSL, 0));
        return;
    }
    /* eight bits at a time */
    for (; u; u &= ~(0xffu << k), rn = rd) {
        for (k = 0; !(u >> k & 1); k++)
            ;
        ot(t2_dp_imm(op, 0, rd, rn, u & 0xffu << k));
    }
}

/* -mfdpic: how a symbol is found. A program's code is there once for all its
   copies, and each has its own data at any distance from it.

   A small variable lies at most 64 KB behind the start of the table, where r9
   points, and takes one movw. A large one can be anywhere in the data. Which of
   the two it is goes by its type, here and for its definition alike; taking a
   small one for large is right too, and the linker refuses the opposite.

   Of a constant that is defined elsewhere the compiler can't know where it lies:
   beside the code, or with the data as it has addresses in it. So its address is
   loaded from the table. A function's address is that of its descriptor, two
   words with the address of the code and its module's r9 (FDPIC ABI). */
enum { BY_PC, BY_TABLE, IS_NEAR, IS_SMALL, IS_LARGE, IS_FUNC };

/* the last member is an array without a size: a definition can be larger */
static int is_open(CType *type)
{
    Sym *f;
    if ((type->t & VT_BTYPE) != VT_STRUCT || (type->t & VT_ARRAY) || !type->ref->next)
        return 0;
    for (f = type->ref->next; f->next; f = f->next)
        ;
    return (f->type.t & VT_ARRAY) ? f->type.ref->c < 0 : is_open(&f->type);
}

static int sym_place(Sym *sym, int c)
{
    ElfSym *esym;
    Section *s;
    CType *t = &sym->type;
    int size, align, small, near;

    if ((t->t & VT_BTYPE) == VT_FUNC)
        return IS_FUNC;
    esym = elfsym(sym);
    /* it may be a library's */
    if (sym->a.is_outside && (!esym || esym->st_shndx == SHN_UNDEF))
        return BY_TABLE;
    if (sym->a.weak)
        return BY_TABLE;
    if (!(sym->r & VT_SYM)) /* a label */
        return BY_PC;
    size = (t->t & VT_BTYPE) == VT_VOID || is_open(t) ? -1 : type_size(t, &align);
    /* outside of the object the sum could be less than 0 or more than 64 KB */
    small = size >= 0 && size <= tcc_state->small_data && c >= 0 && c <= size;
    /* If it isn't near after all, the linker makes an access of its own, which
       uses the stack for a moment: not where asm may have changed sp. Only with
       the new frame is it known in time whether the function has any. */
    near = small && size <= NEAR_SIZE && c < size && tcc_state->near_data && func_new_frame && !func_has_asm;
    if (esym && esym->st_shndx != SHN_UNDEF && esym->st_shndx < SHN_LORESERVE) {
        s = tcc_state->sections[esym->st_shndx];
        if (s == rodata_section || (s->sh_flags & SHF_EXECINSTR))
            return BY_PC;
        if (!strcmp(s->name, ".sdata.near") || !strcmp(s->name, ".sbss.near"))
            return near ? IS_NEAR : small ? IS_SMALL : IS_LARGE;
        if (!strcmp(s->name, ".sdata") || !strcmp(s->name, ".sbss"))
            return small ? IS_SMALL : IS_LARGE;
        /* what else is only read may get addresses in it, and be moved */
        return (s->sh_flags & SHF_WRITE) || !strcmp(s->name, ".data.rel.ro") ? IS_LARGE : BY_TABLE;
    }
    while ((t->t & (VT_BTYPE|VT_ARRAY)) == (VT_PTR|VT_ARRAY))
        t = &t->ref->type;
    return t->t & VT_CONSTANT ? BY_TABLE : near ? IS_NEAR : small ? IS_SMALL : IS_LARGE;
}

static void base_addr(int rd, Sym *sym, int c)
{
    int far = 0, place = sym_place(sym, c);

    if (place == BY_TABLE || (place == IS_FUNC && sym->a.weak)) {
        /* weak: the entry is 0 when nobody has it */
        greloc(cur_text_section, sym, ind, place == IS_FUNC ? R_ARM_THM_FUNCDESC_GOT : R_ARM_THM_GOT_BREL12);
        emit(t2_mem_imm(T2_LDR, rd, BASE, 0));
        add_const(rd, rd, c);
        return;
    }
    if (place == IS_NEAR) {
        greloc(cur_text_section, sym, ind, R_ARM_THM_NEAR_BREL12);
        ot(t2_addw(0, rd, BASE, c));
        return;
    }
    if (place == IS_LARGE) {
        if (c < -0x8000 || c > 0x7fff)
            far = c, c = 0;
        greloc(cur_text_section, sym, ind, R_ARM_THM_MOVW_BREL_NC);
        ot(t2_movw(0, rd, c & 0xffff));
        greloc(cur_text_section, sym, ind, R_ARM_THM_MOVT_BREL);
        ot(t2_movw(1, rd, c & 0xffff));
    } else {
        if (place == IS_FUNC)
            far = c, c = 0;
        greloc(cur_text_section, sym, ind, place == IS_FUNC ? R_ARM_THM_FUNCDESC_BREL : R_ARM_THM_MOVW_BREL);
        ot(t2_movw(0, rd, c));
    }
    ot(t2_dp_reg(T2_ADD, 0, rd, rd, BASE, T2_LSL, 0));
    add_const(rd, rd, far);
}

/* rd = the address of 'sym', and c. There is no other place that makes one,
   but for mem_small(): whoever wants data to be found by another way changes it
   here (and, for tables, in the linker). */
static void sym_addr(int rd, Sym *sym, int c)
{
    int far = 0;

    if (sym->type.t & VT_TLS)
        tcc_error("thread-local storage is not supported");
    if (tcc_state->fdpic && sym_place(sym, c) != BY_PC) {
        base_addr(rd, sym, c);
        return;
    }
    if (sym->a.weak) {
        /* It may stay undefined, and must then be 0 wherever the program is
           loaded: from a word that the linker writes. */
        func_fixed = 1; /* the word stays at a multiple of 4 */
        if (ind & 2)
            ot(T2_NOP);
        ot(t2_ldr_pc(rd, 4));
        ot(t2_b(0, 4));
        greloc(cur_text_section, sym, ind, R_ARM_GOT_PREL);
        o32('d', -8);
        ot(t2_add_pc(rd));
        ot(t2_mem_imm(T2_LDR, rd, rd, 0));
        add_const(rd, rd, c);
        return;
    }
    /* the addend in an instruction has 16 bits, with a sign */
    if (c - 12 < -0x8000 || c > 0x7fff)
        far = c, c = 0;
    greloc(cur_text_section, sym, ind, R_ARM_THM_MOVW_PREL_NC);
    ot(t2_movw(0, rd, (c - 12) & 0xffff));
    greloc(cur_text_section, sym, ind, R_ARM_THM_MOVT_PREL);
    ot(t2_movw(1, rd, (c - 8) & 0xffff));
    ot(t2_add_pc(rd));
    add_const(rd, rd, far);
}

/* lr, for something in between: a function that never takes it needn't save it */
static int take_lr(void)
{
    if (!nocode_wanted)
        func_uses_lr = 1;
    return T2_LR;
}

/* A register for something in between that holds nothing now: one that no value
   on the stack is in and that isn't rt, or else lr. Only where all that is in
   registers is on the stack or is rt. */
static int take_reg(int rt)
{
    SValue *p;
    int t;

    for (t = TREG_R0; t <= TREG_R12; t++) {
        for (p = vstack; p <= vtop && (p->r & VT_VALMASK) != t && p->r2 != t; p++)
            ;
        if (p > vtop && intr(t) != rt)
            return intr(t);
    }
    return take_lr();
}

ST_FUNC void gen_keep_lr(void)
{
    take_lr();
}

static int is_load(int op)
{
    return op == T2_LDR || op == T2_LDRB || op == T2_LDRSB || op == T2_LDRH || op == T2_LDRSH;
}

/* A load or store of rt at rn + off. When 'off' is too far it goes by way of rt
   itself, or for a store and for sp by lr. */
static void mem(int op, int rt, int rn, int off)
{
    int t;

    if (ot_if(t2_mem_imm(op, rt, rn, off)))
        return;
    t = is_load(op) && rt != T2_SP ? rt : take_lr();
    add_const(t, rn, off);
    ot(t2_mem_imm(op, rt, t, 0));
}

static void vmem(int load, int dbl, int d, int rn, int off)
{
    int r = dbl ? d : d * 2;
    if (ot_if(t2_vmem(load, dbl, r, rn, off)))
        return;
    add_const(take_lr(), rn, off);
    ot(t2_vmem(load, dbl, r, T2_LR, 0));
}

/* The FPU loads and stores at multiples of 4 only and faults elsewhere (the
   Armv8-M manual has them as MemA[]). A core register's LDR and STR can go
   anywhere. */
static void vmem_unaligned(int load, int dbl, int d, int rn, int off)
{
    int i, t = rn == T2_LR ? IP : take_lr();

    if (t2_mem_imm(T2_LDR, 0, rn, off) == T2_NO || t2_mem_imm(T2_LDR, 0, rn, off + 4) == T2_NO) {
        if (rn != T2_LR) {
            add_const(T2_LR, rn, off);
            vmem_unaligned(load, dbl, d, T2_LR, 0);
            return;
        }
        add_const(rn, rn, off), off = 0;
    }
    if (t == IP && load && !dbl) { /* the address isn't needed any more */
        ot(t2_mem_imm(T2_LDR, rn, rn, off));
        ot(t2_vmov_core(0, d * 2, rn));
        return;
    }
    if (t == IP) /* may have a value in it */
        ot(t2_mem_wb(T2_STR, 1, IP, T2_SP, -4));
    for (i = 0; i <= dbl; i++) {
        if (load) {
            ot(t2_mem_imm(T2_LDR, t, rn, off + 4 * i));
            ot(t2_vmov_core(0, d * 2 + i, t));
        } else {
            ot(t2_vmov_core(1, d * 2 + i, t));
            ot(t2_mem_imm(T2_STR, t, rn, off + 4 * i));
        }
    }
    if (t == IP)
        ot(t2_mem_wb(T2_LDR, 0, IP, T2_SP, 4));
}

static void vmov(int dbl, int d, int m)
{
    if (d == m)
        return;
    ot(t2_vun(T2_VMOV, d * 2, m * 2));
    if (dbl)
        ot(t2_vun(T2_VMOV, d * 2 + 1, m * 2 + 1));
}

static int is_dbl(int t)
{
    return (t & VT_BTYPE) != VT_FLOAT;
}

/******************************************************/

static int mapcc(int cc)
{
    switch (cc) {
    case TOK_EQ:     return 0;  /* eq */
    case TOK_NE:     return 1;  /* ne */
    case TOK_UGE:    return 2;  /* cs */
    case TOK_ULT:    return 3;  /* cc */
    case TOK_Nset:   return 4;  /* mi */
    case TOK_Nclear: return 5;  /* pl */
    case TOK_UGT:    return 8;  /* hi */
    case TOK_ULE:    return 9;  /* ls */
    case TOK_GE:     return 10; /* ge */
    case TOK_LT:     return 11; /* lt */
    case TOK_GT:     return 12; /* gt */
    case TOK_LE:     return 13; /* le */
    }
    tcc_error("unexpected condition code");
    return 0;
}

/* The offset from fp for a place in the frame. All that goes there asks here:
   a variable in a register has no address. */
static int in_fp(int c)
{
    if (c >= VAR_AT)
        tcc_error("the address of a variable in a register is needed: compile with -fno-register-locals");
    if (!nocode_wanted)
        func_uses_fp = 1;
    return c + FP_TO;
}

/* Where an lvalue is: the base register, and an offset to it in *off. An address
   that isn't in a register yet goes to t, or to lr if that is -1. */
static int lval_base(SValue *sv, int *off, int t)
{
    int v = sv->r & VT_VALMASK, c = sv->c.i;

    *off = 0;
    if (v == VT_LOCAL) {
        *off = in_fp(c);
        return FP;
    }
    if (v == VT_LLOCAL) {
        t = t < 0 ? take_lr() : t;
        mem(T2_LDR, t, FP, in_fp(c));
        return t;
    }
    if (v == VT_CONST) {
        t = t < 0 ? take_lr() : t;
        if (sv->r & VT_SYM)
            sym_addr(t, sv->sym, c);
        else
            load_const(t, c);
        return t;
    }
    if (v > VT_CONST)
        tcc_error("compiler error! no address in %#x", sv->r);
    if (sv->r & VT_INDEX) {
        if (sv->r2 < VT_CONST)
            tcc_error("compiler error! an index where none can be");
        *off = c;
    }
    return intr(v);
}

/* A load or store at base + index in one instruction. 0 when it isn't one. */
static int mem_index(int op, int rt, SValue *sv)
{
    if (!(sv->r & VT_INDEX) || sv->r2 >= VT_CONST)
        return 0;
    ot(t2_mem_idx(op, rt, intr(sv->r & VT_VALMASK), intr(sv->r2), sv->c.i));
    return 1;
}

/* A load or store of a small variable needs no address: the smallest ones are
   near enough to r9 for one instruction; else movw, to rt or for a store to
   another one, and the sum in the instruction itself. 0 when it isn't one. */
static int mem_small(int op, int rt, SValue *sv)
{
    int c = sv->c.i, t, place;

    if (!tcc_state->fdpic || (sv->r & (VT_VALMASK | VT_SYM)) != (VT_CONST | VT_SYM)
        || (sv->sym->type.t & VT_TLS) || (place = sym_place(sv->sym, c), place != IS_SMALL && place != IS_NEAR))
        return 0;
    if (place == IS_NEAR) {
        greloc(cur_text_section, sv->sym, ind, R_ARM_THM_NEAR_BREL12);
        ot(t2_mem_imm(op, rt, BASE, c));
        return 1;
    }
    greloc(cur_text_section, sv->sym, ind, R_ARM_THM_MOVW_BREL);
    t = is_load(op) ? rt : take_reg(rt);
    ot(t2_movw(0, t, c));
    ot(t2_mem_idx(op, rt, BASE, t, 0));
    return 1;
}

/* the load or store for a type; '|4' makes a load of the store */
static int mem_op(int t, int load)
{
    switch (t & VT_BTYPE) {
    case VT_BOOL:
        return load ? T2_LDRB : T2_STRB;
    case VT_BYTE:
        return !load ? T2_STRB : t & VT_UNSIGNED ? T2_LDRB : T2_LDRSB;
    case VT_SHORT:
        return !load ? T2_STRH : t & VT_UNSIGNED ? T2_LDRH : T2_LDRSH;
    }
    return load ? T2_LDR : T2_STR;
}

/* load the core register rd from an integer value */
static void load_int(int rd, SValue *sv)
{
    int v = sv->r & VT_VALMASK, base, off;

    if (v == VT_LOCAL && sv->r & VT_LVAL && (int)sv->c.i >= VAR_AT) {
        int op = mem_op(sv->type.t, 1), n = (int)sv->c.i - VAR_AT;
        int rm = intr(TREG_VAR + n / 4);
        if (n & 3)
            in_fp(sv->c.i);
        if (op == T2_LDR)
            mov(rd, rm);
        else
            ot(t2_extend(op == T2_LDRB || op == T2_LDRH, op == T2_LDRB || op == T2_LDRSB, rd, rm));
    } else if (sv->r & VT_LVAL) {
        if (mem_small(mem_op(sv->type.t, 1), rd, sv) || mem_index(mem_op(sv->type.t, 1), rd, sv))
            return;
        base = lval_base(sv, &off, rd);
        mem(mem_op(sv->type.t, 1), rd, base, off);
    } else if (v == VT_CONST) {
        if (sv->r & VT_SYM)
            sym_addr(rd, sv->sym, sv->c.i);
        else
            load_const(rd, sv->c.i);
    } else if (v == VT_LOCAL) {
        add_const(rd, FP, in_fp(sv->c.i));
    } else if (v == VT_CMP) {
        ot(t2_it(mapcc(sv->c.i), 1, 0)); /* ite */
        ot(t2_dp_imm(T2_ORR, 0, rd, T2_PC, 1));
        ot(t2_dp_imm(T2_ORR, 0, rd, T2_PC, 0));
    } else if (v == VT_JMP || v == VT_JMPI) {
        int t = v & 1;
        flags_free();
        ot(t2_dp_imm(T2_ORR, 0, rd, T2_PC, t));
        if (rd < 8)
            emit(0xe000); /* b over the next instruction, which is short */
        else
            emit(t2_b(0, 4));
        gsym(sv->c.i);
        flags_free();
        ot(t2_dp_imm(T2_ORR, 0, rd, T2_PC, t ^ 1));
        gen_place(); /* the jump over it arrives here */
    } else if (v < VT_CONST) {
        mov(rd, intr(v));
    } else
        tcc_error("load unimplemented!");
}

/* A load or store of a float. Where the address comes from a pointer it isn't
   known to be a multiple of 4: that it leads into a packed structure is
   forgotten as soon as the pointer is put aside. */
static void vmem_sv(int load, int r, SValue *sv)
{
    int off, base = lval_base(sv, &off, -1), v = sv->r & VT_VALMASK;
    int aligned = v == VT_LOCAL ? !(off & 3) : v == VT_CONST && !(sv->r & VT_UNALIGNED);

    (aligned ? vmem : vmem_unaligned)(load, is_dbl(sv->type.t), vfpr(r), base, off);
}

static void store_int(int rt, SValue *sv)
{
    int base, off = var_reg(sv);

    if (off >= 0 && sv->r & VT_LVAL) {
        mov(intr(off), rt);
        return;
    }
    if (mem_small(mem_op(sv->type.t, 0), rt, sv) || mem_index(mem_op(sv->type.t, 0), rt, sv))
        return;
    base = lval_base(sv, &off, (sv->r & VT_VALMASK) == VT_LOCAL ? -1 : take_reg(rt));
    mem(mem_op(sv->type.t, 0), rt, base, off);
}

/* load 'r' from value 'sv' */
void load(int r, SValue *sv)
{
    int v = sv->r & VT_VALMASK;

    if (!is_float(sv->type.t))
        load_int(intr(r), sv);
    else if (sv->r & VT_LVAL)
        vmem_sv(1, r, sv);
    else if (v < VT_CONST)
        vmov(is_dbl(sv->type.t), vfpr(r), vfpr(v));
    else
        tcc_error("load unimplemented!");
}

/* store register 'r' in lvalue 'v' */
void store(int r, SValue *sv)
{
    if (!(sv->r & VT_LVAL) && sv->r != VT_LOCAL)
        tcc_error("store unimplemented");
    if (!is_float(sv->type.t))
        store_int(intr(r), sv);
    else
        vmem_sv(0, r, sv);
}

/* Is the address on top of the stack one in the frame, from where 'size' bytes
   can be reached? Such a one needs no register. */
static int in_frame(int size)
{
    int off = vtop->c.i + FP_TO;
    return (int)vtop->c.i < VAR_AT && (vtop->r & (VT_VALMASK | VT_LVAL | VT_SYM)) == VT_LOCAL
        && t2_mem_imm(T2_LDR, 0, FP, off) != T2_NO
        && t2_mem_imm(T2_LDR, 0, FP, off + size) != T2_NO;
}

/* Copies a structure; the stack has the address of the destination and, on top,
   that of the source, and loses both. Each byte is read and written once, in
   order: source and destination are apart or the same (C11 6.5.16.1p3). Neither
   is known to be at a multiple of 4, since a pointer may lead into a packed
   structure: so there is only LDR and STR here, which can go anywhere, no LDRD
   and no LDM. */
ST_FUNC void gen_struct_copy(int size)
{
    int from, to, t, n, i, from_off = 0, to_off = 0, from_frame, to_frame;

    from_frame = in_frame(size);
    vswap();
    to_frame = in_frame(size);
    vswap();
    if (!from_frame && !to_frame)
        gv2(RC_INT, RC_INT);
    else if (!from_frame)
        gv(RC_INT);
    else if (!to_frame) {
        vswap();
        gv(RC_INT);
        vswap();
    }
    if (from_frame)
        from = FP, from_off = in_fp(vtop->c.i);
    else
        from = intr(vtop->r);
    if (to_frame)
        to = FP, to_off = in_fp(vtop[-1].c.i);
    else
        to = intr(vtop[-1].r);
    t = take_reg(-1); /* none has to be put aside for this */
    for (i = 0; i < size; i += n) {
        n = size - i >= 4 ? 4 : size - i >= 2 ? 2 : 1;
        ot(t2_mem_imm(n == 4 ? T2_LDR : n == 2 ? T2_LDRH : T2_LDRB, t, from, from_off + i));
        ot(t2_mem_imm(n == 4 ? T2_STR : n == 2 ? T2_STRH : T2_STRB, t, to, to_off + i));
    }
    vpop();
    vpop();
}

static void gadd_sp(int val)
{
    add_const(T2_SP, T2_SP, val);
}

/* the code comes back, or goes on, with its own r9 only if 'sym' is in the same
   module: a library's function may have set another one */
ST_FUNC void sym_inside(Sym *sym)
{
    ElfSym *esym = elfsym(sym);
    if (esym && tcc_state->fdpic && !nocode_wanted)
        esym->st_other |= ST_INSIDE;
}

static void load_base(void)
{
    ot(t2_mem_imm(T2_LDR, BASE, FP, in_fp(func_base_at)));
    if (!nocode_wanted)
        func_keeps_base = 1;
}

/* Calls the function 'sym'. 'outside' tells that it isn't in this file, as
   far as the compiler has seen. If it is also declared as a library's, r9 is
   loaded again behind the call; else the linker refuses to take it from a
   library. */
static void call_sym(Sym *sym, int outside)
{
    take_lr();
    greloc(cur_text_section, sym, ind, R_ARM_THM_PC22);
    ot(t2_b(1, -4)); /* bl */
    if (tcc_state->fdpic && outside && sym->a.is_outside)
        load_base();
    else
        sym_inside(sym);
    flags_free();
}

/* Calls the function that a pointer in register r points to, which keeps its
   value if it is a variable's ('keep'). What such a
   pointer holds is decided here and, for its making, in sym_addr(). */
static void call_ptr(int r, int keep)
{
    take_lr();
    if (tcc_state->fdpic) {
        /* a descriptor: it may lead to another module, with an r9 of its own */
        ot(t2_mem_imm(T2_LDR, BASE, r, 4));
        ot(t2_mem_imm(T2_LDR, keep ? T2_LR : r, r, 0));
        if (keep)
            r = T2_LR;
    }
    ot(t2_bx(1, r));
    if (tcc_state->fdpic)
        load_base();
    flags_free();
}

/* the function on top of the value stack */
static void gcall(void)
{
    int r = T2_LR, keep = 0;

    if ((vtop->r & (VT_VALMASK | VT_LVAL)) == VT_CONST) {
        if ((vtop->r & VT_SYM) && !vtop->c.i) {
            ElfSym *esym = elfsym(vtop->sym);
            call_sym(vtop->sym, !esym || esym->st_shndx == SHN_UNDEF);
            return;
        }
        if (vtop->r & VT_SYM)
            sym_addr(r, vtop->sym, vtop->c.i);
        else
            load_const(r, vtop->c.i);
    } else {
        keep = var_reg(vtop) >= 0;
        r = intr(keep ? var_reg(vtop) : gv(RC_INT));
    }
    call_ptr(r, keep);
}

/******************************************************/
/* calls, by the "Procedure Call Standard for the Arm Architecture", in the
   variant for core registers */

/* Return the number of registers needed to return the struct, or 0 if
   returning via struct pointer. */
ST_FUNC int gfunc_sret(CType *vt, int variadic, CType *ret, int *ret_align, int *regsize)
{
    int size, align;
    size = type_size(vt, &align);
    if (size > 0 && size <= 4) {
        *ret_align = 4;
        *regsize = 4;
        ret->ref = NULL;
        ret->t = VT_INT;
        return 1;
    }
    return 0;
}

/* The alignment of an argument in bytes, 4 or 8. It goes by the type's natural
   alignment, which leaves out an 'aligned' of the whole type but not those of
   a structure's members (AAPCS32 5.9 and 6.5, B.5 and C.3). */
ST_FUNC int arg_align(CType *type)
{
    int bt = type->t & VT_BTYPE;
    if (bt == VT_STRUCT)
        return type->ref->a.align8 ? 8 : 4;
    if (bt == VT_LLONG || bt == VT_DOUBLE || bt == VT_LDOUBLE)
        return 8;
    return 4;
}

/* Size and alignment of an argument in words */
static int arg_words(CType *type, int *align)
{
    int size = type_size(type, align);
    *align = arg_align(type) >> 2;
    return (size + 3) >> 2;
}

/* Parameters are copied class after class in this order, because a copy to
   the stack may use any core register:
   - STACK_CLASS: on the stack;
   - STRUCT_CLASS: a structure in core registers, which may go on on the
     stack. It is copied to the stack, the registers are then loaded together;
   - CORE_CLASS: anything else in core registers. */
enum reg_class {
    STACK_CLASS = 0,
    STRUCT_CLASS,
    CORE_CLASS,
    NB_CLASSES
};

struct param_plan {
    int start; /* first register, or word on the stack */
    int end;   /* last register, or next free word */
    SValue *sval; /* pointer to SValue on the value stack */
    struct param_plan *prev; /*  previous element in this class */
};

struct plan {
    struct param_plan *pplans; /* array of all the param plans */
    struct param_plan *clsplans[NB_CLASSES]; /* per class lists of param plans */
    int nb_plans;
};

static struct param_plan *add_param_plan(struct plan *plan, int cls, int start, int end, SValue *v)
{
    struct param_plan *p = &plan->pplans[plan->nb_plans++];
    p->prev = plan->clsplans[cls];
    plan->clsplans[cls] = p;
    p->start = start, p->end = end, p->sval = v;
    return p;
}

/* Assign parameters to registers and stack. 'todo' gets the registers that
   structures go to. Returns the words needed on the stack. */
static int assign_regs(int nb_args, struct plan *plan, int *todo)
{
    int i, j, size, align, start;
    int ncrn = 0; /* next core register number */
    int nsaa = 0; /* next stacked argument address, in words */

    *todo = 0;
    for (i = nb_args; i--; ) {
        CType type = vtop[-i].type;
        type.t &= ~VT_ARRAY;
        size = arg_words(&type, &align);
        ncrn = (ncrn + align - 1) & -align;
        if ((type.t & VT_BTYPE) == VT_STRUCT) {
            if (ncrn < 4 && (ncrn + size <= 4 || !nsaa)) {
                for (j = ncrn; j < 4 && j < ncrn + size; j++)
                    *todo |= 1 << j;
                add_param_plan(plan, STRUCT_CLASS, ncrn, j - 1, &vtop[-i]);
                ncrn += size;
                if (ncrn > 4)
                    nsaa = ncrn - 4;
                continue;
            }
        } else if (ncrn + size <= 4) {
            add_param_plan(plan, CORE_CLASS, ncrn, ncrn + size - 1, &vtop[-i]);
            ncrn += size;
            continue;
        }
        ncrn = 4;
        start = (nsaa + align - 1) & -align;
        add_param_plan(plan, STACK_CLASS, start, start + size, &vtop[-i]);
        nsaa = start + size;
    }
    return nsaa;
}

/* vtop, a float or double, to core registers from 'start' on; it is then an
   int or a long long for whoever has to save it */
static void float_to_core(struct param_plan *pplan)
{
    int dbl = is_dbl(vtop->type.t), d = vfpr(gv(RC_FLOAT));
    int r = get_reg(regmask(pplan->start)), r2 = VT_CONST;

    if (dbl) {
        r2 = get_reg(regmask(pplan->end));
        ot(t2_vmov_core2(1, d, intr(r), intr(r2)));
    } else
        ot(t2_vmov_core(1, d * 2, intr(r)));
    pplan->sval->type.t = dbl ? VT_LLONG : VT_INT;
    pplan->sval->r = r;
    pplan->sval->r2 = r2;
}

/* the number of ones among the lowest four */
static int bits(int x)
{
    return (x & 1) + (x >> 1 & 1) + (x >> 2 & 1) + (x >> 3 & 1);
}

/* Copy parameters to their final destination. Returns the number of SValue
   added by this function on the value stack */
static int copy_params(struct plan *plan, int todo)
{
    int r, i, nb_extra_sval = 0, pass, off;
    int n = bits(todo), odd = n & 1;
    struct param_plan *pplan;

    /* The second pass is for registers that were saved on the stack by
       accident. */
    for (pass = 0; pass < 2; pass++)
    for (i = 0; i < NB_CLASSES; i++) {
    /* Structures for registers are put together below the stack's arguments,
       where one that has both meets its rest, and then loaded at once. */
    if (i == STRUCT_CLASS && !pass)
        gadd_sp(-(n + odd) * 4);
    for (pplan = plan->clsplans[i]; pplan; pplan = pplan->prev) {
        if (pass && (i != CORE_CLASS || pplan->sval->r < VT_CONST))
            continue;
        off = i == STACK_CLASS ? pplan->start : odd + bits(todo & ((1 << pplan->start) - 1));
        off *= 4;
        vpushv(pplan->sval);
        pplan->sval->r = pplan->sval->r2 = VT_CONST; /* disable entry */
        if (i == CORE_CLASS) {
            if (is_float(vtop->type.t))
                float_to_core(pplan);
            else {
                if ((vtop->type.t & VT_BTYPE) == VT_LLONG) {
                    lexpand();
                    gv(regmask(pplan->end));
                    pplan->sval->r2 = vtop->r;
                    vtop--;
                }
                gv(regmask(pplan->start));
                /* Mark register as used so that gcall uses another one */
                pplan->sval->r = vtop->r;
            }
        } else if ((vtop->type.t & VT_BTYPE) == VT_STRUCT) {
            r = get_reg(RC_INT);
            add_const(intr(r), T2_SP, off);
            vset(&vtop->type, r | VT_LVAL, 0);
            vswap();
            vstore(); /* memmove to there */
        } else if (is_float(vtop->type.t)) {
            r = gv(RC_FLOAT);
            vmem(0, is_dbl(vtop->type.t), vfpr(r), T2_SP, off);
        } else {
            if ((vtop->type.t & VT_BTYPE) == VT_LLONG) {
                lexpand();
                mem(T2_STR, intr(gv(RC_INT)), T2_SP, off + 4);
                vtop--;
            }
            mem(T2_STR, intr(gv(RC_INT)), T2_SP, off);
        }
        vtop--;
    }
    }

    if (odd)
        gadd_sp(4);
    if (todo) {
        if (todo & (todo - 1))
            ot(t2_memm(1, 0, 1, T2_SP, todo)); /* pop */
        else
            for (r = 0; r < 4; r++)
                if (todo == 1 << r)
                    ot(t2_mem_wb(T2_LDR, 0, r, T2_SP, 4));
        for (pplan = plan->clsplans[STRUCT_CLASS]; pplan; pplan = pplan->prev) {
            if (pplan->end < pplan->start)
                continue; /* an empty structure */
            pplan->sval->r = pplan->start;
            pplan->sval->type.t = VT_INT; /* this word of it */
            /* An SValue can only pin 2 registers at best (r and r2) but a
               structure can occupy more. Thus, we need to push on the value
               stack some fake parameter for each further register. */
            for (r = pplan->start + 1; r <= pplan->end; r++) {
                nb_extra_sval++;
                vpushi(0);
                vtop->r = r;
            }
        }
    }
    return nb_extra_sval;
}

/* Generate function call. The function address is pushed first, then
   all the parameters in call order. This functions pops all the
   parameters and the function address. */
void gfunc_call(int nb_args)
{
    int args_size, todo, t;
    struct plan plan;
    SValue *p;

    /* the function that is called keeps the registers of variables */
    for (p = vstack; p < vtop - nb_args; p++) {
        if (p->r & VT_INDEX && p->r2 < TREG_VAR)
            save_reg(p->r2);
        if ((p->r & VT_VALMASK) < TREG_VAR)
            save_reg(p->r);
    }

    memset(&plan, 0, sizeof plan);
    if (nb_args)
        plan.pplans = tcc_malloc(nb_args * sizeof(*plan.pplans));
    /* All of it at once: a memmove below is a call too, and SP is a multiple
       of 8 at each (AAPCS32 6.2.1.2). */
    args_size = (assign_regs(nb_args, &plan, &todo) * 4 + 7) & -8;
    /* Structures are loaded into their registers without a look at what is
       there: the function's address, or where that is read from, leaves them. */
    p = &vtop[-nb_args];
    t = p->r & VT_VALMASK;
    if ((t <= TREG_R3 && todo >> t & 1) || (p->r & VT_INDEX && p->r2 <= TREG_R3 && todo >> p->r2 & 1)) {
        vpushv(p);
        t = gv(RC_R12);
        vpop();
        p->r = t;
        p->r2 = VT_CONST;
    }
    gadd_sp(-args_size);
    nb_args += copy_params(&plan, todo);
    tcc_free(plan.pplans);

    /* Move fct SValue on top as required by gcall */
    vrotb(nb_args + 1);
    gcall();
    gadd_sp(args_size); /* pop all parameters passed on the stack */
    t = vtop->type.ref->type.t;
    if (is_float(t))
        ot(is_dbl(t) ? t2_vmov_core2(0, 0, 0, 1) : t2_vmov_core(0, 0, 0));
    vtop -= nb_args + 1; /* Pop all params and fct address from value stack */
}

/* The frame, from high to low addresses: arguments on the stack; r0 to r3 as
   far as there are arguments in them; lr; the caller's fp, where fp points to;
   local variables. */
#define ARGS_AT 8

/* generate function prolog of type 't' */
void gfunc_prolog(Sym *func_sym)
{
    Sym *sym, *s;
    int n, size, align, rs, addr;
    int struct_ret = 0, in_memory, in_reg, c;
    Section *rel = cur_text_section->reloc;
    int pn, sn; /* the next word in core registers, on the stack */
    CType ret_type;

    nb_jumps = 0, func_fixed = 0, func_start = ind, gen_place();
    nb_zeros = 0, zero_last = 0, zero_end = 0;
    func_syms = symtab_section->data_offset;
    func_relocs = rel ? rel->data_offset : 0;
    sym = func_sym->type.ref;
    if ((func_vt.t & VT_BTYPE) == VT_STRUCT
        && !gfunc_sret(&func_vt, func_var, &ret_type, &align, &rs)) {
        struct_ret = 1;
        func_vc = ARGS_AT; /* Offset from fp of the place to store the result */
    }
    n = in_memory = struct_ret;
    for (s = sym->next; s && n < 4; s = s->next) {
        size = arg_words(&s->type, &align);
        n = ((n + align - 1) & -align) + size;
        /* one that is never named, or lives in a register, needs no memory */
        if (!func_new_frame || !(var_wanted(&s->type, s->v & ~SYM_FIELD) || var_unused(s->v & ~SYM_FIELD)))
            in_memory = 1;
    }
    if (func_var || n > 4)
        n = 4;
    n = (n + 1) & -2;
    if (!in_memory && !func_var)
        n = 0;
    if (n)
        ot(t2_memm(0, 1, 1, T2_SP, (1 << n) - 1)); /* push {r0...} */
    func_nb_saved = n;
    func_uses_fp = func_uses_lr = func_has_asm;
    func_sub_sp_offset = ind;
    if (func_new_frame) {
        /* room for the push, for fp and for the stack adjustment in epilog */
        ot(T2_NOP_W);
        ot(T2_NOP_W);
        flags_free();
    } else {
        ot(t2_memm(0, 1, 1, T2_SP, 1 << FP | 1 << T2_LR));
        flags_free();
        add_const(FP, T2_SP, -FP_TO);
        func_sub_sp_offset = ind;
    }
    ot(T2_NOP_W); /* leave space for stack adjustment in epilog */
    if (tcc_state->fdpic)
        ot(T2_NOP_W); /* and for saving r9 */
    func_keeps_base = 0;
    func_base_at = -4 * func_vars - 4;

    pn = struct_ret, sn = 0;
    while ((sym = sym->next)) {
        size = arg_words(&sym->type, &align);
        pn = (pn + align - 1) & -align;
        if (pn < 4 && (pn + size <= 4
                       || (!sn && (sym->type.t & VT_BTYPE) == VT_STRUCT))) {
            addr = pn, in_reg = 1;
            pn += size;
            if (pn > 4)
                sn = pn - 4;
        } else {
            pn = 4;
            sn = (sn + align - 1) & -align;
            addr = n + sn, in_reg = 0;
            sn += size;
        }
        s = gfunc_set_param(sym, ARGS_AT + addr * 4, 0);
        if (func_new_frame && s && (c = var_take(&s->type, s->v))) {
            int rd = intr(TREG_VAR + (c - VAR_AT) / 4);
            if (in_reg)
                mov(rd, addr);
            else
                mem(T2_LDR, rd, FP, in_fp(s->c));
            s->c = c;
        }
    }
    /* below the variables' registers, and r9 if it is saved */
    loc = tcc_state->fdpic ? func_base_at : -4 * func_vars;
}

/* push these, as one instruction */
static uint32_t push_regs(unsigned list)
{
    int i;

    for (i = 0; i <= T2_LR; i++)
        if (list == 1u << i)
            return t2_mem_wb(T2_STR, 1, i, T2_SP, -4);
    return !list ? 0 : t2_memm(0, 1, 1, T2_SP, list);
}

/* pop these, and 'more' bytes behind them */
static void pop_regs(unsigned list, int more)
{
    int i;

    for (i = 0; i <= T2_LR; i++)
        if (list == 1u << i)
            ot(t2_mem_wb(T2_LDR, 0, i, T2_SP, 4 + more)), more = 0;
    if (list & (list - 1))
        ot(t2_memm(1, 0, 1, T2_SP, list));
    if (more)
        gadd_sp(more);
}

/* The end of a function with the new frame: only as much of one as is used.
   From high to low: r0 to r3 if they were saved; lr, if there is a call or lr
   was needed; fp; the registers of variables; r9; local variables. Places count
   from where lr's would be, and there is room for all registers that were
   planned: so they were known from the start. */
static void leave_frame(void)
{
    unsigned list = func_uses_lr ? 1u << T2_LR : 0;
    int i, n = func_uses_lr, size, at = func_sub_sp_offset, to_fp;
    uint32_t x;

    if (func_moves_sp)
        func_uses_fp = 1; /* the way back, also when nothing else is there */
    for (i = 0; i < NB_VAR_REGS; i++)
        if (func_vars_used >> i & 1)
            list |= 1u << intr(TREG_VAR + i), n++;
    if (func_uses_fp)
        list |= 1u << FP, n++;
    if (!func_uses_fp || (loc == (tcc_state->fdpic ? func_base_at : -4 * func_vars) && !func_keeps_base))
        size = 0; /* nothing is below the registers */
    else {
        size = 8 - loc - 4 * n;
        size = (((size < 0 ? 0 : size) + 4 * n + 7) & -8) - 4 * n;
    }
    /* sp is a multiple of 8 for a call, and for what alloca() gives */
    if ((4 * n + size) & 7 && (func_uses_lr || func_moves_sp))
        list |= 1 << 3, n++;
    to_fp = 4 * n - 8 - FP_TO;

    flags_free();
    if (func_uses_fp && (func_moves_sp || func_has_asm || size > 508)) {
        add_const(FP, FP, -to_fp);
        mov(T2_SP, FP);
    } else if (size)
        gadd_sp(size);
    if (!func_uses_lr) {
        pop_regs(list, func_nb_saved * 4);
        ot(t2_bx(0, T2_LR));
    } else if (func_nb_saved) {
        pop_regs(list & ~(1u << T2_LR), 0);
        ot(t2_mem_wb(T2_LDR, 0, T2_PC, T2_SP, 4 + func_nb_saved * 4));
    } else
        ot(t2_memm(1, 0, 1, T2_SP, (list & ~(1u << T2_LR)) | 1u << T2_PC));

    x = push_regs(list);
    if (x)
        put_t2(at, x), x = t2_narrow(x, 0, 0);
    add_jump(at, at, IS_FRAME, 4)->frame = x;
    at += 4;
    x = !func_uses_fp ? 0 : t2_dp_imm(T2_SUB, 0, FP, T2_SP, -to_fp);
    if (x)
        put_t2(at, x);
    add_jump(at, at, IS_FRAME, 4)->frame = x;
    func_sub_sp_offset = at + 4;
    loc = -size; /* what is left to be done */
}

static int jump_order(const void *a, const void *b)
{
    return ((const struct jump *)a)->at - ((const struct jump *)b)->at;
}

/* how many of the jumps are before a place */
static int jumps_before(int at)
{
    int a = 0, b = nb_jumps, m;
    while (a < b)
        if (jumps[m = (a + b) / 2].at < at)
            a = m + 1;
        else
            b = m;
    return a;
}

/* where the code from 'at' has gone; 'gone' has the bytes taken away */
static int moved(const int *gone, int at)
{
    return at - gone[jumps_before(at)];
}

/* Make every jump as short as its distance allows, which is 0 bytes for one to
   the next instruction, and close the gaps. A jump starts without bytes and
   grows while it doesn't reach; none has to shrink again, as others only grow.
   A comparison with 0 before a jump is a part of it: they are 0 bytes, or 2 as
   cbz or cbnz, which go forward only and up to 126 bytes, or both stand. */
static void short_jumps(void)
{
    uint8_t *code = cur_text_section->data;
    Section *rel = cur_text_section->reloc;
    int i, off, size, again, from, to, *gone;
    struct jump *j;
    ElfW(Sym) *sym;
    ElfW_Rel *r;
    Sym *s;

    if (func_fixed || tcc_state->do_debug || tcc_state->test_coverage)
        return;
    qsort(jumps, nb_jumps, sizeof *jumps, jump_order);
    for (i = 0; i < nb_zeros; i++) {
        int at = zeros[i].at, n = jumps_before(at);
        j = &jumps[n];
        if (n < nb_jumps && j->at == at && j->cond < 2
            && read16le(code + at - 2) == (0x2800 | zeros[i].reg << 8))
            j->at -= 2, j->old += 2, j->zero = 1 + zeros[i].reg;
    }
    gone = tcc_mallocz((nb_jumps + 1) * sizeof *gone);
    for (i = 0; i < nb_jumps; i++) {
        j = &jumps[i];
        j->k = jumps_before(j->to);
        if (j->cond == IS_FRAME)
            j->size = !j->frame ? 0 : j->frame < 0x10000 ? 2 : 4;
        if (i && j->at < j[-1].at + j[-1].old)
            tcc_error("compiler error! two jumps in one place");
        if (j->k && j->to < jumps[j->k - 1].at + jumps[j->k - 1].old)
            tcc_error("compiler error! a jump into another");
    }
    do {
        again = 0;
        for (i = 0; i < nb_jumps; i++)
            gone[i + 1] = gone[i] + jumps[i].old - jumps[i].size;
        for (i = 0; i < nb_jumps; i++) {
            j = &jumps[i];
            if (j->cond == IS_FRAME)
                continue;
            from = j->at - gone[i], to = j->to - gone[j->k];
            off = to - (from + 4);
            size = j->cond == 14 ? 2048 : 256;
            if (j->zero) {
                int n = to - from - j->size; /* bytes between it and the target */
                if (j->to <= j->at)
                    size = to - (from + 6) >= -256 ? 4 : 6;
                else
                    size = !n ? 0 : n <= 128 ? 2 : n <= 256 ? 4 : 6;
            } else
                size = to == from && j->to > j->at ? 0 : off >= -size && off < size ? 2 : 4;
            if (size > j->size)
                j->size = size, again = 1;
        }
    } while (again);

    from = to = func_start;
    for (i = 0; i <= nb_jumps; i++) {
        uint32_t x;
        size = (i < nb_jumps ? jumps[i].at : ind) - from;
        memmove(code + to, code + from, size);
        from += size, to += size;
        if (i == nb_jumps)
            break;
        j = &jumps[i];
        size = j->size;
        from += j->old;
        if (j->zero && size > 2) {
            write16le(code + to, 0x2800 | (j->zero - 1) << 8); /* cmp rn, #0 */
            to += 2, size -= 2;
        }
        off = j->to - gone[j->k] - (to + 4);
        if (j->cond == IS_FRAME)
            x = j->frame;
        else if (j->zero && j->size == 2)
            x = t2_cbz(j->cond, j->zero - 1, off);
        else if (size == 2)
            x = j->cond == 14 ? 0xe000 | (off >> 1 & 0x7ff) : 0xd000 | j->cond << 8 | (off >> 1 & 0xff);
        else
            x = j->cond == 14 ? t2_b(0, off) : t2_bcc(j->cond, off);
        if (size && x == T2_NO)
            no_encoding();
        if (size == 2)
            write16le(code + to, x);
        else if (size == 4)
            put_t2(to, x);
        to += size;
    }

    /* all that knows a place in the code */
    if (rel)
        for (r = (ElfW_Rel *)(rel->data + func_relocs); r < (ElfW_Rel *)(rel->data + rel->data_offset); r++)
            r->r_offset = moved(gone, r->r_offset);
    for (sym = (ElfW(Sym) *)(symtab_section->data + func_syms); sym < (ElfW(Sym) *)(symtab_section->data + symtab_section->data_offset); sym++)
        if (sym->st_shndx == cur_text_section->sh_num)
            sym->st_value = moved(gone, sym->st_value & ~1) | (sym->st_value & 1);
    for (s = global_label_stack; s; s = s->prev)
        s->jind = moved(gone, s->jind);
    ind = to;
    tcc_free(gone);
}

/* generate function epilog */
void gfunc_epilog(void)
{
    int size, at;
    uint32_t x;

    if (is_float(func_vt.t))
        ot(is_dbl(func_vt.t) ? t2_vmov_core2(1, 0, 0, 1) : t2_vmov_core(1, 0, 0));
    if (func_new_frame) {
        leave_frame();
        size = -loc;
    } else {
        flags_free();
        add_const(FP, FP, FP_TO);
        mov(T2_SP, FP);
        if (func_nb_saved) {
            ot(t2_mem_wb(T2_LDR, 0, FP, T2_SP, 4));
            ot(t2_mem_wb(T2_LDR, 0, T2_PC, T2_SP, 4 + func_nb_saved * 4));
        } else
            ot(t2_memm(1, 0, 1, T2_SP, 1 << FP | 1 << T2_PC));

        if (tcc_state->fdpic && loc == func_base_at && !func_keeps_base)
            loc = 0;
        size = (-loc + 7) & -8;
    }
    if (nocode_wanted)
        return;
    at = func_sub_sp_offset;
    if (tcc_state->fdpic) {
        x = func_keeps_base ? t2_mem_imm(T2_STR, BASE, FP, FP_TO + func_base_at) : 0;
        if (x)
            put_t2(at + 4, x);
        add_jump(at + 4, at + 4, IS_FRAME, 4)->frame = x;
    }
    x = 0;
    if (size > 4095) {
        /* too large for one instruction: it is done here */
        put_t2(at, t2_b(0, ind - (at + 4)));
        load_const(IP, size);
        ot(t2_dp_reg(T2_SUB, 0, T2_SP, T2_SP, IP, T2_LSL, 0));
        ot(t2_b(0, at + 4 - (ind + 4)));
        func_fixed = 1;
    } else if (size) {
        x = t2_const(size) >= 0 ? t2_dp_imm(T2_SUB, 0, T2_SP, T2_SP, size)
            : t2_addw(1, T2_SP, T2_SP, size);
        put_t2(at, x);
        x = t2_narrow(x, 0, 0);
    }
    add_jump(at, at, IS_FRAME, 4)->frame = x;
    short_jumps();
}

ST_FUNC void gen_fill_nops(int bytes)
{
    if (bytes & 1)
        g(0);
    if (bytes & 2)
        ot(T2_NOP);
    for (bytes &= ~3; bytes > 0; bytes -= 4)
        ot(T2_NOP_W);
}

/******************************************************/
/* Jumps whose target isn't known yet are in a list: in the place of each is
   its condition in the upper four bits, 14 for always, and half the address of
   the next one, 0 at the end. */

#define LINK_NEXT(x) (int)(((x) & 0x0fffffff) << 1)

static int gjmp_link(int cond, int t)
{
    int r = ind, zero = cond < 2 && ind == zero_end;
    if (nocode_wanted)
        return t;
    if (t & ~0x1ffffffe)
        tcc_error("compiler error! jump list");
    if (cond < 14)
        flags_use();
    if (zero) {
        if (nb_zeros == zeros_room)
            zeros = tcc_realloc(zeros, (zeros_room = zeros_room * 2 + 64) * sizeof *zeros);
        zeros[nb_zeros].at = r, zeros[nb_zeros++].reg = zero_reg;
        zero_last = 1;
    }
    o32('t', (uint32_t)cond << 28 | t >> 1);
    return r;
}

/* output a symbol and patch all calls to it */
void gsym_addr(int t, int a)
{
    uint32_t x;
    int off, cond;

    if (t && a == ind)
        gen_place();
    while (t) {
        x = read32le(cur_text_section->data + t);
        cond = x >> 28;
        off = a - (t + 4);
        if (!off)
            x = T2_NOP_W; /* to the next instruction */
        else
            x = cond == 14 ? t2_b(0, off) : t2_bcc(cond, off);
        if (x == T2_NO)
            tcc_error("function too large: a jump over %d bytes", off);
        off = LINK_NEXT(read32le(cur_text_section->data + t));
        put_t2(t, x);
        add_jump(t, a, cond, 4);
        t = off;
    }
}

/* generate a jump to a label */
ST_FUNC int gjmp(int t)
{
    return gjmp_link(14, t);
}

/* generate a jump to a fixed address */
ST_FUNC void gjmp_addr(int a)
{
    int off = a - (ind + 4);
    if (!nocode_wanted)
        add_jump(ind, a, 14, off >= -2048 && off < 2048 ? 2 : 4);
    emit(off >= -2048 && off < 2048 ? 0xe000 | (off >> 1 & 0x7ff) : t2_b(0, off));
}

ST_FUNC int gjmp_cond(int op, int t)
{
    return gjmp_link(mapcc(op), t);
}

ST_FUNC int gjmp_append(int n, int t)
{
    uint8_t *p;
    int at, next;

    if (!n)
        return t;
    for (at = n; ; at = next) {
        p = cur_text_section->data + at;
        next = LINK_NEXT(read32le(p));
        if (!next)
            break;
    }
    write32le(p, (read32le(p) & 0xf0000000) | t >> 1);
    return n;
}

/******************************************************/
/* integers */

static int is_const(SValue *sv)
{
    return (sv->r & (VT_VALMASK | VT_LVAL | VT_SYM)) == VT_CONST;
}

/* rd = rn op c in one instruction, or T2_NO */
static uint32_t op_const(int op, int s, int rd, int rn, uint32_t c)
{
    uint32_t x = t2_dp_imm(op, s, rd, rn, c);
    if (x != T2_NO)
        return x;
    switch (op) {
    case T2_ADD: /* with c from 0x80000000 up too the carry is the same */
    case T2_SUB:
        x = t2_dp_imm(op ^ T2_ADD ^ T2_SUB, s, rd, rn, -c);
        if (x == T2_NO && !s)
            x = t2_addw(op == T2_SUB, rd, rn, c);
        if (x == T2_NO && !s)
            x = t2_addw(op == T2_ADD, rd, rn, -c);
        return x;
    case T2_ADC:
    case T2_SBC:
        return t2_dp_imm(op ^ T2_ADC ^ T2_SBC, s, rd, rn, ~c);
    case T2_AND:
        return t2_dp_imm(T2_BIC, s, rd, rn, ~c);
    case T2_ORR:
        return t2_dp_imm(T2_ORN, s, rd, rn, ~c);
    case T2_EOR:
        if (c == 0xffffffff && !s)
            return t2_dp_reg(T2_ORN, 0, rd, T2_PC, rn, T2_LSL, 0);
    }
    return T2_NO;
}

/* the operand on top in a register, which must not be changed */
static int one_int(void)
{
    int r = var_reg(vtop);
    return intr(r >= 0 ? r : gv(RC_INT));
}

/* the two operands in registers; *a and *b get their numbers */
static void two_ints(int *a, int *b)
{
    int va = var_reg(vtop - 1), vb = var_reg(vtop);

    if (va < 0 && vb < 0) {
        gv2(RC_INT, RC_INT);
        va = vtop[-1].r, vb = vtop[0].r;
    } else if (va < 0) {
        vswap();
        va = gv(RC_INT);
        vswap();
    } else if (vb < 0)
        vb = gv(RC_INT);
    *a = intr(va);
    *b = intr(vb);
}

/* a register for the result, which may be that of an operand */
static int result_reg(void)
{
    return intr(vtop[-1].r = get_reg_ex(RC_INT, two2mask(vtop[-1].r, vtop[0].r)));
}

/* the register (TREG_...) with this number */
static int value_reg(int n)
{
    int r = TREG_R0;
    while (intr(r) != n)
        r = r == TREG_R12 ? TREG_VAR : r + 1;
    return r;
}

/* Is the register used by just one value on the stack? */
static int used_once(int r)
{
    SValue *p;
    int n = 0;

    for (p = vstack; p <= vtop; p++)
        n += (p->r & VT_VALMASK) == r || p->r2 == r;
    return n == 1;
}

/* One of the two operands is what was just shifted: takes that back, and
   returns by how much; less than 0 for the first operand. */
static int take_shift(void)
{
    int i;

    for (i = -1; i <= 0; i++)
        if (!nocode_wanted && shifted.end == ind && vtop[i].r == shifted.reg
            && !(vtop[i].type.t & VT_BITFIELD) && used_once(shifted.reg)) {
            ind = shifted.at;
            shifted.end = 0;
            vtop[i].r = shifted.from;
            return i ? -shifted.n : shifted.n;
        }
    return 0;
}

/* 'reg' was just made by an addition that began at 'at': n is the base's
   number */
static void sum_is(int at, int reg, int n, int index, int c)
{
    sum.end = nocode_wanted ? 0 : ind;
    sum.at = at, sum.reg = reg, sum.base = value_reg(n), sum.index = index, sum.c = c;
}

/* The value on top has become an lvalue. If its address is a sum from just now,
   the load or store computes that itself. */
ST_FUNC void gen_index_take(void)
{
    int bt = vtop->type.t & VT_BTYPE;

    if (nocode_wanted || sum.end != ind || !ind || (vtop->r & (VT_VALMASK | VT_LVAL | VT_INDEX)) != (sum.reg | VT_LVAL)
        || vtop->type.t & (VT_BITFIELD | VT_ARRAY | VT_VLA)
#ifdef CONFIG_TCC_BCHECK
        || vtop->r & VT_MUSTBOUND
#endif
        || !used_once(sum.reg))
        return;
    if (bt != VT_INT && bt != VT_PTR && bt != VT_BYTE && bt != VT_SHORT && bt != VT_BOOL
        && (sum.index != VT_CONST || (bt != VT_FLOAT && bt != VT_DOUBLE && bt != VT_LLONG)))
        return;
    if (sum.index == VT_CONST && (sum.c < -255 || sum.c > 4095 - 4))
        return;
    ind = sum.at;
    sum.end = 0;
    vtop->r = (vtop->r & ~VT_VALMASK) | VT_INDEX | sum.base;
    vtop->r2 = sum.index;
    vtop->c.i = sum.c;
    vtop->sym = NULL;
}

/* The address on top, of an lvalue in a register, grows by c. 0 when the sum
   has to be computed. */
ST_FUNC int gen_index_more(int c)
{
    int old = vtop->r & VT_INDEX ? vtop->c.i : 0;

    if ((vtop->r & VT_VALMASK) >= VT_CONST || !(vtop->r & VT_LVAL)
        || (vtop->r & VT_INDEX && vtop->r2 != VT_CONST) || old + c < -255 || old + c > 4095 - 4)
        return 0;
    vtop->r |= VT_INDEX;
    vtop->r2 = VT_CONST;
    vtop->c.i = old + c;
    return 1;
}

/* rd = the address of an lvalue with VT_INDEX */
static void index_addr(int rd, SValue *sv)
{
    int n = intr(sv->r & VT_VALMASK);

    if (sv->r2 < VT_CONST)
        ot(t2_dp_reg(T2_ADD, 0, rd, n, intr(sv->r2), T2_LSL, sv->c.i));
    else
        add_const(rd, n, sv->c.i);
}

/* The address on top is wanted in a register of its own. */
ST_FUNC void gen_index_addr(void)
{
    int r = get_reg_ex(RC_INT, two2mask(vtop->r, vtop->r2 < VT_CONST ? vtop->r2 : vtop->r));

    if (!(vtop->r & VT_INDEX))
        return; /* it was put aside for that */
    index_addr(intr(r), vtop);
    vtop->r = (vtop->r & ~(VT_VALMASK | VT_INDEX)) | r;
    vtop->r2 = VT_CONST;
    vtop->c.i = 0;
}

/* Puts the address of such an lvalue aside, in the frame at c. */
ST_FUNC void gen_index_save(SValue *sv, int c)
{
    int off = in_fp(c);

    if (t2_mem_imm(T2_STR, T2_LR, FP, off) != T2_NO) {
        index_addr(take_lr(), sv);
        ot(t2_mem_imm(T2_STR, T2_LR, FP, off));
        return;
    }
    ot(t2_mem_wb(T2_STR, 1, 0, T2_SP, -4));
    index_addr(0, sv);
    add_const(take_lr(), FP, off);
    ot(t2_mem_imm(T2_STR, 0, T2_LR, 0));
    ot(t2_mem_wb(T2_LDR, 0, 0, T2_SP, 4));
}

/* generate an integer binary operation */
void gen_opi(int op)
{
    int a, b, o = 0, s = 0, shift = -1, c, d, n = 0, at;

    switch (op) {
    case '+':       o = T2_ADD; break;
    case '-':       o = T2_SUB; break;
    case TOK_ADDC1: o = T2_ADD, s = 1; break; /* add with carry generation */
    case TOK_SUBC1: o = T2_SUB, s = 1; break; /* sub with carry generation */
    case TOK_ADDC2: o = T2_ADC; break; /* add with carry use */
    case TOK_SUBC2: o = T2_SBC; break; /* sub with carry use */
    case '&':       o = T2_AND; break;
    case '^':       o = T2_EOR; break;
    case '|':       o = T2_ORR; break;
    case TOK_SHL:   shift = T2_LSL; break;
    case TOK_SHR:   shift = T2_LSR; break;
    case TOK_SAR:   shift = T2_ASR; break;
    case '*':
        two_ints(&a, &b);
        ot(t2_mul(result_reg(), a, b));
        vtop--;
        return;
    case '/':
    case TOK_PDIV:
    case TOK_UDIV:
        two_ints(&a, &b);
        ot(t2_div(op == TOK_UDIV, result_reg(), a, b));
        vtop--;
        return;
    case '%':
    case TOK_UMOD:
        two_ints(&a, &b);
        d = result_reg(); /* first, as it can put a value aside by lr */
        c = take_reg(a); /* 'a' may be on the stack no more */
        ot(t2_div(op == TOK_UMOD, c, a, b));
        ot(t2_mla(1, d, c, b, a));
        vtop--;
        return;
    case TOK_UMULL:
        two_ints(&a, &b);
        vtop[-1].r2 = get_reg(RC_INT);
        c = intr(vtop[-1].r2);
        vtop[-1].r = get_reg_ex(RC_INT, regmask(vtop[-1].r));
        vtop--;
        ot(t2_mull(1, 0, intr(vtop->r), c, a, b));
        return;
    default:
        if (op < TOK_ULT || op > TOK_GT)
            tcc_error("gen_opi %i unimplemented!", op);
        o = T2_SUB, s = 1;
        break;
    }

    if (is_const(&vtop[-1]) && o == T2_SUB && op < TOK_ULT) {
        vswap();
        o = T2_RSB;
    }
    if (is_const(vtop)) {
        c = vtop->c.i;
        /* an offset to what has one just now: both at once */
        if (op == '+' && !nocode_wanted && sum.end == ind && sum.index == VT_CONST
            && vtop[-1].r == sum.reg && used_once(sum.reg)
            && op_const(T2_ADD, 0, 0, 0, (uint32_t)sum.c + c) != T2_NO) {
            ind = sum.at, sum.end = 0;
            vtop[-1].r = sum.base;
            c += sum.c;
        }
        if (shift >= 0) {
            c &= 31;
            vswap();
            a = one_int();
            vswap();
            b = intr(vtop[-1].r = get_reg_ex(RC_INT, regmask(vtop[-1].r)));
            n = ind;
            ot(t2_dp_reg(T2_ORR, 0, b, T2_PC, a, c ? shift : T2_LSL, c));
            vtop--;
            shifted.end = shift == T2_LSL && c >= 1 && c <= 3 && !nocode_wanted ? ind : 0;
            shifted.at = n, shifted.reg = vtop->r, shifted.from = value_reg(a), shifted.n = c;
            return;
        }
        if (op_const(o, s, 0, 0, c) != T2_NO) {
            vswap();
            a = one_int();
            vswap();
            if (op >= TOK_ULT && op <= TOK_GT)
                b = T2_PC; /* only the flags */
            else
                b = intr(vtop[-1].r = get_reg_ex(RC_INT, regmask(vtop[-1].r)));
            n = ind;
            ot(op_const(o, s, b, a, c));
            if (op == '+' || (op == '-' && o == T2_SUB))
                sum_is(n, vtop[-1].r, a, VT_CONST, op == '+' ? c : -(uint32_t)c);
            if (b == T2_PC && !c && a < 8 && !nocode_wanted)
                zero_end = ind, zero_reg = a;
            goto done;
        }
    }
    if (op == '+')
        n = take_shift();
    two_ints(&a, &b);
    if (n < 0) { /* the first one is shifted */
        c = a, a = b, b = c, n = -n;
    }
    if (shift >= 0) {
        ot(t2_shift_reg(shift, 0, result_reg(), a, b));
        vtop--;
        return;
    }
    if (op >= TOK_ULT && op <= TOK_GT)
        c = T2_PC;
    else
        c = result_reg();
    at = ind;
    ot(t2_dp_reg(o, s, c, a, b, T2_LSL, n));
    if (op == '+')
        sum_is(at, vtop[-1].r, a, value_reg(b), n);
done:
    vtop--;
    if (op >= TOK_ULT && op <= TOK_GT)
        vset_VT_CMP(op);
}

/* Adds c to the variable in 'r', which is on top of the stack. That becomes
   the new value, or the old one ('post'). */
ST_FUNC void gen_inc_var(int r, int post, int c)
{
    int n = intr(r);

    if (post) {
        gv(RC_INT);
        inc_mov = ind - 2;
    } else
        vtop->r = r;
    if (op_const(T2_ADD, 0, n, n, c) != T2_NO)
        ot(op_const(T2_ADD, 0, n, n, c));
    else
        add_const(n, n, c);
    inc_end = post && !nocode_wanted ? ind : 0;
}

/* Something keeps 'ind' as a place in the code, a label or the end of a jump:
   the code in front of it must not get shorter any more. */
ST_FUNC void gen_place(void)
{
    inc_end = shifted.end = sum.end = last.end = 0;
}

/* Nobody wants the value on top of the stack. If it is the old one from just
   now, 'i++;', the copy goes. */
ST_FUNC void gen_inc_unused(void)
{
    uint8_t *code = cur_text_section ? cur_text_section->data : NULL;

    if (!code || nocode_wanted || !inc_end || ind != inc_end || vtop->r > TREG_R12
        || (read16le(code + inc_mov) & 0xff87) != (0x4600 | (intr(vtop->r) & 8) << 4 | (intr(vtop->r) & 7)))
        return;
    memmove(code + inc_mov, code + inc_mov + 2, ind - inc_mov - 2);
    ind -= 2;
    inc_end = 0;
}

/******************************************************/
/* floating point */

static int is_zero(SValue *sv)
{
    if (!is_const(sv))
        return 0;
    return is_dbl(sv->type.t) ? sv->c.d == 0.0 : sv->c.f == 0.f;
}

/* calls a run time function that takes the top 'n' values and returns 't' */
static void call_helper(int func, int n, int t)
{
    CType *type = (t & VT_BTYPE) == VT_FLOAT ? &func_float_type
                : is_float(t) ? &func_double_type : &func_old_type;
    vpushsym(type, external_helper_sym(func));
    vrott(n + 1);
    gfunc_call(n);
    vpushi(0);
    vtop->type.t = t;
    vtop->r = is_float(t) ? REG_FRET : REG_IRET;
    if ((t & VT_BTYPE) == VT_LLONG)
        vtop->r2 = REG_IRE2;
}

/* generate a floating point operation 'v = t1 op t2' instruction. The
   two operands are guaranteed to have the same floating point type */
void gen_opf(int op)
{
    int t = vtop->type.t & VT_BTYPE, dbl = is_dbl(t), a, b, d, o;

    if (op == TOK_NEG) {
        /* only the sign, which for a double is in the upper half */
        a = vfpr(gv(RC_FLOAT));
        d = vfpr(vtop->r = get_reg_ex(RC_FLOAT, regmask(vtop->r)));
        if (dbl && a != d)
            ot(t2_vun(T2_VMOV, d * 2, a * 2));
        ot(t2_vun(T2_VNEG, d * 2 + dbl, a * 2 + dbl));
        return;
    }
    if (op >= TOK_ULT && op <= TOK_GT) {
        if (dbl) {
            o = op == TOK_LT ? TOK___aeabi_dcmplt : op == TOK_LE ? TOK___aeabi_dcmple
                : op == TOK_GT ? TOK___aeabi_dcmpgt : op == TOK_GE ? TOK___aeabi_dcmpge
                : TOK___aeabi_dcmpeq;
            call_helper(o, 2, VT_INT);
            ot(t2_dp_imm(T2_SUB, 1, T2_PC, intr(gv(RC_INT)), 0));
            vset_VT_CMP(op == TOK_NE ? TOK_EQ : TOK_NE);
            return;
        }
        /* vcmpe complains about every NaN, vcmp not about quiet ones */
        o = op == TOK_EQ || op == TOK_NE ? T2_VCMP : T2_VCMPE;
        if (is_zero(vtop)) {
            vtop--;
            ot(t2_vcmp0(o == T2_VCMPE, vfpr(gv(RC_FLOAT)) * 2));
        } else {
            gv2(RC_FLOAT, RC_FLOAT);
            ot(t2_vun(o, vfpr(vtop[-1].r) * 2, vfpr(vtop[0].r) * 2));
            vtop--;
        }
        ot(T2_VMRS);
        /* false when one is a NaN, which sets C and V and clears N and Z */
        if (op == TOK_LT)
            op = TOK_ULT;
        else if (op == TOK_LE)
            op = TOK_ULE;
        vset_VT_CMP(op);
        return;
    }
    if (op != '+' && op != '-' && op != '*' && op != '/')
        tcc_error("unknown fp op %x!", op);
    if (dbl) {
        o = op == '+' ? TOK___aeabi_dadd : op == '-' ? TOK___aeabi_dsub
            : op == '*' ? TOK___aeabi_dmul : TOK___aeabi_ddiv;
        call_helper(o, 2, t);
        return;
    }
    o = op == '+' ? T2_VADD : op == '-' ? T2_VSUB : op == '*' ? T2_VMUL : T2_VDIV;
    gv2(RC_FLOAT, RC_FLOAT);
    a = vfpr(vtop[-1].r);
    b = vfpr(vtop[0].r);
    d = vfpr(vtop[-1].r = get_reg_ex(RC_FLOAT, two2mask(vtop[-1].r, vtop[0].r)));
    ot(t2_vop(o, d * 2, a * 2, b * 2));
    vtop--;
}

/* convert integers to fp 't' type. Must handle 'int', 'unsigned int'
   and 'long long' cases. */
ST_FUNC void gen_cvt_itof(int t)
{
    int u = vtop->type.t & VT_UNSIGNED, dbl, r, d;

    t &= VT_BTYPE;
    dbl = is_dbl(t);
    if ((vtop->type.t & VT_BTYPE) == VT_LLONG) {
        call_helper(dbl ? u ? TOK___floatundidf : TOK___floatdidf
                        : u ? TOK___floatundisf : TOK___floatdisf, 1, t);
    } else if (dbl) {
        if ((vtop->type.t & VT_BTYPE) != VT_INT)
            u = 0; /* a narrow one is in a register as int */
        call_helper(u ? TOK___aeabi_ui2d : TOK___aeabi_i2d, 1, t);
    } else {
        r = intr(gv(RC_INT));
        d = vfpr(vtop->r = get_reg(RC_FLOAT)) * 2;
        ot(t2_vmov_core(0, d, r));
        ot(t2_vun(u ? T2_VCVT_F_U : T2_VCVT_F_S, d, d));
    }
}

/* convert fp to int 't' type */
ST_FUNC void gen_cvt_ftoi(int t)
{
    int u = t & VT_UNSIGNED, dbl = is_dbl(vtop->type.t), d;

    t &= VT_BTYPE;
    if (t == VT_LLONG) {
        call_helper(dbl ? u ? TOK___fixunsdfdi : TOK___fixdfdi
                        : u ? TOK___fixunssfdi : TOK___fixsfdi, 1, t | u);
    } else if (dbl) {
        call_helper(u ? TOK___aeabi_d2uiz : TOK___aeabi_d2iz, 1, VT_INT | u);
    } else {
        d = vfpr(gv(RC_FLOAT)) * 2;
        /* the register's value is gone after this */
        vtop->r = get_reg_ex(RC_FLOAT, regmask(vtop->r));
        ot(t2_vun(u ? T2_VCVT_U_F : T2_VCVT_S_F, vfpr(vtop->r) * 2, d));
        d = vfpr(vtop->r) * 2;
        vtop->r = get_reg(RC_INT);
        ot(t2_vmov_core(1, d, intr(vtop->r)));
    }
}

/* convert from one floating point type to another */
void gen_cvt_ftof(int t)
{
    t &= VT_BTYPE;
    if (is_dbl(vtop->type.t) == is_dbl(t))
        gv(RC_FLOAT);
    else
        call_helper(is_dbl(t) ? TOK___aeabi_f2d : TOK___aeabi_d2f, 1, t);
}

/******************************************************/

/* increment tcov counter */
ST_FUNC void gen_increment_tcov(SValue *sv)
{
    int r1, r2;

    vpushv(sv);
    vtop->r = r1 = get_reg(RC_INT);
    r2 = intr(get_reg(RC_INT));
    r1 = intr(r1);
    sym_addr(r1, sv->sym, 0);
    ot(t2_mem_imm(T2_LDR, r2, r1, 0));
    ot(t2_dp_imm(T2_ADD, 1, r2, r2, 1));
    ot(t2_mem_imm(T2_STR, r2, r1, 0));
    ot(t2_mem_imm(T2_LDR, r2, r1, 4));
    ot(t2_dp_imm(T2_ADC, 0, r2, r2, 0));
    ot(t2_mem_imm(T2_STR, r2, r1, 4));
    vpop();
}

/* computed goto support */
void ggoto(void)
{
    ot(t2_mov_pc(intr(gv(RC_INT))));
    vtop--;
}

/* Save the stack pointer onto the stack and return the location of its address */
ST_FUNC void gen_vla_sp_save(int addr)
{
    mem(T2_STR, T2_SP, FP, in_fp(addr));
}

/* Restore the SP from a location on the stack */
ST_FUNC void gen_vla_sp_restore(int addr)
{
    mem(T2_LDR, T2_SP, FP, in_fp(addr));
    func_moves_sp = 1;
}

/* Subtract from the stack pointer, and push the resulting value onto the stack */
ST_FUNC void gen_vla_alloc(CType *type, int align)
{
    int r = intr(gv(RC_INT)), k;

    func_moves_sp = 1;
    if (align < 8)
        align = 8;
    if (align & (align - 1))
        tcc_error("alignment is not a power of 2: %i", align);
    for (k = 0; 1 << k < align; k++)
        ;
    ot(t2_dp_reg(T2_SUB, 0, r, T2_SP, r, T2_LSL, 0));
    ot(t2_bfi(r, T2_PC, 0, k)); /* the low bits to 0 */
    mov(T2_SP, r);
    vpop();
}

/* end of Thumb-2 code generator */
/*************************************************************/
#endif
/*************************************************************/
