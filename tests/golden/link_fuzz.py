#!/usr/bin/env python3
"""Link random modules with the genuine L80 and with ours.

    link_fuzz.py [-s SEED] [-n SETS] [-j N] [-c COMMANDS] [-o FILE]

A set is a few random modules and a library, linked by several random
commands with different tops of memory. Set I depends only on the seed and I.
A failure is reduced and printed as a case file for link.py.

Code that is loaded over other code breaks the chains of fixups. The original
then follows them into its own code and anything can happen, so differences
after "%Overlaying" are only counted. Common blocks that hold data have a
different name in each module for the same reason. So are differences when a
trace build of ours finds a write outside the linked program.
"""
import argparse
import glob
import os
import random
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

import link
from altair import Guest

LIBRARY = """0 ONE
2 MOD1
7 P 0000 ONE
bytes 01
13 P 0001
14 A 0000
0 TWO
2 MOD2
7 P 0000 TWO
bytes 02 03 cd
6 P 0003 THREE
bytes 00 00
13 P 0005
14 A 0000
0 THREE
2 MOD3
10 A 0003
7 D 0001 THREE
bytes 04
13 P 0001
14 A 0000
15
"""


def module(r, me, names):
    ours = [f"{me}{k}" for k in "PQD"]
    others = [n for n in names if n[0] != me] + ["ONE", "TWO", "THREE"]
    ext = r.sample(others, r.randint(0, min(5, len(others))))
    dup = r.random() < .05
    out = [f"\tname\t('MOD{me}')", "\tpublic\t" + ",".join(ours)]
    if ext:
        out.append("\textrn\t" + ",".join(ext))
    if dup:
        out.append("\tpublic\tdup\ndup\tequ\t5")
    if r.random() < .1:
        out.append("\t.request\tl")
    local = ours + ["a1", "c1", "d1", "x1", "$"]

    def expr():
        a = r.choice(ext + local if ext else local)
        k = r.random()
        if k < .5:
            return a
        if k < .7:
            return f"{a}{r.choice('+-')}{r.choice([0, 1, 5, 255, 4096])}"
        if ext:
            b = r.choice(ext)
            if k < .85:
                return f"{b}{r.choice(['+', '-', '*', '/', ' mod '])}" + \
                    str(r.choice([a, 0, 3, 700]))
            return f"{r.choice(['low ', 'high ', '-', 'not '])}({b}+{a})"
        return a

    def lines(n):
        for _ in range(n):
            k = r.random()
            if k < .35:
                yield f"\t{r.choice(['call', 'jmp', 'lxi h,', 'lda'])}\t{expr()}"
            elif k < .6:
                yield "\tdw\t" + ",".join(expr() for _ in range(r.randint(1, 4)))
            elif k < .75:
                yield f"\tds\t{r.choice([1, 2, 3, 40, 130, 700, 2500])}"
            elif k < .85 and ext:
                yield f"\tdb\t{r.choice(['low', 'high'])}({r.choice(ext)}+1)"
            elif k < .9:
                yield (f"\trept\t{r.randint(2, 300)}\n\tcall\t{expr()}\n"
                       "\tendm")
            else:
                yield "\tdb\t" + ",".join(str(r.randint(0, 255))
                                          for _ in range(r.randint(1, 9)))

    parts = [["\tcseg", f"{me}P:", "c1:", *lines(r.randint(0, 6))],
             ["\tcseg", f"{me}Q:", *lines(r.randint(0, 4))],
             ["\tdseg", f"{me}D:", "d1:", *lines(r.randint(0, 5))],
             [f"\tcommon\t/{me}C/", "x1:", *lines(r.randint(0, 3))],
             [f"\tcommon\t/{r.choice(['B1', 'B2', 'BLANK', ''])}/",
              f"\tds\t{r.randint(1, 300)}"]]
    if r.random() < .2:
        parts.append(["\taseg", f"\torg\t{r.choice([0x110, 0x200, 0x900])}",
                      "a1:", *lines(r.randint(0, 2))])
    else:
        out.append("a1\tequ\t77")
    r.shuffle(parts)
    out += [x for p in parts for x in p]
    out.append("\tend" + r.choice(["", f"\t{me}P", f"\t{me}Q"]))
    return "\n".join(out) + "\n"


def command(r, mods):
    items = r.sample(mods, r.randint(1, len(mods)))
    for sw in "PD":
        while r.random() < .35:
            a = r.choice([0x100, 0x103, 0x120, 0x17f, 0x180, 0x200, 0x400,
                          0x800, 0x1000, 0x2000, 0x3000, r.randrange(0x5000)])
            i = r.randrange(len(items) + 1)
            items.insert(i, f"/{sw}:{a:X}")
    if r.random() < .5:
        items.append("L/S")
    if r.random() < .1:
        items.insert(r.randrange(len(items) + 1), "/O")
    if r.random() < .12:
        items.append(r.choice(["/M", "/U"]))
    else:
        x = r.choice(["", "", "/X"])
        # Without /D, /N:P/X starts at the start address, which can be 0:
        # then the original writes out page zero of CP/M.
        n = r.choice(["/N", "/N:P"]) if not x or items[0][:2] == "/D" else "/N"
        items.append("O" + n + x + r.choice(["", "/Y"]) + "/E" +
                     r.choice(["", "", "", ":" + r.choice(mods) + "P"]))
    top = r.choice(["", "", f"{r.randrange(0x36, 0x60):X}06",
                    f"{r.randrange(0x40, 0xB1):X}06"])
    if len(items) > 1 and r.random() < .1:
        i = r.randrange(1, len(items))
        items[i:i + 1] = ["| " + items[i]]
        text = ",".join(items).replace(",|", " |")
        return f"${top} L80 | {text}"
    return f"${top} L80 " + ",".join(items)


