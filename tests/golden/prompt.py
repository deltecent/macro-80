#!/usr/bin/env python3
"""Compare a session at the * prompt with the genuine M80."""
import os
import subprocess
import sys
import tempfile

from altair import Guest, crlf
from compare import M80, squeeze

A = "\ttitle\tFirst\n" + "x1:\tdw\tx1,1234h\n" + "\tdb\t'text'\n" * 40 \
    + "\tend\n"
B = "\t.z80\n\tld\ta,5\n\tfoo\n\tend\n"
FILES = {"A.MAC": crlf(A), "B.MAC": crlf(B)}
COMMANDS = ["A1,A1=A", "", "=NONE", "B1,B1=B/O", "bad", "a2,a2=b", "A3,A3=A/C",
            "=B", ",=B", "B4,TTY:=B", "B5,B5=B"]


def main():
    with Guest() as g:
        for name, data in FILES.items():
            g.put(name, data)
        before = g.directory()
        g.clear()
        want = ""
        for line in ["M80"] + COMMANDS:
            want += g.run({"input": line + "\r", "until": "\n*",
                           "timeout_ms": 10000})["output"]
        g.run({"input": "\x03", "until": "A>"})
        made = {n: g.get(n) for n in sorted(g.directory() - before)}
    with tempfile.TemporaryDirectory() as tmp:
        for name, data in FILES.items():
            with open(os.path.join(tmp, name), "wb") as fh:
                fh.write(data)
        out = subprocess.run([M80], cwd=tmp, input="\n".join(COMMANDS) + "\n",
                             capture_output=True, text=True, timeout=10).stdout
        got = {}
        for name in sorted(set(os.listdir(tmp)) - set(FILES)):
            with open(os.path.join(tmp, name), "rb") as fh:
                got[name] = fh.read()
    # Only the guest echoes the commands, which also moves its tab stops.
    a = [" ".join(x.split()) for x in squeeze(want.replace("\r", ""))[1:]]
    a = ["*" if x[:1] == "*" else x for x in a]
    b = [" ".join(x.split()) for x in squeeze(out)]
    b = [y for x in b for y in (["*", x[1:].strip()] if x[:1] == "*" and x[1:]
                                else [x])]
    ok = a == b
    if not ok:
        print("console differs", *a, "--- ours", *b, sep="\n  ")
    for name in sorted(set(made) | set(got)):
        x, y = made.get(name), got.get(name)
        if x != y:
            ok = False
            i = next((i for i, (p, q) in enumerate(zip(x or b"", y or b""))
                      if p != q), -1)
            print(f"{name}: {x and len(x)} and {y and len(y)} bytes, "
                  f"differ at {i}")
            print("  want", (x or b"")[max(0, i - 8):i + 40])
            print("  got ", (y or b"")[max(0, i - 8):i + 40])
    print("session matches" if ok else "session differs")
    return not ok


if __name__ == "__main__":
    sys.exit(main())
