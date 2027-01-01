#ifdef TARGET_DEFS_ONLY

#define EM_TCC_TARGET EM_ARM

/* relocation type for 32 bit data relocation */
#define R_DATA_32   R_ARM_ABS32
#define R_DATA_PTR  R_ARM_ABS32
#define R_JMP_SLOT  R_ARM_JUMP_SLOT
#define R_GLOB_DAT  R_ARM_GLOB_DAT
#define R_COPY      R_ARM_COPY
#define R_RELATIVE  R_ARM_RELATIVE

#define R_NUM       R_ARM_NUM

#define ELF_START_ADDR 0x00010000
#define ELF_PAGE_SIZE  0x10000

#define PCRELATIVE_DLLPLT 1
#define RELOCATE_DLLPLT 1

#else /* !TARGET_DEFS_ONLY */

#include "tcc.h"

#ifdef NEED_RELOC_TYPE
/* Returns 1 for a code relocation, 0 for a data relocation. For unknown
   relocations, returns -1. */
ST_FUNC int code_reloc (int reloc_type)
{
    switch (reloc_type) {
	case R_ARM_MOVT_ABS:
	case R_ARM_MOVW_ABS_NC:
	case R_ARM_THM_MOVT_ABS:
	case R_ARM_THM_MOVW_ABS_NC:
	case R_ARM_THM_MOVT_PREL:
	case R_ARM_THM_MOVW_PREL_NC:
	case R_ARM_ABS32:
	case R_ARM_REL32:
	case R_ARM_GOTPC:
	case R_ARM_GOTOFF:
	case R_ARM_GOT32:
	case R_ARM_GOT_PREL:
	case R_ARM_COPY:
	case R_ARM_GLOB_DAT:
	case R_ARM_NONE:
	case R_ARM_TARGET1:
	case R_ARM_MOVT_PREL:
	case R_ARM_MOVW_PREL_NC:
	case R_ARM_TLS_LE32:
	case R_ARM_THM_GOT_BREL12:
	case R_ARM_THM_MOVW_BREL_NC:
	case R_ARM_THM_MOVT_BREL:
	case R_ARM_THM_MOVW_BREL:
	case R_ARM_THM_NEAR_BREL12:
	case R_ARM_THM_FUNCDESC_BREL:
	case R_ARM_THM_FUNCDESC_GOT:
	case R_ARM_FUNCDESC:
	case R_ARM_FUNCDESC_VALUE:
            return 0;

        case R_ARM_PC24:
        case R_ARM_CALL:
	case R_ARM_JUMP24:
	case R_ARM_PLT32:
	case R_ARM_THM_PC22:
	case R_ARM_THM_JUMP24:
	case R_ARM_THM_JUMP19:
	case R_ARM_PREL31:
	case R_ARM_V4BX:
	case R_ARM_JUMP_SLOT:
            return 1;
    }
    return -1;
}

/* Returns an enumerator to describe whether and when the relocation needs a
   GOT and/or PLT entry to be created. See tcc.h for a description of the
   different values. */
