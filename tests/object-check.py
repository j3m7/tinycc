#!/usr/bin/env python3
"""object-check.py <tcc> <object or archive> [n [seed]]: damaged object files and archives. Changes a few bytes, mostly in the
tables, and links. The compiler (best one built with -fsanitize=address) has to say an error or to make a file, not to crash.
Prints and keeps (damaged-<i>.o) what doesn't. If there is a file <object>.with, the damaged one is linked behind it too: for
sections that both have."""
import random, struct, subprocess, sys, os, tempfile
tcc, path = sys.argv[1:3]
n, seed = int(sys.argv[3]) if len(sys.argv) > 3 else 500, int(sys.argv[4]) if len(sys.argv) > 4 else 1
good = open(path, "rb").read(); bad = 0; said = 0
places = [0]
if good[:4] == b"\x7fELF":
    elfs = [0]
else:
    elfs = []; at = 8
    while at + 60 <= len(good):
        places += [at + 48, at + 60]
        if good[at + 60:at + 64] == b"\x7fELF": elfs.append(at + 60)
        at += 60 + (int(good[at + 48:at + 58]) + 1 & ~1)
fields = []            # offsets of the words and halves in all tables
for e in elfs:
    shoff, = struct.unpack_from("<I", good, e + 32); shnum, = struct.unpack_from("<H", good, e + 48)
    fields += [(e + o, 4) for o in range(24, 40, 4)] + [(e + o, 2) for o in range(40, 52, 2)]
    for i in range(shnum):
        s = e + shoff + 40 * i; fields += [(s + 4 * k, 4) for k in range(10)]
        kind, _, _, off, size = struct.unpack_from("<5I", good, s + 4)
        if kind == 2: fields += [(e + off + o + k, w) for o in range(0, size, 16) for k, w in ((0, 4), (4, 4), (8, 4), (12, 1), (14, 2))]
        if kind == 0x70000003: fields += [(e + off + o, 1) for o in range(min(size, 200))] * 4    # attributes
        if kind == 9: fields += [(e + off + o, 4) for o in range(0, size, 4)]
small = [0, 1, 2, 3, 4, 7, 8, 0xff, 0x7fff, 0x8000, 0xfeff, 0xff00, 0xfff1, 0xfff2, 0xffff, 0x7fffffff, 0x80000000, 0xfffffff0, 0xffffffff]
with tempfile.TemporaryDirectory() as d:
    for i in range(n):
        r = random.Random(seed * 1000003 + i); b = bytearray(good)
        for _ in range(r.choice((1, 1, 1, 2, 4))):
            what = r.randrange(10)
            if what < 8:
                at, w = r.choice(fields); old = int.from_bytes(b[at:at + w], "little")
                v = r.choice(small + [old + 1, old - 1, old + 4, old * 2, r.getrandbits(32), len(good), len(good) - 1])
                b[at:at + w] = (v & (1 << 8 * w) - 1).to_bytes(w, "little")
            elif what == 8: b[r.choice(places) + r.randrange(60)] = r.choice(b"0179-/ \0\xff")
            else: del b[r.randrange(1, len(b)):]
            if len(b) != len(good): break
        f = f"{d}/x{os.path.splitext(path)[1]}"; open(f, "wb").write(b)
        both = [[tcc, "-nostdlib", "-o", d + "/out", path + ".with", f]] if os.path.exists(path + ".with") else []
        for args in (*both, [tcc, "-nostdlib", "-o", d + "/out", f], [tcc, "-ar", "rcs", d + "/l.a", f]) if path.endswith(".o") else ([tcc, "-nostdlib", "-o", d + "/out", path + ".main.o", f],):
            try: p = subprocess.run(args, capture_output=True, timeout=20, text=True, errors="replace", env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0:allocator_may_return_null=1"})
            except subprocess.TimeoutExpired: p = None
            if p is None or p.returncode not in (0, 1, 2, -25) or "Sanitizer" in p.stderr or "runtime error" in p.stderr:
                bad += 1; keep = f"damaged-{seed}-{i}{os.path.splitext(path)[1]}"; open(keep, "wb").write(b)
                w = [l for l in (p.stderr if p else "endless").split("\n") if "ERROR" in l or "runtime error" in l or " in " in l][:4]
                print(keep, args[1], " | ".join(x.strip()[:110] for x in w)[:330] or (p.returncode if p else "endless"))
            else: said += p.returncode > 0
print(f"{n} damaged files: {bad} wrong, {said} refused")
