#!/usr/bin/env python3
"""thumb-enc-llvm.py <directory of thumb-enc-test.sh's files>: the same encodings by LLVM's assembler, which shares no code with
the GNU one. A line that LLVM doesn't take is tried without ".w" (it lacks some of these names); what it then refuses is counted."""
import collections, re, subprocess, sys
d = sys.argv[1]
lines = open(d + "/code.s").read().split("\n"); ours = open(d + "/code.bin", "rb").read()
at, where = 0, {}
for i, l in enumerate(lines):
    if i >= 5 and l:
        n = 4 if ours[at + 1] >= 0xe8 else 2
        where[i] = ours[at:at + n]; at += n
lines[:5] = [l if l.startswith((".syntax", ".thumb", ".text")) else "" for l in lines[:5]]
refused = {}
for turn in range(4):
    open(d + "/llvm.s", "w").write("\n".join(lines))
    p = subprocess.run(["llvm-mc", "--triple=thumbv8m.main-none-eabi", "--mattr=+dsp,+fp-armv8d16sp,+hwdiv", "-filetype=obj", "-o", d + "/llvm.o", d + "/llvm.s"], capture_output=True, text=True)
    errors = sorted({int(m) - 1 for m in re.findall(r"^[^\n]*llvm\.s:(\d+):\d+: error", p.stderr, re.M)})
    if not errors: break
    for i in errors:
        if ".w" in lines[i] and turn == 0: lines[i] = lines[i].replace(".w", "", 1)
        else: refused[i] = lines[i]; lines[i] = ".space %d" % len(where[i])
else: sys.exit("LLVM still refuses lines: " + p.stderr[:500])
subprocess.run(["llvm-objcopy", "-O", "binary", "-j", ".text", d + "/llvm.o", d + "/llvm.bin"], check=True)
theirs = open(d + "/llvm.bin", "rb").read(); at = wrong = 0
for i, b in where.items():
    if i not in refused and theirs[at:at + len(b)] != b:
        wrong += 1
        if wrong <= 20: print(lines[i], "ours", b.hex(), "LLVM", theirs[at:at + 4].hex())
        if len(theirs) != len(ours): break
    at += len(b)
print(f"{len(where)} instructions, {len(refused)} refused by LLVM, {wrong} different")
for name, n in collections.Counter(l.split()[0] for l in refused.values()).most_common(12): print("   refused:", name, n, "such as", next(l for l in refused.values() if l.split()[0] == name))