ST_FUNC int gotplt_entry_type (int reloc_type)
{
    switch (reloc_type) {
	case R_ARM_NONE:
	case R_ARM_COPY:
	case R_ARM_GLOB_DAT:
	case R_ARM_JUMP_SLOT:
	case R_ARM_TLS_LE32:
            return NO_GOTPLT_ENTRY;

        case R_ARM_PC24:
        case R_ARM_CALL:
	case R_ARM_JUMP24:
	case R_ARM_PLT32:
	case R_ARM_THM_PC22:
	case R_ARM_THM_JUMP24:
	case R_ARM_THM_JUMP19:
	case R_ARM_MOVT_ABS:
	case R_ARM_MOVW_ABS_NC:
	case R_ARM_THM_MOVT_ABS:
	case R_ARM_THM_MOVW_ABS_NC:
	case R_ARM_THM_MOVT_PREL:
	case R_ARM_THM_MOVW_PREL_NC:
	case R_ARM_PREL31:
	case R_ARM_ABS32:
	case R_ARM_REL32:
	case R_ARM_V4BX:
	case R_ARM_TARGET1:
	case R_ARM_MOVT_PREL:
	case R_ARM_MOVW_PREL_NC:
            return AUTO_GOTPLT_ENTRY;

	case R_ARM_GOTPC:
	case R_ARM_GOTOFF:
            return BUILD_GOT_ONLY;

	case R_ARM_GOT32:
	case R_ARM_GOT_PREL:
	case R_ARM_THM_GOT_BREL12:
            return ALWAYS_GOTPLT_ENTRY;

	/* -mfdpic: the table is there anyway, the descriptors are made by
	   make_func_descs() */
	case R_ARM_THM_MOVW_BREL_NC:
	case R_ARM_THM_MOVT_BREL:
	case R_ARM_THM_MOVW_BREL:
	case R_ARM_THM_NEAR_BREL12:
	case R_ARM_THM_FUNCDESC_BREL:
	case R_ARM_THM_FUNCDESC_GOT:
	case R_ARM_FUNCDESC:
	case R_ARM_FUNCDESC_VALUE:
            return NO_GOTPLT_ENTRY;
    }
    return -1;
}

#ifdef NEED_BUILD_GOT
ST_FUNC unsigned create_plt_entry(TCCState *s1, unsigned got_offset, struct sym_attr *attr)
{
    Section *plt = s1->plt;
    uint8_t *p;
    unsigned plt_offset;

    /* when building a DLL, GOT entry accesses must be done relative to
       start of GOT (see x86_64 example above)  */

    /* empty PLT: create PLT0 entry that push address of call site and
       jump to ld.so resolution routine (GOT + 8) */
    if (plt->data_offset == 0) {
        p = section_ptr_add(plt, 20);
        write32le(p,    0xe52de004); /* push {lr}         */
        write32le(p+4,  0xe59fe004); /* ldr lr, [pc, #4] */
        write32le(p+8,  0xe08fe00e); /* add lr, pc, lr    */
        write32le(p+12, 0xe5bef008); /* ldr pc, [lr, #8]! */
        /* p+16 is set in relocate_plt */
    }
    plt_offset = plt->data_offset;

    if (attr->plt_thumb_stub) {
        p = section_ptr_add(plt, 4);
        write32le(p,   0x4778); /* bx pc */
        write32le(p+2, 0x46c0); /* nop   */
    }
    p = section_ptr_add(plt, 16);
    /* save GOT offset for relocate_plt */
    write32le(p + 4, got_offset);
    return plt_offset;
}

/* relocate the PLT: compute addresses and offsets in the PLT now that final
   address for PLT and GOT are known (see fill_program_header) */
ST_FUNC void relocate_plt(TCCState *s1)
{
    uint8_t *p, *p_end;

    if (!s1->plt)
      return;

    p = s1->plt->data;
    p_end = p + s1->plt->data_offset;

    if (p < p_end) {
        int x = s1->got->sh_addr - s1->plt->sh_addr - 12;
        write32le(s1->plt->data + 16, x - 4);
        p += 20;
        while (p < p_end) {
            unsigned off;
            if (read32le(p) == 0x46c04778) /* PLT Thumb stub present */
                p += 4;
            /* The saved GOT offset and the PC-relative ADD both belong
               to the ARM entry after the optional Thumb veneer. */
            off = x + read32le(p + 4) + (s1->plt->data - p) + 4;
            write32le(p, 0xe28fc200 | ((off >> 28) & 0xf));      // add ip, pc, #0xN0000000
            write32le(p + 4, 0xe28cc600 | ((off >> 20) & 0xff)); // add ip, pc, #0xNN00000
            write32le(p + 8, 0xe28cca00 | ((off >> 12) & 0xff)); // add ip, ip, #0xNN000
            write32le(p + 12, 0xe5bcf000 | (off & 0xfff));	 // ldr pc, [ip, #0xNNN]!
            p += 16;
        }
    }

    if (s1->plt->reloc) {
        ElfW_Rel *rel;
        p = s1->got->data;
        for_each_elem(s1->plt->reloc, 0, rel, ElfW_Rel) {
            write32le(p + rel->r_offset, s1->plt->sh_addr);
	}
    }
}
#endif
#endif

