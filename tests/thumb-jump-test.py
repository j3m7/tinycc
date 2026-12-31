#!/usr/bin/env python3
"""thumb-jump-test.py > file.c: functions whose jumps, forward and back, go about as far as the short instructions reach (256 bytes
for one with a condition, 2048 for one without), in steps of 2 bytes, with calls, data and labels whose address is taken in the
code that moves. The program compares each with the value worked out here and prints "0 wrong"."""
print('#include <stdio.h>\nstatic int one(int x) { return x + 1; }\nstatic int bad, n;')
print('static void is(int k, int got, int want) { n++; if (got != want) { if (bad++ < 9) printf("function %d: %d, not %d\\n", k, got, want); } }')
calls = []; k = 0
def fill(size):     # x += 1 has 6 bytes, y = x has 4
    a = size // 6 if size % 6 == 0 else size // 6 - (1 if size % 6 == 2 else 0); rest = size - 6 * a
    return "x += 1; " * a + "y = x; " * (rest // 4), a
for middle in (118, 244, 2036):
    for size in range(middle - 40, middle + 40, 2):
        code, a = fill(size)
        # over it when c is 0; back over it; both, with a call and a table of labels
        print(f"static int f{k}(int c) {{ int x = 0, y = 0; if (c) {{ {code} }} return x + y * 0; }}"); calls += [(k, 0, 0), (k, 1, a)]; k += 1
        print(f"static int f{k}(int c) {{ int x = 0, y = 0; do {{ {code} }} while (--c > 0); return x; }}"); calls += [(k, 1, a), (k, 3, 3 * a)]; k += 1
        print(f"static int f{k}(int c) {{ static void *const t[] = {{ &&a, &&b, &&c }}; int x = 0, y = 0; again: goto *t[c]; a: {code} return one(x); b: x = one(x); {code} c = 2; goto again; c: return x * 2 + (x > 7 || y == 5 ? one(c) : c); }}")
        calls += [(k, 0, a + 1), (k, 1, (a + 1) * 2 + (3 if a + 1 > 7 else 2)), (k, 2, 2)]; k += 1
        print(f"static int f{k}(int c) {{ int x = 0, y = 0; for (;;) {{ if (x > 2000) break; {code} if (c == 1) continue; if (c == 2) goto out; x += c; }} out: return x; }}")
        x = 0
        while x <= 2000: x += a
        w = 0
        while w <= 2000: w += a + 5
        calls += [(k, 1, x), (k, 2, a), (k, 5, w)]; k += 1
print("int main(void) {")
for f, c, want in calls: print(f"    is({f}, f{f}({c}), {want});")
print('    printf("%d wrong\\n", bad); return bad != 0; }')
