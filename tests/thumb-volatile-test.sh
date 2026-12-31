#!/bin/sh
# thumb-volatile-test.sh <tcc>: how often is a volatile object read and written? Counts the loads and stores in each function that
# don't go to its frame (C11 5.1.2.3p2, 6.7.3p7; bit-fields: AAPCS32, "Volatile bit-fields", 6.5.16 footnote 111)
set -u
d=$(mktemp -d); bad=0
cat > "$d/v.c" <<'C'
volatile int vi; volatile short vs; volatile struct { unsigned a : 3, b : 5; } vb;
void r1w0_a(void) { vi; } void r1w0_b(void) { (void)vi; } void r1w0_c(void) { (char)vi; } void r1w0_d(void) { (unsigned)vi; }
void r1w0_e(void) { (void)(char)vs; } void r1w0_f(void) { vi * 0; } void r1w0_g(void) { 0 & vi; } void r1w0_h(void) { 0 << vi; } void r1w0_i(void) { vb.a; }
void r0w0_a(void) { sizeof vi; } void r0w0_b(void) { 0 && vi; } void r0w1_a(void) { vi = 1; } void r1w1_a(void) { vi += 2; } void r1w1_b(void) { vb.a = 1; } void r2w1_a(void) { vb.b += 2; }
unsigned char r1w0_j(void) { return vi; }
C
"$1" -w -c "$d/v.c" -o "$d/v.o" || exit 1
"${OBJDUMP:-arm-none-eabi-objdump}" -d "$d/v.o" > "$d/v.s"
for f in $(sed -n 's/.*<\(r[0-9]w.*\)>:/\1/p' "$d/v.s"); do
    c=$(sed -n "/<$f>:/,/^\$/p" "$d/v.s" | grep -vE '\[(r7|sp|pc)' | awk '$3 ~ /^ldr/ || $4 ~ /^ldr/ { r++ } $3 ~ /^str/ || $4 ~ /^str/ { w++ } END { print "r" r + 0 "w" w + 0 }')
    [ "$c" = "${f%_*}" ] || { echo "WRONG: $f: $c"; bad=1; }
done
grep -q 'ldrb' "$d/v.s" && sed -n '/<r1w0_j>:/,/^$/p' "$d/v.s" | grep -q 'ldrb' && { echo "WRONG: only a part of a volatile object is read"; bad=1; }
rm -r "$d"; [ $bad = 0 ] && echo "volatile: right"; exit $bad