def random_set(seed, i, commands):
    r = random.Random(f"{seed} {i}")
    mods = "ABCDE"[:r.randint(1, 5)]
    names = [m + k for m in mods for k in "PQD"] + ["GONE"]
    src = {m + ".MAC": module(r, m, names) for m in mods}
    src["L.REL"] = LIBRARY
    return src, [command(r, mods) for _ in range(commands)]


def try_one(guest, src, cmd):
    """Return None if it matches, or the messages."""
    lines = []
    files = link.assemble(src)
    want = link.genuine(guest, files, cmd)
    return None if link.check(want, files, cmd, lines.append) else lines


def reduce(guest, src, cmd, seconds=20):
    """Drop files, then blocks of lines, then lines, while it still fails."""
    end = time.monotonic() + seconds

    def fails(less):
        try:
            return time.monotonic() < end and try_one(guest, less, cmd)
        except RuntimeError:
            return False

    for name in sorted(src):
        text = src[name].split("\n")
        size = len(text)
        while size:
            i = 0
            while i < len(text):
                less = text[:i] + text[i + size:]
                if fails({**src, name: "\n".join(less)}):
                    text = less
                    src = {**src, name: "\n".join(text)}
                else:
                    i += size
            size //= 2
    return src


def show_case(src, cmd):
    used = {n: t for n, t in src.items() if t.strip()}
    return "".join(f"--- {n}\n{t.rstrip()}\n" for n, t in used.items()) + cmd


def new_guest():
    guest = Guest().__enter__()
    guest.patience = 30
    return guest


def overlaid(text):
    """Whether the data and the program use the same addresses."""
    m = re.search(r"Data\s+([0-9A-F]+)\s+([0-9A-F]+)\s+<[^P]*"
                  r"Program\s+([0-9A-F]+)\s+([0-9A-F]+)", text)
    if not m:
        return "%Overlaying" in text
    a, b, c, d = (int(x, 16) for x in m.groups())
    return "%Overlaying" in text or a < d and c < b


def build_trace(folder):
    path = os.path.join(folder, "l80")
    src = glob.glob(os.path.join(link.ROOT, "src", "l80_*.c"))
    subprocess.run(["cc", "-std=c11", "-D_DEFAULT_SOURCE", "-DL80_TRACE",
                    "-I" + os.path.join(link.ROOT, "include"), "-o", path,
                    *src, os.path.join(link.ROOT, "src", "host.c")],
                   check=True)
    return path


def strays(trace, files, cmd):
    """Whether ours follows a broken chain out of the linked program."""
    top, lines = link.split(cmd)
    with tempfile.TemporaryDirectory() as tmp:
        for name, data in files.items():
            with open(os.path.join(tmp, name), "wb") as fh:
                fh.write(data)
        p = subprocess.run([trace, "--top", top] + lines[0].split()[1:],
                           cwd=tmp, timeout=10, stdout=subprocess.DEVNULL,
                           input="".join(x + "\n" for x in lines[1:]).encode(),
                           stderr=subprocess.PIPE)
    return b"stray write" in p.stderr


def share(args, k):
    """Every args.j-th set, in a simulator of its own. Returns the failures,
    the number of links and the numbers that differ after an overlay and after
    a stray write."""
    out, done, over, stray = [], 0, 0, 0
    guest = new_guest()
    for i in range(k, args.n, args.j):
        src, cmds = random_set(args.s, i, args.c)
        files = link.assemble(src)
        for cmd in cmds:
            done += 1
            ok, text = False, ""
            for _ in range(2):          # an earlier link may have hurt CP/M
                lines = []
                try:
                    want = link.genuine(guest, files, cmd)
                    text = want[0]
                    ok = link.check(want, files, cmd, lines.append)
                except Exception as e:
                    text = str(e.args)
                    lines = [f"  {type(e).__name__}: {text[-300:]}"]
                if ok:
                    break
                guest.__exit__()
                guest = new_guest()
            if ok:
                continue
            if not ok and "Stopped" in lines[0] or "Error" in lines[0]:
                mine = link.ours(files, cmd)[0]
                if mine.rstrip().endswith("?Out of memory"):
                    text += "%Overlaying"       # it ran into its own tables
                text += mine
            if overlaid(text):
                over += 1
                continue
            if strays(args.trace, files, cmd):
                stray += 1
                continue
            if not args.q:
                src = reduce(guest, dict(src), cmd)
            out.append("\n".join([f"set {i}", show_case(src, cmd)] + lines))
            break
    guest.__exit__()
    return out, done, over, stray


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-s", default="1", help="seed")
    ap.add_argument("-n", type=int, default=60)
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("-c", type=int, default=8)
    ap.add_argument("-q", action="store_true", help="do not reduce")
    ap.add_argument("-o", help="also write the failures here")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        args.trace = build_trace(tmp)
        with ThreadPoolExecutor(args.j) as pool:
            res = list(pool.map(lambda k: share(args, k), range(args.j)))
    bad = [x for r in res for x in r[0]]
    print("\n\n".join(bad))
    if args.o:
        with open(args.o, "w") as fh:
            fh.write("\n\n".join(bad))
    done, over, stray = (sum(r[i] for r in res) for i in (1, 2, 3))
    print(f"{done} links, {over} differ after an overlay, {stray} after a "
          f"stray write, {len(bad)} failures")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
