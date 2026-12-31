#!/bin/bash
# full-disk-test.sh <tcc> [option...]: an output file that can't be written whole is an error, and doesn't stay. The limit for the size of
# files (ulimit -f) stands for the full disk.
t=$(realpath "${1:?}"); shift; d=$(mktemp -d); cd "$d" || exit 1; bad=0
echo 'int big[20000] = { 1 }; int _start(void) { return 0; }' > a.c
for i in $(seq 3000); do echo "int name_that_is_long_$i(void) { return $i; }"; done > b.c
"$t" "$@" -c a.c -o a.o && "$t" "$@" -c b.c -o b.o || exit 1
no() { f=$1; shift; rm -f "$f"; if (trap '' XFSZ; ulimit -f 16; "$t" "$@") > log 2>&1; then echo "WRONG: no error: $*"; bad=1; elif ! grep -q 'could not write' log; then echo "WRONG: $*: $(cat log)"; bad=1; elif [ -e "$f" ]; then echo "WRONG: $f stays"; bad=1; fi; }
no a1.o "$@" -c a.c -o a1.o
no prog "$@" -nostdlib a.o -o prog
no big.a -ar rcs big.a a.o b.o; [ ! -e big.a.tmp ] || { echo "WRONG: big.a.tmp stays"; bad=1; }
"$t" -ar rcs good.a a.o && mv a.o a.old && no a.o -ar x good.a
for i in $(seq 900); do echo "#include \"a_header_with_a_long_name_$i.h\""; : > a_header_with_a_long_name_$i.h; done > c.c
no c.d "$@" -MD -MF c.d -c c.c -o c.o
if (trap '' XFSZ; ulimit -f 16; "$t" "$@" -E b.c -o b.i) 2> log || ! grep -q 'could not write' log; then echo "WRONG: -E into a file"; bad=1; fi
if [ -e /dev/full ] && "$t" "$@" -E b.c > /dev/full 2> log; then echo "WRONG: -E to a full device"; bad=1; fi
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
