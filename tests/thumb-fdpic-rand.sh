#!/bin/bash
# thumb-fdpic-rand.sh <kit> <first seed> <last seed> <jobs> <new directory>: the programs of thumb-fdpic-test.py by the PC's compiler and by the kit's, in
# the emulator. Each with another limit for small variables. What differs stays in the directory; log: log. The kit is as for
# thumb-self-test.sh (PYTHON as there), of either form.
k=$(realpath "$1") g=$(realpath "$(dirname "$0")")/thumb-fdpic-test.py; export k g PY=${PYTHON:-python3}; mkdir "$5" && cd "$5" || exit 1; ulimit -c 0 -f 200000
one() {
    s=$1; mkdir "$s" && cd "$s" || exit 0; limit=1024; [ -e "$k/thumb-tcc.bin" ] && case $((s % 4)) in 1) limit=0;; 2) limit=4;; 3) limit=1020;; esac
    m=; [ -e "$k/thumb-tcc.bin" ] && m=-msmall-data-limit=$limit
    python3 "$g" "$s" . > gen.log 2>&1 || { cd ..; rm -r "./$s"; echo "$s skipped"; exit 0; }
    gcc -m32 -w -std=gnu11 -fwrapv -funsigned-char -ffp-contract=off -fno-strict-aliasing -msse2 -mfpmath=sse -O0 a.c b.c -o pc 2> gcc.log || { echo "$s gcc refuses"; exit 0; }
    timeout 60 ./pc > want || { cd ..; rm -r "./$s"; echo "$s skipped"; exit 0; }
    o=(-B"$k" -nostdlib -nostdinc -I"$k/headers" -I"$k/include" -w $m)
    # a small variable in a section behind large ones can be refused; never without a limit
    build || { grep -q msmall-data-limit cc.log && o+=(-msmall-data-limit=0) && build; } || { echo "$s REFUSED"; exit 0; }
    MEM=8388608 timeout 300 "$PY" "$k/runelf.py" "$PWD" p.elf > have 2> run.log
    if cmp -s want have; then cd ..; rm -r "./$s"; echo "$s same"; else echo "$s DIFFERS"; fi
}
build() {
    { "$k/tcc" "${o[@]}" -c a.c -o a.o && "$k/tcc" "${o[@]}" -c b.c -o b.o && "$k/tcc" "${o[@]}" -stack-size=131072 "$k/lib/sos.o" "$k/lib/note.o" a.o b.o \
        "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o p.elf; } > cc.log 2>&1
}
export -f one build
seq "$2" "$3" | nice -n 15 xargs -P "$4" -I{} bash -c 'one {}' >> log
cut -d' ' -f2- log | sort | uniq -c
! grep -qE 'DIFFERS|REFUSED|gcc refuses' log
