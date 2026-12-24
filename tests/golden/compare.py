#!/usr/bin/env python3
"""Assemble sources with the genuine M80 and with ours, and compare.

    compare.py [-v] [-j N] FILE...      files of cases, or .MAC sources
    compare.py --record                 also save the genuine results of all
                                        the golden cases for run_golden.py

A case file holds sources that each start with a line "=== NAME [/switches]".
With $ in place of switches, the rest of the line is the whole command.
A line "--- NAME.EXT" starts another file for the same case (for INCLUDE).
Cases are shared among N simulators (default 4). The REL
file, the listing and the console output must all match exactly.
"""
import argparse
import glob
import json
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from altair import Guest, crlf  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__))))
M80 = os.path.abspath(os.environ.get(
    "M80", os.path.join(ROOT, "build-make", "m80")))


HERE = os.path.dirname(os.path.abspath(__file__))


def case_files():
    return sorted(glob.glob(os.path.join(HERE, "cases", "*.txt")))


def expected(path):
    base = os.path.splitext(os.path.basename(path))[0]
    return os.path.join(HERE, "expected", base + ".json")


def parse(text):
    """Return [(name, switches, {file: text})]."""
    cases = []
    for line in text.split("\n"):
        if line.startswith("==="):
            name, _, sw = line[3:].strip().partition(" ")
            current = name + ".MAC"
            cases.append((name, sw.strip(), {current: []}))
        elif line.startswith("--- "):
            current = line[4:].strip()
            cases[-1][2][current] = []
        elif cases:
            cases[-1][2][current].append(line)
    return [(n, s, {f: "\n".join(t).rstrip("\n") + "\n"
                    for f, t in files.items()}) for n, s, files in cases]


def load(path):
    with open(path, encoding="latin-1", newline="") as fh:
        text = fh.read()
    if text.startswith("==="):
        return parse(text)
    name = os.path.splitext(os.path.basename(path))[0].upper()
    return [(name, "", {name + ".MAC": text})]


def command(name, sw):
    return sw[1:].strip() if sw[:1] == "$" else f"{name},{name}={name}{sw}"


def ours(name, sw, files):
    with tempfile.TemporaryDirectory() as tmp:
        for f, data in files.items():
            with open(os.path.join(tmp, f), "wb") as fh:
                fh.write(data)
        p = subprocess.run([M80, command(name, sw)], cwd=tmp,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=10)
        made = {}
        for f in sorted(set(os.listdir(tmp)) - set(files)):
            with open(os.path.join(tmp, f), "rb") as fh:
                made[f] = fh.read()
    return p.returncode, p.stdout.decode("latin-1"), made


def expand(line):
    """Expand tabs as CP/M does: control characters take no column."""
    out, col = "", 0
    for c in line:
        if c == "\t":
            n = 8 - col % 8
            out += " " * n
            col += n
        else:
            out += c
            col += c >= " "
    return out.rstrip()


def squeeze(console):
    return [expand(x) for x in console.split("\n") if x.strip()]


def show(say, kind, want, got, limit=12):
    a = want.replace(b"\r", b"").split(b"\n")
    b = got.replace(b"\r", b"").split(b"\n")
    if a[:-1] != b[:-1]:        # the padding differs as a result
        a.pop()
        b.pop()
    n = 0
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else None
        y = b[i] if i < len(b) else None
        if x != y:
            say(f"  {kind} line {i + 1}\n    want {x!r}\n    got  {y!r}")
            n += 1
            if n == limit:
                break


def genuine(guest, name, sw, files):
    """Return the console output and the files made by the real M80."""
    files = {f: crlf(t) for f, t in files.items()}
    console, made = guest.job(files, ["M80 " + command(name, sw)])
    if not console[0].strip() and not any(made.values()):
        raise RuntimeError("the genuine M80 crashed")
    return console[0], made


def compare(guest, name, sw, files, say=print, verbose=False):
    result = genuine(guest, name, sw, files)
    return check(result, name, sw, files, say, verbose)


def check(result, name, sw, files, say=print, verbose=False):
    """Run ours and compare with a genuine result."""
    console, want = result
    rc, out, got = ours(name, sw, {f: crlf(t) for f, t in files.items()})
    ok = True
    if rc == 2 and not any(want.values()):
        want = {}               # it stopped; the original leaves empty files
    elif rc not in (0, 1):
        say(f"  exit status {rc}")
        ok = False
    for f in sorted(set(want) | set(got)):
        a, b = want.get(f), got.get(f)
        if a == b:
            continue
        ok = False
        if a is None or b is None:
            say(f"  {f}: only from {'ours' if a is None else 'genuine'}")
        elif f.endswith(".REL"):
            i = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y),
                     min(len(a), len(b)))
            say(f"  {f}: {len(a)} and {len(b)} bytes, differ at {i}")
        else:
            show(say, f, a, b)
    a, b = squeeze(console), squeeze(out)
    if a != b:
        ok = False
        show(say, "console", "\n".join(a).encode("latin-1"),
             "\n".join(b).encode("latin-1"))
    if verbose:
        say(want.get(name.upper() + ".PRN", b"").decode("latin-1"))
    return ok


def share(jobs, verbose, saved):
    """Run a list of (index, case); return {index: (ok, messages)}."""
    results = {}
    with Guest() as guest:
        for i, case in jobs:
            lines = []
            try:
                saved[i] = genuine(guest, *case)
                ok = check(saved[i], *case, lines.append, verbose)
            except Exception as e:  # report it against the case
                lines.append(f"  {type(e).__name__}: {e}")
                results[i] = (False, lines)
                results.update((k, (False, ["  not run"])) for k, _ in jobs
                               if k not in results)
                break
            results[i] = (ok, lines)
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-v", action="store_true", help="print genuine listings")
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("--record", action="store_true")
    ap.add_argument("files", nargs="*")
    args = ap.parse_args()
    if args.record:
        args.files = case_files()
    owner = [f for f in args.files for _ in load(f)]
    jobs = list(enumerate(c for f in args.files for c in load(f)))
    saved = {}
    n = max(1, min(args.j, len(jobs)))
    with ThreadPoolExecutor(n) as pool:
        results = {}
        for r in pool.map(lambda k: share(jobs[k::n], args.v, saved), range(n)):
            results.update(r)
    bad = 0
    for i, case in jobs:
        ok, lines = results[i]
        bad += not ok
        print("\n".join(lines + [("ok   " if ok else "FAIL ")
                                 + f"{case[0]} {case[1]}".rstrip()]))
    print(f"{len(jobs) - bad} of {len(jobs)} match")
    if args.record:
        if len(saved) < len(jobs):
            print("not recorded: some cases have no genuine result")
            return 1
        for f in args.files:
            data = [{"case": f"{jobs[i][1][0]} {jobs[i][1][1]}".rstrip(),
                     "console": saved[i][0],
                     "files": {n: b.decode("latin-1")
                               for n, b in saved[i][1].items()}}
                    for i in range(len(jobs)) if owner[i] == f]
            with open(expected(f), "w") as fh:
                json.dump(data, fh, indent=0)
                fh.write("\n")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
