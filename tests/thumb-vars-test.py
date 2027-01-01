#!/usr/bin/env python3
"""thumb-vars-test.py <seed>: a random C program about variables that live in registers, to stdout. thumb-vars-rand.py runs many.

An even seed: the C standard fixes the output. No variable is changed and used in one full expression without a sequence point
between, and no order of operands or arguments shows (T() is a function: what it is given is computed before h is read).
An odd one: variables are changed and used anywhere in an expression. C says nothing of the result, but it must be the same with
and without -fno-register-locals.

In it: more variables than registers, int, unsigned, long, enum and pointers beside char, short, long long, float, double and
structures; labels right behind a step whose value nobody wants; alloca() where nothing is in the frame; assignments, ++ and compound assignments inside operands, arguments, conditions, comma and statement expressions, those
inside each other and with one name for several variables; narrow reads; pointers walked with *p++; variables whose address is taken;
shadowing, goto, switch, loops, calls through pointers, recursion, parameters on the stack and variable ones, structures returned,
variable-length arrays."""
import random, sys

def program(seed):
    R = random.Random(seed); WILD = seed % 2; cnt = [0]; out = []
    def new(): cnt[0] += 1; return cnt[0]
    TY = ["int", "unsigned", "long", "unsigned long", "enum e", "char", "unsigned char", "signed char", "short", "unsigned short", "long long", "unsigned long long", "float", "double"]
    W = [9, 9, 3, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1]
    class V:
        def __init__(s, n, t): s.n, s.t = n, t
    # expressions: 'free' are the variables that this full expression may still change; a change takes one from it and from 'read'
    class C:
        def __init__(s, vs, ps):
            s.vs, s.ps = vs, ps; s.free = [v for v in vs if R.random() < 0.4]; s.read = [v for v in vs if v not in s.free]; s.pf = [p for p in ps if R.random() < 0.4]; s.pr = [p for p in ps if p not in s.pf]
            if WILD: s.free, s.read, s.pf, s.pr = list(vs), list(vs), list(ps), list(ps)
            s.calls = R.random() < 0.6 and len(fs) > 0
            if s.calls and not WILD: s.pf, s.pr = [], [] # a function changes what they point to
    def num(): return R.choice([str(R.randrange(10)), str(R.randrange(10)), str(R.randrange(300)), hex(R.getrandbits(32)) + "u", "255u", "65536u"])
    def small(v): # its value as unsigned, defined for each type
        return f"(unsigned)(int){v.n}" if v.t in ("float", "double") else f"(unsigned){v.n}"
    def expr(c, d=0):
        r = R.random()
        if WILD and d < 4 and R.random() < 0.3:
            if c.pr and R.random() < 0.4: return f"((unsigned)*{(p := R.choice(c.pr))} + (unsigned)({p} = {p} {R.choice('+-')} 1, {expr(c, d + 2)}))"
            iv = [v for v in c.read if v.t in ('int', 'unsigned', 'long', 'unsigned long')]
            if len(iv) > 1:
                a, b = R.sample(iv, 2); return f"((unsigned)({a.n} = {b.n}) {R.choice('+-^')} {R.choice([f'(unsigned)({b.n} ^= {expr(c, d + 2)})', f'(unsigned)({b.n} = {expr(c, d + 2)})', expr(c, d + 1)])})"
        if d > 3 or r < 0.26:
            if c.read and R.random() < 0.8: return small(R.choice(c.read))
            return num()
        if r < 0.50: return f"({expr(c, d + 1)} {R.choice(['+', '-', '*', '^', '&', '|', '+', '-'])} {expr(c, d + 1)})"
        if r < 0.56: return f"({expr(c, d + 1)} {R.choice(['<<', '>>'])} ({expr(c, d + 1)} & 15))"
        if r < 0.60: return f"({expr(c, d + 1)} {R.choice(['/', '%'])} (({expr(c, d + 1)} & 255) + 1))"
        if r < 0.66: return f"({expr(c, d + 1)} {R.choice(['<', '>', '==', '!=', '<=', '>=', '&&', '||'])} {expr(c, d + 1)})"
        if r < 0.70: return f"({expr(c, d + 1)} ? {expr(c, d + 1)} : {expr(c, d + 1)})"
        if r < 0.74: return f"(unsigned)({R.choice(['char', 'signed char', 'short', 'unsigned short', 'unsigned char', 'int', 'long long'])}){expr(c, d + 1)}"
        if r < 0.77: return R.choice(["-", "~", "!"]) + f"({expr(c, d + 1)})"
        if r < 0.87 and c.free: return change(c, d)
        if r < 0.90 and c.pf:
            p = R.choice(c.pf) if WILD else c.pf.pop(R.randrange(len(c.pf)))
            return R.choice([f"(unsigned)*{p}++", f"(unsigned)*++{p}", f"(unsigned)*{p}--", f"({p} += 1, (unsigned){p}[-1])", f"(unsigned)*({p} = {p} + 1)"])
        if r < 0.92 and c.pr:
            p = R.choice(c.pr); return R.choice([f"(unsigned)*{p}", f"(unsigned){p}[1]", f"(unsigned){p}[({expr(c, d + 2)} & 1)]", f"(unsigned)({p} - buf)"])
        if r < 0.96 and c.calls:
            c.calls = False # one call that shows in an expression
            f = R.randrange(len(fs)); return call(c, d, f)
        if r < 0.985:
            n = R.choice(["qa", "qb", f"q{new()}"]); v = V(n, "unsigned"); kr, kf = c.read[:], c.free[:]; c.read[:] = [x for x in kr if x.n != n]; c.free[:] = [x for x in kf if x.n != n]; e = expr(c, d + 1); kf = [x for x in kf if x.n == n or x in c.free]; c.read[:] = kr; c.read[:] = [x for x in c.read if x.n != n] + [v] * 3; c.free[:] = [x for x in c.free if x.n != n] + [v] * 2 * WILD; m = expr(c, d + 2)
            c.free[:] = [x for x in kf if x.n == n or x in c.free]; c.read[:] = kr
            return f"({{ {R.choice(TY[:5])} {n} = {e}; {n} {R.choice(['+=', '^=', '*='])} {m}; {R.choice([n + '++;', '--' + n + ';', ''])} (unsigned){n}; }})".replace("enum e " + n + " =", "unsigned " + n + " =").replace("int " + n + " =", "unsigned " + n + " =").replace("unsigned unsigned", "unsigned").replace("long " + n + " =", "unsigned long " + n + " =").replace("unsigned unsigned", "unsigned")
        return f"pure({expr(c, d + 1)}, {expr(c, d + 1)})"
    def change(c, d):
        v = R.choice(c.free) if WILD else c.free.pop(R.randrange(len(c.free))); r = R.random()
        if v.t in ("float", "double"): return f"(unsigned)(int)({v.n} = (int)(({expr(c, d + 1)}) & 0xffff))"
        if r < 0.35: return f"(unsigned)({v.n} = {expr(c, d + 1)})"
        if r < 0.62 and v.t.startswith("unsigned"): return f"(unsigned)({R.choice([v.n + '++', '++' + v.n, v.n + '--', '--' + v.n])})"
        if r < 0.62: return f"(unsigned)({v.n} {R.choice(['^=', '&=', '|='])} {expr(c, d + 1)})"
        if r < 0.85: return f"(unsigned)({v.n} {R.choice(['+=', '-=', '*='])} {expr(c, d + 1)})" if v.t.startswith("unsigned") else f"(unsigned)({v.n} {R.choice(['^=', '&='])} {expr(c, d + 1)})"
        return f"({v.n} = {expr(c, d + 1)}, {small(v)} {R.choice('+^-')} {num()})"
    fs = []
    def call(c, d, f):
        kind, n, ps = fs[f]
        a = ", ".join(expr(c, d + 1) for _ in ps)
        if kind == "va": a = a + ", 3, " + ", ".join(expr(c, d + 2) for _ in range(3))
        s = f"{n}({a})" if R.random() < 0.7 else f"(*{R.choice(['', '*'])}fp_{n})({a})"
        return f"(unsigned){s}.b" if kind == "st" else f"(unsigned){s}"
    def full(vs, ps): return expr(C(vs, ps))
    def stmt(vs, ps, taken, depth, loop, labels):
        r = R.random(); n = new()
        uv = [v for v in vs if v.t.startswith("unsigned")]
        if uv and depth < 4 and R.random() < 0.06: # a jump ends right behind 'v++;' in a statement expression
            a, b = R.choice(uv).n, R.choice(uv).n; q = f"Q{n}"; e = full(vs, ps); s1, s2 = [R.choice([f"{x}++", f"++{x}", f"{x}--", f"{x} += 3"]) for x in (a, b)]
            return R.choice([f"({{ if ({e} & 1) goto {q}; {s1}; {q}:; }});", f"T({n}, ({{ if ({e} & 1) goto {q}; {s1}; {q}: {s2}; 0; }}));", f"({{ if ({e} & 1) goto {q}; {s1}; {q}: {s2}; }});",
                             f"{{ unsigned k{n} = {e} & 3; T({n}, ({{ {s1}; {{ {q}: {s2}; }} if (k{n}++ < 3) goto {q}; 1; }})); }}", f"({{ switch ({e} & 1) {{ case 0: {s1}; case 1: {s2}; }} {s1}; }});"]) + f" {b} += {a}; T({n}, {a});"
        if r < 0.40 or depth > 3:
            c = C(vs, ps)
            if R.random() < 0.6 and c.free: return change(c, 0) + ";"
            return f"T({n}, {expr(c)});"
        if r < 0.45 and ps: p = R.choice(ps); return f"{p} = buf + ({full(vs, [])} % 40 + 12);"
        if r < 0.49 and ps:
            c = C(vs, ps); return (f"*{R.choice(c.pr)} = {expr(c)} & 127;" if c.pr else f"T({n}, 1);")
        if r < 0.53 and taken: v = R.choice(taken); return f"poke(&{v}, {full(vs, ps)}); T({n}, {v});"
        if r < 0.62: return f"if ({full(vs, ps)}) {block(vs, ps, taken, depth + 1, loop, labels)}" + (f" else {block(vs, ps, taken, depth + 1, loop, labels)}" if R.random() < 0.6 else "")
        if r < 0.70: return f"while ({full(vs, ps)} & 1) {block(vs, ps, taken, depth + 1, True, labels, 'if (--fuel < 0) break;')}"
        if r < 0.76: return f"do {block(vs, ps, taken, depth + 1, True, labels, 'if (--fuel < 0) break;')} while ({full(vs, ps)} & 3);"
        if r < 0.84:
            i = R.choice([f"i{n}"] * 3 + [v.n for v in vs if v.t in ("int", "unsigned")][:1]); t = R.choice(["int", "unsigned", "long", "short"])
            return f"for ({t} {i} = 0; {i} < {R.randrange(1, 6)}; {R.choice([i + '++', '++' + i, i + ' += 2', i + '++, g[0] ^= ' + i])}) {block([v for v in vs if v.n != i], ps, [t for t in taken if t != i], depth + 1, True, labels, f'if (--fuel < 0) break; T({n}, {i});')}"
        if r < 0.90:
            cs = [f"case {k}: {stmt(vs, ps, taken, depth + 1, loop, labels)}{R.choice([' break;', '', ' break;'])}" for k in R.sample(range(5), 3)]
            return f"switch ({full(vs, ps)} % 5) {{ {' '.join(cs)} default: ; }}"
        if r < 0.93 and labels: return f"if ({full(vs, ps)} & 1) goto {R.choice(labels)};"
        if r < 0.95 and loop: return f"if ({full(vs, ps)} & 1) {R.choice(['break', 'continue'])};"
        if r < 0.97: return f"{{ unsigned w[({full(vs, ps)} & 3) + 1]; w[0] = {full(vs, ps)}; T({n}, w[0]); }}"
        if r < 0.985: c = C(vs, ps); return f"{{ struct s s = mk({expr(c)}, {expr(c)}), t = s; T({n}, t.a + t.b + t.c); }}"
        return f"T({n}, {full(vs, ps)}), T({n}, {full(vs, ps)});"
    def decl(vs, ps, n):
        t = R.choices(TY, W)[0]
        e = full(vs, ps)
        if t in ("float", "double"): e = f"(int)(({e}) & 0xffff)"
        return V(n, t), f"{R.choice(['', '', '', 'register ', ''])}{t} {n} = {e};"
    def block(vs, ps, taken, depth, loop, labels, first=""):
        vs, ps, taken = list(vs), list(ps), list(taken); s = [first] if first else []
        for _ in range(R.randrange(1, 4)):
            if R.random() < 0.3:
                old = [v.n for v in vs if v.n[0] == "v"]
                n = R.choice(old) if old and R.random() < 0.35 else f"v{new()}"
                if n in [v.n for v in vs]: # hides one: its own name must not be in what it begins with
                    vs = [v for v in vs if v.n != n]; taken = [t for t in taken if t != n]; s.append("{")
                    v, x = decl(vs, ps, n); s.append(x); s.append(stmt(vs + [v], ps, taken, depth + 1, loop, labels)); s.append("}")
                else:
                    v, x = decl(vs, ps, n); vs.append(v); s.append(x)
            else: s.append(stmt(vs, ps, taken, depth, loop, labels))
        return "{ " + " ".join(s) + " }"
    out += ["#include <stdio.h>", "#include <stdarg.h>", "#include <alloca.h>", "enum e { E0, E1, E2 = 0x7fffffff, E3 = -1 }; struct s { unsigned a; short b; unsigned c; };",
            "static unsigned h, g[2] = { 5, 11 }; static int fuel = 2000, deep; static signed char buf[80];", "static void T(unsigned n, unsigned x) { h = h * 31u + n + x; }",
            "static __attribute__((noinline)) unsigned fill(signed char *p, unsigned v) { unsigned i, s = 0; for (i = 0; i < 9; i++) p[i] = v + i; for (i = 0; i < 9; i++) s = s * 3 + p[i]; return s; }", "static unsigned pure(unsigned a, unsigned b) { return a * 7u ^ b; }", "static void poke(unsigned *p, unsigned v) { *p = *p * 3u + v; }",
            "static struct s mk(unsigned a, unsigned b) { struct s s; s.a = a; s.b = (short)(b & 0x7fff); s.c = a ^ b; return s; }"]
    for f in range(R.randrange(2, 5)):
        kind = R.choice(["u", "u", "u", "st", "va"]); np = R.choice([0, 1, 2, 3, 4, 5, 6]) if kind != "va" else R.randrange(1, 4)
        n = f"f{f}"; pt = [R.choice(["int", "unsigned", "unsigned", "long", "char", "short", "unsigned char", "long long", "unsigned"]) for _ in range(np)]
        ps = [V(f"p{k}", t) for k, t in enumerate(pt)]
        sig = ", ".join(f"{t} p{k}" for k, t in enumerate(pt)) or "void"
        if kind == "va": sig += ", int count, ..."
        vs = list(ps); body = ["if (++deep > 6 || --fuel < 0) { deep--; " + ("struct s z = { 1, 2, 3 }; return z;" if kind == "st" else "return 1;") + " }"]
        if kind == "va": body.append(f"va_list ap; va_start(ap, count); for (int k = 0; k < count; k++) T(k, va_arg(ap, unsigned)); va_end(ap);")
        taken = []
        for k in range(R.randrange(2, 7)):
            v, x = decl(vs, [], f"v{new()}"); vs.append(v); body.append(x)
        for k in range(R.randrange(0, 3)): t = f"t{new()}"; body.append(f"unsigned {t} = {full(vs, [])};"); taken.append(t); vs.append(V(t, "unsigned"))
        ptr = [f"r{new()}" for _ in range(R.randrange(0, 3))]
        for p in ptr: body.append(f"signed char *{p} = buf + {R.randrange(12, 50)};")
        m = R.randrange(2, 7)
        # no pointer leaves buf: each statement moves one by at most 1, and it is set again before each statement at the top
        for k in range(m):
            for p in ptr:
                if R.random() < 0.5: body.append(f"T({k}, {p} - buf);")
                body.append(f"if ({p} < buf + 8 || {p} > buf + 70) {p} = buf + 30;")
            body.append(stmt(vs, [], taken, 0, False, [f"L{f}_{x}" for x in range(k, m)]) if R.random() < 0.4 else R.choice([lambda: "T(9, %s);" % full(vs, ptr), lambda: change2(vs, ptr), lambda: stmt(vs, [], taken, 1, False, [f"L{f}_{x}" for x in range(k, m)])])())
            body.append(f"L{f}_{k}: T({k}, {full(vs, [])});")
        tail = " + ".join(small(v) for v in vs) or "0"
        body.append("deep--; " + (f"{{ unsigned z = {full(vs, [])}; return mk({tail}, z); }}" if kind == "st" else f"return {tail};"))
        rt = "struct s" if kind == "st" else "unsigned"
        out.append(f"static {rt} {n}({sig}) {{ {' '.join(body)} }}"); out.append(f"static {rt} (*fp_{n})({sig}) = {n};")
        fs.append((kind, n, pt))
    for f in range(R.randrange(3)): # sp moves, and mostly nothing is in the frame
        n = f"al{f}"; x = lambda: R.choice(["a", "b", "c", "a + b", "b ^ c", "a * 3u", "c - a", "b >> 2", "7u"]); st = []
        for _ in range(R.randrange(1, 5)):
            s = f"{R.choice('abc')} {R.choice(['+=', '^=', '='])} fill({R.choice(['', '__builtin_'])}alloca(({x()}) % 90 + 9), {x()});"
            st.append(R.choice([s, s, f"if (({x()}) & 1) {s}", f"for (c = 0; c < {R.randrange(1, 4)}; c++) b += fill(alloca((a & 63) + 9), c);", f"{R.choice('abc')}++;", "T(a, b);"]))
        two = R.random() < 0.5
        out.append(f"static unsigned {n}(unsigned a{', unsigned b' * two}) {{ unsigned {'' if two else 'b = a * 5u, '}c = a; {' '.join(st)} return a + b * 3u + c; }}")
        fs.append(("u", n, ["unsigned"] * (1 + two)))
    def main_call(k):
        kind, n, pt = fs[k]; a = ", ".join(str(R.randrange(100)) for _ in pt)
        if kind == "va": a += ", 3, 4u, 5u, 6u"
        return f"T({k}, {n}({a}){'.a' if kind == 'st' else ''}); fuel = 2000; deep = 0;"
    out.append("int main(void) { for (int i = 0; i < 80; i++) buf[i] = i * 5 % 127; " + " ".join(main_call(k) for k in range(len(fs)) for _ in range(2)) + ' for (int i = 0; i < 80; i++) T(i, buf[i]); printf("%u %u %u\\n", h, g[0], g[1]); return 0; }')
    return "\n".join(out) + "\n"
def change2(vs, ps): return "T(8, 8);"
if __name__ == "__main__": sys.stdout.write(program(int(sys.argv[1])))
