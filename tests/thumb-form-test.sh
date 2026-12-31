#!/bin/sh
# thumb-form-test.sh <build directory with thumb-tcc> <0 or 1>: which form a program gets, in one part or in two (-mfdpic), by the
# options and by CONFIG_TCC_FDPIC, which is the second argument; and what is said when the forms don't fit.
t="$(cd "${1:?}" && pwd)/thumb-tcc -nostdlib"; one=${2:?}; d=$(mktemp -d); cd "$d" || exit 1; bad=0
wrong() { echo "WRONG: $*"; bad=1; }
printf '.text\n.global _start\n.type _start, %%function\n_start: b .\n.section .note.sos, "a"\n.word 4, 12, 1, 0x00534f53, 1, 0, 0\n' > start.S
echo 'int v = 1; int f(void) { return v; }' > a.c
printf '#ifdef __FDPIC__\nint two;\n#else\nint one;\n#endif\n' > form.c
# <form, 0 or 1> <options>: the object file, the program and what the preprocessor says are all of that form
form() {
    want=$1; shift; abi=$((want * 65))
    $t "$@" -c a.c -o a.o > log 2>&1 && [ "$(od -An -tu1 -j7 -N1 a.o | tr -d ' ')" = $abi ] || wrong "the object file by '$*': $(cat log)"
    $t "$@" a.c start.S -o p > log 2>&1 && [ "$(od -An -tu1 -j7 -N1 p | tr -d ' ')" = $abi ] || wrong "the program by '$*': $(cat log)"
    $t "$@" -E form.c > log 2>&1; if [ $want = 1 ]; then w=two; else w=one; fi; grep -q "int $w;" log || wrong "__FDPIC__ by '$*'"
}
form "$one"; form 1 -mfdpic; form 0 -mno-fdpic
form 0 -mfdpic -mno-fdpic; form 1 -mno-fdpic -mfdpic
form 0 -static; form 0 -static -mno-fdpic; form 0 -mno-fdpic -static
no() { w=$1; shift; if $t "$@" -o p start.S > log 2>&1; then wrong "'$*' is accepted"; elif ! grep -q -e "$w" log; then wrong "'$*': $(cat log)"; fi; }
no "not with -static" -static -mfdpic a.c; no "not with -static" -mfdpic -static a.c
$t -mfdpic -c a.c -o two.o; $t -mno-fdpic -c a.c -o one.o
no "again, or link with -mno-fdpic" -mfdpic one.o; no "again with -mno-fdpic" -mno-fdpic two.o; no "again with -mno-fdpic" -static two.o
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
