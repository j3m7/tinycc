#!/usr/bin/env python3
"""thumb-narrow-test.py <code.bin of thumb-enc-test.sh> [most]: t2_narrow() of thumb-enc.c: each 32 bit instruction and the 16 bit
one made of it run in an emulated Cortex-M33 (the package unicorn) from the same random registers, flags and memory, and must leave
the same. With 'flags' (nobody wants them) the flags may differ; without, and in an it block, not."""
import os, random, struct, subprocess, sys, tempfile, collections
from unicorn import *; from unicorn.arm_const import *
here = os.path.dirname(os.path.realpath(__file__)); most = int(sys.argv[2]) if len(sys.argv) > 2 else 60000
prog = '''#include <stdint.h>
#include <stdio.h>
#include "%s/../thumb-enc.c"
int main(void) { unsigned char b[4]; while (fread(b, 1, 2, stdin) == 2) { uint32_t x = b[0] | b[1] << 8, r[3], i; if (x < 0xe800) continue;
 if (fread(b + 2, 1, 2, stdin) != 2) break; x = x << 16 | b[2] | b[3] << 8;
 r[0] = t2_narrow(x, 0, 0), r[1] = t2_narrow(x, 0, 1), r[2] = t2_narrow(x, 1, 0);
 for (i = 0; i < 3; i++) if (r[i] != x) printf("%%u %%u %%u\\n", i, x, r[i]); } return 0; }''' % here
with tempfile.TemporaryDirectory() as d:
    open(d + "/n.c", "w").write(prog); subprocess.run(["cc", "-w", "-O2", "-o", d + "/n", d + "/n.c"], check=True)
    out = subprocess.run([d + "/n"], stdin=open(sys.argv[1], "rb"), capture_output=True, text=True, check=True).stdout
pairs = sorted(set(tuple(map(int, l.split())) for l in out.splitlines())); r = random.Random(1)
def group(p):   # the same number of each form, of the short one
    return p[0], p[2] >> 9
groups = collections.defaultdict(list)
for p in pairs: groups[group(p)].append(p)
chosen = [p for g in groups.values() for p in (g if len(g) <= most // len(groups) else r.sample(g, most // len(groups)))]
CODE, DATA, SIZE = 0x10000, 0x20000000, 0x4000
uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS); uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
uc.mem_map(CODE, 0x1000); uc.mem_map(DATA, SIZE); uc.mem_write(CODE + 0x900, b"\x00\xbf" * 8)
REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8, UC_ARM_REG_R9,
        UC_ARM_REG_R10, UC_ARM_REG_R11, UC_ARM_REG_R12, UC_ARM_REG_SP, UC_ARM_REG_LR]
memory = r.randbytes(SIZE); bad = 0
def run(x, it, regs, flags, mem):
    code = (struct.pack("<H", 0xBF08) if it else b"") + (struct.pack("<H", x) if x < 0x10000 else struct.pack("<HH", x >> 16, x & 0xFFFF))
    # another place each time: the emulator keeps what it translated
    run.at = CODE + (run.at + 16 - CODE) % 0x800; uc.mem_write(run.at, code + b"\x00\xbf" * 3); uc.ctl_remove_cache(run.at, run.at + 16)
    uc.mem_write(DATA, mem); uc.reg_write_batch([(a, v) for a, v in zip(REGS, regs)]); uc.reg_write(UC_ARM_REG_XPSR, 0x01000000 | flags)
    end = run.at + len(code)
    try: uc.emu_start(run.at | 1, end, count=2 if it else 1)
    except UcError as e: return str(e)
    if x >> 8 == 0xBD or x >> 16 == 0xE8BD and x >> 15 & 1: end = uc.reg_read(UC_ARM_REG_PC); at = "gone"
    else: at = uc.reg_read(UC_ARM_REG_PC) - end
    return [uc.reg_read(a) for a in REGS], uc.reg_read(UC_ARM_REG_XPSR) >> 28, at, end if at == "gone" else 0, bytes(uc.mem_read(DATA, SIZE))
run.at = CODE
for mode, wide, short in chosen:
    for turn in range(2):
        regs = [r.choice((DATA + 0x1400 + r.randrange(0, 0x800, 4), r.getrandbits(32), r.randrange(40))) for _ in REGS]
        base = wide >> 16 & 15
        if wide >> 25 == 0x7C and wide >> 20 & 0xE0 | 1 or wide >> 27 == 0x1D:
            if base < 15: regs[base] = DATA + 0x1400 + r.randrange(0, 0x800, 4)
        regs[13] = DATA + 0x1400 + r.randrange(0, 0x800, 8)
        flags = r.getrandbits(4) << 28 | (1 << 30 if mode == 2 else 0)
        mem = memory
        if short >> 8 == 0xBD:  # pop {..., pc}: to a place with code
            k = regs[13] - DATA + 4 * bin(short & 0xFF).count("1"); mem = memory[:k] + struct.pack("<I", CODE + 0x901) + memory[k + 4:]
        a, b = (run(x, mode == 2, regs, flags, mem) for x in (wide, short))
        if mode == 1 and not isinstance(a, str) and not isinstance(b, str): a, b = a[:1] + a[2:], b[:1] + b[2:]
        if a != b or isinstance(a, str):
            bad += 1
            if bad <= 20: print(f"mode {mode}: {wide:08x} and {short:04x} differ:", a if isinstance(a, str) else [f"{i}: {x:x} {y:x}" for i, (x, y) in enumerate(zip(a[0], b[0])) if x != y] if not isinstance(b, str) else b)
            break
print(f"{len(pairs)} pairs in {len(groups)} groups, {len(chosen)} run: {bad} wrong")
sys.exit(bad > 0)
