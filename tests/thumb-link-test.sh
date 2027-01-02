#!/bin/sh
# thumb-link-test.sh <build directory with thumb-tcc>: what the linker accepts and refuses, and the shape of its programs.
b=$(cd "${1:?}" && pwd); t="$b/thumb-tcc -mno-fdpic"; d=$(mktemp -d); cd "$d" || exit 1; bad=0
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
$t -mfdpic -c d.c -o fd.o; no "an object file of the other form" "made with -mfdpic" a.c fd.o
yes "the heap's size" -heap-size=0x5000 a.c
[ "$(od -An -tx4 -j$((0x$(od -An -tx4 -j$((52+32*3+4)) -N4 p | tr -d ' ')+20)) -N4 p | tr -d ' ')" = 00005000 ] || { echo "WRONG: the heap's size isn't in the note"; bad=1; }
no "a bad size" "invalid size" -heap-size=5k a.c
# the mark of a program whose code isn't copied to flash: the other bits and words stay, and it is never lost without a word
third() { od -An -tx4 -j$((0x$(od -An -tx4 -j$((52+32*3+4)) -N4 p | tr -d ' ')+20)) -N8 p | tr -s ' '; }
yes "a program without the mark" a.c; [ "$(third)" = " 00000000 00000000" ] || { echo "WRONG: marked without the option: $(third)"; bad=1; }
yes "the mark" -private-code -heap-size=0x5000 a.c; [ "$(third)" = " 00005000 40000000" ] || { echo "WRONG: the mark, and the heap's size: $(third)"; bad=1; }
sed -i 's/1, 0, 0$/1, 0, 0x80000001/' start.S; yes "the mark beside others" -private-code a.c; [ "$(third)" = " 00000000 c0000001" ] || { echo "WRONG: the mark changes other bits: $(third)"; bad=1; }
sed -i 's/0x80000001$/0/' start.S
no "the mark with -static" "not with -static" -private-code -static a.c; no "the mark with -r" "not with -r" -private-code -r a.c
$t -B"$b" -private-code -c a.c -o pa.o 2> log; grep -q "say it again when linking" log || { echo "WRONG: no word about the mark with -c: $(cat log)"; bad=1; }
# the mark of a program that may run command lines, in the same way; a library can't have it
yes "the other mark" -runs-lines -heap-size=0x5000 a.c; [ "$(third)" = " 00005000 20000000" ] || { echo "WRONG: the other mark: $(third)"; bad=1; }
yes "both marks" -runs-lines -private-code a.c; [ "$(third)" = " 00000000 60000000" ] || { echo "WRONG: both marks: $(third)"; bad=1; }
no "the other mark with -static" "not with -static" -runs-lines -static a.c; no "the other mark with -r" "not with -r" -runs-lines -r a.c
no "the other mark with -shared" "not with -shared" -mfdpic -shared -Wl,-soname=a.so -runs-lines a.c
$t -B"$b" -runs-lines -c a.c -o pa.o 2> log; grep -q "say it again when linking" log || { echo "WRONG: no word about the other mark with -c: $(cat log)"; bad=1; }
{ echo '#pragma comment(option, "-runs-lines")'; cat a.c; } > pragma.c; no "the other mark from a source" "for the command line" pragma.c
# and of one that may log in to other machines
yes "the third mark" -uses-ssh -heap-size=0x5000 a.c; [ "$(third)" = " 00005000 10000000" ] || { echo "WRONG: the third mark: $(third)"; bad=1; }
yes "all marks" -uses-ssh -runs-lines -private-code a.c; [ "$(third)" = " 00000000 70000000" ] || { echo "WRONG: all marks: $(third)"; bad=1; }
no "the third mark with -static" "not with -static" -uses-ssh -static a.c; no "the third mark with -r" "not with -r" -uses-ssh -r a.c
no "the third mark with -shared" "not with -shared" -mfdpic -shared -Wl,-soname=a.so -uses-ssh a.c
$t -B"$b" -uses-ssh -c a.c -o pa.o 2> log; grep -q "say it again when linking" log || { echo "WRONG: no word about the third mark with -c: $(cat log)"; bad=1; }
{ echo '#pragma comment(option, "-uses-ssh")'; cat a.c; } > pragma.c; no "the third mark from a source" "for the command line" pragma.c
sed -i '/note/,$d' start.S; no "the third mark without a note" "note.sos" -uses-ssh a.c; no "the other mark without a note" "note.sos" -runs-lines a.c; no "the heap's size without a note" "note.sos" -heap-size=0x5000 a.c; no "the mark without a note" "note.sos" -private-code a.c
# what the system would refuse is refused here
printf '.text\n.global _start\n.type _start, %%function\n_start: b .\n' > start.S
echo 'char a[0x60000000], b[0x60000000], c[0x40000000];' > big.c; no "3.5 GB in a file" "too large" big.c
for n in 1 2 3; do echo "char big$n[0x55555558];" > big$n.c; done; no "and in three" "too large" big1.c big2.c big3.c
printf '.section .rwx,"awx",%%progbits\n.word 1\n' > wx.S; no "code that can be written" "can be written" wx.S
echo 'int al __attribute__((aligned(8)));' > al.c; printf '.data\n.p2align 13\n.word 1\n' > al13.S; no "an alignment of 8192" "4096 is" al.c al13.S
printf '.text\n.global _start\n_start: b .\n' > start2.S; if $t -B"$b" -nostdlib -o p start2.S > log 2>&1 || ! grep -q "is no function" log; then echo "WRONG: a start that is no function: $(cat log)"; bad=1; fi
no "a shared library of one part" "needs -mfdpic" -shared a.c
printf '.text\n.global armf\n.type armf, %%function\narmf: .word 0xe12fff1e\n' > arm.S
echo 'void armf(void); void g(void) { armf(); }' > arm1.c; echo 'void armf(void); void (*p)(void) = armf;' > arm2.c; echo 'void armf(void); void *g(void) { return armf; }' > arm3.c
sed -i 's/^armf:/.arm\n&/' arm.S; if arm-none-eabi-as -o arm.o arm.S 2> /dev/null; then for n in 1 2 3; do no "ARM code, use $n" "is ARM code" arm$n.c arm.o; done; else echo "(no GNU assembler: ARM code not tried)"; fi
# a library has its file's SHA-256 in its note, made with zeros there, whatever the file's length; what the source has there doesn't count
printf '.section .note.sos, "a"\n.word 4, 44, 1, 0x00534f53, 1, 0, 0\n.space 32, 7\n' > lib.S; i=0; lengths=
while [ $i -lt 64 ]; do
    echo "const char n$i[$((i * 4 + 1))] = \"x\";" > l.c
    $t -B"$b" -nostdlib -mfdpic -shared -Wl,-soname=l.so -o l.so l.c lib.S > log 2>&1 || { echo "WRONG: a library: $(cat log)"; bad=1; break; }
    at=$(($(LC_ALL=C grep -abo 'SOS' l.so | head -n 1 | cut -d: -f1) + 16)); size=$(wc -c < l.so); lengths="$lengths $((size % 64))"
    { head -c $at l.so; head -c 32 /dev/zero; tail -c +$((at + 33)) l.so; } > zeros
    [ "$(od -An -v -tx1 -j$at -N32 l.so | tr -d ' \n')" = "$(sha256sum < zeros | cut -d' ' -f1)" ] || { echo "WRONG: the SHA-256 of a library of $size bytes"; bad=1; }
    i=$((i + 1))
