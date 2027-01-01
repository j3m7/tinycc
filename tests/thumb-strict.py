#!/usr/bin/env python3
"""thumb-strict.py <kit> <directory> <program> [arguments]: as the kit's runelf.py, and looks at the rules for calls (AAPCS32) while
the program runs. When a function returns, r4 to r8, r10, r11 and sp are what they were at the call, r9 too unless the program is of
the form with two parts; sp is a multiple of 8 at each call. The 128 bytes below sp are overwritten after every instruction. Slow."""
import os, sys
sys.path.insert(0, sys.argv[1])
import runelf  # noqa: F401, its strict loader
import sosrun
from unicorn import UC_HOOK_CODE

A, BASE = sosrun.A, sosrun.BASE
with open(sys.argv[3], "rb") as f: two_parts = f.read(8)[7] == 65    # ELFOSABI_ARM_FDPIC
KEEP = [4, 5, 6, 7, 8, 10, 11] + [9] * (not two_parts)
REGS = [getattr(A, f"UC_ARM_REG_R{n}") for n in KEEP]
program = sosrun.Program(None, sys.argv[2], sys.argv[3:])
frames, wrong, bad = [], set(), b"\xEE\xDB\xEA\x0D" * 32

def say(at, text):
    if at not in wrong: wrong.add(at); print(f"STRICT: {text}")

def code(uc, at, size, _):
    sp = uc.reg_read(A.UC_ARM_REG_SP); uc.mem_write(sp - 128, bad)
    while frames and sp > frames[-1][1]: frames.pop()       # longjmp
    if frames and (at, sp) == frames[-1][:2]:
        _, _, before, call = frames.pop(); now = [uc.reg_read(r) for r in REGS]
        if now != before: say(call, f"the call at {call - BASE:#x} changed {[(f'r{n}', hex(x), hex(y)) for n, x, y in zip(KEEP, before, now) if x != y]}")
    h = uc.mem_read(at, size); first = h[0] | h[1] << 8
    if size == 4 and first & 0xF800 == 0xF000 and h[3] & 0xD0 == 0xD0 or size == 2 and first & 0xFF80 == 0x4780:  # bl, blx
        if sp & 7: say(at, f"sp is {sp:#x} at the call at {at - BASE:#x}")
        frames.append((at + size, sp, [uc.reg_read(r) for r in REGS], at))

program.uc.hook_add(UC_HOOK_CODE, code)
status = program.run() or 0
sys.exit(status or (3 if wrong else 0))
