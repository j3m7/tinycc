#!/bin/sh
# thumb-types-test.sh <kit> [<seed>...]: random expressions (thumb-types-test.py): value, sign, sizeof and
# _Generic of each, beside gcc -m32 and clang -m32. Where those two agree we must agree with them. Without numbers four seeds
# that have found mistakes: 5,000 lines, some seconds. The kit is as for thumb-self-test.sh; a program that differs stays, its directory is named.
set -eu
k=$(realpath "$1"); shift; [ $# != 0 ] || set -- 9 20 23 35; t=$(realpath "$(dirname "$0")/thumb-types-test.py"); w=$(mktemp -d); cd "$w"
mkdir root; lines=0; wrong=0; o="-w -O0 -fwrapv -funsigned-char -m32"; export MEM=67108864
for s; do
    python3 "$t" "$s" 120 3 > "$s.c" 2> "$s.txt"
    gcc $o "$s.c" -o g; clang $o "$s.c" -o c; ./g > g.out; ./c > c.out
    "$k/tcc" -B"$k" -nostdlib -nostdinc -I"$k/headers" -I"$k/include" -w -stack-size=262144 "$k/lib/sos.o" "$k/lib/note.o" "$s.c" \
        "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o t.elf
    ${PYTHON:-python3} "$k/runelf.py" root t.elf > t.all; sed '/^\[exit [0-9]*\]$/d' t.all > t.out
    [ "$(wc -l < g.out)" = "$(wc -l < t.out)" ] || { echo "seed $s: $(wc -l < t.out) lines of $(wc -l < g.out), in $w"; exit 1; }
    paste -d'|' t.out g.out c.out | awk -F'|' -v s="$s" '$2 == $3 && $1 != $2 { print "seed " s ": " $1 ", not " $2 }' > d
    lines=$((lines + $(wc -l < g.out))); wrong=$((wrong + $(wc -l < d))); head -5 d
done
[ $wrong = 0 ] || { echo "$wrong of $lines lines wrong, in $w"; exit 1; }
rm -r "$w"; echo "right: $lines lines"
