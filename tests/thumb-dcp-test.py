#!/usr/bin/env python3
"""thumb-dcp-test.py <directory with thumb-tcc and thumb-libtcc1.a> [rounds]: lib/thumb-dcp.S and lib/thumb-ddiv.S in an emulator (unicorn)
that has no such coprocessor. Its instructions raise an exception there, and a model answers them: IEEE 754, but subnormal numbers are zero on the way in
and out, as the RP2350's datasheet says (3.6.2.9). Of a division it does only the coprocessor's part, with the chip's table for 1/Y (tests/thumb-ddiv-proof.c). Every result must have the bits of the function in software, whatever the numbers, the
registers a function has to keep must be kept, and without __thumb_has(1) no such instruction may run. What the chip itself does is
for thumb-dcp-test.c to say, on a board. Needs arm-none-eabi-binutils."""
import os, random, struct, subprocess, sys, tempfile
from fractions import Fraction
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_INTR
from unicorn import arm_const as A

where, rounds = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 20000
SIGN, INF, MASK = 1 << 63, 0x7ff << 52, (1 << 64) - 1
NAMES = ["__aeabi_dadd", "__aeabi_dsub", "__aeabi_drsub", "__aeabi_dmul", "__aeabi_ddiv"]
exp = lambda x: x >> 52 & 0x7ff
flush = lambda x: x if exp(x) else x & SIGN
as_float = lambda x: struct.unpack("<d", struct.pack("<Q", x))[0]
as_bits = lambda d: struct.unpack("<Q", struct.pack("<d", d))[0]
SEED = random.Random(int(os.environ.get("SEED", 1)))


class Coprocessor:
    """X and Y as they were written, and what the instructions so far make of them. One out of order is an error."""
    def __init__(self):
        self.x = self.y = 0; self.did = []; self.count = 0

    def mantissa(self, v):
        return 0 if not exp(v) else 1 << 62 | (v & (1 << 52) - 1) << 10

    def run(self, h1, h2, get, put):
        self.count += 1
        rt, rt2, op, crm = h2 >> 12, h1 & 15, h2 >> 4 & 15, h2 & 15
        assert h2 >> 8 & 15 == 4, "another coprocessor"
        kind = h1 & 0xfff0
        if kind == 0xec40:                                      # mcrr
            v = get(rt) | get(rt2) << 32
            if (op, crm) == (1, 0): self.x, self.did = flush(v), ["x"]
            elif (op, crm) == (1, 1): self.y = flush(v); self.did.append("y")
            elif (op, crm) == (2, 0): self.sticky = v != 0; self.did.append("low")
            elif (op, crm) == (3, 0): self.high = v | self.sticky; self.did.append("high")
            elif (op, crm) == (4, 0): self.quotient = v; self.did.append("quotient")
            else: raise SystemExit(f"unknown: mcrr {op} c{crm}")
        elif kind & 0xff00 == 0xee00:                           # cdp
            self.did.append({(0, 1, 0): "compare", (1, 1, 0): "add", (1, 1, 1): "sub", (8, 0, 1): "round"}[h1 >> 4 & 15, h2 & 15, h2 >> 5 & 7])
        elif kind in (0xec50, 0xfc50):                          # mrrc, mrrc2
            if crm in (4, 5):
                v = self.mantissa(self.y if crm == 5 else self.x) >> op
            elif (op, crm) == (2, 1):                           # 1/Y from its upper 8 bits, and Y one place further up
                v = self.mantissa(self.y) >> 31
                v = v << 32 | (int(256 / (1 + ((v >> 24 & 127) + 0.5) / 128) + 0.5) << 23)
                self.did.append("1/y")
            else:
                v = self.result(op)
                assert crm == 0
                self.did.append("peek" if kind == 0xfc50 else "read")
            put(rt, v & 0xffffffff); put(rt2, v >> 32)
        else:
            raise SystemExit(f"unknown: {h1:04x} {h2:04x}")

    def result(self, op):
        did = [d for d in self.did if d != "peek"]
        a, b = as_float(self.x), as_float(self.y)
        want = {1: ["x", "y", "compare", "add", "round"], 3: ["x", "y", "compare", "sub", "round"], 5: ["x", "y", "low", "high", "round"], 7: ["x", "y", "1/y", "quotient", "round"]}
        assert did == want[op], did
        if op == 5:
            if exp(self.x) not in (0, 0x7ff) and exp(self.y) not in (0, 0x7ff):
                whole = self.mantissa(self.x) * self.mantissa(self.y)
                assert self.high == whole >> 64 | (whole & MASK != 0), "the product"
            return flush(as_bits(a * b))
        if op == 7:
            sign = (self.x ^ self.y) & SIGN
            if exp(self.x) in (0, 0x7ff) or exp(self.y) in (0, 0x7ff):
                if a != a or b != b or a == b == 0 or abs(a) == abs(b) == float("inf"): return 0xfff8 << 48
                return sign | (INF if b == 0 or abs(a) == float("inf") else 0)
            n = self.quotient.bit_length() - 53
            m, rest = self.quotient >> n, self.quotient & (1 << n) - 1
            m += rest > 1 << n - 1 or rest == 1 << n - 1 and m & 1
            e = exp(self.x) - exp(self.y) + 1023 + n + 52 - 57              # a quotient of 1 is 2^57 here
            if m >> 53: m >>= 1; e += 1
            return sign | (0 if e < 1 else INF if e > 2046 else e << 52 | m & (1 << 52) - 1)
        return flush(as_bits(a + b if op == 1 else a - b))