done
[ "$(echo "$lengths" | tr ' ' '\n' | sort -u | grep -c .)" = 16 ] || { echo "WRONG: not each length of the last block was tried:$lengths"; bad=1; }
# without -nostdlib a library has the C library behind it, and not what a program begins with
mkdir -p own/lib; $t -B"$b" -c b.c -o own/lib/crt1.o; echo 'int put(void) { return 4; }' > put.c; $t -B"$b" -mfdpic -c put.c; $t -ar rcs own/lib/libc.a put.o
cp "$b/thumb-libtcc1.a" own/lib/; echo 'int put(void); int f(void) { return put(); }' > lc.c
$t -Bown -I"$b/include" -mfdpic -shared -Wl,-soname=l.so -o l.so lc.c lib.S > log 2>&1 || { echo "WRONG: a library with the C library: $(cat log)"; bad=1; }
# one whose files have no note gets lib_note.o, and one that has its own doesn't need it
if $t -Bown -I"$b/include" -mfdpic -shared -Wl,-soname=l.so -o l.so lc.c > log 2>&1 || ! grep -q lib_note.o log; then echo "WRONG: a library without a note: $(cat log)"; bad=1; fi
$t -B"$b" -mfdpic -c lib.S -o own/lib/lib_note.o
$t -Bown -I"$b/include" -mfdpic -shared -Wl,-soname=l.so -o l.so lc.c > log 2>&1 && [ "$(LC_ALL=C grep -abo SOS l.so | wc -l)" = 1 ] || { echo "WRONG: a library gets no note: $(cat log)"; bad=1; }
$t -Bown -I"$b/include" -mfdpic -shared -Wl,-soname=l.so -o l.so lc.c lib.S > log 2>&1 && [ "$(LC_ALL=C grep -abo SOS l.so | wc -l)" = 1 ] || { echo "WRONG: a library with its own note: $(cat log)"; bad=1; }
# names wanted weakly
echo 'int opt(void) __attribute__((weak)); int has(void) { return opt != 0; }' > wk.c; echo 'int opt(void) { return 1; }' > opt.c; echo 'int opt(void); int uses(void) { return opt(); }' > st.c
$t -B"$b" -c opt.c && $t -ar rcs opt.a opt.o
size() { $t -B"$b" -nostdlib -o p start.S "$@" > log 2>&1 && grep -c opt p; }
[ "$(size -g wk.c opt.a)" = "$(size -g wk.c)" ] || { echo "WRONG: a weak name takes a member out of an archive"; bad=1; }
no "a name wanted by one file, and weakly by the next" "unresolved reference to 'opt'" st.c wk.c; no "in the other order" "unresolved reference to 'opt'" wk.c st.c
yes "with the archive" st.c wk.c opt.a; yes "in the other order" wk.c st.c opt.a
# jumps to a weak name that nobody has go on behind them
printf '.syntax unified\n.thumb\n.text\n.weak gone\n.global j\n.type j, %%function\nj: bl gone\n b.w gone\n beq.w gone\n bx lr\n' > wj.S
if $t -B"$b" -nostdlib -o wj start.S wj.S > log 2>&1; then
    [ "$(od -An -v -tx1 wj | tr -d ' \n' | grep -c 'aff30080aff30080aff300807047')" = 1 ] || { echo "WRONG: jumps to a weak name that isn't there"; bad=1; }
