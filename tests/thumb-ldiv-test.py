#!/usr/bin/env python3
"""thumb-ldiv-test.py <directory with thumb-libtcc1.a> [rounds]: lib/thumb-ldiv.S in an emulator (unicorn) against Python's whole
numbers: quotient and remainder, signed and unsigned, the registers a function must keep, and nothing written at or above sp. Half the
numbers are made for the hard cases. An instruction that never ran is an error
(looked at up to 100000 rounds).
$SEED: other numbers. Needs arm-none-eabi-binutils."""
import os, random, re, subprocess, sys, tempfile
from collections import Counter
from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn import arm_const as A

where, rounds = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 40000
R = random.Random(int(os.environ.get("SEED", 1)))
M32, M64, SP = (1 << 32) - 1, (1 << 64) - 1, 0x90000
with tempfile.TemporaryDirectory() as d:
    subprocess.run(["arm-none-eabi-ld", "-Ttext=0x10000", "-e", "__aeabi_uldivmod", "-u", "__aeabi_ldivmod", "-o", d + "/t",
                    os.path.abspath(where) + "/thumb-libtcc1.a"], check=True, stderr=subprocess.DEVNULL)
    nm = [l.split() for l in subprocess.run(["arm-none-eabi-nm", "-S", d + "/t"], capture_output=True, text=True).stdout.splitlines()]
    at = {l[3]: int(l[0], 16) & ~1 for l in nm if len(l) == 4}
    size = {l[3]: int(l[1], 16) for l in nm if len(l) == 4}
    listing = subprocess.run(["arm-none-eabi-objdump", "-d", "--no-show-raw-insn", d + "/t"], capture_output=True, text=True).stdout
    subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", d + "/t", d + "/b"], check=True)
    code = open(d + "/b", "rb").read()
first, both = at["__aeabi_uldivmod"], ("__aeabi_uldivmod", "__aeabi_ldivmod")
ins = [(int(m[1], 16), m[2]) for m in re.finditer(r"^\s+([0-9a-f]+):\t(\S+)", listing, re.M)]
ins = [(a, n) for a, n in ins if any(at[f] <= a < at[f] + size[f] for f in both)]
uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
uc.ctl_set_cpu_model(A.UC_CPU_ARM_CORTEX_M33)
uc.mem_map(0, 0x100000); uc.mem_write(0x10000, code)
ran = Counter()
REGS = [getattr(A, f"UC_ARM_REG_R{i}") for i in range(12)]
KEEP = [0x44440000 + i for i in range(8)]
ABOVE = bytes(range(64)); uc.mem_write(SP, ABOVE)


def call(name, n, d):
    for r, x in zip(REGS, [n & M32, n >> 32, d & M32, d >> 32] + KEEP): uc.reg_write(r, x)
    uc.reg_write(A.UC_ARM_REG_SP, SP); uc.reg_write(A.UC_ARM_REG_LR, 0x80001)
    uc.emu_start(at[name] | 1, 0x80000, count=1000)
    v = [uc.reg_read(r) for r in REGS]
    kept = v[4:] == KEEP and uc.reg_read(A.UC_ARM_REG_SP) == SP and uc.reg_read(A.UC_ARM_REG_PC) == 0x80000 and bytes(uc.mem_read(SP, 64)) == ABOVE
    return v[0] | v[1] << 32, v[2] | v[3] << 32, kept


def bits(n):                                                    # n bits: any length, few ones, few zeros, at an edge
    full = (1 << n) - 1; k = R.randrange(n + 1)
    return R.choice([0, full, 1 << k & full, (1 << k) - 1, full ^ (1 << k) - 1, R.getrandbits(n), R.getrandbits(n) >> R.randrange(n), R.getrandbits(n) & R.getrandbits(n)])


def near(x): return x + R.randrange(-2, 3) & M64


def pair():
    how = R.randrange(12); a, b = bits(64), bits(R.choice([8, 16, 17, 31, 32, 33, 48, 64]))
    if how == 0: b = near(1 << 32)                              # the divisor around 2^32
    if how == 1: b = (1 << 32) + bits(R.randrange(1, 33)) & M64
    if how == 2: b = near(a)                                    # equal, one apart
    if how == 3: a = near(b * bits(64))                         # the remainder 0, or nearly the divisor
    if how == 4: a = near(b * bits(32))
    if how == 5:                                                # digits too large: the divisor's upper half small, its lower half large
        b = (0x8000 + R.choice([0, 0, 1, R.getrandbits(4)]) << 16 | 0xffff - R.choice([0, 0, 1, R.getrandbits(6)])) << R.randrange(33)
        b = b >> R.randrange(32) | R.choice([0, 1]); a = near(b * (bits(16) << 16 | bits(16))) if R.random() < .7 else a
    if how == 6: a, b = near(1 << 63), R.choice([1, M64, near(1 << 63), near(0), near(1 << 32)])    # the signed extremes
    if how == 7: a, b = R.choice([near(0), near(1 << 63), a]), near(1 << 63)
    if how == 8: b = 0 if R.random() < .3 else near(1 << R.randrange(64))
    if how == 9: a, b = bits(32), bits(32)
    return a, b


def signed(x): return x - (1 << 64) if x >> 63 else x


uc.hook_add(UC_HOOK_CODE, lambda u, a, s, x: ran.update([a]), begin=ins[0][0], end=ins[-1][0]) if rounds <= 100000 else None
wrong = 0
for i in range(rounds):
    n, d = pair()
    for name, s in ("__aeabi_uldivmod", 0), ("__aeabi_ldivmod", 1):
        x, y = (signed(n), signed(d)) if s else (n, d)
        if y: q = abs(x) // abs(y) * (-1 if (x < 0) != (y < 0) else 1); r = x - q * y
        else: q, r = 0, x
        got = None
        try: got = call(name, n, d)
        except UcError as e: got = str(e)
        if got != (q & M64, r & M64, True):
            wrong += 1
            if wrong <= 10: print(f"{name} {n:#x} / {d:#x}: {got if isinstance(got, str) else [hex(v) for v in got[:2]] + [got[2]]}, right is {q & M64:#x}, {r & M64:#x}")
never = [f"{a - first:#x} {n}" for a, n in ins if not ran[a] and n != "nop"] if rounds <= 100000 else []
print(f"{2 * rounds} divisions, {wrong} wrong" + (f"; never ran: {never}" if never else ""))
sys.exit(1 if wrong or never else 0)
