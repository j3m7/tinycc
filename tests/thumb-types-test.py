# Small expressions whose TYPE is checked, not only their bits: random casts between all integer types,
# ! ~ - +, comparisons, && ||, ?:, comma, ++ --, assignments, arithmetic; operands are variables of every integer
# type, constants and bit-fields. Each expression E is checked by sizeof(E), _Generic(E), E < 0, (E) - 2 < 0, widening
# to 64 bits of E, -E, ~E and E >> 1, as a double, and as a condition. Every check prints one line; the state is set
# anew before every evaluation. Compare with gcc -m32 AND clang -m32 (both -fwrapv -funsigned-char): only where
# those two agree is a difference ours.          python3 thumb-types-test.py <seed> <expressions> [depth]
# Bit-fields are reached in a global structure, through a pointer, in a local copy and in a volatile structure.
# Also float and double (casts to them and their variables; never cast back, which could overflow), pointers
# made from integers (compared, tested, stepped and turned back into a number), two enum types, statement expressions.
import sys, random
seed, count = int(sys.argv[1]), int(sys.argv[2])
depth0 = int(sys.argv[3]) if len(sys.argv) > 3 else 3
R = random.Random(seed)
TYPES = [("_Bool", "b"), ("char", "c"), ("signed char", "sc"), ("unsigned char", "uc"), ("short", "s"), ("unsigned short", "us"),
         ("int", "i"), ("unsigned", "u"), ("long", "l"), ("unsigned long", "ul"), ("long long", "ll"), ("unsigned long long", "ull")]
VALS = {"_Bool": [1, 0, 1], "char": [3, 200, 0], "signed char": [-3, 5, -128], "unsigned char": [1, 255, 7],
        "short": [-2, 300, -32768], "unsigned short": [2, 65535, 9], "int": [3, -7, 2147483647], "unsigned": [5, 4000000000, 0],
        "long": [-9, 11, -2147483647], "unsigned long": [13, 4294967295, 1], "long long": [-17, 1 << 40, 19],
        "unsigned long long": [23, (1 << 63) + 5, 0]}
VARS = []          # (name, type, volatile)
for t, s in TYPES:
    for k in range(3):
        VARS.append((f"v_{s}{k}", t, k == 2))
FIELDS = [("unsigned char", 3, 5), ("signed char", 4, -3), ("unsigned short", 9, 300), ("signed short", 7, -20), ("unsigned", 5, 21),
          ("unsigned", 31, 2147483647), ("unsigned", 32, 4000000000), ("signed int", 6, -9), ("signed int", 31, -5), ("signed int", 32, -6),
          ("_Bool", 1, 1), ("unsigned long long", 20, 77), ("unsigned long long", 40, 1 << 38), ("signed long long", 33, -(1 << 31) - 4),
          ("signed long long", 10, -100), ("unsigned char", 8, 255), ("unsigned short", 16, 65535)]
CONSTS = ["0", "1", "2", "-1", "255", "65535", "2147483647", "0x80000000", "1u", "0u", "4000000000u", "1L", "1UL", "1LL", "-1LL", "0ULL",
          "1ULL", "3000000000", "'a'", "(-2147483647 - 1)", "0x7fffffffffffffffLL", "0xffffffffffffffffULL"]
CMP = ["<", ">", "<=", ">=", "==", "!="]
ARI = ["+", "-", "*", "&", "|", "^"]
ASG = ["=", "+=", "-=", "|=", "^=", "&=", "*="]
def lit(t, v):
    suf = {"unsigned": "u", "long": "L", "unsigned long": "UL", "long long": "LL", "unsigned long long": "ULL"}.get(t, "")
    if v == -(1 << 31): return "(-2147483647 - 1)"
    return f"({v}{suf})" if v < 0 else f"{v}{suf}"
class Ctx:
    def __init__(self): self.read = set(); self.mod = set()
# a bit-field is reached in the global structure, through a pointer to it, in a local copy, through a pointer to that,
# and in a volatile structure
BASES = [("g.", "g"), ("g.", "g"), ("gp->", "g"), ("l.", "l"), ("lp->", "l"), ("vg.", "v")]
def lvalue(c, fresh):
    for _ in range(20):
        if R.random() < 0.35:
            i = R.randrange(len(FIELDS)); base, obj = R.choice(BASES); name = f"{base}f{i}"; key = f"{obj}{i}"; vol = obj == "v"
        else:
            name, t, vol = R.choice(VARS); key = name
        if key in c.mod: continue
        if fresh and key in c.read: continue
        if vol and key in c.read: continue
        return name, key
    return None
