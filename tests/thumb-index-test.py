#!/usr/bin/env python3
"""thumb-index-test.py <kit> <first seed> <last seed> <jobs> [<new directory for what differs>]: random C programs that read and write
memory: elements of arrays of every type, by an index that is a variable, a sum or a call's result, members near and far (to where an
offset no longer fits an instruction), negative offsets, structures in arrays and arrays in structures, each in assignments, compound
ones, ++ and --, arguments, conditions, under '&' and '*', with calls and jumps between the address and its use, in small and large
frames. By the kit's compiler with and without -fno-register-locals, in the emulator, beside gcc -m32 and, where that differs, clang: where
those two differ C leaves it open.
The kit is as for thumb-self-test.sh, of either form; this Python needs the package unicorn. thumb-index-test.py <seed>: the program."""
import os, random, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor

def program(seed):
    R = random.Random(seed); T = ["int", "unsigned", "char", "signed char", "short", "unsigned short", "long long", "unsigned long long", "float", "double", "_Bool", "unsigned char"]; N = 16
    pad = R.choice([0, 1, 3, 200, 240, 250, 1000, 4060, 4090, 5000])
    flds = [(f"m{i}", R.choice(T)) for i in range(7)]; R.shuffle(flds)
    st = f"struct in {{ short p; int q; unsigned char r[5]; long long w; }}; struct s {{ {' '.join(f'{t} {n};' for n, t in flds[:3])} char pad[{pad + 1}]; struct in in; {' '.join(f'{t} {n};' for n, t in flds[3:])} int arr[6]; struct in ia[3]; struct s *next; int bit : 5; unsigned bis : 11; {R.choice(T)} last; }}{R.choice(['', '', ' __attribute__((packed))'])};"
    o = ["#include <stdio.h>", st, "static unsigned h; static int fuel; static void T(unsigned x) { h = h * 31u + x; }", "static int pure(int a, int b) { return (a * 7 ^ b) & 7; }",
         "static int set(int *p, int v) { *p += v & 15; return v & 7; }", "static struct s S[3];", f"static int big(int n) {{ char a[{R.choice([40, 300, 5000])}]; a[n] = n; return a[n]; }}"]
    for i, t in enumerate(T): o.append(f"static {t} g{i}[{N}];")
    def u(x, t): return f"(unsigned)(int){x}" if t in ("float", "double") else f"(unsigned){x}"
    def idx(d=0):    # 0 to 7
        r = R.random()
        if r < .45 or d > 2: return R.choice(["i", "j", "k", "i", "j", "(i & 3)", str(R.randrange(8)), "us", "sc"])
        if r < .6: return f"(({idx(d + 1)} {R.choice('+-*^')} {idx(d + 1)}) & 7)"
        if r < .68: return f"pure({idx(d + 1)}, {idx(d + 1)})"
        if r < .76: return f"(({u(*place(d + 1))}) & 7)"
        if r < .82: return f"({idx(d + 1)} ? {idx(d + 1)} : {idx(d + 1)})"
        if r < .86: return f"(int)({R.choice(['char', 'short', 'unsigned char', 'long long'])}){idx(d + 1)}"
        return R.choice(["(i + 1 & 7)", "(j ^ 1)", "(7 - k & 7)", "(unsigned)i", "(i * 1)", "(k + 0)"])
    def struct(d): return R.choice(["(*s)", "s[0]", "S[1]", "(*s->next)", f"S[{idx(d + 1)} % 3]", "(*(struct s *)((char *)S + sizeof *s))", "(s + 1)[-1]", "l"])
    def place(d=0): # an lvalue and its type
        r = R.random()
        if r < .42:
            t = R.randrange(len(T)); a = R.choice([f"g{t}", f"p{t}", f"p{t}", f"p{t}", f"p{t}"]); i = idx(d + 1); w = R.random()
            if w < .6: return f"{a}[{i}]", T[t]
            if w < .7: return f"*({a} + {i})", T[t]
            if w < .78: return f"{a}[{i} + {R.randrange(1, 8)}]", T[t]
            if w < .84: return f"({a} + 8)[-{i}]", T[t]
            if w < .9: return f"*&{a}[{i}]", T[t]
            if w < .95: return f"(&{a}[{i}])[{R.randrange(3)}]", T[t]
            return f"*({T[t]} *)((char *){a} + {i} * sizeof *{a})", T[t]
        s = struct(d); w = R.random(); f, t = R.choice(flds)
        if w < .5: return f"{s}.{f}", t
        if w < .62: return f"{s}.arr[{idx(d + 1)} % 6]", "int"
        if w < .74: n, t = R.choice([("p", "short"), ("q", "int"), ("w", "long long"), ("r[1]", "unsigned char"), (f"r[{idx(d + 1)} % 5]", "unsigned char")]); return f"{s}.in.{n}", t
        if w < .9: n, t = R.choice([("p", "short"), ("q", "int"), ("w", "long long"), (f"r[{idx(d + 1)} % 5]", "unsigned char")]); return f"{s}.ia[{idx(d + 1)} % 3].{n}", t
        return f"{s}.{R.choice(['bit', 'bis'])}", "int"
    def expr(d=0):
        r = R.random()
        if r < .45 or d > 3: return u(*place(d))
        if r < .55: return R.choice([f"(unsigned)(({R.choice('ijk')} << {R.randrange(1, 5)}) + {R.choice('ijk')})", f"(unsigned)({idx(3)} + {idx(3)} * {R.choice([2, 4, 8, 16])} + {R.randrange(9)})", "(unsigned)i", "(unsigned)(j * 3)", str(R.randrange(300)) + "u", "x", "x", "(unsigned)l.arr[k % 6]"])
        if r < .8: return f"({expr(d + 1)} {R.choice('+-*^|&')} {expr(d + 1)})"
        if r < .86: return f"({expr(d + 1)} ? {expr(d + 1)} : {expr(d + 1)})"
        if r < .9: return f"(unsigned)({expr(d + 1)} {R.choice(['<', '==', '&&', '||'])} {expr(d + 1)})"
        if r < .95: return f"(unsigned)pure({expr(d + 1)} & 255, {expr(d + 1)} & 255)"
        return f"({{ int i0 = {idx()}, i = i0; x ^= 3u; {u(*place(2))}; }})" if d == 0 else expr(4)
    def val(t, e): return f"(int)(({e}) & 0x3fff)" if t in ("float", "double") else e
    def stmt(d=0):
        r = R.random(); (p, t) = place(); e = expr(1)
        if r < .30: return f"{p} = {val(t, e)};" + R.choice(["", f" T({u(p, t)});"])
        if r < .42: return f"{p} {R.choice(['^=', '|=', '&='] if t not in ('float', 'double') else ['=', '='])} {val(t, e)};" if t in ("float", "double", "_Bool") or "unsigned" not in t else f"{p} {R.choice(['+=', '-=', '*=', '^='])} {e};"
        if r < .50 and t in ("unsigned", "unsigned char", "unsigned short", "unsigned long long", "char", "double"): return R.choice([f"{p}++;", f"--{p};", f"T({u(p + '++', t)});", f"T({u('++' + p, t)});", f"T({u(p + '--', t)});"])
        if r < .56: (q, t2) = place(); return f"T((unsigned)({p} = {val(t, u(q, t2))}));" if t not in ("float", "double") else f"{p} = (int){q};"
        if r < .60: return f"T(set(&g0[{idx()}], {idx()}) + {R.choice(['x', '1u'])}); T(set(&s->arr[{idx()} % 6], i));"
        if r < .66: return f"{p} = {val(t, f'({idx()} & 1 ? {expr(2)} : {expr(2)})')};"
        if r < .70: return f"{p} = {val(t, f'(unsigned)big({idx()}) + x')};"
        if r < .74: return f"{{ volatile int *vp = &g0[{idx()}]; *vp += 1; T(vp[0]); vp[0] = vp[-0] & 99; }}"
        if d < 2 and r < .80: return f"for ({R.choice('ijk')} = 0; fuel-- > 0 && {(v := R.choice('ijk'))} < 7; {v}++) {{ {stmt(d + 1)} {stmt(d + 1)} }}"
        if d < 2 and r < .85: return f"if ({expr(1)} & 1) {{ {stmt(d + 1)} }} else {{ {stmt(d + 1)} }}"
        if r < .90: return f"{R.choice('ijk')} = {idx()};"
        if r < .93: t = R.randrange(len(T)); return f"p{t} = g{t} + {R.choice(['0', '(i & 1)'])};"
        if r < .95: return f"s = &S[{idx()} % 3];"
        if r < .96: return f"*({{ int *q = g0 + {idx()}, a = {idx()}; q + a; }}) = ({{ int z = {idx()}, y = z * 3; z + y; }}) + ({{ int z = {idx()}; z * 1; }}) * ({{ int y = j + 2; y ^ 5; }});"
        if r < .97: return f"x = {expr()};"
        return f"T({expr()});"
    fs = []
    for f in range(R.randrange(1, 4)):
        ptr = list(range(len(T))); R.shuffle(ptr); par = ptr[:R.randrange(0, 4)]; extra = R.choice(["", f"char frame[{R.choice([200, 900, 5000])}]; frame[i] = 1; T(frame[i]); "])
        sig = ", ".join(["int i", "int j"] + [f"{T[t]} *p{t}" for t in par] + (["struct s *s"] if R.random() < .5 else []))
        o.append(f"static void f{f}({sig}) {{ int k = (i + j) & 7; unsigned x = i * 9u; unsigned short us = j; signed char sc = i; {'' if 'struct s *s' in sig else 'struct s *s = S; '}{' '.join(f'{T[t]} *p{t} = g{t};' for t in ptr if t not in par)} struct s l = S[2]; l.next = S; {extra}{' '.join(stmt() for _ in range(R.randrange(5, 14)))} T(x + i + j + k); T(l.in.q); }}")
        fs.append(f"fuel = 60; f{f}({R.randrange(8)}, {R.randrange(8)}{''.join(f', g{t} + {R.randrange(2)}' for t in par)}{', S + 1' if 'struct s *s' in sig else ''});")
    o.append("int main(void) { for (int i = 0; i < 16; i++) { " + " ".join(f"g{i}[i] = i * {i + 3} % 50;" for i in range(len(T))) + " } for (int i = 0; i < 3; i++) { S[i].next = &S[(i + 1) % 3]; for (int k = 0; k < 6; k++) S[i].arr[k] = i + k; S[i].in.q = i + 7; } "
             + " ".join(fs) + " for (int i = 0; i < 16; i++) { " + " ".join(f"T({u(f'g{i}[i]', t)});" for i, t in enumerate(T)) + " } for (int i = 0; i < 3; i++) { " + " ".join(f"T({u(f'S[i].{n}', t)});" for n, t in flds) + " for (int k = 0; k < 6; k++) T(S[i].arr[k]); for (int k = 0; k < 3; k++) T(S[i].ia[k].q + S[i].ia[k].r[k + 1] + S[i].ia[k].w); T(S[i].in.w + S[i].in.p + S[i].bit + S[i].bis); } printf(\"%u\\n\", h); return 0; }")
    return "\n".join(o) + "\n"