/* the 16 bits in a Thumb movw or movt */
static int thm_mov_imm(unsigned char *ptr)
{
    int hi = read16le(ptr), lo = read16le(ptr + 2);
    return (hi & 0xf) << 12 | (hi >> 10 & 1) << 11 | (lo >> 12 & 7) << 8 | (lo & 0xff);
}

static void thm_set_mov_imm(unsigned char *ptr, unsigned x)
{
    write16le(ptr, (read16le(ptr) & 0xfbf0) | (x >> 12 & 0xf) | (x >> 11 & 1) << 10);
    write16le(ptr + 2, (read16le(ptr + 2) & 0x8f00) | (x >> 8 & 7) << 12 | (x & 0xff));
}

/* R_ARM_THM_NEAR_BREL12: the constant in a load, a store or an addw with r9, the
   register to *rt; -1 for any other instruction. */
ST_FUNC int thm_near(unsigned char *ptr, int *rt)
{
    int a = read16le(ptr), b = read16le(ptr + 2), r;

    if ((a & 0xfbff) == 0xf209 && !(b & 0x8000)) {
        r = b >> 8 & 15;
        b = (a & 0x400) << 1 | (b & 0x7000) >> 4 | (b & 0xff);
    } else if (a == 0xf8d9 || a == 0xf899 || a == 0xf8b9 || a == 0xf999 || a == 0xf9b9
               || a == 0xf8c9 || a == 0xf889 || a == 0xf8a9) {
        r = b >> 12;
        b &= 0xfff;
    } else
        return -1;
    if (r == 13 || r == 15)
        return -1;
    if (rt)
        *rt = r;
    return b;
}

/* -mfdpic: all that is counted from the start of the module's table, which is
   in r9, and the descriptors of functions */