def leaf(c):
    if R.random() < 0.25: return R.choice(CONSTS)
    n = lvalue(c, False)
    if n is None: return R.choice(CONSTS)
    c.read.add(n[1]); return n[0]
def modifiable(c):
    n = lvalue(c, True)
    if n is None: return None
    c.mod.add(n[1]); c.read.add(n[1]); return n[0]
def cast(): return R.choice(TYPES + [("enum EU", ""), ("enum ES", "")])[0]
PTRS = ["char *", "int *", "long long *", "void *", "struct G *"]
def geni(c, d):
    """an expression of an integer type"""
    t, k = gen(c, d)
    if k == 'i': return t
    if k == 'p': return R.choice([f"(unsigned long)({t})", f"!({t})", f"(({t}) != 0)", f"(({t}) ? 3 : -3)"])
    return R.choice([f"(({t}) < 2)", f"!({t})", f"(({t}) ? 2 : -2)", f"(({t}) != 0)", f"(({t}) >= -1)"])
def genp(c, d):
    p = R.choice(PTRS)
    t = f"(({p})({geni(c, d - 1)}))"
    if p not in ("void *", "struct G *") and R.random() < 0.5: t = f"({t} + {R.randint(1, 3)})"
    return t
def gen(c, d):
    if d <= 0: return leaf(c), 'i'
    k = R.random()
    if k < 0.08: return leaf(c), 'i'
    if k < 0.28: return f"({cast()})({geni(c, d - 1)})", 'i'
    if k < 0.32:
        t, kk = gen(c, d - 1)
        if kk == 'p': t = f"(unsigned long)({t})"
        return f"({R.choice(['float', 'double'])})({t})", 'f'
    if k < 0.35: return R.choice(["v_f0", "v_d0", "1.5", "-0.5f", "0.0", "3e9"]), 'f'
    if k < 0.39: return genp(c, d), 'p'
    if k < 0.50:
        op = R.choice(['!', '!', '~', '-', '+'])
        t, kk = gen(c, d - 1)
        if op == '!': return f"!({t})", 'i'
        if kk == 'p' or (kk == 'f' and op == '~'): return f"{op}({geni(c, d - 1)})", 'i'
        return f"{op}({t})", kk
    if k < 0.60:
        a, ka = gen(c, d - 1)
        if ka == 'p': return f"({a} {R.choice(CMP)} {genp(c, d - 1)})", 'i'
        b, kb = gen(c, d - 1)
        if kb == 'p': b = f"(unsigned long)({b})"
        return f"({a} {R.choice(CMP)} {b})", 'i'
    if k < 0.68: return f"({gen(c, d - 1)[0]} {R.choice(['&&', '||'])} {gen(c, d - 1)[0]})", 'i'
    if k < 0.74:
        a, ka = gen(c, d - 1)
        if ka == 'p':
            b = genp(c, d - 1) if R.random() < 0.7 else "0"
            return f"({gen(c, d - 1)[0]} ? (void *){a} : (void *){b})", 'p'
        b, kb = gen(c, d - 1)
        if kb == 'p': b, kb = f"(unsigned long)({b})", 'i'
        return f"({gen(c, d - 1)[0]} ? {a} : {b})", ('f' if 'f' in (ka, kb) else 'i')
    if k < 0.79:
        b, kb = gen(c, d - 1)
        return f"({gen(c, d - 1)[0]}, {b})", kb
    if k < 0.81:
        b, kb = gen(c, d - 1)
        return f"({{ {b}; }})", kb
    if k < 0.87:
        j = R.random()
        if j < 0.6:
            op = R.choice(ARI)
            if op in "+-*":
                a, ka = gen(c, d - 1); b, kb = gen(c, d - 1)
                if ka == 'p': a = f"(unsigned long)({a})"
                if kb == 'p': b = f"(unsigned long)({b})"
                return f"({a} {op} {b})", ('f' if 'f' in (ka, kb) else 'i')
            return f"({geni(c, d - 1)} {op} {geni(c, d - 1)})", 'i'
        if j < 0.8: return f"({geni(c, d - 1)} {R.choice(['<<', '>>'])} {R.randint(0, 7)})", 'i'
        return f"({geni(c, d - 1)} {R.choice(['/', '%'])} {R.choice([3, 5, 7])})", 'i'
    if k < 0.94:
        n = modifiable(c)
        if n is None: return leaf(c), 'i'
        return R.choice([f"{n}++", f"{n}--", f"++{n}", f"--{n}"]), 'i'
    n = modifiable(c)
    if n is None: return leaf(c), 'i'
    op = R.choice(ASG)
    if R.random() < 0.15: return f"({n} {R.choice(['<<=', '>>='])} {R.randint(0, 7)})", 'i'
    return f"({n} {op} {geni(c, d - 1)})", 'i'
