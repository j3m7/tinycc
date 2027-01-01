#!/bin/sh
# thumb-lib-test.sh <kit made with -mfdpic> [<runs>]: shared libraries (-shared) and programs that use them, in the emulator, with the modules at
# other places in each run; then what is refused, and the shape of the files. The kit is as for thumb-fdpic-test.sh, with runlibs.py beside
# runelf.py, which loads several modules.
set -eu
k=$(realpath "$1"); n=${2:-6}; s=$(realpath "$(dirname "$0")"); d=$(mktemp -d); cd "$d"; bad=0; export MEM=4194304 LIBS=.
t="$k/tcc -mfdpic -B$k -nostdlib -nostdinc -I$k/headers -I$k/include -I$s"; rt="$k/lib/thumb-libtcc1.a"; end="$k/lib/libc.a $rt"
wrong() { echo "WRONG: $*"; bad=1; }
lib() { name=$1; shift; $t -shared -Wl,-soname=$name "$@" note.o $rt -o $name; }
prog() { out=$1; shift; $t -stack-size=16384 "$k/lib/sos.o" "$k/lib/note.o" "$@" $end -o $out; }
runs() {                # <program> <what it prints>
    i=0; while [ $i -lt "$n" ]; do i=$((i + 1)); got=$(GAP=$i ${PYTHON:-python3} "$k/runlibs.py" . $1 2>&1) || true; [ "$got" = "$2" ] || { wrong "$1, places $i: $got"; return; }; done
}
no() {                  # <the message> <command...>
    m=$1; shift; if "$@" > log 2>&1; then wrong "accepted, not \"$m\": $*"; elif ! grep -q -- "$m" log; then wrong "not \"$m\": $(head -3 log)"; fi
}
cat > note.c <<'C'
__attribute__((section(".note.sos"), used, aligned(4)))
static const struct { unsigned name_len, len, type; char name[4]; unsigned calls, heap, finds; unsigned char hash[32]; } note = { 4, 44, 1, "SOS", 1, 0, 2 };
C
$t -c note.c -o note.o
for o in -O0 -O2; do for limit in 1024 0; do
    lib one.so $o -msmall-data-limit=$limit $s/thumb-lib-one.c && prog use $o -msmall-data-limit=$limit $s/thumb-lib-use.c one.so && runs use "0 bad"
done; done
arm-none-eabi-readelf -dW use 2> /dev/null | grep -q 'NEEDED.*\[one.so\]' || wrong "the program doesn't name its library"

# a second library, which uses the first one, and the order of both in the command; what nobody uses isn't needed
cat > two.h <<'C'
#pragma GCC visibility push(default)
int both(int), (*of_one(void))(int); extern int own_two, *const ptr_one; void set_hook(int (*)(int)); int hook(int);
#pragma GCC visibility pop
int weak_there(void) __attribute__((weak, visibility("default"))), weak_gone(void) __attribute__((weak, visibility("default")));
C
cat > two.c <<'C'
#include "thumb-lib-one.h"
#include "two.h"
int own_two = 100, *const ptr_one = &count; static int (*h)(int) = twice;
int both(int v) { int r = twice(v) + own_two; return r + add(v); }
int (*of_one(void))(int) { return add; }
void set_hook(int (*f)(int)) { h = f; }
int hook(int v) { int r = h(v); return r + own_two; }
int weak_there(void) { return 1; }
C
cat > spare.c <<'C'
__attribute__((visibility("default"))) int spare(void) { return 1; }
C
cat > main2.c <<'C'
#include <stdio.h>
#include "thumb-lib-one.h"
#include "two.h"
static int seen; static int mine(int v) { seen += v; return add(v); }
int call_asm(int);
int main(void)
{
    int a = both(1), b = hook(1), c; set_hook(mine); c = hook(7);
    printf("%d %d %d %d %d %d ", a, b, c, seen, of_one() == add, ptr_one == &count);
    printf("%d %d %d %d\n", weak_there ? weak_there() : 0, weak_gone ? 1 : 0, call_asm(3), count);
    return 0;
}
C
# assembly calls a library's function too: it loads its r9 again itself, by a descriptor
cat > call.S <<'C'
    .syntax unified
    .text
    .align 2
    .global call_asm
    .type call_asm, %function
call_asm: push {r4, lr}
    bl own_add
    pop {r4, pc}
