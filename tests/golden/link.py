#!/usr/bin/env python3
"""Run the L80, LIB80 and CREF80 golden cases with ours and compare.

    link.py [FILE...]             with the saved genuine results
    link.py --genuine [FILE...]   with the real L80, run now
    link.py --record              also save the genuine results of all cases

A file in link/ holds sources, then commands. "--- NAME.MAC" starts a source,
which our M80 assembles; "--- NAME.MAC/C" makes a .CRF file instead;
"--- NAME.REL" starts a list of items for relmake.py; "--- NAME.CRF" is text in
which ^A is a control character; any other name is copied as it is. Each "$ COMMAND" is one case and sees all of
these files. "$HHHH COMMAND" sets the top of memory (the word at 0006) first.
"|" separates the lines typed at the * prompt after the first command.
All files made and the console must match exactly.
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

from altair import KEEP, Guest, crlf
from compare import HERE, M80, ROOT, show, squeeze
from relmake import build

L80 = os.path.abspath(os.environ.get(
    "L80", os.path.join(ROOT, "build-make", "l80")))
LIB80 = os.path.abspath(os.environ.get(
    "LIB80", os.path.join(ROOT, "build-make", "lib80")))
CREF80 = os.path.abspath(os.environ.get(
    "CREF80", os.path.join(ROOT, "build-make", "cref80")))
TOP = "B906"                    # of the simulated machine


def case_files():
    return sorted(glob.glob(os.path.join(HERE, "link", "*.txt")))


def saved_path(path):
    base = os.path.splitext(os.path.basename(path))[0]
    return os.path.join(HERE, "expected", "link-" + base + ".json")


def pad(data):
    return data + b"\x1a" * (-len(data) % 128)


def assemble(sources):
    """Turn {name: text} into the files that L80 will see."""
    files = {}
    with tempfile.TemporaryDirectory() as tmp:
        for name, text in sources.items():
            if name.endswith(".REL"):
                files[name] = build(text)
            elif name.endswith(".CRF"):
                files[name] = pad(re.sub(rb"\^([@-_])", lambda m: bytes(
                    [m[1][0] - 64]), crlf(text)))
            elif name.endswith(".MAC/C"):
                src, crf = (os.path.join(tmp, name[:-5] + x)
                            for x in ("MAC", "CRF"))
                with open(src, "wb") as fh:
                    fh.write(crlf(text))
                subprocess.run([M80, "-n", "-c", src], timeout=10,
                               capture_output=True)
                with open(crf, "rb") as fh:
                    files[name[:-5] + "CRF"] = fh.read()
            elif not name.endswith(".MAC"):
                files[name] = pad(crlf(text))
            else:
                src = os.path.join(tmp, name)
                with open(src, "wb") as fh:
                    fh.write(crlf(text))
                rel = src[:-3] + "REL"
                p = subprocess.run([M80, "-o", rel, src], timeout=10,
                                   capture_output=True, text=True)
                if p.returncode not in (0, 1) or not os.path.exists(rel):
                    raise RuntimeError(f"{name}: {p.stdout}{p.stderr}")
                with open(rel, "rb") as fh:
                    files[name[:-3] + "REL"] = fh.read()
    return files


def load(path):
    sources, commands, current = {}, [], None
    with open(path, encoding="latin-1") as fh:
        for line in fh.read().split("\n"):
            if line.startswith("--- "):
                current = sources.setdefault(line[4:].strip(), [])
            elif re.match(r"\$[0-9A-F]* ", line):
                commands.append(line.strip())
            elif current is not None and not commands:
                current.append(line)
    return assemble({n: "\n".join(t) + "\n" for n, t in sources.items()}), \
        commands


def split(command):
    top, _, text = command[1:].partition(" ")
    return top or TOP, [x.strip() for x in text.split("|")]


def set_top(guest, top):
    """Put a jump to the BDOS lower in memory, and its address at 0006."""
    if top == TOP:
        return
    w = guest.monitor("DUMP 0")["content"][0]["text"].split()
    a = int(top, 16)
    for at, v in ((a, "C3"), (a + 1, w[7]), (a + 2, w[8]),
                  (6, top[2:]), (7, top[:2])):
        guest.monitor(f"FILL {at:X}-{at:X} {v}")


class Stopped(RuntimeError):
    """The genuine L80 hangs. The second argument is its output."""


def wait(guest, command, line):
    """Type a line. Return the output, without the echo, up to one of the
    places where the guest waits."""
    args, out = {"input": line + "\r"}, ""
    for _ in range(getattr(guest, "patience", 200)):
        out += guest.run({**args, "until": "\nA>", "timeout_ms": 50}
                         ).get("output", "")
        args = {}
        if out.endswith(("\nA>", "\n*", "(Y or N)?")):
            return out.split("\n", 1)[1]
    raise Stopped(f"{command!r} stopped", out)


def genuine(guest, files, command):
    """Return (console, {name: bytes}) from the real L80."""
    top, lines = split(command)
    if getattr(guest, "files", None) is not files:
        guest.erase(*sorted(guest.directory() - KEEP))
        for name, data in files.items():
            guest.put(name, data)
        guest.files = files
    guest.clear()
    set_top(guest, top)
    console, ended = "", False
    for line in lines:
        out = wait(guest, command, line)
        if out.endswith("(Y or N)?"):
            out = out[:out.rindex("Origin")]
            guest.run({"input": "N\r", "until": "A>", "timeout_ms": 20000})
            ended = True
        elif out.endswith("A>"):
            out = out[:-2]
            ended = True
        else:
            out = out[:-1]
        console += out + "\n"
        if ended:
            break
    if not ended:
        guest.run({"input": "\x03", "until": "A>", "timeout_ms": 5000})
    written = {x.partition("/")[0].strip().upper().split(":")[-1].partition(".")[0]
               for x in re.split("[,=<]", ",".join(lines))}
    made = {}
    for name in sorted(guest.directory() - KEEP):
        if name in files and name.partition(".")[0] not in written:
            continue            # L80 cannot have changed it
        data = guest.get(name)
        if data != files.get(name):
            made[name] = data
            guest.erase(name)
            if name in files:
                guest.put(name, files[name])
    return console.replace("\r", ""), made


def ours(files, command):
    top, lines = split(command)
    with tempfile.TemporaryDirectory() as tmp:
        for name, data in files.items():
            with open(os.path.join(tmp, name), "wb") as fh:
                fh.write(data)
        tool, *args = lines[0].split()
        argv = [{"CREF80": CREF80, "M80": M80}[tool]] + args \
            if tool in ("CREF80", "M80") else \
            [{"L80": L80, "LIB80": LIB80}[tool], "--top", top] + args
        p = subprocess.run(argv, cwd=tmp, timeout=10,
                           input="".join(x + "\n" for x in lines[1:]).encode(),
                           capture_output=True)
        made = {}
        for name in sorted(os.listdir(tmp)):
            with open(os.path.join(tmp, name), "rb") as fh:
                data = fh.read()
            if data != files.get(name):
                made[name] = data
    if p.returncode not in (0, 2):
        raise RuntimeError(f"exit status {p.returncode}: {(p.stdout + p.stderr)[-300:]!r}")
    text = p.stdout.decode("latin-1")
    return re.sub(r"^\*", "", text, flags=re.M), made


def check(want, files, command, say=print):
    console, made = want
    out, got = ours(files, command)
    ok = True
    for name in sorted(set(made) | set(got)):
        a, b = made.get(name), got.get(name)
        if a == b:
            continue
        ok = False
        if a is None or b is None:
            say(f"  {name}: only from {'ours' if a is None else 'genuine'}")
        elif name.endswith((".SYM", ".HEX", ".PRN")):
            show(say, name, a, b)
        else:
            i = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y),
                     min(len(a), len(b)))
            say(f"  {name}: {len(a)} and {len(b)} bytes, differ at {i:04X}\n"
                f"    want {a[max(0, i - 4):i + 20].hex(' ')}\n"
                f"    got  {b[max(0, i - 4):i + 20].hex(' ')}")
    a, b = squeeze(console), squeeze(out)
    if a != b:
        ok = False
        show(say, "console", "\n".join(a).encode("latin-1"),
             "\n".join(b).encode("latin-1"))
    return ok


def run_genuine(jobs):
    """Run [(key, files, command)] in one simulator."""
    results = {}
    guest = None
    try:
        for key, files, command in jobs:
            if guest is None:
                guest = Guest().__enter__()
            try:
                results[key] = genuine(guest, files, command)
            except Exception as e:      # start afresh after a hang
                results[key] = e
                guest.__exit__()
                guest = None
    finally:
        if guest:
            guest.__exit__()
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--genuine", action="store_true")
    ap.add_argument("--record", action="store_true")
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("files", nargs="*")
    args = ap.parse_args()
    paths = case_files() if args.record else args.files or case_files()
    jobs = []
    for path in paths:
        files, commands = load(path)
        jobs += [((path, i), files, c) for i, c in enumerate(commands)]
    saved = {}
    with ThreadPoolExecutor(args.j) as pool:
        if args.genuine or args.record:
            for r in pool.map(lambda k: run_genuine(jobs[k::args.j]),
                              range(args.j)):
                saved.update(r)
        else:
            for path in paths:
                with open(saved_path(path)) as fh:
                    for i, x in enumerate(json.load(fh)):
                        saved[path, i] = (x["case"], x["console"], {
                            n: d.encode("latin-1")
                            for n, d in x["files"].items()})

        def one(job):
            key, files, command = job
            want, lines = saved.get(key), []
            try:
                if isinstance(want, Exception):
                    raise want
                if want is None or len(want) == 3 and want[0] != command:
                    raise RuntimeError("the cases changed; run --record")
                return check(want[-2:], files, command, lines.append), lines
            except Exception as e:      # report it against the case
                return False, lines + [f"  {type(e).__name__}: {e}"]

        bad = 0
        for job, (ok, lines) in zip(jobs, pool.map(one, jobs)):
            bad += not ok
            if not ok:
                print("\n".join(lines + [
                    f"FAIL {os.path.basename(job[0][0])} {job[2]}"]))
    print(f"{len(jobs)} link cases, {bad} failed")
    if args.record:
        if any(isinstance(x, Exception) for x in saved.values()):
            print("not recorded: some cases have no genuine result")
            return 1
        for path in paths:
            data = [{"case": c, "console": saved[p, i][0],
                     "files": {n: d.decode("latin-1")
                               for n, d in saved[p, i][1].items()}}
                    for (p, i), _, c in jobs if p == path]
            with open(saved_path(path), "w") as fh:
                json.dump(data, fh, indent=0)
                fh.write("\n")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