else echo "WRONG: jumps to a weak name are refused: $(cat log)"; bad=1; fi
printf '.data\n.weak gone\n.word gone - .\n' > wd.S; no "the distance to a weak name that isn't there" "the distance to weak 'gone'" wd.S; yes "with a fixed address" -static wd.S
# files whose functions take floats in other registers (.eabi_attribute 28)
if arm-none-eabi-as --version > /dev/null 2>&1; then
    for n in 0 1 3; do printf '.cpu cortex-m33\n.fpu fpv5-sp-d16\n.eabi_attribute 28, %s\n.eabi_attribute 67, "2.09"\n.data\n.word 1\n' $n > ha.s; arm-none-eabi-as -o ha$n.o ha.s; done
    yes "floats in core registers" ha0.o; no "floats in registers of the FPU" "mfloat-abi=hard" ha1.o; yes "no matter which" ha3.o
fi
# a named section, first without values
echo '__attribute__((section(".mine"))) int z1;' > z1.c; echo '__attribute__((section(".mine"))) int z2 = 5;' > z2.c; $t -B"$b" -c z1.c; $t -B"$b" -c z2.c
yes "a section without and with values" z1.o z2.o; yes "in the other order" z2.o z1.o
# archives
echo 'static int only;' > only.c; $t -B"$b" -c only.c; $t -ar rcs only.a only.o; [ "$($t -ar t only.a)" = only.o ] || { echo "WRONG: a member without global names is lost"; bad=1; }
echo 'int l1(void) { return 1; }' > a_name_of_16_ch.c; echo 'int l2(void) { return 2; }' > a_much_longer_name_than_fits.c; echo 'int l3(void) { return 3; }' > a_much_longer_name_that_fits.c; echo 'int l1(void), l2(void), l3(void), opt(void); int all(void) { return l1() + l2() + l3() + opt(); }' > all.c
ln="a_name_of_16_ch.o opt.o a_much_longer_name_than_fits.o a_much_longer_name_that_fits.o"; for f in $ln; do $t -B"$b" -c ${f%.o}.c; done; $t -ar rcs long.a $ln
[ "$($t -ar t long.a | tr '\n' ' ')" = "$ln " ] || { echo "WRONG: long names: $($t -ar t long.a)"; bad=1; }
yes "an archive with long names" all.c long.a; yes "all of it" all.c -Wl,-whole-archive long.a
printf '%s\n' $ln > names; printf 'opt.o "a b.o"\n@names2' > names1; echo put.o > names2; cp b.c 'a b.c'; $t -B"$b" -c 'a b.c' -o 'a b.o'
$t -ar rcs listed.a @names && cmp listed.a long.a || { echo "WRONG: an archive of files in a list"; bad=1; }
rm listed.a; $t -ar rcs listed.a @names1 only.o; [ "$($t -ar t listed.a | tr '\n' ' ')" = "opt.o a b.o put.o only.o " ] || { echo "WRONG: a list in a list: $($t -ar t listed.a)"; bad=1; }
echo -ar > names3; if $t -w @names3 @names > log 2>&1 || ! grep -q "cannot parse -ar here" log; then echo "WRONG: -ar behind another option: $(cat log)"; bad=1; fi
if $t -ar rcs listed.a @none > log 2>&1 || ! grep -q "'none' not found" log; then echo "WRONG: a list that isn't there: $(cat log)"; bad=1; fi
mkdir lx; (cd lx; $t -ar x ../long.a; for f in $ln; do cmp $f ../$f; done) || { echo "WRONG: long names, extracted"; bad=1; }
if ar --version > /dev/null 2>&1; then
    [ "$(ar t long.a | tr '\n' ' ')" = "$ln " ] || { echo "WRONG: long names, read by GNU ar"; bad=1; }
    ar rcs gnu.a $ln; [ "$($t -ar t gnu.a | tr '\n' ' ')" = "$ln " ] || { echo "WRONG: long names of GNU ar"; bad=1; }
