#!/bin/sh
# thumb-asm-test.sh [thumb-tcc [directory for the files]]
# Compares the assembler for Thumb-2 with the GNU assembler, and looks whether
# it refuses what it has to. Needs arm-none-eabi-binutils.
here=$(cd "$(dirname "$0")" && pwd)
tcc=${1:-$here/../thumb-tcc}
out=${2:-.}
as=${AS:-arm-none-eabi-as}
objcopy=${OBJCOPY:-arm-none-eabi-objcopy}
bad=0

"$tcc" -c "$here/thumb-asm-test.s" -o "$out/tcc.o" || exit 1
"$as" -mthumb -o "$out/as.o" "$here/thumb-asm-test.s" || exit 1
for t in tcc as; do
    "$objcopy" -O binary -j .text "$out/$t.o" "$out/$t.bin" || exit 1
done
if ! cmp "$out/tcc.bin" "$out/as.bin"; then
    for t in tcc as; do
        "${OBJDUMP:-arm-none-eabi-objdump}" -d -z -M force-thumb "$out/$t.o" | sed 1,3d > "$out/$t.dis"
    done
    diff "$out/as.dis" "$out/tcc.dis"
    bad=1
fi

# marks for code and data
printf '.text\n nop\n.word 5\n b x\n beq x\nx: nop\n.data\n.word 1\n' > "$out/map.s"
echo 'int f(int a) { while (a) if (a & 1) a--; else a -= 2; return a; }' > "$out/map2.c"
"$tcc" -c "$out/map.s" -o "$out/map.o" && "$tcc" -c "$out/map2.c" -o "$out/map2.o" || bad=1
echo "extern int w __attribute__((weak)); int f(void) { return w; }" > "$out/map3.c"; "$tcc" -mno-fdpic -c "$out/map3.c" -o "$out/map3.o"
for f in "map.o t d t" "map2.o t" "map3.o t d t"; do
    set -- $f
    have=$("${READELF:-arm-none-eabi-readelf}" -sW "$out/$1" | sed -n 's/.* \$\([td]\)$/\1/p' | tr '\n' ' ')
    [ "$have" = "$(shift; echo "$*") " ] || { echo "marks in $1: $have"; bad=1; }
done

# the distance to a function has the Thumb bit, from its own section and from another (AAELF32, R_ARM_REL32: ((S + A) | T) - P)
printf '.text\n nop\n.type fn, %%function\nfn: bx lr\n.align 2\n.word fn - .\nl: nop\n nop\n.word l - .\n.word fn - l\n.data\n.word fn - .\n' > "$out/rel.s"
"$tcc" -c "$out/rel.s" -o "$out/rel.o"
have=$("${READELF:-arm-none-eabi-readelf}" -rW "$out/rel.o" | grep -c 'R_ARM_REL32.*fn')
[ "$have" = 3 ] || { echo "a distance to a function: $have of 3 left to the linker"; bad=1; }

# another name for a function is a function
printf '.text\n nop\n.type fn, %%function\nfn: bx lr\n.global a1\n.set a1, fn\na2 = fn\n.set n, 5\n' > "$out/set.s"
echo 'int f1(void) { return 1; } __asm__(".global s1\n.set s1, f1"); int s1(void); int (*p)(void) = s1;' > "$out/set2.c"
"$tcc" -c "$out/set.s" -o "$out/set.o" && "$tcc" -c "$out/set2.c" -o "$out/set2.o"
have=$(for f in set set2; do "${READELF:-arm-none-eabi-readelf}" -sW "$out/$f.o"; done | awk '$NF ~ /^(a1|a2|n|s1)$/ { printf "%s %s %s, ", $NF, substr($2, 8) % 2, $4 }')
case $have in *"a1 1 FUNC"*) ;; *) echo "a1: $have"; bad=1 ;; esac
case $have in *"a2 1 FUNC"*) ;; *) echo "a2: $have"; bad=1 ;; esac
case $have in *"n 1 NOTYPE"*) ;; *) echo "n: $have"; bad=1 ;; esac
case $have in *"s1 1 FUNC"*) ;; *) echo "s1: $have"; bad=1 ;; esac

while IFS='|' read -r message text; do
    printf '\t.text\n\t%s\n' "$text" > "$out/bad.s"
    if said=$("$tcc" -c "$out/bad.s" -o "$out/bad.o" 2>&1); then
        echo "taken: $text"
        bad=1
    else
        case $said in
        *"bad.s:2: error: "*"$message"*) ;;
        *) echo "wrong message for '$text': $said"; bad=1 ;;
        esac
    fi
done < "$here/thumb-asm-bad.s"

[ $bad = 0 ] && echo "thumb-asm: right"
exit $bad
