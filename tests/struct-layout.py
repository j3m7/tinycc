#!/usr/bin/env python3
"""struct-layout.py <tcc> [structures [seed]]
struct-layout.py --program [structures [seed]] > file.c

Random structures with bit-fields: are they laid out as GCC does it?

Every field in turn is set to all ones in initialised data; the data that tcc and arm-none-eabi-gcc write for the
same source must have the same bytes. Sizes and alignments are in the data too.

The program does the same at run time: it writes every field, compares the bytes with those of initialised data, and
reads the field back. It prints what is wrong and ends with 0 if nothing is."""
import os, random, subprocess, sys, tempfile

# tcc refuses packed fields of 64 bits
TYPES = {'char': 8, 'signed char': 8, 'unsigned char': 8, 'short': 16, 'unsigned short': 16, 'int': 32,
         'unsigned': 32, 'long': 32, 'long long': 63, 'unsigned long long': 63, '_Bool': 1}
NAMES = ('typedef long long __attribute__((aligned(4))) ll4;\ntypedef long long __attribute__((aligned(16))) ll16;\n'
         'typedef int __attribute__((aligned(2))) int2;\ntypedef short __attribute__((aligned(8))) s8;\n'
         '#define A __attribute__((aligned(16)))\n')
OTHER = ['char', 'short', 'int', 'long long', 'double', 'float', 'char *', 'struct { char a, b, c; }',
         'struct { long long a; }', 'll4', 'll16', 'int2', 's8', 'struct { short a : 3; }', 'union { char a; short b; }']


def structure(rnd, n):
    kind = 'union' if rnd.random() < .12 else 'struct'
    fields, names, used = [], [], False
    for i in range(rnd.randint(1, 8)):
        attr = ''
        if rnd.random() < .06:
            attr = ' __attribute__((packed))'
        elif rnd.random() < .05:
            attr = f' __attribute__((aligned({rnd.choice([1, 2, 4, 8])})))'
        if rnd.random() < .7:
            t = rnd.choice(list(TYPES))
            w = rnd.randint(1, TYPES[t]) if rnd.random() < .8 else TYPES[t]
            if rnd.random() < .15:
                fields.append(f'{t} : {0 if rnd.random() < .5 else w}')
                continue
            fields.append(f'{t} f{i} : {w}{attr}')
            names.append((f'f{i}', '-1' if t != '_Bool' else '1'))
        else:
            t = rnd.choice(OTHER)
            if t[-1].isdigit() and 'aligned' in attr:   # a limit of tcc: a member has one alignment
                attr = ''
            fields.append(f'{t} f{i}{attr}')
            names.append((f'f{i}', '{-1}' if '{' in t else '(char *)-1' if '*' in t else '-1'))
        used = True
    if not used:
        fields.append('char z')
        names.append(('z', '-1'))
    attr = ''
    if rnd.random() < .12:
        attr = '__attribute__((packed)) '
    elif rnd.random() < .06:
        attr = f'__attribute__((aligned({rnd.choice([2, 4, 8])}))) '
    pack = rnd.choice([1, 2, 4]) if rnd.random() < .08 else 0
    out = [f'#pragma pack({pack})'] if pack else []
    out.append(f'{kind} {attr}s{n} {{ ' + ' '.join(f + ';' for f in fields) + ' };')
    if pack:
        out.append('#pragma pack()')
    out.append(f'int i{n}[] A = {{ {n}, sizeof({kind} s{n}), _Alignof({kind} s{n}) }};')
    out += [f'{kind} s{n} v{n}_{name} A = {{ .{name} = {value} }};' for name, value in names]
    out.append(f'struct {{ char c; {kind} s{n} s; }} w{n} A = {{ 1, {{ .{names[0][0]} = {names[0][1]} }} }};')
    text = '\n'.join(out) + '\n'
    # bytes that belong to nothing are zero in both: everything is set by memset first
    checks = ''.join(f'    CHECK({kind} s{n}, v{n}_{name}, {name})\n' for name, value in names if '{' not in value)
    return text, checks


def program(count, seed):
    rnd = random.Random(seed)
    parts = [structure(rnd, n) for n in range(count)]
    print('#include <stdio.h>\n#include <string.h>\n' + NAMES + 'static int bad;')
    print('#define CHECK(type, init, f) { type x, *p = &x; memset(p, 0, sizeof x); x.f = init.f; \\\n'
          '    if (memcmp(p, &init, sizeof x) || x.f != init.f || p->f != x.f) bad++, printf("%s.%s\\n", #init, #f); \\\n'
          '    memset(p, 255, sizeof x); p->f = 0; if (x.f) bad++, printf("%s.%s: 0\\n", #init, #f); }')
    for text, _ in parts:
        print(text, end='')
    for i in range(0, count, 50):
        print(f'static void test{i}(void)\n{{')
        for _, checks in parts[i:i + 50]:
            print(checks, end='')
        print('}')
    print('int main(void)\n{')
    for i in range(0, count, 50):
        print(f'    test{i}();')
    print('    printf("%d wrong\\n", bad);\n    return bad != 0;\n}')


def data(cmd, src, d, name):
    obj = os.path.join(d, name)
    subprocess.run([*cmd, '-c', src, '-o', obj + '.o'], check=True)
    subprocess.run(['arm-none-eabi-objcopy', '-O', 'binary', '-j', '.data', obj + '.o', obj], check=True)
    with open(obj, 'rb') as f:
        return f.read()


def main():
    if sys.argv[1] == '--program':
        return program(int((sys.argv[2:] or [500])[0]), int((sys.argv[3:] or [1])[0]))
    tcc, count, seed = sys.argv[1], int((sys.argv[2:] or [2000])[0]), int((sys.argv[3:] or [1])[0])
    rnd, wrong = random.Random(seed), 0
    gcc = ['arm-none-eabi-gcc', '-w', '-Wno-packed-bitfield-compat', '-O0', '-mcpu=cortex-m33', '-fno-toplevel-reorder', '-funsigned-char',
           '-fno-section-anchors', '-fno-zero-initialized-in-bss', '-fno-common']
    # OTHER=clang: the same rules by a compiler that shares no code with GCC
    other = gcc if os.environ.get('OTHER') != 'clang' else ['clang', '--target=armv8m.main-none-eabi', '-w', '-O0',
             '-mcpu=cortex-m33', '-funsigned-char', '-fno-zero-initialized-in-bss', '-fno-common']
    with tempfile.TemporaryDirectory(dir=os.environ.get('OUT', '.')) as d:
        def same(texts):
            src = os.path.join(d, 't.c')
            with open(src, 'w') as f:
                f.write(NAMES)
                f.writelines(texts)
            return data([tcc, '-w'], src, d, 'tcc') == data(other, src, d, 'other')
        for start in range(0, count, 100):
            texts = [structure(rnd, n)[0] for n in range(start, min(start + 100, count))]
            if same(texts):
                continue
            for text in texts:
                if wrong < 40 and not same([text]):
                    wrong += 1
                    if wrong <= 8:
                        print(text)
    print(f'struct-layout: {count} structures, {wrong} wrong')
    sys.exit(wrong != 0)


main()
