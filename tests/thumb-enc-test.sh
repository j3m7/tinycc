#!/bin/sh
# thumb-enc-test.sh [directory]: compares ../thumb-enc.c with the GNU assembler
# (AS, by default arm-none-eabi-as): every form that we encode has the same
# bytes there, and what we refuse the assembler refuses, or warns about, too.
# What the assembler takes and we don't is in thumb-enc-test.known, with the
# reasons.
set -e
here=$(cd "$(dirname "$0")" && pwd)
as=${AS:-arm-none-eabi-as}
objcopy=${OBJCOPY:-$(echo "$as" | sed 's/as$/objcopy/')}
if [ -n "$1" ]; then dir=$1; mkdir -p "$dir"; else dir=$(mktemp -d); trap 'rm -r "$dir"' EXIT; fi
${CC:-cc} -O2 -w -o "$dir/enc" "$here/thumb-enc-test.c"
"$dir/enc" self
"$dir/enc" s "$dir/code.s" "$dir/code.bin"
"$as" -W -o "$dir/code.o" "$dir/code.s" 2> "$dir/code.log" || { head -20 "$dir/code.log"; exit 1; }
"$objcopy" -O binary -j .text "$dir/code.o" "$dir/as.bin"
if ! cmp "$dir/code.bin" "$dir/as.bin"; then
    echo "the first difference:"
    n=$(cmp "$dir/code.bin" "$dir/as.bin" | sed 's/.*byte \([0-9]*\).*/\1/')
    python3 - "$dir" "$n" <<'P'
import sys, struct
d, n = sys.argv[1], int(sys.argv[2]) - 1
ours, theirs = open(d + '/code.bin', 'rb').read(), open(d + '/as.bin', 'rb').read()
at = 0
for line in open(d + '/code.s').read().split('\n')[5:]:
    size = 4 if struct.unpack_from('<H', ours, at)[0] >= 0xe800 else 2
    if at + size > n:
        print(line, ' ours', ours[at:at+size].hex(), ' theirs', theirs[at:at+4].hex()); break
    at += size
P
    exit 1
fi
"$dir/enc" no "$dir/no.s"
"$as" -o "$dir/no.o" "$dir/no.s" > "$dir/no.log" 2>&1 || true
sed -n 's/^[^:]*:\([0-9]*\): \(Error\|Warning\).*/\1/p' "$dir/no.log" | sort -un > "$dir/no.lines"
awk 'NR == FNR { said[$1] = 1; next } FNR > 5 && !(FNR in said)' "$dir/no.lines" "$dir/no.s" > "$dir/taken"
grep -v '^#' "$here/thumb-enc-test.known" | grep . > "$dir/known"
if grep -v -x -E -f "$dir/known" "$dir/taken" > "$dir/unknown"; then
    echo "$(wc -l < "$dir/unknown") that only the assembler takes, such as:"
    awk '{ if (n[$1]++ < 3) print "    " $0 }' "$dir/unknown" | head -60
    exit 1
fi
echo "$(wc -l < "$dir/taken") of them taken by the assembler, all for a known reason"
echo "thumb-enc: right"
