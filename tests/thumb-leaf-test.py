#!/usr/bin/env python3
"""thumb-leaf-test.py <kit> <first seed> <last seed> <jobs> [<new directory for what differs>]: random C programs of small functions
that call nothing, or only something the compiler adds (divisions, doubles, copies), or only on one way through: with 0 to 7
parameters of every kind, a few variables, globals, arrays near and far in the frame, structures, alloca(), variable arguments,
__builtin_return_address(). Their caller has values of its own in all registers. By the kit's compiler with and without
-fno-register-locals, in the emulator, beside gcc -m32 and, where that differs, clang: where those two differ C leaves it open.
DIV=1: with many divisions and remainders. STRICT=1: thumb-strict.py looks at each call's rules too. The kit is as for thumb-self-test.sh, of either form; this Python needs the package
unicorn. thumb-leaf-test.py <seed>: the program."""
import os, random, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor

DIV = os.environ.get("DIV") == "1"

def program(seed):
    R = random.Random(seed); T = ["int", "int", "int", "unsigned", "char", "signed char", "short", "unsigned short", "long long", "float", "double", "_Bool"]
    o = ["#include <stdio.h>", "#include <stdarg.h>", "struct a { int x, y; }; struct b { char c; short s; int v[5]; }; struct c { long long l; char t; };",
         "static unsigned h; static void T(unsigned x) { h = h * 31u + x; } int G[16]; short H[70000]; unsigned char B[9]; long long L; static int z; struct b S; double D = 1.5; int *P = G + 3;",
         "static int other(int a) { z += a; return z & 7; }"]
    calls = []
    for f in range(R.randrange(4, 9)):
        q0 = R.random() < .7; ps = [R.choice([t for t in T if not (q0 and t in ("float", "double"))] + ["int *", "int *", "struct a", "struct b", "struct c", "struct a *", "char *"]) for _ in range(R.choice([0, 1, 1, 2, 2, 2, 3, 3, 4, 5, 7]))]
        names = [f"p{i}" for i in range(len(ps))]; used = [n for n in names if R.random() < .85]; kind = R.random(); loc = []; body = []
        for i in range(R.choice([0, 0, 1, 2, 3, 5, 8])): loc.append(f"v{i}"); body.append(f"int v{i} = {R.randrange(-9, 300)};")
        arr = R.choice([0, 0, 0, 0, 0, 3, 40, 300, 1500]); body += [f"int a[{arr}]; a[{arr - 1}] = 5; a[1] = 3; a[0] = 2;"] if arr else []
        if R.random() < .1: body.append("char *m = __builtin_alloca(24); m[3] = 4; m[20] = 9; T((unsigned)(unsigned long)m & 7); "); loc.append("m[3]"); loc.append("m[20]")
        if R.random() < .1: n = R.choice([n for n in used if ps[int(n[1:])] in ("int", "unsigned", "char", "short")] or ["z"]); body.append(f"{{ int w[({n} & 15) + 1]; w[0] = 1; w[{n} & 15] = {n}; w[0] += 3; z ^= w[0] + w[{n} & 15]; }}" + (f" int u[({n} & 7) + 2]; u[0] = 4; u[1] = {n};" if R.random() < .5 else "")); loc += ["u[0]", "u[1]"] if " u[" in body[-1] else []
        quiet = q0     # nothing in it that the compiler makes a call of
        def term():
            r = R.random()
            if r < .5 and used:
                n = R.choice(used); t = ps[int(n[1:])]
                return {"int *": R.choice([f"*{n}", f"{n}[2]", f"{n}[({atom()}) & 3]"]), "char *": f"{n}[({atom()}) & 7]", "struct a": f"{n}.{R.choice('xy')}", "struct a *": f"{n}->{R.choice('xy')}", "struct b": R.choice([f"{n}.c", f"{n}.s", f"{n}.v[{R.randrange(5)}]"]), "struct c": R.choice([f"(int){n}.l", f"{n}.t"])}.get(t, f"(int){n}" if t in ("float", "double", "long long") else n)
            if r < .75: return R.choice(["G[1]", "z", "H[9]", "H[65000]", "B[2]", "(int)L", "S.v[2]", "*P", "G[(%s) & 15]" % atom(), "H[(%s) & 1023]" % atom(), "(int)L" if quiet else "(int)D"] + (["a[0]", f"a[{arr - 1}]", "a[(%s) & 1]" % atom()[:60].replace("a[", "G[")] if arr else []))
            return atom()
        def atom(): return R.choice((loc or ["5"]) + [str(R.randrange(99)), "z"] + [n for n in used if ps[int(n[1:])] in ("int", "unsigned", "char", "short")])
        def ex(d=0):
            if DIV and d < 5 and R.random() < .45: # the operands can be such ones again, so that many registers are in use
                x, y, o = ex(d + 1), ex(d + 1), R.choice("/%%%")
                return R.choice([f"({x} {o} (({y} & 63) + 1))", f"({x} {o} (-(({y} & 15) + 2)))", f"((unsigned)({x}) {o} ((unsigned)({y}) >> 1 | 1))", f"({atom()} - ({x} {o} (({atom()} & 31) | 1)))"])
            r = R.random()
            if r < .4 or d > 2: return term()
            if r < .8: return f"({ex(d + 1)} {R.choice('+-*^&|')} {ex(d + 1)})"
            if r < .86: return f"({ex(d + 1)} {R.choice('/%')} (({ex(d + 1)} & 7) + 1))"
            if r < .9: return f"({ex(d + 1)} {R.choice(['<', '==', '>='])} {ex(d + 1)})"
            if r < .95: return f"({ex(d + 1)} ? {ex(d + 1)} : {ex(d + 1)})"
            return f"(({ex(d + 1)} & 0xffff) {R.choice(['<<', '>>'])} {R.randrange(1, 9)})"
        def st(d=0):
            r = R.random()
            if r < .35 and loc: return f"{R.choice(loc)} {R.choice(['=', '+=', '^=', '-='])} {ex()};"
            if r < .6: return f"{R.choice(['G[2]', 'z', 'H[3]', 'H[69999]', 'B[1]', 'L', 'S.v[1]', 'G[(%s) & 15]' % atom(), 'S.c'])} = {ex()};"
            if r < .62 and used: n = R.choice(used); t = ps[int(n[1:])]; return f"{n}{'.x' if t == 'struct a' else '->y' if t == 'struct a *' else '.v[1]' if t == 'struct b' else '.t' if t == 'struct c' else '[1]' if '*' in t else ''} = {ex()} & 63;"
            if r < .72 and d < 2: return f"if ({ex()}) {{ {st(d + 1)} }}" + R.choice(["", f" else {{ {st(d + 1)} }}"])
            if r < .8 and d < 2: return f"for (int i = 0; i < {R.randrange(1, 6)}; i++) {{ {st(d + 1)} z += i; }}"
            if r < .85: return f"if ({ex()} > {R.randrange(900)}) return {ex()} & 0xfffff;"
            if r < .88 and not quiet: return f"D = D + {R.randrange(4)};"
            if r < .91 and kind < .25 and not quiet: return f"if (z & 1) z ^= other({atom()});"
            if r < .93: return "S = S;" if R.random() < .5 else "{ struct b t = S; S.v[0] = t.v[3] + 1; }"
            if r < .95: return "if (!__builtin_return_address(0)) z = 99;"
            return f"z ^= {ex()};"
        body += [st() for _ in range(R.randrange(0, 5))]; rt = R.choice(["int", "int", "int", "unsigned", "char", "short", "long long", "double", "float", "void", "struct a", "struct b"]); va = ps and R.random() < .1
        if va: body.insert(0, f"va_list ap; int q; va_start(ap, {names[-1]}); q = va_arg(ap, int); q += va_arg(ap, int); va_end(ap); z ^= q;")
        ret = "" if rt == "void" else "{ struct a r = { %s, 3 }; return r; }" % ex() if rt == "struct a" else "{ struct b r = S; r.v[4] = %s; return r; }" % ex() if rt == "struct b" else f"return {ex()} & 0xfffff;"
        if rt in ("void", "struct a", "struct b"): body = [b for b in body if "return " not in b or "__builtin_return" in b and "else" not in b]
        o.append(f"__attribute__((noinline)) {rt} f{f}({', '.join(f'{t} {n}' for t, n in zip(ps, names)) or 'void'}{', ...' if va else ''}) {{ {' '.join(body)} {ret} }}")
        arg = {"int *": "G + 4", "char *": "(char *)B", "struct a": "sa", "struct b": "S", "struct c": "sc", "struct a *": "&sa"}
        call = f"f{f}({', '.join(arg.get(t, R.choice(['i', 'j', 'k + 1', str(R.randrange(100))])) for t in ps)}{', j, 17' if va else ''})"
        calls.append({"void": f"{call};", "struct a": f"T({call}.x);", "struct b": f"T({call}.v[4]);"}.get(rt, f"T((unsigned)(int){call});") + " T(i * 3 + j * 5 + k * 7 + l * 11 + m * 13 + n * 17); T(sa.x + sa.y + sc.t); T(z);")
    o.append("static void caller(int i, int j) { int k = i ^ 5, l = j * 3, m = i + j, n = 77; struct a sa = { i, 9 }; struct c sc = { 1234567890123ll, 7 }; " + " ".join(calls) + " k += n; l ^= m; T(k + l + i + j + m); }")
    o.append("int main(void) { for (int i = 0; i < 16; i++) G[i] = i * 7 - 20, H[i * 4001] = i * 31; for (int i = 0; i < 5; i++) S.v[i] = i + 2; for (int i = 0; i < 9; i++) B[i] = i * 40; caller(3, 8); caller(-2, 5); caller(100, 1); "
             "for (int i = 0; i < 16; i++) T(G[i] + H[i]); for (int i = 0; i < 5; i++) T(S.v[i]); T((unsigned)L + (unsigned)(int)D + B[1] + S.c); T(H[69999]); printf(\"%u\\n\", h); return 0; }")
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