if __name__ == "__main__" and len(sys.argv) == 2: sys.stdout.write(program(int(sys.argv[1]))); sys.exit()
K, OUT = os.path.realpath(sys.argv[1]), sys.argv[5] if len(sys.argv) > 5 else None
HERE = os.path.dirname(os.path.realpath(__file__)); PC = ["-w", "-std=gnu11", "-O0", "-fwrapv", "-funsigned-char", "-m32", "-msse2", "-mfpmath=sse", "-fno-strict-aliasing"]

def run(cmd):
    try: p = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired: return 1, "timeout"
    return p.returncode, (p.stdout + p.stderr[:300]).strip()

def one(seed):
    with tempfile.TemporaryDirectory() as d:
        text = program(seed); open(d + "/p.c", "w").write(text)
        pc = lambda cc: run([d + "/" + cc]) if not run([cc, *PC, d + "/p.c", "-o", d + "/" + cc])[0] else None
        def ours(*o):
            r = run([K + "/tcc", "-B" + K, "-nostdlib", "-nostdinc", f"-I{K}/headers", f"-I{K}/include", "-w", *o, "-stack-size=65536", K + "/lib/sos.o", K + "/lib/note.o", d + "/p.c", K + "/lib/libc.a", K + "/lib/thumb-libtcc1.a", "-o", d + "/x"])
            return r if r[0] else run([sys.executable, *([HERE + "/thumb-strict.py", K] if os.environ.get("STRICT") else [K + "/runelf.py"]), d, d + "/x"])
        g = pc("gcc")
        if g is None: return f"{seed} gcc refuses it"
        a, b = ours(), ours("-fno-register-locals")
        if a == b == g: return None
        c = pc("clang"); why = f"{'apart from gcc only' if a == c else 'gcc and clang differ'}: {a}, {g}, {c}" if a == b and g != c and not a[0] else f"WRONG: {a}, without registers {b}, gcc {g}, clang {c}"
        if OUT: open(f"{OUT}/{seed}.c", "w").write(text)
        return f"{seed} {why}"

if __name__ == "__main__":
    first, last, wrong = int(sys.argv[2]), int(sys.argv[3]), 0
    if OUT: os.mkdir(OUT)
    with ProcessPoolExecutor(int(sys.argv[4])) as ex:
        for r in ex.map(one, range(first, last + 1), chunksize=4):
            if r: print(r, flush=True); wrong += "WRONG" in r
    print(f"seeds {first} to {last}: {wrong} wrong", flush=True); sys.exit(wrong != 0)