out = ["#include <stdio.h>", "enum EU { EU_A = 1, EU_B = 200 }; enum ES { ES_A = -1, ES_B = 5 };", "float v_f0; double v_d0;"]
VARS += [("v_eu0", "enum EU", False), ("v_es0", "enum ES", False)]
VALS["enum EU"] = [200]; VALS["enum ES"] = [-1]
for name, t, vol in VARS: out.append(f"{'volatile ' if vol else ''}{t} {name};")
out.append("struct G { " + " ".join(f"{t} f{i} : {w};" for i, (t, w, v) in enumerate(FIELDS)) + " } g, *gp = &g; volatile struct G vg;")
rs = ["__attribute__((noinline)) static void reset(void) {"]
for name, t, vol in VARS: rs.append(f"  {name} = {lit(t, VALS[t][int(name[-1])])};")
rs.append("  v_f0 = 2.5f; v_d0 = -3.25;")
for i, (t, w, v) in enumerate(FIELDS): rs.append(f"  g.f{i} = vg.f{i} = {v}{'LL' if 'long long' in t else ''};")
rs.append("}")
out += rs
out.append('#define KIND(x) _Generic((x), _Bool: "bool", char: "char", signed char: "schar", unsigned char: "uchar", short: "short", '
           'unsigned short: "ushort", int: "int", unsigned: "unsigned", long: "long", unsigned long: "ulong", long long: "llong", '
           'unsigned long long: "ullong", float: "float", double: "double", char *: "charp", int *: "intp", long long *: "llp", void *: "voidp", struct G *: "gp", default: "other")')
fns = []
for n in range(count):
    c = Ctx(); e, kind = gen(c, R.randint(1, depth0))
    import re
    bare = re.fullmatch(r"(g\.|gp->|l\.|lp->|vg\.)f\d+", e) is not None          # sizeof of a bit-field itself is refused by all
    b = [f"static void t{n}(void) {{ long long w; int z; double d; struct G l, *lp = &l;"]
    if not bare: b.append(f'  printf("{n} size %d\\n", (int)sizeof({e}));')
    b.append(f'  printf("{n} kind %s\\n", KIND({e}));')
    if kind == 'p':
        b.append(f'  reset(); l = g; w = (long long)(unsigned long)({e}); printf("{n} wide %lld\\n", w);')
        b.append(f'  reset(); l = g; w = (long long)(unsigned long)(({e}) == 0); printf("{n} null %lld\\n", w);')
    elif kind == 'f':
        b.append(f'  reset(); l = g; z = ({e}) < 0; printf("{n} neg %d\\n", z);')
        b.append(f'  reset(); l = g; d = (double)({e}); printf("{n} dbl %.6g\\n", d);')
        b.append(f'  reset(); l = g; d = (double)(({e}) / 3); printf("{n} third %.6g\\n", d);')
    else:
        b.append(f'  reset(); l = g; z = ({e}) < 0; printf("{n} neg %d\\n", z);')
        b.append(f'  reset(); l = g; z = (({e}) - 2) < 0; printf("{n} neg2 %d\\n", z);')
        b.append(f'  reset(); l = g; w = (long long)({e}); printf("{n} wide %lld\\n", w);')
        b.append(f'  reset(); l = g; w = (long long)-({e}); printf("{n} minus %lld\\n", w);')
        b.append(f'  reset(); l = g; w = (long long)~({e}); printf("{n} not %lld\\n", w);')
        b.append(f'  reset(); l = g; w = (long long)(({e}) >> 1); printf("{n} shr %lld\\n", w);')
        b.append(f'  reset(); l = g; d = (double)({e}); printf("{n} dbl %.0f\\n", d);')
    b.append(f'  reset(); l = g; z = ({e}) ? 11 : 22; printf("{n} cond %d\\n", z);')
    b.append(f'  reset(); l = g; z = !({e}); printf("{n} lnot %d\\n", z);')
    b.append("}")
    out += b; fns.append(e)
out.append("int main(void) { " + " ".join(f"t{n}();" for n in range(count)) + " return 0; }")
print("\n".join(out))
with open("/dev/stderr", "w") as f:
    for n, e in enumerate(fns): f.write(f"{n} {e}\n")
