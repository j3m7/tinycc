#!/bin/sh
# thumb-fdpic-test.sh <kit made with -mfdpic> [<runs>]: thumb-fdpic-test.c in the emulator, at another distance between code and data
# in each run, with two limits for small variables; then what the compiler and linker refuse, and the shape of the file. The kit is as for
# thumb-self-test.sh: its library and runtime are of this form, and its tcc takes -mfdpic by itself or doesn't mind it twice.
set -eu
k=$(realpath "$1"); n=${2:-8}; s=$(realpath "$(dirname "$0")"); d=$(mktemp -d); cd "$d"; mkdir root; bad=0; export MEM=4194304
t="$k/tcc -mfdpic -B$k -nostdlib -nostdinc -I$k/headers -I$k/include"
wrong() { echo "WRONG: $*"; bad=1; }
for limit in 1024 0 8; do
    # each file by itself, and the library with its own limit
    for f in thumb-fdpic-test thumb-fdpic-test2; do $t -w -msmall-data-limit=$limit -c "$s/$f.c" -o $f.o; done
    $t -stack-size=65536 "$k/lib/sos.o" "$k/lib/note.o" thumb-fdpic-test.o thumb-fdpic-test2.o "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o p$limit
    i=0; while [ $i -lt "$n" ]; do i=$((i + 1)); ${PYTHON:-python3} "$k/runelf.py" root p$limit > out 2>&1 && grep -q '^right' out || wrong "limit $limit: $(head -3 out)"; done
done
# stored addresses at the edges: behind the last constant, where the data can begin at once, before the first variable, and far outside
cat > edge.c <<'C'
#include <stdio.h>
extern const int last[], *const last_end; extern const int *last_end2, *far_end; extern int *before, *far_before, *behind, *far_behind; extern int first[];
int main(void)
{
    const int *p; int s = 0;
    for (p = last; p != last_end; p++) s += *p;
    printf("%d %d %d %d %d %d %d %d\n", s, (int)(last_end - last), (int)(last_end2 - last), (int)(far_end - last), (int)(first - before), (int)(first - far_before), (int)(behind - first), (int)(far_behind - first));
    return 0;
}
C
# assembly finds data by "name(GOTOFF)": large and small, and what it can't be is refused
cat > goff.S <<'C'
    .syntax unified
#define AT(n) .align 2; w##n: .word n(GOTOFF); .global at_##n; .type at_##n, %function; at_##n: ldr r0, w##n; add r0, r9; bx lr
    .bss
    .align 2
own: .space 4
    .text
AT(own)
AT(small)
AT(large)
    .align 2
wfar: .word large + 4000(GOTOFF)
    .global at_far
    .type at_far, %function
at_far: ldr r0, wfar
    add r0, r9
    bx lr
