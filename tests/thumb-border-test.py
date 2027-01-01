#!/usr/bin/env python3
"""thumb-border-test.py <tcc> [its arguments]: character constants with a prefix, and names that begin with one, at every place around
the end of the 8192 bytes that the compiler reads at once."""
import subprocess, sys
bad = n = 0
for text in ("#if u'a' == 97 && U'b' == 98 && L'c' == 99\n@\n#endif\n", "#if 1\n@ int x = u'a' + U'b' + L'c';\n#endif\n", "#if 1\n@ int u1, Uv, u, U, L;\n#endif\n", "#if u\\\n'a' == 97\n@ int u\\\nx;\n#endif\n"):
    for at in range(8192 - len(text) - 2, 8194):
        for size in (1, 2):
            n += 1; body = text.replace("@", "int found;"); fill = at + (size - 1) * 8192
            p = subprocess.run([*sys.argv[1:], "-E", "-P", "-"] if text[4] != "1" else [*sys.argv[1:], "-c", "-", "-o", "/dev/null"], input=("/*" + "." * (fill - 5) + "*/\n" + body), capture_output=True, text=True)
            if p.returncode or text[4] != "1" and "int found" not in p.stdout: bad += 1; print(f"{text!r} at {fill}: {p.stderr.strip()[:100]}") if bad < 9 else None
print(f"{bad} of {n} wrong" if bad else f"right: {n} files"); sys.exit(bad != 0)
