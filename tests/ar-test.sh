#!/bin/bash
# ar-test.sh <tcc> [option...]: `tcc -ar` beside GNU ar ($AR): the members of an archive after each command, their contents and the table
# of symbols. An archive that is there stays as it is when a command fails.
t=$(realpath "${1:?}"); shift; ar=${AR:-ar}; d=$(mktemp -d); cd "$d" || exit 1; bad=0
wrong() { echo "WRONG: $*"; bad=1; }
long=a_file_with_a_long_name; mkdir d e
for f in a b c "$long" d/a e/a "d/$long"; do
    echo "int in_$(echo "$f" | tr / _)(void) { return 1; } int ${f##*/}_too;" > "$f.c"; "$t" "$@" -c "$f.c" -o "$f.o" || exit 1
done
echo 'some text of odd length' > text
both() { "$t" -ar "$1" t.a "${@:2}" > log 2>&1 || wrong "$*: $(cat log)"; "$ar" "$1" g.a "${@:2}" 2> /dev/null; same "$*"; }
same() {
    cmp -s <("$ar" t t.a) <("$ar" t g.a) || wrong "$1: members: $("$ar" t t.a | xargs), not $("$ar" t g.a | xargs)"
    cmp -s <("$ar" p t.a) <("$ar" p g.a) || wrong "$1: contents"
    cmp -s <(table t.a) <(table g.a) || wrong "$1: symbols"
    [ "$("$t" -ar t t.a)" = "$("$ar" t t.a)" ] || wrong "$1: -ar t"
    [ "$(echo t.a?*)" = 't.a?*' ] || wrong "$1: left behind: $(echo t.a?*)"
}
table() { nm -s "$1" 2> /dev/null | sed -n '/^Archive index/,/^$/p' | sort; }
new() { rm -f t.a g.a; }

new; both rcs a.o b.o; both r b.o; both r c.o; both rcs a.o "$long.o"; both rc "d/$long.o" d/a.o; both r b.o c.o a.o; both rcs; both s
new; both rcs a.o d/a.o; both r e/a.o; both r e/a.o a.o; both q a.o b.o; both qs "$long.o"; both r a.o
new; both rcs; both r a.o
# made by the other, with a member that is no object, and its date and rights
new; "$ar" rcU t.a text a.o "$long.o"; cp t.a g.a; both r b.o; both r a.o
cmp -s <("$ar" tv t.a | grep text) <("$ar" tv g.a | grep text) || wrong 'a date'
# a link and the rights of the file stay
new; both rcs a.o; mkdir there; mv t.a there/; ln -s there/t.a t.a; chmod 640 there/t.a
"$t" -ar r t.a b.o; [ -L t.a ] && [ "$("$ar" t there/t.a | xargs)" = 'a.o b.o' ] && [ "$(stat -c %a there/t.a)" = 640 ] || wrong 'a link'
# files with names like those of its own
new; both rcs a.o; for n in t.a.tmp t.a.0.tmp t.a.1.tmp t.a.3.tmp t.a.new; do cp b.o $n; done
"$t" -ar r t.a t.a.0.tmp; [ "$("$ar" t t.a | xargs)" = 'a.o t.a.0.tmp' ] || wrong 'a file with a name like its own'
for n in t.a.tmp t.a.0.tmp t.a.1.tmp t.a.3.tmp t.a.new; do cmp b.o $n || wrong "$n isn't as it was"; done; rm t.a.*
ln -s nowhere t.a.0.tmp; ln -s nowhere t.a.1.tmp; "$t" -ar r t.a b.o; [ ! -L t.a ] && [ ! -e nowhere ] && [ -L t.a.1.tmp ] || wrong 'a link with a name like its own'; rm t.a.*
# a path of any length
p=$PWD; for i in 1 2 3; do p=$p/$(printf '%0120d' "$i"); mkdir "$p"; done
"$t" -ar rcs "$p/t.a" a.o && "$t" -ar r "$p/t.a" b.o && [ "$("$ar" t "$p/t.a" | xargs)" = 'a.o b.o' ] || wrong 'a long path'

fails() {       # <file> <arguments>: an error, the file as it was, nothing beside it
    local f=$1; shift; cp "$f" before; ls > names
    "$t" -ar "$@" > log 2>&1; case $? in 1 | 2) ;; *) wrong "no error, or a crash: $*" ;; esac
    [ -s log ] || wrong "no message: $*"
    cmp -s "$f" before || wrong "$f isn't as it was: $*"
    cmp -s names <(ls) || wrong "left behind: $*"
}
touch names before log empty; new; "$t" -ar rcs t.a a.o b.o
fails t.a rcs t.a a.o missing.o
fails t.a r t.a text
# the table of sections at an odd address
at=$(od -An -tu4 -j32 -N4 a.o | tr -d ' '); { head -c "$at" a.o; printf 'x'; tail -c +$((at + 1)) a.o; } > odd.o
printf "\\x$(printf %02x $(((at + 1) & 255)))\\x$(printf %02x $(((at + 1) >> 8)))" | dd of=odd.o bs=1 seek=32 conv=notrunc 2> /dev/null
fails t.a r t.a odd.o
fails a.o rcs a.o b.o
fails a.c rc a.c
fails empty r empty a.o
for op in d m p; do fails t.a $op t.a a.o; done
for n in 9 70 200 $(($(stat -c %s t.a) - $(stat -c %s b.o) - 40)); do head -c "$n" t.a > cut.a; [ "$n" = 9 ] || fails cut.a r cut.a c.o; done
for i in $(seq 200); do echo "char big_$i[400] = { 1 };"; done > big.c; "$t" "$@" -c big.c -o big.o; rm -f cut.a
# at the last of these sizes only the archive itself doesn't fit, not what is written before it
cp t.a u.a; "$t" -ar r u.a big.o; last=$(($(stat -c %s u.a) / 1024)); rm u.a
for blocks in 0 1 2 16 40 80 $last; do
    (trap '' XFSZ; ulimit -f "$blocks"; "$t" -ar r t.a big.o) > /dev/null 2>&1; case $? in 1 | 2) ;; *) wrong "no error at $blocks blocks" ;; esac
    [ "$("$ar" t t.a | xargs)" = 'a.o b.o' ] && [ "$(echo t.a?*)" = 't.a?*' ] || wrong "a full disk at $blocks blocks"
done
truncate -s 200M huge.o; dd if=big.o of=huge.o conv=notrunc 2> /dev/null
(ulimit -v 100000; "$t" -ar r t.a huge.o) > log 2>&1; [ $? = 1 ] && grep -q 'memory full' log && [ "$("$ar" t t.a | xargs)" = 'a.o b.o' ] && [ "$(echo t.a?*)" = 't.a?*' ] || wrong "no memory: $(cat log)"
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
