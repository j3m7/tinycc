#!/usr/bin/env python3
"""thumb-dint-test.py <directory with thumb-libtcc1.a> [rounds]: lib/thumb-dint.S in an emulator (unicorn) against lib/thumb-dbl.c built
for this machine, which thumb-dbl-test.c compares with the machine's own arithmetic. All bits have to be the same, and the registers a
function must keep are looked at. $SEED: other numbers. Needs arm-none-eabi-binutils and cc."""
import ctypes, os, random, subprocess, sys, tempfile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn import arm_const as A

where, rounds = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 20000
R = random.Random(int(os.environ.get("SEED", 1)))
SIGN, INF, M32 = 1 << 63, 0x7ff << 52, 0xffffffff
# name: arguments, result (d: 64 bits, w: 32)
F = {"ddiv": "ddd", "dcmplt": "ddw", "dcmple": "ddw", "dcmpgt": "ddw", "dcmpge": "ddw", "dcmpeq": "ddw", "dcmpun": "ddw",
     "i2d": "wd", "ui2d": "wd", "f2d": "wd", "d2iz": "dw", "d2uiz": "dw", "d2f": "dw"}

with tempfile.TemporaryDirectory() as d:
    src = os.path.dirname(os.path.abspath(__file__)) + "/../lib/thumb-dbl.c"
    subprocess.run(["cc", "-O2", "-shared", "-fPIC", "-o", d + "/c.so", src], check=True)
    C = ctypes.CDLL(d + "/c.so")
    subprocess.run(["arm-none-eabi-ld", "-Ttext=0x10000", "-Tbss=0x40000", "-e", "__aeabi_ddiv", "-o", d + "/t"]
                   + [w for n in F for w in ("-u", "__aeabi_" + n)] + [os.path.abspath(where) + "/thumb-libtcc1.a"], check=True, stderr=subprocess.DEVNULL)
    nm = [l.split() for l in subprocess.run(["arm-none-eabi-nm", d + "/t"], capture_output=True, text=True).stdout.splitlines()]
    names = {l[2]: int(l[0], 16) for l in nm if len(l) == 3}
    subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", d + "/t", d + "/b"], check=True)
    code = open(d + "/b", "rb").read()
T = {"d": ctypes.c_uint64, "w": ctypes.c_uint32}
for n, t in F.items():
    f = getattr(C, "__aeabi_" + n); f.restype = T[t[-1]]; f.argtypes = [T[x] for x in t[:-1]]
uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
uc.ctl_set_cpu_model(A.UC_CPU_ARM_CORTEX_M33)
uc.mem_map(0, 0x100000); uc.mem_write(0x10000, code)
REGS = [getattr(A, f"UC_ARM_REG_R{i}") for i in range(12)]
KEEP = [0x44440000 + i for i in range(8)]


def call(n, args):
    t, v = F[n], []
    for x, a in zip(t, args): v += [a & M32, a >> 32] if x == "d" else [a]
    v += [0x5a5a5a5a] * (4 - len(v))
    for r, x in zip(REGS, v + KEEP): uc.reg_write(r, x)
    uc.reg_write(A.UC_ARM_REG_SP, 0x90000); uc.reg_write(A.UC_ARM_REG_LR, 0x80001)
    uc.emu_start(names["__aeabi_" + n] | 1, 0x80000, count=1000)
    assert [uc.reg_read(r) for r in REGS[4:]] == KEEP and uc.reg_read(A.UC_ARM_REG_SP) == 0x90000, n + ": a register is not kept"
    return uc.reg_read(REGS[0]) | (uc.reg_read(REGS[1]) << 32 if t[-1] == "d" else 0)


def bits(n):                                                    # n bits: any, few ones, few zeros, at an edge
    k = R.randrange(n + 1); full = (1 << n) - 1
    return R.choice([0, full, 1 << k & full, (1 << k) - 1, full ^ (1 << k) - 1, R.getrandbits(n), R.getrandbits(n), R.getrandbits(n), R.getrandbits(n) & R.getrandbits(n)])


def double(near=None):
    if near is not None and R.random() < .5: e = ((near >> 52 & 0x7ff) + R.randrange(-3, 4)) % 2048
    else: e = R.choice([0, 0, 1, 2, 1021, 1022, 1023, 1024, 2045, 2046, 2047, R.randrange(2048), R.randrange(2048), R.randrange(870, 900), R.randrange(1020, 1060), R.randrange(1148, 1153)])
    return R.getrandbits(1) << 63 | e << 52 | bits(52)


def pair():
    a = double(); b = double(a); how = R.randrange(8)
    if how == 0: b = a ^ R.choice([0, SIGN]) ^ R.choice([0, 0, 1, 1 << 32])
    if how == 1: b = (b & ~INF) | ((a >> 52 & 0x7ff) + 1023 - R.choice([1, 2, 3, 2044, 2045, 2046, 2047])) % 2048 << 52     # a quotient at an end
    if how == 2:                                                # a a little beside q * b: the remainder is small, or nearly b
        m, q = 1 << 52 | bits(52), 1 << 52 | bits(52)
        p = m * q; s = p.bit_length() - 53
        a = 1100 << 52 | (p >> s) + R.randrange(-1, 2) & (1 << 52) - 1; b = 1000 << 52 | m & (1 << 52) - 1
    return a, b


wrong = done = 0
for i in range(rounds):
    p = pair(); w = R.choice([bits(32), R.getrandbits(1) << 31 | R.choice([0, 1, 254, 255, R.randrange(256)]) << 23 | bits(23)])
    f = p[0]
    if i & 1:                                                   # halves of a float's unit, down to its subnormal numbers
        e = R.randrange(870, 1152); lost = 29 + max(0, 897 - e)
        f = R.getrandbits(1) << 63 | e << 52 | (R.getrandbits(52) >> min(lost, 52) << min(lost, 52) | 1 << min(lost, 52) - 1) + R.choice([-1, 0, 0, 1]) & (1 << 52) - 1
    for n, t in F.items():
        a = p if len(t) == 3 else (w,) if t[0] == "w" else (f if n == "d2f" else R.choice(p),)
        have, want = call(n, a), getattr(C, "__aeabi_" + n)(*a)
        done += 1
        if have != want:
            wrong += 1
            if wrong < 15: print(n, " ".join(f"{x:x}" for x in a), f"= {have:x}, in C {want:x}")
print(f"thumb-dint: {'right' if not wrong else f'{wrong} wrong'}, {done} results")
sys.exit(wrong != 0)