C
echo '#include "thumb-lib-one.h"
int own_add(int v) { int r = add(v); return r + 1000; }' > own.c
lib two.so two.c one.so; lib spare.so spare.c; prog p2 main2.c own.c call.S spare.so two.so one.so; runs p2 "118 112 112 7 1 1 1 0 1008 5"
prog p2 main2.c own.c call.S one.so two.so; runs p2 "118 112 112 7 1 1 1 0 1008 5"
arm-none-eabi-readelf -dW p2 2> /dev/null | grep -q spare && wrong "a library that nobody uses is needed"
mkdir -p dir; cp one.so dir/libone.so; lib libone.so $s/thumb-lib-one.c; mv libone.so dir/; prog pl $s/thumb-lib-use.c -Ldir -lone; LIBS=dir runs pl "0 bad"

# FDPIC_LD=<GNU's ld with armelf_linux_fdpiceabi>: a library made by GCC and it is taken, and ours is by it. Only linked: SOS's loader wants
# the layout of our own
if [ -n "${FDPIC_LD:-}" ]; then
    g="arm-none-eabi-gcc -mcpu=cortex-m33 -mthumb -mfloat-abi=softfp -mfpu=fpv5-sp-d16 -mfdpic -O2 -fPIC -ffreestanding -w -nostdinc -I$k/headers -I$k/include -I$s"
    l="$FDPIC_LD -m armelf_linux_fdpiceabi --no-undefined"; lg=$(arm-none-eabi-gcc -mcpu=cortex-m33 -mthumb -mfloat-abi=softfp -mfpu=fpv5-sp-d16 -print-libgcc-file-name)
    echo 'int main(void); void _start(void) { main(); } int printf(const char *f, ...) { return 0; } int strcmp(const char *a, const char *b) { return 0; }' > st.c
    mkdir gnu; $g -c $s/thumb-lib-one.c -o one-g.o; $g -c $s/thumb-lib-use.c -o use-g.o; $g -c st.c -o st.o
    $l -shared -soname one.so one-g.o $lg -o gnu/one.so 2> log || wrong "GNU's library: $(cat log)"
    lib one.so $s/thumb-lib-one.c; prog useg $s/thumb-lib-use.c gnu/one.so && runs useg "0 bad"
    $l -pie use-g.o st.o one.so $lg -o gnu/use 2> log || wrong "GNU's linker with our library: $(cat log)"
fi

# Objects say on each name that its calls load r9 again. One without that, an older compiler's or somebody else's, can't call a library:
# beside a new one that calls the same function, out of an archive and after -r too. What it calls in its own module is as before.
cat > unsign.py <<'P'
import struct, sys      # unsign.py <object> <out>: takes the signs away, as an older compiler made it
f = bytearray(open(sys.argv[1], "rb").read()); off, n = struct.unpack_from("<I", f, 32)[0], struct.unpack_from("<H", f, 48)[0]; signs = 0
for i in range(n):
    kind, o, size = (struct.unpack_from("<I", f, off + 40 * i + x)[0] for x in (4, 16, 20))
    for s in range(o, o + size, 16) if kind == 2 else ():
        signs += f[s + 13] >> 4 & 1; f[s + 13] &= ~0x10
