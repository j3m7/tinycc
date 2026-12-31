#!/bin/sh
# thumb-link-test.sh <build directory with thumb-tcc>: what the linker accepts and refuses, and the shape of its programs.
b=$(cd "${1:?}" && pwd); t=$b/thumb-tcc; d=$(mktemp -d); cd "$d" || exit 1; bad=0
link() { $t -B"$b" -nostdlib "$@" -o p start.S > log 2>&1; }
yes() { n=$1; shift; link "$@" || { echo "WRONG: $n: $(cat log)"; bad=1; }; }
no() { n=$1 w=$2; shift 2; if link "$@"; then echo "WRONG: $n is accepted"; bad=1; elif ! grep -q "$w" log; then echo "WRONG: $n: $(cat log)"; bad=1; fi; }
printf '.text\n.global _start\n.type _start, %%function\n_start: b .\n.section .note.sos, "a"\n.word 4, 12, 1, 0x00534f53, 1, 0, 0\n' > start.S
echo 'int f(void) { return 1; } int v = 1;' > a.c; echo 'int f(void) { return 2; }' > b.c; echo 'int v = 2;' > c.c
echo 'int v;' > d.c; echo 'int v[4];' > e.c; echo '__attribute__((weak)) int f(void) { return 3; }' > w.c
no "a function in two files" "'f' defined twice" a.c b.c
no "with hidden names too" "'f' defined twice" -fvisibility=hidden a.c b.c
no "a variable in two files" "'v' defined twice" a.c c.c
yes "a variable with one value" a.c d.c
yes "in the other order" d.c a.c
no "a larger one without value" "'v' defined twice" a.c e.c
no "in the other order" "'v' defined twice" e.c a.c
yes "a weak function" a.c w.c
yes "in the other order" w.c a.c
echo 'int f; int s(void) { return f; }' > i.c; $t -B"$b" -fcommon -c i.c -o j.o
for v in i.c j.o; do no "a variable and a function" "'f' defined twice" $v a.c; no "in the other order" "'f' defined twice" a.c $v; done
for n in 0 0x40000; do printf '.section .gnu.linkonce.d.x,"aw",%%progbits\n.global once\nonce: .space %s\n.word once\n.word once\n' $n > o$n.S; done
printf '.section .gnu.linkonce.d.x,"aw",%%progbits\n.global once\nonce: .word 1\n' > o.S
for n in o0 o0x40000 o; do $t -B"$b" -c $n.S; done
yes "a section to link once, twice" o0.o o0x40000.o; yes "in the other order" o0x40000.o o0.o; yes "the first without relocations" o.o o0.o
no "an address for the code" "needs -static" -Wl,-Ttext=0x1000 a.c; yes "but with -static" -static -Wl,-Ttext=0x1000 a.c
echo 'void g(void); void h(void) { g(); }' > u.c; no "no such function" "unresolved reference to 'g'" u.c
printf '.text\n.word v\n.data\n.global v\nv: .word 1\n' > x.S; no "an address in the code" "can't be used here" x.S
yes "the heap's size" -heap-size=0x5000 a.c
[ "$(od -An -tx4 -j$((0x$(od -An -tx4 -j$((52+32*3+4)) -N4 p | tr -d ' ')+20)) -N4 p | tr -d ' ')" = 00005000 ] || { echo "WRONG: the heap's size isn't in the note"; bad=1; }
no "a bad size" "invalid size" -heap-size=5k a.c
sed -i '/note/,$d' start.S; no "the heap's size without a note" "note.sos" -heap-size=0x5000 a.c
# archives
python3 - <<'P'
import struct
def ar(name, *members):
    with open(name, "wb") as f:
        f.write(b"!<arch>\n")
        for n, d in members: f.write(b"%-16s%-12d%-6d%-6d%-8o%-10d`\n" % (n, 0, 0, 0, 0o644, len(d)) + d + b"\n" * (len(d) & 1))
ar("m.a", (b"good.o/", b"x\n"), (b"../bad/", b"z\n"), (b"/tmp/x/", b"z\n"), (b"../", b"z\n"), (b"after.o/", b"y\n"))
P
mkdir in; cd in; if "$t" -ar x ../m.a > ../log 2>&1; then echo "WRONG: names outside are accepted"; bad=1; fi
[ "$(ls | tr '\n' ' ')" = "after.o good.o " ] && [ ! -e ../bad ] || { echo "WRONG: extracted $(ls . ..)"; bad=1; }
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