def number(near=None):
    r = SEED.random
    m = SEED.choice([0, (1 << 52) - 1, 1 << SEED.randrange(52), (1 << SEED.randrange(53)) - 1, SEED.getrandbits(52), SEED.getrandbits(52)])
    if near is not None and r() < .6: e = (exp(near) + SEED.randrange(-60, 61)) % 2048
    else: e = SEED.choice([0, 0, 1, 2, 53, 54, 55, 56, 57, 1022, 1023, 1024, 2045, 2046, 2047, SEED.randrange(2048), SEED.randrange(120)])
    return SEED.getrandbits(1) << 63 | e << 52 | m


def hard():
    """Mantissas whose quotient lies as near as can be beside half a unit, or beside a number that a double holds: A 2^n = B Q + d."""
    while True:
        n, half = SEED.choice([53, 54]), SEED.getrandbits(1)
        q = SEED.randrange(1 << 52 + half, 1 << 53 + half) | 1; n -= not half
        d = SEED.choice([1, -1]) * SEED.choice([1, 1, 3, 5, 7, SEED.getrandbits(20) | 1])
        b = -d * pow(q, -1, 1 << n) % (1 << n); a = b * q + d >> n
        if b >> 52 == 1 and a >> 52 == 1: return a & (1 << 52) - 1, b & (1 << 52) - 1


def pair():
    a = number(); b = number(a)
    how = SEED.randrange(9)
    if how >= 6:                                                                         # quotients: hard to round, and at the checks' edges
        x, y = hard()
        if how == 8: x, y = a & (1 << 52) - 1, b & (1 << 52) - 1
        e = SEED.choice([1, 2, 511, 512, 513, 1023, 1534, 1535, 1536, 2046, SEED.randrange(512, 1536), SEED.randrange(2048)])
        f = SEED.choice([1, 2, 515, 516, 517, 1023, 1530, 1531, 1532, 2046, SEED.randrange(516, 1532), max(0, min(2047, e - SEED.randrange(-1030, 1031)))])
        return a & SIGN | e << 52 | x, b & SIGN | f << 52 | y
    if how == 0: b = a ^ SEED.choice([0, SIGN]) ^ SEED.choice([0, 0, 1, 2])              # the same, or nearly
    if how == 1: b = b & ~INF | max(0, min(2047, 1023 - exp(a) + SEED.randrange(-3, 4))) << 52     # a product at the lower end
    if how == 2: b = b & ~INF | max(0, min(2047, 1023 + 2046 - exp(a) + SEED.randrange(-3, 4))) << 52      # at the upper
    if how == 3:                                                                         # rounded up to 2^-1022, or not quite
        m = SEED.randrange(1, 1 << SEED.randrange(1, 53)); f = SEED.randrange(300, 1700)
        q = Fraction((1 << 53) - 1, 1 << 53) * Fraction(1 << 52, (1 << 52) + m)
        a = f << 52 | m; b = as_bits(float(q * 2)) & ~INF | (1023 - f + 0) % 2048 << 52
        b = (b + SEED.randrange(-2, 3)) & MASK
    if how == 4:                                                                         # half a unit of a small sum: the limit
        a = SEED.getrandbits(1) << 63 | SEED.randrange(52, 58) << 52 | SEED.choice([0, 0, 1, SEED.getrandbits(52)])
        b = SEED.getrandbits(1) << 63 | SEED.choice([(1 << 52) - 1, 1 << 51, (1 << 51) + 1, SEED.getrandbits(52)])
    return (a, b) if SEED.getrandbits(1) else (b, a)