static void relocate_fdpic(TCCState *s1, int sym_index, int type, unsigned char *ptr, addr_t val)
{
    ElfW(Sym) *sym = (ElfW(Sym) *)symtab_section->data + sym_index;
    const char *name = (char *)symtab_section->link->data + sym->st_name;
    struct sym_attr *attr = get_sym_attr(s1, sym_index, 0);
    addr_t base, desc = 0;

    if (!s1->fdpic || !s1->got || !s1->func_descs) {
        tcc_error_noabort("'%s' is used as in an object file made with -mfdpic", name);
        return;
    }
    base = s1->got->sh_addr;
    if (attr && attr->func_desc)
        desc = s1->func_descs->sh_addr + attr->func_desc - 1;
    switch (type) {
    case R_ARM_FUNCDESC_VALUE: /* the second word is the loader's */
        add32le(ptr, val);
        return;
    case R_ARM_FUNCDESC: /* a weak function that nobody has is 0 */
        if (desc && !attr->func_dyn)
            add32le(ptr, desc);
        return;
    case R_ARM_THM_GOT_BREL12:
    case R_ARM_THM_FUNCDESC_GOT:
        val = !attr ? 0 : type == R_ARM_THM_GOT_BREL12 ? attr->got_offset : attr->func_got;
        if (!val)
            tcc_error_noabort("'%s' has no entry in the table of addresses", name);
        else if (val > 4095)
            tcc_error_noabort("the table of addresses is too long: '%s' is at %u, 4095 is the most", name, (unsigned)val);
        write16le(ptr + 2, (read16le(ptr + 2) & 0xf000) | (val & 0xfff));
        return;
    case R_ARM_THM_FUNCDESC_BREL:
        /* a call by fdpic_plt() alone has no entry in the table, but a descriptor of its own */
        if (attr && attr->func_dyn && attr->func_got) {
            /* movw rd, #n and add rd, r9: the address is known to the loader
               only, so they become ldr.w rd, [r9, #n] and nop */
            int rd = read16le(ptr + 2) >> 8 & 15;
            if ((read16le(ptr) & 0xfbf0) != 0xf240
                || read16le(ptr + 4) != (0x4448 | (rd & 8) << 4 | (rd & 7)) || attr->func_got > 4095) {
                tcc_error_noabort(attr->func_got > 4095 ? "the table of addresses is too long: '%s' is behind 4095"
                    : "the address of '%s' is known only when the program starts: not by this instruction", name);
                return;
            }
            write16le(ptr, 0xf8d9);
            write16le(ptr + 2, rd << 12 | attr->func_got);
            write16le(ptr + 4, 0xbf00);
            return;
        }
        val = desc;
        break;
    }
    if (sym->st_shndx == SHN_UNDEF && !desc) {
        tcc_error_noabort("the address of weak '%s' is taken as if it were defined", name);
        return;
    }
    if (type == R_ARM_THM_NEAR_BREL12) {
        int c = thm_near(ptr, NULL);
        val += c - base;
        if (c < 0 || val > 4095)
            tcc_error_noabort(c < 0 ? "'%s' is found from r9 by an instruction that can't do that"
                : "'%s' is too far from the start of the data", name);
        else if ((read16le(ptr) & 0xfbff) == 0xf209) {
            write16le(ptr, (read16le(ptr) & 0xfbff) | (val & 0x800) >> 1);
            write16le(ptr + 2, (read16le(ptr + 2) & 0x8f00) | (val & 0x700) << 4 | (val & 0xff));
        } else
            write16le(ptr + 2, (read16le(ptr + 2) & 0xf000) | val);
        return;
    }
    val += (int16_t)thm_mov_imm(ptr) - base;
    if ((type == R_ARM_THM_MOVW_BREL || type == R_ARM_THM_FUNCDESC_BREL) && val > 0xffff)
        tcc_error_noabort("'%s' is too far from the start of the data for a small variable: it is larger"
            " where it is defined, or is in a section of its own behind large ones, or there are more"
            " than 64 KB of small ones (-msmall-data-limit=)", name);
    if (type == R_ARM_THM_MOVT_BREL)
        val >>= 16;
    thm_set_mov_imm(ptr, val);
}

