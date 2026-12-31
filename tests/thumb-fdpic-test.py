#!/usr/bin/env python3
"""thumb-fdpic-test.py <seed> <directory>: a random program in files, a.c, b.c, c.c and all.h, about where variables lie: all types and
sizes around the limits between small and large, static or not, const, weak, in sections, declared before or after their use or in
the other file, with and without size; stored addresses at both edges of variables and outside (c.c, to be linked last); loads, stores, addresses and pointers in tables; calls by pointers. It prints one sum after each
function. The PC's compiler with -m32 -funsigned-char must print the same (thumb-fdpic-rand.sh)."""
import random, sys
r = random.Random(int(sys.argv[1])); out = sys.argv[2]
TYPES = [("signed char", 1), ("unsigned char", 1), ("short", 2), ("unsigned short", 2), ("int", 4), ("unsigned", 4), ("long long", 8),
         ("unsigned long long", 8), ("float", 4), ("double", 8), ("struct s3", 3), ("struct s12", 12), ("struct s40", 40)]
SIZES = [1, 1, 2, 3, 4, 8, 16, 64, 1000, 1016, 1020, 1023, 1024, 1025, 1028, 1032, 1040, 2048, 5000, 33000, 70000]
FIELD = {"struct s3": ".c[1]", "struct s12": ".b", "struct s40": ".d"}
head = ["#include <stdio.h>", "struct s3 { signed char c[3]; }; struct s12 { int a; short b; char c; int *p; }; struct s40 { int a[8]; double d; };",
        "extern unsigned sum; void mix(unsigned x);"]
