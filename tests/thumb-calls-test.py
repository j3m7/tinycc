#!/usr/bin/env python3
"""thumb-calls-test.py <kit> <first seed> <last seed> <jobs> [<new directory for what differs>]: random C programs that call functions
through pointers read from memory: members of structures, tables, pointers to pointers, results of calls; with structures of 1 to 24
bytes by value, in registers, on the stack and in both, beside int, char, short, long long, float and double, and with calls inside the
arguments. By the kit's compiler, in the emulator, beside gcc -m32. The kit is as for thumb-self-test.sh, of either form; this Python
needs the package unicorn. FLAGS: for the compiler. thumb-calls-test.py <seed>: that program, to stdout."""
import os, random, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor

def program(seed):
    R = random.Random(seed); out = ["#include <stdio.h>", "static unsigned h; static void T(unsigned x) { h = h * 31u + x; }"]
    SC = ["int", "unsigned", "char", "short", "unsigned char", "long long", "float", "double"]; ST = []
    for k in range(4):
        n = R.choice([1, 2, 3, 4, 4, 5, 7, 8, 8, 12, 16, 17, 20, 24]); ST.append((f"struct s{k}", n))
        out.append(f"struct s{k} {{ " + (f"int a[{n // 4}];" if n % 4 == 0 and R.random() < 0.7 else f"unsigned char a[{n}];") + " };")
        m = f"(int)sizeof(struct s{k})"
        out.append(f"static struct s{k} mk{k}(unsigned x) {{ struct s{k} s; unsigned char *p = (unsigned char *)&s; for (int i = 0; i < {m}; i++) p[i] = x += x * 5 + i + 1; return s; }}")
        out.append(f"static unsigned of{k}(struct s{k} s) {{ unsigned char *p = (unsigned char *)&s; unsigned x = 7; for (int i = 0; i < {m}; i++) x = x * 33u + p[i]; return x; }}")
    fs = []
    for f in range(R.randrange(3, 6)):
        ps = [R.choice(SC) if R.random() < 0.5 else R.choice(ST)[0] for _ in range(R.randrange(1, 6))]; rt = R.choice(["int", "unsigned", "unsigned", "long long", "double", R.choice(ST)[0]])
        su = " + ".join(f"of{p[-1]}(p{i}) * {i * 2 + 3}u" if p[0] == "s" and "struct" in p else f"(unsigned)(int)p{i} * {i * 2 + 3}u" for i, p in enumerate(ps))
        sig = ", ".join(f"{p} p{i}" for i, p in enumerate(ps)); va = R.random() < 0.15
        ret = f"mk{rt[-1]}(x)" if "struct" in rt else "(int)x" if rt != "unsigned" else "x"
        out.append(f"typedef {rt} F{f}({sig}{', ...' * va}); static {rt} f{f}({sig}{', ...' * va}) {{ unsigned x = {su}; return {ret}; }}"); fs.append((rt, ps, va))
    mem = " ".join(f"F{f} *f{f};" for f in range(len(fs)))
    out.append(f"struct ops {{ int pad; {mem} struct ops *next; F0 *t[3]; F1 **pp; }};")
    out.append("static struct ops o1, o2 = { 1, " + ", ".join(f"f{f}" for f in range(len(fs))) + ", &o1, { f0, f0, f0 }, &o1.f1 }, *to = &o2; static struct ops *get(int n) { return n & 1 ? &o1 : &o2; }")
    def way(f):
        w = [f"o->f{f}", f"(*o->f{f})", f"o->next->f{f}", f"o[i].f{f}", f"get({R.randrange(4)})->f{f}", f"(*&o->f{f})", f"to->f{f}", f"o2.f{f}", f"f{f}", f"(i ? o->f{f} : f{f})", f"l{f}", f"(*pl{f})", f"pl{f}[i]", f"({{ o->f{f}; }})"]
        if f == 0: w += ["o->t[i]", "o->t[j + 1]", "(*o->t[j])", "to->next->t[2 - j]"]
        if f == 1: w += ["(*o->pp)", "o->pp[i]", "(**o->pp)"]
        return R.choice(w)
    def val(t, d):
        if "struct" in t:
            fit = [f for f in range(len(fs)) if fs[f][0] == t]
            if fit and d < 2 and R.random() < 0.3: return call(R.choice(fit), d + 1)
            return R.choice([f"v{t[-1]}", f"v{t[-1]}", f"(*w{t[-1]})", f"w{t[-1]}[i]", f"mk{t[-1]}({R.randrange(99)})"])
        fit = [f for f in range(len(fs)) if "struct" not in fs[f][0]]
        if fit and d < 2 and R.random() < 0.25: return f"(int){call(R.choice(fit), d + 1)} % 100"
        return R.choice([str(R.randrange(100)), "i", "j", "(i + 3)", "n", "n % 7", f"(int)sizeof *o % 3", "q", "(int)q + j"])
    def call(f, d): return f"{way(f)}({', '.join(val(t, d) for t in fs[f][1])}{', 5, 6.5' * fs[f][2]})"
    for c in range(3):
        keep = [k for k in range(4) if R.random() < 0.7]; R.shuffle(keep); first = R.random() < 0.6
        sig = ", ".join((["struct ops *o"] if first else []) + [f"struct s{k} v{k}" for k in keep] + ([] if first else ["struct ops *o"]) + ["int n"])
        b = [f"struct s{k} v{k} = mk{k}(n + {k});" for k in range(4) if k not in keep] + [f"struct s{k} *w{k} = &v{k};" for k in range(4)] + [f"F{f} *l{f} = o->f{f}, **pl{f} = &l{f};" for f in range(len(fs))] + ["int i = 0, j = n & 1; long long q = n * 3;"]
        for _ in range(R.randrange(3, 8)):
            f = R.randrange(len(fs)); e = call(f, 0); rt = fs[f][0]
            b.append(f"T(of{rt[-1]}({e}));" if "struct" in rt else f"T((unsigned)(int){e}{R.choice(['', ' + (unsigned)(int)' + call(R.choice([x for x in range(len(fs)) if 'struct' not in fs[x][0]]), 1)])});")
        out.append(f"static void c{c}({sig}) {{ {' '.join(b)} }}"); arg = ", ".join((["&o2"] if first else []) + [f"mk{k}({k + 40})" for k in keep] + ([] if first else ["&o2"]) + [str(R.randrange(1, 50))])
        out.append(f"static void m{c}(void) {{ c{c}({arg}); }}")
    out.append("int main(void) { o1 = o2; o1.next = &o2; m0(); m1(); m2(); printf(\"%u\\n\", h); return 0; }")
    return "\n".join(out) + "\n"