fi
python3 - <<'P'
import struct
def ar(name, *members):
    with open(name, "wb") as f:
        f.write(b"!<arch>\n")
        for n, d in members: f.write(b"%-16s%-12d%-6d%-6d%-8o%-10d`\n" % (n, 0, 0, 0, 0o644, len(d)) + d + b"\n" * (len(d) & 1))
ar("m.a", (b"good.o/", b"x\n"), (b"../bad/", b"z\n"), (b"/tmp/x/", b"z\n"), (b"../", b"z\n"), (b"after.o/", b"y\n"))
ar("m2.a", (b"//", b"../bad/\n"), (b"/0", b"z\n")); ar("m3.a", (b"//", b"x/\n"), (b"/900", b"z\n")); ar("m4.a", (b"/0", b"z\n"))
P
mkdir in; cd in; if $t -ar x ../m.a > ../log 2>&1; then echo "WRONG: names outside are accepted"; bad=1; fi
for m in m2 m3 m4; do if $t -ar x ../$m.a > ../log 2>&1; then echo "WRONG: $m.a is accepted"; bad=1; fi; done
[ "$(ls | tr '\n' ' ')" = "after.o good.o " ] && [ ! -e ../bad ] || { echo "WRONG: extracted $(ls . ..)"; bad=1; }
cd ..; mkdir objects; cd objects; cp ../start.S .
# Object files whose tables don't hold together, by themselves and as a member of a library: small, over 4 KB and over 64 KB.
echo 'int f(void); int main_(void) { return f(); }' > u.c
for many in 1 2000 20000; do
    echo "int big[$many] = { 1 }; int f(void) { return big[0]; }" > o.c; $t -B"$b" -c o.c -o o.o; rm -f o.a; $t -ar rcs o.a o.o
    yes "a good object" u.c o.o; yes "a good member" u.c o.a
    python3 - <<'P'
import struct
for kind in ("o", "a"):
    good = open("o." + kind, "rb").read(); at = good.index(b"\x7fELF"); end = len(good) - at
    shoff, = struct.unpack_from("<I", good, at + 32); count, names = struct.unpack_from("<2H", good, at + 48)
    if kind == "a": end = int(good[at - 12:at - 2])
    head = lambda i, k: at + shoff + 40 * i + 4 * k
    kinds = [struct.unpack_from("<I", good, head(i, 1))[0] for i in range(count)]; symbols = kinds.index(2)
    first = [(head(0, 1), "I", 3), (head(0, 5), "I", 1 << 20)]          # the first header, which is no section, as strings
    for name, changes in (("first", first), ("names", first + [(at + 50, "H", 0)]), ("strings", first + [(head(symbols, 6), "I", 0)]),
                          ("size", [(head(symbols, 5), "I", end - end % 16 + 16)]), ("place", [(head(names, 4), "I", end)]),
                          ("count", [(at + 48, "H", 0xff00)])):
        b = bytearray(good)
        for where, form, value in changes: struct.pack_into("<" + form, b, where, value)
        open(f"bad-{name}.{kind}", "wb").write(b)
    if kind == "a":
        b = bytearray(good); b[at - 12:at - 2] = b"%-10d" % (end - 50); open("bad-short.a", "wb").write(b)
P
    for v in bad-*; do no "$many: $v" "invalid object file" u.c $v; done
done
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