files = {"a": [], "b": []}; late = {"a": [], "b": []}; variables = []; functions = []
for i in range(r.randint(25, 60)):
    t, size = r.choice(TYPES); bytes_ = r.choice(SIZES); n = max(1, bytes_ // size)
    v = dict(name=f"v{i}", t=t, n=n, file=r.choice("ab"), static=r.random() < .3, const=r.random() < .25, array=n > 1 or r.random() < .2, first=None)
    q = "const " if v["const"] else ""; dim = f"[{n}]" if v["array"] else ""; init = ""; f = v["file"]
    v["at"] = at = r.randrange(n)
    if v["const"] or r.random() < .5:
        x = r.randint(-100, 100); one = f"{{ {FIELD[t]} = {x} }}" if t in FIELD else str(x)
        if v["array"]: one = f"{{ [{at}] = {one} }}"
        init = f" = {one}"
    a = ""
    if not v["static"] and r.random() < .08 and init: a = "__attribute__((weak)) "
    elif r.random() < .1 and init: a = f'__attribute__((section("own{"c" if v["const"] else ""}{r.randrange(2)}"))) '
    elif r.random() < .1: a = "__attribute__((aligned(8))) "
    line = f"{'static ' if v['static'] else ''}{a}{q}{t} {v['name']}{dim}{init};"
    if v["static"]: files[f].append(line)
    else:
        head.append(f"extern {q}{t} {v['name']}{r.choice([dim, '[]']) if v['array'] else ''};"); r.choice((files, late))[f].append(line)
    variables.append(v)
def place(v, i=None):
    i = v["at"] if i is None else i
    return v["name"] + (f"[{i}]" if v["array"] else "") + FIELD.get(v["t"], "")
def index(v): return r.choice([0, v["n"] - 1, v["at"], r.randrange(v["n"])])
def body(f, k):
    L = []; mine = [v for v in variables if v["file"] == f or not v["static"]]
    for j in range(r.randint(4, 14)):
        v = r.choice(mine); i = index(v); p = place(v, i); w = r.choice(mine); kind = r.randrange(9); num = lambda x: f"mix((int)({x}));"
        put = [u for u in mine if not u["const"]]; u = r.choice(put) if put else None
        if kind == 0: L.append(num(p))
        elif kind == 1 and u: L.append(f"{place(u, index(u))} = {r.randint(-99, 99)};")
        elif kind == 2 and u: q = place(u, index(u)); L.append(f"{q} = (int){q} % 50 + {r.randint(1, 9)}; {num(q)}")
        elif kind == 3 and v["array"]: L.append(f"{{ int i, j = x & 1; for (i = {i}; i >= 0 && i > {i} - 5; i--) mix((int){place(v, 'i')} + j); }}")
        elif kind == 4: q = "const " if v["const"] else ""; L.append(f"{{ {q}{v['t']} *p = &{v['name']}{f'[{i}]' if v['array'] else ''}; mix((int)(*p){FIELD.get(v['t'], '')}); }}")
        elif kind == 5 and u and v["t"] == u["t"]: L.append(f"{u['name']}{'[0]' if u['array'] else ''} = {v['name']}{f'[{i}]' if v['array'] else ''}; {num(place(u, 0))}")
        elif kind == 6 and k: c = r.randrange(k); L.append(f"if (depth < 3) {{ depth++; mix(calls{f}[{c}](x + 1)); depth--; }}")
        elif kind == 7 and w["t"] == v["t"] and v["n"] > 1: L.append(f"mix((const char *)&{v['name']}[{v['n'] - 1}] - (const char *){v['name']});")
        elif kind == 8: L.append(f"{{ static {v['t']} own[{r.choice([1, 2, 200])}]; static int count = {r.randrange(9)}; count += 3; own[0]{FIELD.get(v['t'], '')} = (int){p} % 60; mix(count + (int)own[0]{FIELD.get(v['t'], '')}); }}")
        else: L.append(f"mix(which(&{v['name']}{f'[{i}]' if v['array'] else ''}));" if v["t"] == "int" else num(p))
    return "\n    ".join(L)
n = r.randint(6, 16); head.append("extern int depth; int which(const int *p);")
where = [r.choice("ab") for _ in range(n)]; static = [r.random() < .4 for _ in range(n)]
for f in "ab":
    see = [k if where[k] == f or not static[k] else r.choice([j for j in range(n) if not static[j] or where[j] == f] or [-1]) for k in range(n)]
    files[f] += [f"{'static ' if static[k] else ''}int f{k}(int x);" for k in range(n) if where[k] == f]
    files[f].append(f"{r.choice(['static ', ''])}int (*{r.choice(['', 'const '])}calls{f}[])(int) = {{ " + ", ".join(f"f{k}" if k >= 0 else "0" for k in see) + " };")
    if -1 in see: sys.exit("no function for a table")
head += [f"int f{k}(int x);" for k in range(n) if not static[k]] + [f"void run{f}(void);" for f in "abc"]
for f in "ab":
    for k in range(n):
        if where[k] == f:
            pad = r.choice(["", "", "char room[5000]; room[x & 7] = 1; mix(room[x & 7]);"])
            files[f].append(f"{'static ' if static[k] else ''}int f{k}(int x)\n{{\n    {pad}\n    {body(f, n)}\n    return x * {r.randrange(9)} + (int)sum % 100;\n}}")
    ints = [v for v in variables if v["t"] == "int" and (v["file"] == f or not v["static"])]
    files[f].append(f"void run{f}(void)\n{{\n" + "".join(f'    mix(calls{f}[{k}]({k})); printf("{f}{k} %08x\\n", sum);\n' for k in range(n)) + "}")
    if f == "a": files[f].append("unsigned sum; int depth; void mix(unsigned x) { sum = (sum ^ x) * 16777619u + 7; }\nint which(const int *p) { return p != 0; }\nint main(void) { runa(); runb(); runa(); runc(); printf(\"c %08x\\n\", sum); return 0; }")
open(f"{out}/all.h", "w").write("\n".join(head) + "\n")
edges = [v for v in variables if not v["static"]]; r.shuffle(edges); L = ["const char pad[PAD] = { 1 }; const int last[4] = { 1, 2, 3, 4 };", "const int *last_ends[] = { last + 4, last, last - 1, last + 50000 }, *const last_end = last + 4;"]; M = []
for v in edges[:12]:
    q = "const " if v["const"] else ""; e = f"e{v['name']}"; k = [v["n"], 0, -1, r.choice([-30000, 30000]), r.randint(-3, v["n"] + 3)]; b = "" if v["array"] else "&"
    L.append(f"{r.choice(['static ', ''])}{q}{v['t']} *{r.choice(['', 'const '])}{e}[] = {{ " + ", ".join(f"{b}{v['name']} + {x}" for x in k) + " };")
    M += [f"mix((unsigned)((const char *){e}[{j}] - (const char *){b}{v['name']}));" for j in range(5)]
files["c"] = L + ["void runc(void)\n{\n    const int *p;\n    for (p = last; p != last_end && p < last + 9; p++) mix(*p);\n    mix(last_ends[0] - last); mix(last_ends[1] - last); mix(last_ends[2] - last); mix(last_ends[3] - last);\n    " + "\n    ".join(M) + "\n}"]; late["c"] = []
for f in "abc": open(f"{out}/{f}.c", "w").write('#include "all.h"\n' + "\n".join(files[f] + late[f]) + "\n")