K, OUT = os.path.realpath(sys.argv[1]), sys.argv[5] if len(sys.argv) > 5 else None

def run(cmd):
    try: p = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired: return 1, "timeout"
    return p.returncode, (p.stdout + p.stderr[:300]).strip()

def one(seed):
    with tempfile.TemporaryDirectory() as d:
        text = program(seed); open(d + "/p.c", "w").write(text)
        if (e := run(["gcc", "-w", "-std=gnu11", "-m32", "-O0", "-funsigned-char", "-msse2", "-mfpmath=sse", d + "/p.c", "-o", d + "/pc"]))[0]: return f"{seed} gcc refuses it: {e}"
        r = run([K + "/tcc", "-B" + K, "-nostdlib", "-nostdinc", f"-I{K}/headers", f"-I{K}/include", "-w", *os.environ.get("FLAGS", "").split(), "-stack-size=65536",
                 K + "/lib/sos.o", K + "/lib/note.o", d + "/p.c", K + "/lib/libc.a", K + "/lib/thumb-libtcc1.a", "-o", d + "/x"])
        a = r if r[0] else run([sys.executable, K + "/runelf.py", d, d + "/x"]); g = run([d + "/pc"])
        if a == g: return None
        if OUT: open(f"{OUT}/{seed}.c", "w").write(text)
        return f"{seed} WRONG: {a}, gcc {g}"

if __name__ == "__main__":
    if len(sys.argv) == 2: sys.stdout.write(program(int(sys.argv[1]))); sys.exit()
    first, last, wrong = int(sys.argv[2]), int(sys.argv[3]), 0
    if OUT: os.mkdir(OUT)
    with ProcessPoolExecutor(int(sys.argv[4])) as ex:
        for r in ex.map(one, range(first, last + 1), chunksize=4):
            if r: print(r, flush=True); wrong += 1
    print(f"seeds {first} to {last}: {wrong} wrong", flush=True); sys.exit(wrong != 0)
