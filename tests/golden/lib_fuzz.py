#!/usr/bin/env python3
"""Random REL files and random LIB80 commands, through the real one and ours.

    lib_fuzz.py -s SEED -n SETS [-j N] [-q]

Each set is a few files with 4 command sequences. Failing sets are printed as a
case for link.py. All modules have names: the original cannot list others.
"""
import argparse
import os
import random
from concurrent.futures import ThreadPoolExecutor

import link
from relmake import build

FILES = ["A", "B", "CC", "LONGNAME"]


def a_file(r):
    """Return (text, module names)."""
    size = r.choice([20, 20, 200, 1500])
    names, lines = [], []
    symbols = [f"S{i}" for i in range(r.choice([3, 12]))]
    for i in range(r.choice([1, 2, 3, 6, 12, 40])):
        name = r.choice(["M", "MOD", "$X"]) + str(i if r.random() < .9
                                                  else r.randrange(4))
        names.append(name)
        for s in r.sample(symbols, r.randrange(3)):
            lines.append(f"0 {s}")
        lines.append(f"2 {name}")
        for _ in range(r.randrange(3)):
            lines.append(f"5 A {r.randrange(500):04X} "
                         f"{r.choice(['BLK', 'S1', 'C2', 'Z'])}")
        if r.random() < .9:
            lines.append(f"10 A {r.randrange(3000):04X}")
            lines.append(f"13 {r.choice('AP')} {r.randrange(3000):04X}")
        for _ in range(r.randrange(8)):
            k = r.randrange(6)
            if k < 3:
                lines.append("bytes " + " ".join(
                    f"{r.randrange(256):02X}"
                    for _ in range(r.randrange(1, size))))
            elif k < 5:
                lines.append(f"word {r.choice('PDC')} "
                             f"{r.randrange(65536):04X}")
            else:
                lines.append(r.choice(["1 BLK", "3 LIBREQ", "4 A 03",
                                       "4 C 01 34 12", "9 P 0004",
                                       "11 D 0100", "12 P 0001"]))
        for s in r.sample(symbols, r.randrange(4)):
            lines.append(f"{r.choice([6, 6, 7])} {r.choice('APD')} "
                         f"{r.randrange(65536):04X} {s}")
        lines.append(f"14 {r.choice('AP')} {r.randrange(300):04X}")
    lines.append("15")
    return "\n".join(lines), names


def a_module(r, names):
    k = r.random()
    if k < .1:
        return f"+{r.randrange(1, 6)}"
    name = r.choice(names) if k < .97 else "NONE"
    if r.random() < .25:
        name += r.choice("+-") + str(r.randrange(4))
    return name


def a_command(r, files):
    items = []
    for _ in range(r.choice([1, 1, 2, 3])):
        f = r.choice(list(files))
        s = f + r.choice(["", "", ".REL"])
        if r.random() < .6:
            pick = []
            for _ in range(r.choice([1, 1, 2, 4])):
                k, m, n = r.random(), a_module(r, files[f]), \
                    a_module(r, files[f])
                pick.append(m if k < .5 else ".." + m if k < .6 else
                            m + ".." if k < .7 else m + ".." + n)
            s += "<" + ",".join(pick) + ">"
        items.append(s)
    text = ",".join(items)
    k = r.random()
    if k < .35:
        return text + "/L"
    if k < .5:
        return text + "/U"
    if k < .8:
        text = r.choice(["OUT", "OUT", "NEW", "OUT.ABL", "OUT.LIB"]) + "=" \
            + text
    return text + r.choice(["", "", "/E", "/R", "/R", "/C"])


def a_set(seed):
    r = random.Random(seed)
    made = {n: a_file(r) for n in r.sample(FILES, r.choice([1, 2, 3]))}
    text = "".join(f"--- {n}.REL\n{t}\n" for n, (t, _) in made.items())
    files = {n + ".REL": build(t) for n, (t, _) in made.items()}
    names = {n: m for n, (_, m) in made.items()}
    commands = []
    for _ in range(4):
        top = r.choice(["", "", "", "1C00", "2000", "2800", "4000"])
        lines = [a_command(r, names) for _ in range(r.choice([1, 2, 4]))]
        commands.append(f"${top} LIB80 | " + " | ".join(
            x[:120] for x in lines + ["/E"] * (r.random() < .5)))
    return text, files, commands


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-s", type=int, default=1)
    ap.add_argument("-n", type=int, default=20)
    ap.add_argument("-j", type=int, default=6)
    ap.add_argument("-q", action="store_true", help="only the command")
    args = ap.parse_args()
    sets = [a_set(f"{args.s}/{i}") for i in range(args.n)]
    jobs = [((i, k), s[1], c) for i, s in enumerate(sets)
            for k, c in enumerate(s[2])]
    results, bad, hangs, stale = {}, 0, 0, 0
    with ThreadPoolExecutor(args.j) as pool:
        # An offset that leads to module 255 stops the original. Do not wait
        # long for commands that may have one.
        texts = dict(zip((k for k, _, _ in jobs), pool.map(
            lambda x: link.ours(x[1], x[2])[0], jobs)))
        for suspect in 0, 1:
            link.Guest.patience = 40 if suspect else 200
            some = [x for x in jobs
                    if ("number not found" in texts[x[0]]) == suspect]
            for part in pool.map(lambda k: link.run_genuine(some[k::args.j]),
                                 range(args.j)):
                results.update(part)
    for key, files, command in jobs:
        want, lines = results[key], []
        try:
            if isinstance(want, link.Stopped) and \
                    "number not found" in texts[key]:
                hangs += 1
                continue
            if isinstance(want, Exception):
                raise want
            ok = link.check(want, files, command, lines.append)
        except Exception as e:
            ok, lines = False, [f"  {type(e).__name__}: {str(e)[:300]}"]
        if not ok and "Out of memory" in texts[key] and \
                command.count("|") > 1:
            stale += 1                  # the original goes on with old data
        elif not ok:
            bad += 1
            print(f"FAIL {args.s}/{key[0]} {command}")
            if not args.q:
                print("\n".join(x[:300] for x in lines))
    print(f"{len(jobs)} commands, {hangs} stop the original, "
          f"{stale} differ after running out of memory, {bad} differ")
    return 1 if bad else 0


if __name__ == "__main__":
    raise SystemExit(main())