open(sys.argv[2], "wb").write(f); sys.exit(not signs)
P
lib one.so $s/thumb-lib-one.c; echo '#include "thumb-lib-one.h"
int by_new(int v) { int r = add(v); return r + 1; }' > new.c; echo '#include <stdio.h>
#include "thumb-lib-one.h"
int by_new(int); int main(void) { int r = add(1); printf("%d\n", r + by_new(1)); return 0; }' > caller.c
$t -c new.c -o new.o; $t -c caller.c -o caller.o; ${PYTHON:-python3} unsign.py caller.o old.o || wrong "the compiler doesn't say that it loads r9 again"
prog signs caller.o new.o one.so; runs signs "$(prog linked caller.o new.o $s/thumb-lib-one.c && runs linked x | sed 's/.*: //')"
m="'add' is in one.so, and isn't used so here"; no "$m" prog x old.o new.o one.so; no "$m" prog x new.o old.o one.so
"$k/tcc" -ar rcs old.a old.o; no "$m" prog x -Wl,-u,main new.o old.a one.so
$t -r old.o new.o -o both.o; no "$m" prog x both.o one.so; $t -r caller.o new.o -o both.o; prog x both.o one.so || wrong "two new objects as one"
prog x old.o new.o $s/thumb-lib-one.c || wrong "an old object without a library"
prog x -Wl,--calls-reload-r9 old.o new.o one.so || wrong "--calls-reload-r9 doesn't let it in"
# the compiler's own functions that call memcpy and the like: these can be in the library, or linked in
echo '#pragma GCC visibility push(default)
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
void *memset(void *d, int c, __SIZE_TYPE__ n) { char *p = d; while (n--) *p++ = c; return d; }
void *memmove(void *d, const void *s, __SIZE_TYPE__ n) { return memcpy(d, s, n); }' > mem.c
echo 'void *__aeabi_memmove(void *, const void *, __SIZE_TYPE__); int to, from = 3; void _start(void) { __aeabi_memmove(&to, &from, 4); }' > usemem.c
$t -shared -Wl,-soname=mem.so mem.c note.o -o mem.so; $t "$k/lib/note.o" usemem.c mem.so $rt -o usemem 2> log && [ ! -s log ] || wrong "memmove from a library: $(cat log)"
arm-none-eabi-readelf -W --dyn-syms usemem | grep -q "UND memmove" || wrong "memmove isn't the library's"

# a name that two modules have: said, and each has its own
echo '#include <stdio.h>
#include "thumb-lib-one.h"
int twice(int v) { return 100; } int main(void) { int r = add(1); printf("%d %d\n", twice(1), r > 0); return 0; }' > own2.c
prog own2 own2.c one.so 2> log; [ "$(grep -c "is also in" log)" = 1 ] && grep -q "'twice' is also in one.so, which goes on with its own" log || wrong "not said that a name is in both: $(cat log)"; runs own2 "100 1"
arm-none-eabi-readelf -rW one.so 2>&1 | grep -qi "bad\|warning" && wrong "readelf doesn't understand the library's relocations"

# the mark for code that isn't copied to flash: each file has its own, and nothing else in it changes
third() { python3 -c 'import sys; b = open(sys.argv[1], "rb").read(); i = b.index(b"\1\0\0\0SOS\0"); print(b[i + 16:i + 20].hex(), b[i - 4:i].hex(), *{x for x in b[i + 20:i + 52]} if b[i - 4] == 44 else "")' $1; }
V='__attribute__((visibility("default"))) int pv(int);'; echo "$V"' int pv(int x) { return x * 3; }' > pv.c; echo '#include <stdio.h>
'"$V"' int main(void) { printf("%d\n", pv(14)); return 0; }' > usepv.c
for l in "" -private-code; do for p in "" -private-code; do
    lib pv.so $l pv.c; prog usepv $p usepv.c pv.so; runs usepv 42
    [ "$(third pv.so | cut -c7-)" = "$([ "$l" ] && echo 40 || echo 00) 2c000000 0" ] || wrong "the mark of a library '$l': $(third pv.so)"
    [ "$(third usepv | cut -c7-)" = "$([ "$p" ] && echo 40 || echo 00) 0c000000" ] || wrong "the mark of a program '$p' with a library '$l': $(third usepv)"
    cp pv.so "pv$l.so.kept"; cp usepv "usepv$p.kept"
done; done
python3 - <<'P' || wrong "the mark changes more than its bit"
import sys
bad = 0
for n in ("pv%s.so.kept", "usepv%s.kept"):
    a, b = (open(n % x, "rb").read() for x in ("", "-private-code")); d = [(x, y) for x, y in zip(a, b) if x != y]
    bad |= len(a) != len(b) or d != [(0, 0x40)]
sys.exit(bad)
P

# the names that libraries can have
for x in .. . .hid -a a/b 'a b' "$(printf 'a\033b')" 12345678901234567890123456789012; do no "-shared needs -soname" $t -shared -Wl,-soname="$x" spare.c note.o $rt -o x.so; done

