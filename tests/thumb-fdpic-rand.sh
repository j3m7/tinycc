#!/bin/bash
# thumb-fdpic-rand.sh <kit> <first seed> <last seed> <jobs> <new directory>: the programs of thumb-fdpic-test.py by the PC's compiler and by the kit's, in
# the emulator. Each with another limit for small variables. What differs stays in the directory; log: log. The kit is as for
# thumb-self-test.sh (PYTHON as there), of either form. LIBRARY=1: b.c is a library; the kit then has runlibs.py, which loads several modules.
k=$(realpath "$1") g=$(realpath "$(dirname "$0")")/thumb-fdpic-test.py; export k g PY=${PYTHON:-python3} LIBRARY=${LIBRARY:-}; mkdir "$5" && cd "$5" || exit 1; ulimit -c 0 -f 200000
one() {
    run=runelf.py; [ -z "$LIBRARY" ] || run=runlibs.py
    s=$1; mkdir "$s" && cd "$s" || exit 0; limit=1024; [ -e "$k/thumb-tcc.bin" ] && case $((s % 4)) in 1) limit=0;; 2) limit=4;; 3) limit=1020;; esac
    m=; [ -e "$k/thumb-tcc.bin" ] && m=-msmall-data-limit=$limit
    python3 "$g" "$s" . ${LIBRARY:+lib} > gen.log 2>&1 || { cd ..; rm -r "./$s"; echo "$s skipped"; exit 0; }
    gcc -m32 -w -std=gnu11 -fwrapv -funsigned-char -ffp-contract=off -fno-strict-aliasing -msse2 -mfpmath=sse -O0 -DPAD=4 a.c b.c c.c -o pc 2> gcc.log || { echo "$s gcc refuses"; exit 0; }
    timeout 60 ./pc > want || { cd ..; rm -r "./$s"; echo "$s skipped"; exit 0; }
    o=(-B"$k" -nostdlib -nostdinc -I"$k/headers" -I"$k/include" -w $m)
    # a small variable in a section behind large ones can be refused; never without a limit
    build || { grep -q msmall-data-limit cc.log && o+=(-msmall-data-limit=0) && build; } || { echo "$s REFUSED"; exit 0; }
    LIBS=. MEM=8388608 timeout 300 "$PY" "$k/$run" "$PWD" p.elf > have 2> run.log
    if cmp -s want have; then cd ..; rm -r "./$s"; echo "$s same"; else echo "$s DIFFERS"; fi
}
# in three of four programs the constants end where the data begins: a second time, with as many bytes more as were missing
build() {
    { "$k/tcc" "${o[@]}" -c a.c -o a.o && "$k/tcc" "${o[@]}" -c b.c -o b.o && ends 4; } > cc.log 2>&1 || return
    [ $((s / 4 % 4)) = 0 ] || ends $((4 + (32 - $(edge) % 32) % 32)) >> cc.log 2>&1 || return
    [ $((s / 4 % 4)) = 0 ] || [ $(($(edge) % 32)) = 0 ] || echo "$s apart"
}
ends() {
    b=b.o; [ -z "$LIBRARY" ] || { b=b.so; "$k/tcc" "${o[@]}" -shared -Wl,-soname=b.so -Wl,--version-script=../names "$k/lib/libnote.o" b.o "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o b.so || return; }
    "$k/tcc" "${o[@]}" -DPAD=$1 -c c.c -o c.o && "$k/tcc" "${o[@]}" -stack-size=131072 "$k/lib/sos.o" "$k/lib/note.o" a.o $b \
        "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" c.o -o p.elf
}
edge() { readelf -lW p.elf 2> /dev/null | awk '$1 == "LOAD" { print $3, $6; exit }' | { read -r a b; echo $((a + b)); }; }
echo "{ global: v*; f*; run*; sum; depth; mix; which; say; local: *; };" > names
export -f one build ends edge
seq "$2" "$3" | nice -n 15 xargs -P "$4" -I{} bash -c 'one {}' >> log
cut -d' ' -f2- log | sort | uniq -c
! grep -qE 'DIFFERS|REFUSED|gcc refuses' log