ST_FUNC void relocate(TCCState *s1, ElfW_Rel *rel, int type, unsigned char *ptr, addr_t addr, addr_t val)
{
    ElfW(Sym) *sym;
    int sym_index, esym_index;

    sym_index = ELFW(R_SYM)(rel->r_info);
    sym = &((ElfW(Sym) *)symtab_section->data)[sym_index];

#ifdef TCC_TARGET_THUMB
    /* a call, a jump or an address: the lowest bit says Thumb (AAELF32 5.5.3) */
    if (ELFW(ST_TYPE)(sym->st_info) == STT_FUNC && sym->st_shndx != SHN_UNDEF
        && !(sym->st_value & 1))
        tcc_error_noabort("'%s' is ARM code, which this processor hasn't",
            (char *)symtab_section->link->data + sym->st_name);
#endif

    switch(type) {
        case R_ARM_PC24:
        case R_ARM_CALL:
        case R_ARM_JUMP24:
        case R_ARM_PLT32:
            {
                int x, is_thumb, is_call, h, blx_avail, is_bl, th_ko;
                unsigned code = read32le(ptr);
                x = code & 0x00ffffff;
#ifdef DEBUG_RELOC
		printf ("reloc %d: x=0x%x val=0x%x ", type, x, val);
#endif
                code &= 0xff000000;
                x <<= 2;
                if (x & 0x2000000)
                    x -= 0x4000000;
                blx_avail = (CONFIG_TCC_CPUVER >= 5);
                is_thumb = val & 1;
                is_bl = code == 0xeb000000;
                is_call = (type == R_ARM_CALL || (type == R_ARM_PC24 && is_bl));
                x += val - addr;
#ifdef DEBUG_RELOC
		printf (" newx=0x%x name=%s\n", x,
			(char *) symtab_section->link->data + sym->st_name);
#endif
                h = x & 2;
                th_ko = (x & 3) && (!blx_avail || !is_call);
                if (th_ko || x >= 0x2000000 || x < -0x2000000)
                    tcc_error_noabort("can't relocate value at %x,%d",addr, type);
                x >>= 2;
                x &= 0xffffff;
                /* Only reached if blx is avail and it is a call */
                if (is_thumb) {
                    x |= h << 24;
                    code = 0xfa000000; /* bl -> blx */
                }
                write32le(ptr, code | x);
            }
            return;
        /* Since these relocations only concern Thumb-2 and blx instruction was
           introduced before Thumb-2, we can assume blx is available and not
           guard its use */
        case R_ARM_THM_PC22:
        case R_ARM_THM_JUMP24:
            {
                int x, hi, lo, s, j1, j2, i1, i2, imm10, imm11;
                int to_thumb, is_call, to_plt, blx_bit = 1 << 12;
                Section *plt;

                /* weak reference */
                if (sym->st_shndx == SHN_UNDEF &&
                    ELFW(ST_BIND)(sym->st_info) == STB_WEAK) {
                    /* as the ABI wants it: go on at the next instruction */
                    write16le(ptr, 0xf3af); /* nop.w */
                    write16le(ptr+2, 0x8000);
                    return;
                }

                /* Get initial offset */
                hi = read16le(ptr);
                lo = read16le(ptr+2);
                s = (hi >> 10) & 1;
                j1 = (lo >> 13) & 1;
                j2 = (lo >> 11) & 1;
                i1 = (j1 ^ s) ^ 1;
                i2 = (j2 ^ s) ^ 1;
                imm10 = hi & 0x3ff;
                imm11 = lo & 0x7ff;
                x = (s << 24) | (i1 << 23) | (i2 << 22) |
                    (imm10 << 12) | (imm11 << 1);
                if (x & 0x01000000)
                    x -= 0x02000000;

                /* Relocation infos */
                to_thumb = val & 1;
#ifdef TCC_TARGET_THUMB
                to_thumb = 1; /* there is nothing else */
#endif
                plt = s1->plt;
                to_plt = plt && (val >= plt->sh_addr) &&
                         (val < plt->sh_addr + plt->data_offset);
                is_call = (type == R_ARM_THM_PC22);

                if (!to_thumb && !to_plt && !is_call) {
                    int index;
                    uint8_t *p;
                    char *name, buf[1024];
                    Section *text;

                    name = (char *) symtab_section->link->data + sym->st_name;
                    text = s1->sections[sym->st_shndx];
                    /* Modify reloc to target a thumb stub to switch to ARM */
                    snprintf(buf, sizeof(buf), "%s_from_thumb", name);
                    index = put_elf_sym(symtab_section,
                                        text->data_offset + 1,
                                        sym->st_size, sym->st_info, 0,
                                        sym->st_shndx, buf);
                    to_thumb = 1;
                    val = text->data_offset + 1;
                    rel->r_info = ELFW(R_INFO)(index, type);
                    /* Create a thumb stub function to switch to ARM mode */
                    put_elf_reloc(symtab_section, text,
                                  text->data_offset + 4, R_ARM_JUMP24,
                                  sym_index);
                    p = section_ptr_add(text, 8);
                    write32le(p,   0x4778); /* bx pc */
                    write32le(p+2, 0x46c0); /* nop   */
                    write32le(p+4, 0xeafffffe); /* b $sym */
                }

                /* Compute final offset */
                x += val - addr;
                if (!to_thumb && is_call) {
                    blx_bit = 0; /* bl -> blx */
                    x = (x + 3) & -4; /* Compute offset from aligned PC */
                }

                /* Check that relocation is possible
                   * offset must not be out of range
                   * if target is to be entered in arm mode:
                     - bit 1 must not set
                     - instruction must be a call (bl) or a jump to PLT */
                if (!to_thumb || x >= 0x1000000 || x < -0x1000000)
                    if (to_thumb || (val & 2) || (!is_call && !to_plt))
                        tcc_error_noabort("can't relocate value at %x,%d",addr, type);

                /* Compute and store final offset */
                s = (x >> 24) & 1;
                i1 = (x >> 23) & 1;
                i2 = (x >> 22) & 1;
                j1 = s ^ (i1 ^ 1);
                j2 = s ^ (i2 ^ 1);
                imm10 = (x >> 12) & 0x3ff;
                imm11 = (x >> 1) & 0x7ff;
                write16le(ptr, (hi & 0xf800) |
                               (s << 10) | imm10);
                write16le(ptr+2, (lo & 0xc000) |
                                 (j1 << 13) | blx_bit | (j2 << 11) |
                                 imm11);
            }
            return;
        case R_ARM_MOVT_ABS:
        case R_ARM_MOVW_ABS_NC:
            {
                int x, imm4, imm12;
                if (type == R_ARM_MOVT_ABS)
                    val >>= 16;
                imm12 = val & 0xfff;
                imm4 = (val >> 12) & 0xf;
                x = (imm4 << 16) | imm12;
                if (type == R_ARM_THM_MOVT_ABS)
                    write32le(ptr, read32le(ptr) | x);
                else
                    add32le(ptr, x);
            }
            return;
        case R_ARM_MOVT_PREL:
        case R_ARM_MOVW_PREL_NC:
            {
		int insn = read32le(ptr);
                int addend = ((insn >> 4) & 0xf000) | (insn & 0xfff);

		addend = (addend ^ 0x8000) - 0x8000;
		val += addend - addr;
		if (type == R_ARM_MOVT_PREL)
		    val >>= 16;
		write32le(ptr, (insn & 0xfff0f000) |
			       ((val & 0xf000) << 4) | (val & 0xfff));
            }
            return;
        case R_ARM_THM_MOVT_ABS:
        case R_ARM_THM_MOVW_ABS_NC:
        case R_ARM_THM_MOVT_PREL:
        case R_ARM_THM_MOVW_PREL_NC:
            val += (int16_t)thm_mov_imm(ptr);
            if (type == R_ARM_THM_MOVT_PREL || type == R_ARM_THM_MOVW_PREL_NC) {
                if (sym->st_shndx == SHN_UNDEF)
                    tcc_error_noabort("the address of weak '%s' is taken as if it were defined",
                        (char *)symtab_section->link->data + sym->st_name);
                val -= addr;
            }
            if (type == R_ARM_THM_MOVT_ABS || type == R_ARM_THM_MOVT_PREL)
                val >>= 16;
            thm_set_mov_imm(ptr, val);
            return;
        case R_ARM_THM_NEAR_BREL12:
        case R_ARM_THM_MOVW_BREL:
        case R_ARM_THM_MOVW_BREL_NC:
        case R_ARM_THM_MOVT_BREL:
        case R_ARM_THM_FUNCDESC_BREL:
        case R_ARM_THM_FUNCDESC_GOT:
        case R_ARM_THM_GOT_BREL12:
        case R_ARM_FUNCDESC:
        case R_ARM_FUNCDESC_VALUE:
            relocate_fdpic(s1, sym_index, type, ptr, val);
            return;
        case R_ARM_THM_JUMP19:
            {
                int hi = read16le(ptr), lo = read16le(ptr + 2), x;
                if (sym->st_shndx == SHN_UNDEF) { /* weak: as above */
                    write16le(ptr, 0xf3af); /* nop.w */
                    write16le(ptr+2, 0x8000);
                    return;
                }
                x = (hi >> 10 & 1) << 20 | (lo >> 11 & 1) << 19 | (lo >> 13 & 1) << 18
                    | (hi & 0x3f) << 12 | (lo & 0x7ff) << 1;
                x = (x ^ 0x100000) - 0x100000;
                x += (val & ~1) - addr;
                if (x < -0x100000 || x > 0xffffe)
                    tcc_error_noabort("can't relocate value at %x,%d", addr, type);
                write16le(ptr, (hi & 0xfbc0) | (x >> 20 & 1) << 10 | (x >> 12 & 0x3f));
                write16le(ptr + 2, (lo & 0xd000) | (x >> 18 & 1) << 13 | (x >> 19 & 1) << 11
                                   | (x >> 1 & 0x7ff));
            }
            return;
        case R_ARM_PREL31:
            {
                int x;
                x = read32le(ptr) & 0x7fffffff;
                write32le(ptr, read32le(ptr) & 0x80000000);
                x = (x * 2) / 2;
                x += val - addr;
                if((x^(x>>1))&0x40000000)
                    tcc_error_noabort("can't relocate value at %x,%d",addr, type);
                write32le(ptr, read32le(ptr) | (x & 0x7fffffff));
            }
            return;
        case R_ARM_ABS32:
        case R_ARM_TARGET1:
            if (s1->output_type & TCC_OUTPUT_DYN) {
                esym_index = get_sym_attr(s1, sym_index, 0)->dyn_index;
                qrel->r_offset = rel->r_offset;
                if (esym_index) {
                    qrel->r_info = ELFW(R_INFO)(esym_index, R_ARM_ABS32);
                    qrel++;
                    return;
                } else {
                    qrel->r_info = ELFW(R_INFO)(0, R_ARM_RELATIVE);
                    qrel++;
                }
            }
            add32le(ptr, val);
            return;
        case R_ARM_REL32:
            if (s1->static_pie && sym->st_shndx == SHN_UNDEF)
                /* it would be 0 minus a place that nobody knows yet */
                tcc_error_noabort("the distance to weak '%s', which isn't defined", (char *) symtab_section->link->data + sym->st_name);
            add32le(ptr, val - addr);
            return;
        case R_ARM_GOTPC:
            add32le(ptr, s1->got->sh_addr - addr);
            return;
        case R_ARM_GOTOFF:
            if (s1->fdpic && sym->st_shndx == SHN_UNDEF)
                tcc_error_noabort("the address of weak '%s' is taken as if it were defined", (char *) symtab_section->link->data + sym->st_name);
            add32le(ptr, val - s1->got->sh_addr);
            return;
        case R_ARM_GOT32:
            /* we load the got offset */
            add32le(ptr, get_sym_attr(s1, sym_index, 0)->got_offset);
            return;
	case R_ARM_GOT_PREL:
            /* we load the pc relative got offset */
            add32le(ptr, s1->got->sh_addr +
			 get_sym_attr(s1, sym_index, 0)->got_offset -
			 addr);
            return;
        case R_ARM_COPY:
            return;
        case R_ARM_V4BX:
            /* trade Thumb support for ARMv4 support */
            if ((0x0ffffff0 & read32le(ptr)) == 0x012FFF10)
                write32le(ptr, read32le(ptr) ^ 0xE12FFF10 ^ 0xE1A0F000); /* BX Rm -> MOV PC, Rm */
            return;
        case R_ARM_GLOB_DAT:
        case R_ARM_JUMP_SLOT:
            write32le(ptr, val);
            return;
        case R_ARM_NONE:
            /* Nothing to do.  Normally used to indicate a dependency
               on a certain symbol (like for exception handling under EABI).  */
            return;
        case R_ARM_RELATIVE:
#ifdef TCC_TARGET_PE
            add32le(ptr, val - s1->pe_imagebase);
#endif
            /* do nothing */
            return;
        case R_ARM_TLS_LE32:
            {
                int32_t x;
                if (s1->tls_end) {
                    x = val - s1->tls_start + 8;
                } else {
                    ElfW(Sym) *sym = &((ElfW(Sym) *)symtab_section->data)[sym_index];
                    Section *sec = s1->sections[sym->st_shndx];
                    x = val - sec->sh_addr - sec->data_offset + 8;
                }
                add32le(ptr, x);
            }
            return;
        default:
            fprintf(stderr,"FIXME: handle reloc type %d at %x [%p] to %x\n",
                type, (unsigned)addr, ptr, (unsigned)val);
            return;
    }
}

#endif /* !TARGET_DEFS_ONLY */