# the list of names to offer
printf '{ global: count; table; greeting; add; twice; apply; pick; many; half; wide; name; local: *; };\n' > names
lib one.so $s/thumb-lib-one.c -Wl,--version-script=names; prog use $s/thumb-lib-use.c one.so; runs use "0 bad"
[ "$(arm-none-eabi-readelf -W --dyn-syms one.so | grep -c GLOBAL)" = 11 ] || wrong "the list isn't what is offered"
echo '{ global: add; nothere; local: *; };' > names; no "'nothere' is in the list of names to offer, and isn't in the library" lib x.so $s/thumb-lib-one.c -Wl,--version-script=names
echo '{ global: gone; local: *; };' > names; echo '__attribute__((visibility("hidden"))) int gone(void) { return 1; }' > hid.c
no "is hidden" lib x.so hid.c -Wl,--version-script=names
echo 'V1 { global: add; local: *; };' > names; no "names can't have versions" lib x.so $s/thumb-lib-one.c -Wl,--version-script=names

# -u: taken from an archive though nobody uses it
echo 'int unused(void) { return 42; }' > unused.c; $t -c unused.c -o unused.o; "$k/tcc" -ar rcs un.a unused.o
lib x.so $s/thumb-lib-one.c un.a; arm-none-eabi-readelf -W --dyn-syms x.so | grep -q unused && wrong "an unused member of an archive is in the library"
lib x.so $s/thumb-lib-one.c -Wl,-u,unused un.a; arm-none-eabi-readelf -W --dyn-syms x.so | grep -q unused || wrong "-u brought nothing in"
no "'nowhere'" lib x.so $s/thumb-lib-one.c -Wl,-u,nowhere

# refused
echo 'int add(int); int main(void) { return add(1); }' > bare.c; no "'add' is in one.so, and isn't used so here" prog x bare.c one.so
echo 'extern int count; int main(void) { return count; }' > bare.c; no "'count' is in one.so, and isn't used so here" prog x bare.c one.so
echo '#include "thumb-lib-one.h"
int missing(int); int main(void) { return missing(add(1)); }' > bare.c; no "'missing'" prog x bare.c one.so
cp spare.c spare2.c; lib spare2.so spare2.c; echo '__attribute__((visibility("default"))) int spare(void); int main(void) { return spare(); }' > bare.c
no "'spare' is also in spare.so" prog x bare.c spare.so spare2.so
no "-shared needs -soname" $t -shared spare.c note.o $rt -o x.so
echo 'static int hidden(void) { return 1; } int main(void) { return hidden(); } ' > bare.c
echo 'static int x = 1;' > none.c; no "the library offers no name" lib x.so none.c
echo 'static void start(void) __attribute__((constructor)); static void start(void) { } __attribute__((visibility("default"))) int spare(void) { return 1; }' > con.c
no "a library can't have constructors or destructors" lib x.so con.c
no "undefined\|unresolved" lib x.so two.c
head -c 400 one.so > cut.so; no "not a library, or damaged" prog x $s/thumb-lib-use.c cut.so
$t -w -c $s/thumb-lib-use.c -o use.o
${PYTHON:-python3} - "$k" <<'P' || bad=1
# a damaged library is refused or taken, and never ends the linker: each byte of its tables changed once
import os, re, struct, subprocess, sys
k = sys.argv[1]; f = open("one.so", "rb").read(); off = struct.unpack_from("<I", f, 32)[0]; n = struct.unpack_from("<H", f, 48)[0]; at = list(range(52)) + list(range(off, off + 40 * n))
for i in range(1, n):
    kind, o, size = (struct.unpack_from("<I", f, off + 40 * i + x)[0] for x in (4, 16, 20))
    if kind in (6, 11): at += range(o, o + min(size, 120))
bad = 0
for i, v in [(i, v) for i in at for v in (0, 255)]:
    if f[i] == v: continue
    open("hurt.so", "wb").write(f[:i] + bytes([v]) + f[i + 1:])
    r = subprocess.run([k + "/tcc", "-mfdpic", "-B" + k, "-nostdlib", "-r" if 0 else "-w", "-stack-size=16384", k + "/lib/sos.o", k + "/lib/note.o", "use.o", "hurt.so", k + "/lib/libc.a", k + "/lib/thumb-libtcc1.a", "-o", "hurt"], capture_output=True, text=True, timeout=20)
    if r.returncode not in (0, 1) or "Sanitizer" in r.stderr or "runtime error" in r.stderr: print("WRONG: byte", i, "as", v, r.returncode, r.stderr[-200:]); bad += 1
sys.exit(bad > 0)
P
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