C
cat > goffc.c <<'C'
#include <stdio.h>
int small = 5, large[3000] = { 7 }; int *at_own(void), *at_small(void), *at_large(void), *at_far(void);
int main(void) { *at_own() += 3; ++*at_own(); printf("%d %d %d %d\n", *at_own(), at_small() == &small, at_large() == large, at_far() == large + 1000); return 0; }
C
$t -w -stack-size=65536 "$k/lib/sos.o" "$k/lib/note.o" goffc.c goff.S "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o goff || wrong "(GOTOFF): no program"
for gap in 0 65536; do [ "$(GAP=$gap ${PYTHON:-python3} "$k/runelf.py" root goff 2>&1 | head -1)" = "4 1 1 1" ] || wrong "(GOTOFF), distance $gap"; done
echo 'extern int main(void); extern int nobody __attribute__((weak)); int main(void) { return 0; }' > goffm.c
for x in "x(GOT):GOTOFF" "fixed(GOTOFF):isn't declared const" "nobody(GOTOFF):as if it were defined"; do
    printf '.text\n.weak nobody\nx: .word %s\n.section .rodata\nfixed: .word 1\n' "${x%%:*}" > goffb.S
    if $t -w "$k/lib/sos.o" "$k/lib/note.o" goffm.c goffb.S "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o goffb > log 2>&1; then wrong "${x%%:*} is accepted"; elif ! grep -q "${x#*:}" log; then wrong "${x%%:*}: $(cat log)"; fi
done
seen=0
for n in 4 8 12 16 20 24 28 32; do
    echo "const char pad[$n] = { 0 }; const int last[4] = { 1, 2, 3, 4 }; const int *const last_end = last + 4, *last_end2 = last + 4, *far_end = last + 90000;" > last.c
    echo 'int first[2000] = { 1 }; int *before = first - 1, *far_before = first - 90000, *behind = first + 2000, *far_behind = first + 90000;' > first.c
    # the linker puts the first file's variables first, the last one's constants last
    $t -w -stack-size=65536 "$k/lib/sos.o" "$k/lib/note.o" first.c edge.c "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" last.c -o e$n || { wrong "edges, $n: no program"; continue; }
    readelf -r e$n 2> /dev/null | awk '$2 == "00000017" { exit 1 }' || wrong "edges, $n: a side isn't said"
    readelf -lW e$n 2> /dev/null | awk '$1 == "LOAD" { if (!e) e = $3 " " $6; else print e, $3 }' | { read -r a b c; [ $((a + b)) = $((c)) ]; } && seen=1
    for gap in 0 4096 65536; do [ "$(GAP=$gap ${PYTHON:-python3} "$k/runelf.py" root e$n 2>&1 | head -1)" = "10 4 4 90000 1 90000 2000 90000" ] || wrong "edges, $n bytes before, distance $gap"; done
done
[ $seen = 1 ] || wrong "the data never begins where the code ends"
readelf -hlSdr p1024 > shape 2> /dev/null
grep -q 'OS/ABI:.*FDPIC' shape || wrong "OS/ABI"
[ "$(grep -c '^  LOAD' shape)" = 2 ] || wrong "segments"
got=$(awk '$1 == "0x00000003" || /PLTGOT/ { print $NF }' shape); at=$(sed -n 's/.* \.got  *PROGBITS  *0*\([0-9a-f]*\) .*/0x\1/p' shape)
[ "$got" = "$at" ] || wrong "DT_PLTGOT is $got, the table at $at"

printf '.text\n.global _start\n.type _start, %%function\n_start: b .\n.section .note.sos, "a"\n.word 4, 12, 1, 0x00534f53, 1, 0, 0\n' > start.S
yes() { n=$1; shift; $t -o p start.S "$@" > log 2>&1 || wrong "$n: $(cat log)"; }
no() { n=$1 w=$2; shift 2; if $t -o p start.S "$@" > log 2>&1; then wrong "$n is accepted"; elif ! grep -q "$w" log; then wrong "$n: $(cat log)"; fi; }
echo 'extern int v; int f(void) { return v; }' > use.c; echo 'extern int v; int *f(void) { return &v; }' > addr.c; echo 'extern int v[]; int f(void) { return v[2]; }' > open.c
echo 'extern const int v; int f(void) { return v; }' > cuse.c; echo 'int fill[20000] = { 1 };' > fill.c
echo 'int v = 1;' > small.c; echo 'const int v = 1;' > const.c; echo 'int v[30000] = { 1 };' > large.c; echo 'int v[30000];' > zlarge.c; echo 'int v(void) { return 1; }' > func.c
yes "a small variable" use.c small.c; yes "its address" addr.c small.c; yes "for large" open.c small.c; yes "a large one for large" open.c large.c; yes "a large one without values" open.c zlarge.c
yes "const for const" cuse.c const.c; yes "a variable for const" cuse.c small.c
for f in use addr; do no "a large one for small, $f" "too far from the start" $f.c large.c; no "a constant for a variable, $f" "isn't declared const here" $f.c const.c; no "a function for a variable, $f" "isn't declared const here" $f.c func.c; done
no "a constant for a large variable" "isn't declared const here" open.c const.c
echo 'extern int v(void); int (*p)(void) = v;' > fdata.c; echo 'extern int v(void); void *f(void) { return v; }' > fcode.c
for f in fdata fcode; do yes "a function, $f" $f.c func.c; no "a variable for a function, $f" "is used as a function and is none" $f.c small.c; done
i=0; while [ $i -lt 70 ]; do echo "char s$i[1000];"; i=$((i + 1)); done > many.c; echo 'char *f(void) { return s69; }' >> many.c
echo 'int zero; __attribute__((section("own"))) int own[30000] = { 1 }; int f(void) { return zero + own[0]; }' > own.c; yes "a large section of its own" own.c
no "70 KB of small ones" "msmall-data-limit" many.c; yes "with a lower limit" -msmall-data-limit=512 many.c
echo 'int x; const int c = (int)&x;' > cint.c; no "an address in a constant that is no pointer" "can't be used here" cint.c
i=0; while [ $i -lt 1100 ]; do echo "extern const int c$i; int f$i(void) { return c$i; }"; i=$((i + 1)); done > table.c; sed 's/extern \(const int c[0-9]*\);.*/\1 = 1;/' table.c > table2.c
no "more than 1,021 constants of other files" "table of addresses is too long" table.c table2.c
printf '.text\n.global d\nd: .word v - .\n' > dist.S; no "from the code to a variable" "the distance to 'v' isn't known" dist.S small.c; yes "to a constant" dist.S const.c
printf '.data\n.global d\nd: .word v - .\n' > dist.S; no "from a variable to a constant" "the distance to 'v' isn't known" dist.S const.c; yes "to a variable" dist.S small.c
for l in -1 32768 1k ''; do no "a limit of '$l'" "invalid size" -msmall-data-limit=$l small.c; done
no "with -static" "not with -static" -static small.c
# object files of both forms never meet
$t -c small.c -o small.o; yes "an object file" small.o use.c
printf '\0' | dd of=small.o bs=1 seek=7 conv=notrunc 2> /dev/null; no "one of the other form" "made without -mfdpic" small.o
$t -c small.c -o small.o; $t -c use.c -o use.o; "$k/tcc" -ar rcs lib.a small.o; yes "an archive" use.o lib.a
printf '\0' | dd of=small.o bs=1 seek=7 conv=notrunc 2> /dev/null; "$k/tcc" -ar rcs lib.a small.o; no "one of the other form in an archive" "made without -mfdpic" use.o lib.a
cd /; rm -r "$d"; [ $bad = 0 ] && echo "right"; exit $bad