with tempfile.TemporaryDirectory() as d:
    lib = os.path.abspath(where) + "/thumb-libtcc1.a"
    subprocess.run(["arm-none-eabi-ld", "-Ttext=0x10000", "-Tbss=0x40000", "-e", "__aeabi_dadd", "-o", d + "/t"]
                   + [w for n in NAMES + ["__thumb_has"] for w in ("-u", n)] + [lib], check=True, stderr=subprocess.DEVNULL)
    names = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run(["arm-none-eabi-nm", d + "/t"], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3}
    subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", d + "/t", d + "/b"], check=True)
    code = open(d + "/b", "rb").read()
uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
uc.ctl_set_cpu_model(A.UC_CPU_ARM_CORTEX_M33)
uc.mem_map(0, 0x100000)
uc.mem_write(0x10000, code)
REGS = [getattr(A, f"UC_ARM_REG_R{i}") for i in range(13)] + [A.UC_ARM_REG_SP, A.UC_ARM_REG_LR]
cp = Coprocessor()


def trap(uc, number, _):
    pc = uc.reg_read(A.UC_ARM_REG_PC)
    if number != 17:                                            # "no coprocessor"
        raise SystemExit(f"exception {number} at {pc:#x}")
    h1, h2 = struct.unpack("<HH", uc.mem_read(pc, 4))
    cp.run(h1, h2, lambda r: uc.reg_read(REGS[r]), lambda r, v: uc.reg_write(REGS[r], v))
    uc.reg_write(A.UC_ARM_REG_PC, pc + 4 | 1)


uc.hook_add(UC_HOOK_INTR, trap)
KEEP = [0x44440000 + i for i in range(8)]
if "_GLOBAL_OFFSET_TABLE_" in names: KEEP[5] = names["_GLOBAL_OFFSET_TABLE_"]       # built with -mfdpic: r9 is the base of the data


def call(name, a, b=0):
    for r, v in zip(REGS, (a & 0xffffffff, a >> 32, b & 0xffffffff, b >> 32)):
        uc.reg_write(r, v)
    for r, v in zip(REGS[4:12], KEEP):
        uc.reg_write(r, v)
    uc.reg_write(A.UC_ARM_REG_SP, 0x90000); uc.reg_write(A.UC_ARM_REG_LR, 0x80001)
    uc.emu_start(names[name] | 1, 0x80000)
    assert [uc.reg_read(r) for r in REGS[4:12]] == KEEP and uc.reg_read(A.UC_ARM_REG_SP) == 0x90000, name + ": a register is not kept"
    return uc.reg_read(REGS[0]) | uc.reg_read(REGS[1]) << 32


cases, wrong, long_way, divided = [pair() for _ in range(rounds)], 0, 0, 0
for a, b in cases[:200]:
    for n in NAMES: call(n, a, b)
if cp.count: sys.exit("the coprocessor is used without a word that it may be")
call("__thumb_has", 0xfffffffe)
call(NAMES[0], *cases[0])
if cp.count: sys.exit("another bit than 0 opens it")
call("__thumb_has", 1)
for a, b in cases:
    for n in NAMES:
        cp.did = ["nothing"]
        have, soft = call(n, a, b), call(n.replace("aeabi", "thumb"), a, b)
        long_way += cp.did[-1] == "peek"
        divided += "quotient" in cp.did and n == "__aeabi_ddiv"
        if have != soft:
            wrong += 1
            if wrong < 10: print(f"{n} {a:016x} {b:016x}: {have:016x}, in software {soft:016x}")
print(f"thumb-dcp: {'right' if not wrong else f'{wrong} wrong'}, {len(cases) * 5} results, {long_way} of the first four's the long way, {divided} quotients by the coprocessor")
if divided < rounds / 20: sys.exit("too few quotients")
sys.exit(wrong != 0)
