#!/bin/sh
# thumb-self-test.sh <kit> <build directory with config.h and tccdefs_.h> <new directory>: the compiler builds itself for SOS; that
# copy, in the emulated Cortex-M33, builds the same source again; objects and programs must be equal, byte for byte. The kit has
# tcc, lib/, include/, headers/ and runelf.py, which needs the package unicorn (PYTHON, PYTHONPATH). FLAGS=-mfdpic or -mno-fdpic with
# a kit of that form, if it isn't the default (CONFIG_TCC_FDPIC).
set -eu
k=$(realpath "$1"); b=$(realpath "$2"); s=$(cd "$(dirname "$0")/.." && pwd); mkdir "$3"; cd "$3"
export MEM=8388608; run="${PYTHON:-python3} $k/runelf.py root"
mkdir -p root/b root/src root/lib; cp -r "$k/include" "$k/headers" root/b/; cp "$s"/*.[ch] "$s"/*.def "$b/config.h" "$b/tccdefs_.h" root/src/; cp "$k"/lib/* root/lib/
g="${FLAGS:-} -nostdlib -nostdinc -w"; l="${FLAGS:-} -nostdlib -stack-size=262144 lib/sos.o lib/note.o"; a="lib/libc.a lib/thumb-libtcc1.a"
d='-DONE_SOURCE=1 -DTCC_TARGET_ARM -DTCC_ARM_VFP -DTCC_ARM_EABI -DTCC_TARGET_THUMB -DCONFIG_TCC_STATIC -DCONFIG_TCC_SEMLOCK=0 -DCONFIG_TCC_BACKTRACE=0 -DCONFIG_TCC_BCHECK=0 -DCONFIG_TCCDIR="/b" -Isrc -c src/tcc.c'
(cd root; "$k/tcc" -B"$k" $g -I"$k/headers" -I"$k/include" $d -o 1.o; "$k/tcc" -B"$k" $l 1.o $a -o ../1.elf)
$run 1.elf -B/b $g -I/b/headers -I/b/include $d -o 2.o
$run 1.elf -B/b $l 2.o $a -o 2.elf
cmp root/1.o root/2.o; cmp 1.elf root/2.elf; echo "right: the same $(wc -c < 1.elf) bytes"
