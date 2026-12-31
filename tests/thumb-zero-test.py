#!/usr/bin/env python3
"""thumb-zero-test.py > file.c: comparisons with 0 before a jump. cbz and cbnz reach 126 bytes forward, the short jump behind a cmp
about 254: so functions with all distances around both, forward and back, one such jump inside the other's reach; and the places where
the comparison is used again after the jump. The program compares with the values worked out here and prints "0 wrong"."""
print('#include <stdio.h>\nstatic int bad, n;\nstatic int one(int x) { return x + 1; }')
print('static void is(int k, long long got, long long want) { n++; if (got != want) { if (bad++ < 9) printf("function %d: %lld, not %lld\\n", k, got, want); } }')
calls = []; k = 0
def fill(size):     # x += 1 has 6 bytes, y = x has 4
    a = size // 6 if size % 6 == 0 else size // 6 - (1 if size % 6 == 2 else 0); rest = size - 6 * a
    return "x += 1; " * a + "y = x; " * (rest // 4), a
def f(args, body, *tests):
    global k
    print(f"static long long f{k}({args}) {{ {body} }}"); calls.extend((k, *t) for t in tests); k += 1
for middle in (124, 252):
    for size in range(middle - 28, middle + 28, 2):
        code, a = fill(size)
        f("int c", f"int x = 0, y = 0; if (c) {{ {code} }} return x;", ("0", 0), ("1", a), ("-1", a), ("0x80000000", a))
        f("unsigned char *c", f"int x = 0, y = 0; if (!c) {{ {code} }} return x;", ("0", a), ('(unsigned char *)"a"', 0))
        f("int c", f"int x = 0, y = 0; do {{ {code} }} while (--c); return x;", ("1", a), ("3", 3 * a))
        f("int c", f"int x = 0, y = 0; while (c) {{ {code} c--; }} return x;", ("0", 0), ("2", 2 * a))
        # both end at one place; the first reaches over the second; each grows when the other does
        half, b = fill(size // 4 * 2)
        f("int c, int d", f"int x = 0, y = 0; if (c) {{ {half} if (d) {{ {half} }} x += 100; }} return x;", ("0, 1", 0), ("1, 0", b + 100), ("1, 1", 2 * b + 100))
        f("int c, int d", f"int x = 0, y = 0; if (c && d) {{ {code} }} else if (c || !d) x = one(c); return x;", ("1, 1", a), ("0, 1", 0), ("1, 0", 2), ("0, 0", 1))
        f("int c, int d", f"int x = 0, y = 0; if (!c) goto out; {half} if (d == 0) goto out; {half} x += 7; out: return x;", ("0, 1", 0), ("1, 0", b), ("1, 1", 2 * b + 7))
        f("int c", f"static void *const t[] = {{ &&a, &&b }}; int x = 0, y = 0; if (!c) goto b; {code} goto *t[x == 5]; a: return x; b: return -1;", ("0", -1), ("1", a))
# the comparison is used twice, or its value waits while other code runs
T = ["-1", "0", "1", "2", "4294967295", "4294967296", "-4294967296", "4294967297", "-4294967295", "9223372036854775807", "(-9223372036854775807-1)"]
V = [eval(t) for t in T]
for op in ("<", "<=", ">", ">=", "==", "!="):
    for z in (0, 1, -1, 1 << 32):
        f("long long a", f"int x = 1; if (a {op} {z}LL) x = 2; else x += 4; return x;", *[(t + "LL" if t[0] != "(" else "(-9223372036854775807LL-1)", 2 if eval(f"{v} {op} {z}") else 5) for t, v in zip(T, V)])
        f("unsigned long long a", f"return (a {op} {z}ULL) + 2 * !(a {op} {z}ULL);", *[(t + "LL" if t[0] != "(" else "(-9223372036854775807LL-1)", 1 if eval(f"{v % 2**64} {op} {z % 2**64}") else 2) for t, v in zip(T, V)])
R = [("%d, %d, %d" % (a, b, c), a, b, c) for a in (0, 1) for b in (0, 1, 2) for c in (0, 5)]
f("int a, int b, int c", "if (a ? b == 0 : c == 0) return 1; return 2;", *[(s, 1 if (b == 0 if a else c == 0) else 2) for s, a, b, c in R])
f("int a, int b, int c", "return a ? b == 0 : one(c);", *[(s, (b == 0) if a else c + 1) for s, a, b, c in R])
f("int a, int b, int c", "return (a ? b != 0 : c) + (b ? a == 0 : c == 0);", *[(s, (int(b != 0) if a else c) + int(a == 0 if b else c == 0)) for s, a, b, c in R])
f("int a, int b, int c", "switch (b == 0) { case 0: return a + 10; case 1: return c + 20; } return 0;", *[(s, c + 20 if b == 0 else a + 10) for s, a, b, c in R])
f("int a, int b, int c", "int r = b == 0; if (r) c++; if (b == 0) a++; return (a == 0) * 100 + (c != 0) * 10 + r;",
  *[(s, (a + (b == 0) == 0) * 100 + (c + (b == 0) != 0) * 10 + (b == 0)) for s, a, b, c in R])
f("int a, int b, int c", "return !a + 2 * !!b + 4 * (!c ? !a : !b) + 8 * (_Bool)c;", *[(s, (not a) + 2 * (b != 0) + 4 * ((not a) if not c else (not b)) + 8 * (c != 0)) for s, a, b, c in R])
print("int main(void) {")
for g, c, want in calls: print(f"    is({g}, f{g}({c}), {int(want)});")
print('    printf("%d wrong\\n", bad); return bad != 0; }')
