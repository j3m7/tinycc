#!/usr/bin/env python3
"""thumb-vars-rand.py <kit> <first seed> <last seed> <jobs> [<new directory for what differs>]: the programs of thumb-vars-test.py
by the kit's compiler, with and without -fno-register-locals, in the emulator, beside gcc -m32. Where gcc differs from us clang is
asked too: only what both say against us counts as wrong, the rest is listed. The kit is as for thumb-self-test.sh, of either form;
this Python needs the package unicorn. STRICT=1: in the emulator of thumb-strict.py, slower."""
import importlib.util, os, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.realpath(__file__))
spec = importlib.util.spec_from_file_location("gen", HERE + "/thumb-vars-test.py"); gen = importlib.util.module_from_spec(spec); spec.loader.exec_module(gen)
K, OUT = os.path.realpath(sys.argv[1]), sys.argv[5] if len(sys.argv) > 5 else None
PC = ["-w", "-std=gnu11", "-O0", "-fwrapv", "-funsigned-char", "-m32", "-msse2", "-mfpmath=sse"]

def run(cmd):
    try: p = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    except subprocess.TimeoutExpired: return 1, "timeout"
    return p.returncode, (p.stdout + p.stderr[:300]).strip()

def one(seed):
    with tempfile.TemporaryDirectory() as d:
        text = gen.program(seed); open(d + "/p.c", "w").write(text)
        def pc(cc):
            return run([d + "/" + cc]) if not run([cc, *PC, d + "/p.c", "-o", d + "/" + cc])[0] else None
        def ours(*o):
            r = run([K + "/tcc", "-B" + K, "-nostdlib", "-nostdinc", f"-I{K}/headers", f"-I{K}/include", "-w", *o, "-stack-size=65536",
                     K + "/lib/sos.o", K + "/lib/note.o", d + "/p.c", K + "/lib/libc.a", K + "/lib/thumb-libtcc1.a", "-o", d + "/x"])
            emulator = [HERE + "/thumb-strict.py", K] if os.environ.get("STRICT") else [K + "/runelf.py"]
            return r if r[0] else run([sys.executable, *emulator, d, d + "/x"])
        a, b = ours(), ours("-fno-register-locals"); why = None
        if a != b or a[0]: why = f"WRONG: {a} and without registers {b}"
        elif seed % 2 == 0:
            g = pc("gcc")
            if g is None: return f"{seed} gcc refuses it"
            if g != a:
                c = pc("clang"); why = f"WRONG: {a}, gcc and clang {g}" if c == g else f"apart from gcc only: {a}, gcc {g}, clang {c}"
        if why and OUT: open(f"{OUT}/{seed}.c", "w").write(text)
        return f"{seed} {why}" if why else None

if __name__ == "__main__":
    first, last, wrong = int(sys.argv[2]), int(sys.argv[3]), 0
    if OUT: os.mkdir(OUT)
    with ProcessPoolExecutor(int(sys.argv[4])) as ex:
        for r in ex.map(one, range(first, last + 1), chunksize=4):
            if r: print(r, flush=True); wrong += "WRONG" in r
    print(f"seeds {first} to {last}: {wrong} wrong", flush=True); sys.exit(wrong != 0)
