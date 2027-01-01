#!/usr/bin/env python3
"""thumb-stmtexpr-test.py <kit> <first seed> <last seed> <jobs> [<new directory for what differs>]: random C programs whose statement
expressions are left by return, goto, break and continue, while values wait outside for theirs: comparisons, && and ||, calls,
long long, float, double, globals, places in arrays and structures, arguments, copies of structures, results of i++. By the kit's compiler with and
without -fno-register-locals, in the emulator, beside gcc -m32 and, where that differs, clang: where those two differ C leaves it open, and so it
does where clang's sanitizer finds something in a program that differs: a large number made an int, mostly.
The kit is as for thumb-self-test.sh, of either form; this Python needs the package unicorn. thumb-stmtexpr-test.py <seed>: the program."""
import os, random, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor

def program(seed):
    R = random.Random(seed)
    o = ["#include <stdio.h>", "static unsigned h; static void T(unsigned x) { h = h * 31u + x; } static int n, left; static void gone(int **p) { left += **p; }",
         "int g = 5, G[16]; short H[16]; unsigned char B[16]; long long L = 77, M[4] = { 5, -6, 1ll << 40, 9 }; float F = 1.5f; double D = 2.25; struct s { int a; short b; long long l; unsigned f:5; int v[3]; } S[4], *P = S + 1; int *Q = G + 2; char far_away[70000]; int Z[4];",
         "static int call(int a, int b) { return a * 3 - b; } static long long wide(int a) { return (long long)a << 33 | 5; } static float half(int a) { return a / 2.0f; } static double dbl(int a) { return a * 1.25; }",
         "static int many(int a, int b, int c, long long d, int e, int f) { return a + b * 2 + c * 3 + (int)d * 5 + e * 7 + f * 11; } static struct s whole(int i) { return S[i & 3]; } static int (*ptr)(int, int) = call; static int vary(int n, ...) { return n; }"]
    def cond(): return f"{R.choice(['x', 'y', 'i', 'g', 'n'])} {R.choice(['<', '>', '==', '!=', '<=', '>='])} {R.choice(['x', 'y', '3', '7', '(i & 3)', 'G[i & 7]', '0'])}"
    def v():     # a value that waits; whatever it reads is not changed in any statement expression
        return R.choice(["(x > y)", "(x < 7)", "(x == i)", "(x && y)", "(x || i)", "!x", "!(x > i)", "((unsigned)x > (unsigned)y)", "(a > b)", "(a == 3)", "(L > a)", "(f > F)", "(f <= 2)", "(d > D)", "(d != 0)", "(x > y && i)", "(x > y || a > b)", "(x > 3 ? y : i)", "(x ? a : b)", "(x < y ? f : F)",
            "call(x, y)", "wide(i)", "half(x)", "dbl(y)", "ptr(y, i)", "x", "y", "i", "a", "b", "f", "d", "g", "L", "F", "D", "x * y", "(x + y)", "(a + b)", "a * y", "(a >> (i & 15))", "(f * F)", "(d + D)", "(x << 2)", "-x", "~y", "G[i & 7]", "H[x & 7]", "B[(x + 1) & 7]", "M[i & 3]", "S[i & 3].b", "S[i & 3].l",
            "P->v[i % 3 & 1]", "P->f", "*Q", "Q[1]", "(long)&G[i & 7] % 4", "(&G[x & 7] - G)", "(char)x", "(short)(x * 99)", "(unsigned char)y", "(x % 7)", "(a / 3)", "(_Bool)x", "(x & 1 ? 1.5 : d)", "S[x & 3].v[y & 1]", "far_away[65000 + (i & 7)]", "whole(i).a", "whole(x).l", "(int)d", "(unsigned)(f + 9)", "(0, x)"])
    def leave(loop):
        r = R.choice(["return", "goto", "goto"] + ["break", "continue", "continue"] * loop)
        return f"{{ n++; {'return ' + R.choice(['9', 'x + 1', 'i', 'call(x, 3)', 'x > y']) if r == 'return' else 'goto out' if r == 'goto' else r}; }}"
    def se(d, loop):
        s = []
        if R.random() < .25: s.append("int z = i + 1; __attribute__((cleanup(gone))) int *q = &z;")
        s.append(f"{R.choice(['int', 'int', 'unsigned', 'long long', 'short', 'float', 'double'])} w = {R.choice(['g', 'x', '8', 'L', 'G[i & 3]', 'call(i, x)', '(int)f', '(int)d'])};")
        for _ in range(R.randrange(1, 3)):
            r = R.random()
            if r < .7: s.append(f"if ({cond()}) {leave(loop)}")
            elif r < .8: s.append(f"if ({cond()}) w += {ex(d + 1, loop)}; else {leave(loop)}")
            elif r < .9: s.append(f"for (int k = 0; k < 3; k++) {{ if (k == (i & 3)) break; w += k; if ({cond()}) {R.choice(['return 4;', 'goto out;', 'continue;'])} }}")
            else: s.append(f"switch (i & 3) {{ case 0: w += 2; break; case 1: {leave(0)} default: w -= 1; }}")
        s.append(R.choice(["w;", "w;", "w > 3;", "w + 1;", "w && x;", "call(w, 2);", "G[(int)w & 7];", f"{v()};"]))
        return "({ " + " ".join(s) + " })"
    def ex(d, loop):
        r = R.random()
        if d > 2: return v()
        a, b = v(), se(d, loop)
        if r < .55: return f"({a} {R.choice('+-*')} {b})"
        if r < .63: return f"({v()} {R.choice('+-')} ({a} {R.choice('+-*')} {b}))"
        if r < .68: return f"({b} {R.choice('+-')} {se(d + 1, loop)})"
        if r < .73: return f"({a} {R.choice(['<', '==', '>', '&&', '||'])} {b})"
        if r < .77: return f"({a} ? {b} : {v()})"
        if r < .82: return f"call({a}, {b})"
        if r < .86: return f"many({v()}, {a}, {v()}, {v()}, {b}, {v()})"
        if r < .89: return f"ptr({a}, {b})"
        if r < .93: return f"G[({a if 'f' not in a and 'd' not in a and 'F' not in a and 'D' not in a and 'half' not in a else 'x'} + (int){b}) & 7]"
        return f"({a}, {b})" if r < .96 else f"({v()} + {ex(d + 1, loop)})"
    def safe(e): return f"T((unsigned)(long long)({e}));"
    def st(loop):
        r = R.random()
        if r < .55: return safe(ex(0, loop))
        if r < .7: return f"{R.choice(['r', 'r', 'Z[1]', 'Z[i & 3]', 'll', '*(Z + (x & 3))'])} {R.choice(['=', '+=', '-=', '^='])} (int)(long long){ex(0, loop)};"
        if r < .76: return f"{R.choice(['fl', 'db', 'll', 'r'])} = {v()}, r += {se(0, loop)};"
        if r < .82: return f"if ({ex(0, loop)}) r++; else r += 2;"
        if r < .88: return f"{{ struct s t = S[({v() if 0 else 'x'} + (int){se(0, loop)}) & 3]; T(t.a + t.v[2]); }}"
        if r < .94: return f"{{ int u = i; r += u++ + {se(0, loop)}; T(u); }}"
        return f"T(({v()}, (x > y)) + {se(0, loop)});"
    k = R.randrange(3, 7)
    for m in range(k):
        o.append(f"__attribute__((noinline)) int f{m}(int x, int y, long long a, long long b, float f, double d) {{ int i = 0, r = 0; long long ll = 1; float fl = 0; double db = 0; {' '.join(st(0) for _ in range(R.randrange(0, 2)))} "
                 f"for (i = 0; i < 5; i++) {{ {' '.join(st(1) for _ in range(R.randrange(1, 4)))} T(r); }} T(77); out: T(r + (unsigned)ll + (int)fl + (int)db); return r + i; }}")
    o.append("int main(void) { for (int i = 0; i < 16; i++) G[i] = i * 5 - 9, H[i] = i * 7 - 20, B[i] = i * 31; for (int i = 0; i < 4; i++) { S[i].a = i + 3; S[i].b = -i; S[i].l = i * 1000000007ll * 9; S[i].f = i * 7; S[i].v[0] = i; S[i].v[1] = 2; S[i].v[2] = 8; } for (int i = 0; i < 8; i++) far_away[65000 + i] = i * 9; "
             + " ".join(f"T(f{m}({R.randrange(-3, 12)}, {R.randrange(-3, 12)}, {R.randrange(-3, 12)}, {R.choice(['3', '1ll << 34', '-2'])}, {R.choice(['1.5f', '2', '-3.25f'])}, {R.choice(['0', '2.25', '7.5'])}));" for m in range(k) for _ in range(3))
             + ' for (int i = 0; i < 4; i++) T(Z[i]); printf("%u %d %d\\n", h, n, left); return 0; }')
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
        if "WRONG" in why and not run(["clang", *PC, "-fsanitize=undefined", "-fno-sanitize=shift,signed-integer-overflow", d + "/p.c", "-o", d + "/san"])[0] and "runtime error" in subprocess.run([d + "/san"], capture_output=True, text=True).stderr:
            why = f"open in C: {a}"
        if OUT: open(f"{OUT}/{seed}.c", "w").write(text)
        return f"{seed} {why}"

if __name__ == "__main__":
    first, last, wrong = int(sys.argv[2]), int(sys.argv[3]), 0
    if OUT: os.mkdir(OUT)
    with ProcessPoolExecutor(int(sys.argv[4])) as ex:
        for r in ex.map(one, range(first, last + 1), chunksize=4):
            if r: print(r, flush=True); wrong += "WRONG" in r
    print(f"seeds {first} to {last}: {wrong} wrong", flush=True); sys.exit(wrong != 0)
