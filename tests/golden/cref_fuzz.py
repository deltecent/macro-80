#!/usr/bin/env python3
"""Random .CRF files through the real CREF80 and ours.

    cref_fuzz.py -s SEED -n FILES [-j N]
"""
import argparse
import random
from concurrent.futures import ThreadPoolExecutor

import link

CHARS = b"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789$.?@_"


def a_file(r):
    names = [bytes(r.choice(CHARS[:r.choice([2, 41])])
                   for _ in range(r.choice([1, 2, 3, 6, 6, 16, 31])))
             for _ in range(r.choice([1, 5, 40, 150]))]
    names += [n[:-1] or b"A" for n in names[:5]]
    popular = r.sample(names, min(3, len(names)))
    out = [b"\x0c\tTITLE\tPAGE\t1\r\n\r\n"]
    for _ in range(r.choice([1, 3, 30, 120, 300])):
        for _ in range(r.choice([0, 1, 1, 2, 5])):
            out.append(r.choice([b"\1", b"\1", b"\2"])
                       + r.choice(r.choice([names, popular])))
        if out[-1][:1] in b"\1\2" or r.random() < .9:
            out.append(b"\3")
        out.append(b"".join(r.choice([b"\t", b" ", b"text", b"x", b"~", b"\x0c"])
                            for _ in range(r.randrange(12))) + b"\r\n")
    data = b"".join(out) + r.choice([b"\0", b"", b"\x1a"])
    return data.ljust((len(data) + 127) // 128 * 128, b"\x1a")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-s", type=int, default=1)
    ap.add_argument("-n", type=int, default=40)
    ap.add_argument("-j", type=int, default=6)
    args = ap.parse_args()
    jobs = []
    for i in range(args.n):
        r = random.Random(f"{args.s}/{i}")
        files = {"A.CRF": a_file(r), "B.CRF": a_file(r)}
        jobs += [((i, k), files, c) for k, c in enumerate([
            "$ CREF80 =A", "$ CREF80 | X=B | Y=A", "$ CREF80 LST:=B"])]
    results, bad, stale = {}, 0, 0
    with ThreadPoolExecutor(args.j) as pool:
        # A simulator gets all commands for one set of files together.
        for part in pool.map(lambda k: link.run_genuine(
                [x for x in jobs if x[0][0] % args.j == k]), range(args.j)):
            results.update(part)
    for key, files, command in jobs:
        lines = []
        try:
            if isinstance(results[key], Exception):
                raise results[key]
            ok = link.check(results[key], files, command, lines.append)
        except Exception as e:
            ok, lines = False, [f"  {type(e).__name__}: {str(e)[:300]}"]
        if not ok and "Y=A" in command and not any(
                c in files["A.CRF"].partition(b"\0")[0] for c in (1, 2)):
            stale += 1          # shows a symbol of the listing before
        elif not ok:
            bad += 1
            print(f"FAIL {args.s}/{key[0]} {command}", *lines[:6], sep="\n")
    print(f"{len(jobs)} commands, {stale} without symbols after "
          f"another listing, {bad} differ")
    return 1 if bad else 0


if __name__ == "__main__":
    raise SystemExit(main())
