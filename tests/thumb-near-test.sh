#!/bin/sh
# thumb-near-test.sh <kit made with -mfdpic>: small variables that one instruction from r9 finds (-mnear-data-limit=). A program of two files with
# 1,500 variables of up to 8 bytes, more than one instruction reaches, beside gcc -m32 and with other limits: with 1 all go the long way, with 0
# none is near. Each file with each limit, so that code of both kinds uses the other's variables. Then the code's shape and what is refused.
# The kit is as for thumb-fdpic-test.sh.
set -eu
k=$(realpath "$1"); d=$(mktemp -d); cd "$d"; mkdir root; bad=0; export MEM=4194304
t="$k/tcc -mfdpic -B$k -nostdlib -nostdinc -w -I$k/headers -I$k/include"
wrong() { echo "WRONG: $*"; bad=1; }
${PYTHON:-python3} - <<'P'
import random
R = random.Random(1); T = ["int", "unsigned", "char", "signed char", "short", "unsigned short", "_Bool", "long long", "float", "double", "struct s", "int *"]
V = [(f"v{i}", R.choice(T), R.random() < .4) for i in range(1500)]
def size(t): return "struct s { short a; unsigned char b[5]; };\n"
def init(t): return {"struct s": f"{{ {R.randrange(-999, 999)}, {{ {R.randrange(99)}, 2, 3 }} }}", "int *": "(int *)" + str(R.randrange(4, 999) * 4), "_Bool": "1"}.get(t, str(R.randrange(-99, 99)))
def read(v, t): return {"struct s": f"{v}.a + {v}.b[{R.randrange(5)}]", "int *": f"(int)(unsigned long){v}", "long long": f"(int){v} + (int)({v} >> 32)", "float": f"(int){v}", "double": f"(int){v}"}.get(t, f"(int){v}")
def write(v, t): return {"struct s": f"{v}.b[{R.randrange(5)}] = x, {v}.a = y", "int *": f"{v} += x & 7", "long long": f"{v} = {v} * 3 + x", "float": f"{v} = x & 1023", "double": f"{v} = {v} + (y & 63)"}.get(t, R.choice([f"{v} = x", f"{v} += y", f"{v} ^= x + y", f"{v}++"]))
def take(v, t): return f"h ^= *({t if t not in ('struct s',) else 'short'} *)(void *)({R.choice(['&' + v, f'f() ? &{v} : 0'])}) != 0;" if t != "struct s" else f"h += ({v}.b + 2)[0] + (&{v})->a;"
for part in (0, 1):
    o = [size(0), "unsigned h; int f(void);\n".replace("unsigned", "extern unsigned") if part else "unsigned h; int f(void) { return 1; }\n"]
    for i, (v, t, z) in enumerate(V): o.append((f"extern {t} {v};" if (i & 1) != part else f"{t} {v};" if z else f"{t} {v} = {init(t)};") + "\n")
    for n in range(0, 1500, 10):
        body = []
        for v, t, z in V[n:n + 10]: body.append(f"{write(v, t)}; if (x < y) h++; h = h * 31 + {read(v, t)}; {take(v, t)}")
        # many values waiting, and a comparison's flags across a store and a load
        a, b, c = [v for v, t, z in V if t in ("int", "unsigned")][n // 10 % 90: n // 10 % 90 + 3]
        body.append(f"h += {a} - ({b} ^ ({c} + (x * ({a} & 7) - (y | ({b} + {c}))))); {a} = ({b} = x) + ({c} = y); x = ({a} < {c}) + ({c} == {b} ? {a} : {c});")
        o.append(f"__attribute__((noinline)) int f{part}_{n}(int x, int y) {{ {' '.join(body)} return x ^ y; }}\n")
    if part: o.append("int g(int x) { int i; for (i = 0; i < 3; i++) { " + " ".join(f"x ^= f1_{n}(x & 0xffff, i);" for n in range(0, 1500, 10)) + " } return x; }\n")
    else: o.append("int g(int x); int printf(const char *, ...); int main(void) { int i, x = 7; for (i = 0; i < 3; i++) { " + " ".join(f"x ^= f0_{n}(x & 0xffff, i);" for n in range(0, 1500, 10)) + " x ^= g(x); printf(\"%u %d\\n\", h, x); } return 0; }\n")
    open(f"part{part}.c", "w").write("".join(o))
P
gcc -m32 -w -O0 -fwrapv -funsigned-char -msse2 -mfpmath=sse part0.c part1.c -o pc && ./pc > want || { echo "no gcc -m32"; exit 1; }
for l in 4095 1000 1 0; do for p in 0 1; do $t -mnear-data-limit=$l -c part$p.c -o $p-$l.o; done; done
run() { # <limit for the linker> <object> <object>
    $t -mnear-data-limit=$1 -stack-size=65536 "$k/lib/sos.o" "$k/lib/note.o" $2 $3 "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o p > log 2>&1 && timeout 120 ${PYTHON:-python3} "$k/runelf.py" root p > out 2>&1 && cmp -s out want || wrong "limit $1, $2 $3: $(head -3 log) $(head -3 out)"
}
for l in 4095 1000 1; do run $l 0-4095.o 1-4095.o; run $l 0-4095.o 1-0.o; run $l 0-0.o 1-4095.o; done; run 4095 0-0.o 1-0.o; run 0 0-0.o 1-0.o
# the shape: one instruction each; functions with asm use the older way
near() { arm-none-eabi-readelf -rW $1 2> /dev/null | awk '$1 ~ /^[0-9a-f]+$/ && $2 ~ /74$/' | wc -l; }
echo 'extern int a; int b; static short c; struct { int x, y; } s; int f(void) { b = a; c = b; s.y = c; return (int)&s; }' > shape.c; $t -c shape.c -o shape.o
[ $(near shape.o) = 7 ] || wrong "7 accesses, near: $(near shape.o)"
echo 'extern int a; int f(void) { __asm__("nop"); return a; }' > asm.c; for o in -O2 -O0 -g -fno-register-locals; do $t $o -c asm.c -o asm.o; [ $(near asm.o) = 0 ] || wrong "near in a function with asm, $o"; done
echo 'extern int a[3], b; extern int c __attribute__((weak)); int f(void) { return a[1] + c; }' > other.c; $t -c other.c -o other.o; [ $(near other.o) = 0 ] || wrong "near: an array or a weak name"
$t -mnear-data-limit=0 -c shape.c -o off.o; [ $(near off.o) = 0 ] || wrong "near with 0"
# who uses a variable doesn't see that it is in a section of its own, which is in front of r9 or far behind it: each half, with each limit
cat > own0.c <<'C'
#define OWN __attribute__((section(".mine")))
char pad[6000] OWN = { 1 }; long long v OWN = 0x1122334455667788ll; struct two { int a, b; } w OWN = { 5, 7 }; double e OWN = 2.5; short p[4] OWN = { 1, 2, 3, 4 };
char gap[3] __attribute__((section(".none"), aligned(4096))) = { 1 }; int zero;
C
cat > own1.c <<'C'
#include <stdio.h>
extern long long v; extern struct two { int a, b; } w; extern double e; extern short p[4]; extern int zero; int late;
int main(void) { w.b += 3; p[3] = w.b; v ^= (long long)w.a << 40; e *= 2; zero += p[3]; late = zero; printf("%llx %d %d %g %d %d %d\n", v, w.a, w.b, e, p[3], p[1], late + (&w.b - &w.a)); return 0; }
C
gcc -m32 -w own0.c own1.c -o pc && ./pc > want
for l in 4095 1000 1 0; do $t -mnear-data-limit=$l -c own0.c -o own0.o; $t -mnear-data-limit=$l -c own1.c -o own1.o; run $l own0.o own1.o; done
# refused: an instruction that isn't one of those, a constant, a large variable, a limit that is none
printf '.text\n.global _start\n.type _start, %%function\n_start: b .\n.section .note.sos, "a"\n.word 4, 12, 1, 0x00534f53, 1, 0, 0\n' > start.S
no() { n=$1 w=$2; shift 2; if $t -o p start.S "$@" > log 2>&1; then wrong "$n is accepted"; elif ! grep -q "$w" log; then wrong "$n: $(cat log)"; fi; }
echo 'extern int a; int f(void) { return a; }' > use.c; $t -c use.c -o use.o; echo 'int a = 3;' > a.c
for b in '\330\370' '\331\350'; do B=$b ${PYTHON:-python3} - <<'P'
import os
s = open("use.o", "rb").read(); new = os.environ["B"].encode().decode("unicode_escape").encode("latin-1"); assert s.count(b"\xd9\xf8") == 1; open("bent.o", "wb").write(s.replace(b"\xd9\xf8", new))
P
no "another instruction" "by an instruction that can't do that" bent.o a.c; done
echo 'const int a = 3;' > ca.c; no "a constant" "isn't declared const here" use.o ca.c; echo 'int a[30000] = { 1 };' > la.c; no "a large variable" "too far from the start" use.o la.c
for l in -1 4096 1k ''; do no "a limit of '$l'" "invalid size" -mnear-data-limit=$l a.c; done
cd /; rm -r "$d"; [ $bad = 0 ] && echo "right"; exit $bad
