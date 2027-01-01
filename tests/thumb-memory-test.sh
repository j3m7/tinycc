#!/bin/sh
# thumb-memory-test.sh <kit> [<fillings>]: what the compiler makes doesn't depend on what was in the memory it got. The compiler is built
# here so that new memory is filled: with zeros, then with words as an earlier file leaves them, small numbers and letters, another mix
# each time. The objects have to be the same, and as many files refused. With clang, also under its sanitizer for memory. The kit is as
# for thumb-leaf-test.py, in either form. CONFIG: more options for building the compiler.
set -eu
k=$(realpath "$1"); n=${2:-12}; s=$(realpath "$(dirname "$0")/.."); d=$(mktemp -d); cd "$d"
mkdir src; cp "$s"/*.[ch] "$s"/*.def src/
sed -i 's/ptr1 = realloc(ptr, size);/ptr1 = fill_realloc(ptr, size);/' src/libtcc.c
[ "$(grep -c fill_realloc src/libtcc.c)" = 1 ] || { echo "WRONG: the compiler's allocator isn't where it was"; exit 1; }
cat > fill.h <<'C'
#include <stdlib.h>
#include <malloc.h>
static void *fill_realloc(void *p, size_t n)
{
    static unsigned seed, known;
    size_t i = p ? malloc_usable_size(p) : 0;
    unsigned *w = realloc(p, n);
    if (!known) { char *e = getenv("FILL"); known = 1, seed = e ? atoi(e) : 0; }
    for (i /= 4; w && i < malloc_usable_size(w) / 4; i++) {
        unsigned r = (seed * 0x9e3779b9u) ^ (unsigned)i * 0x85ebca6bu; r ^= r >> 15; r *= 0xc2b2ae35u; r ^= r >> 13;
        w[i] = !seed ? 0 : r & 1 ? (r >> 8) % 12 + 1 : ((r >> 3 & 0x1f1f1f1f) | 0x60606060);
    }
    return w;
}
C
def="-w -DTCC_TARGET_ARM -DTCC_ARM_VFP -DTCC_ARM_EABI -DTCC_TARGET_THUMB ${CONFIG:-}"
export FILL=0
gcc -O1 $def -include ./fill.h -Isrc src/tcc.c -o filled -lm
if [ "${SANITIZE-1}" ] && clang --version > /dev/null 2>&1; then
    clang -O1 -g $def -fsanitize=memory -fsanitize-memory-track-origins=1 "-I$s" "$s/tcc.c" -o sane -lm
else echo "(no clang: only the fillings look for memory that nobody has set)"; fi
cat > one.sh <<'E1'
# one.sh <kit> <fillings> <form> <source>
inc="-B$1 -nostdinc -I$1/headers -I$1/include"; o=$(mktemp -d); export FILL=0; r=0
timeout 60 ./filled $inc $3 -w -c "$4" -o $o/want.o > $o/said 2>&1 || r=$?
echo "$r" >> status; i=0
while [ $i -lt $2 ]; do
    i=$((i + 1)); FILL=$i; q=0; rm -f $o/have.o; timeout 60 ./filled $inc $3 -w -c "$4" -o $o/have.o > $o/said 2>&1 || q=$?
    if [ $q != $r ] || { [ $r = 0 ] && ! cmp -s $o/want.o $o/have.o; }; then echo "WRONG: $(basename "$4") $3, filling $i, exit $q: $(head -c 200 $o/said)"; break; fi
done
if [ -e sane ]; then
    ./sane $inc $3 -w -c "$4" -o $o/have.o > $o/said 2>&1 || true
    if grep -q MemorySanitizer $o/said; then echo "WRONG: $(basename "$4") $3: $(grep -m 3 'WARNING\|#0\|#1' $o/said | tr '\n' ' ' | cut -c1-300)"; fi
fi
rm -r $o
E1
for form in -mfdpic -mno-fdpic; do for c in "$s"/tests/tests2/*.c "$s"/tests/thumb-*.c; do echo "$form $c"; done; done > list
xargs -P "$(nproc)" -L 1 sh one.sh "$k" "$n" < list > log 2>&1 || true
# the largest program there is here, the compiler itself: compiled, and linked with the library of the kit
self='-DONE_SOURCE=1 -DCONFIG_TCC_STATIC -DCONFIG_TCC_SEMLOCK=0 -DCONFIG_TCC_BACKTRACE=0 -DCONFIG_TCC_BCHECK=0 -DCONFIG_TCCDIR="/b"'
link() { "$1" "-B$k" -nostdlib -nostdinc "-I$k/headers" "-I$k/include" $2 $def $self "-I$s" -stack-size=262144 "$k/lib/sos.o" "$k/lib/note.o" "$s/tcc.c" "$k/lib/libc.a" "$k/lib/thumb-libtcc1.a" -o "$3"; }
form=-mfdpic; link ./filled $form want > said 2>&1 || { form=-mno-fdpic; link ./filled $form want > said 2>&1; } || echo "WRONG: the compiler doesn't make itself: $(head -c 300 said)" >> log
i=0; while [ $i -lt "$n" ]; do i=$((i + 1)); FILL=$i link ./filled $form have > said 2>&1 && cmp -s want have || echo "WRONG: the compiler made by itself, filling $i: $(head -c 200 said)" >> log; done
if [ -e sane ]; then link ./sane $form have > said 2>&1 && cmp -s want have || echo "WRONG: the compiler made by itself, sanitizer: $(grep -m 3 'WARNING\|#0\|#1' said | tr '\n' ' ' | cut -c1-300)" >> log; fi
cat log; good=$(grep -c '^0$' status); [ "$good" -ge 200 ] || { echo "WRONG: only $good files were compiled" | tee -a log; }
bad=0; ! grep -q WRONG log || bad=1
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
