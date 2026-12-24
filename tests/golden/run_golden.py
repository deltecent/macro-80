#!/usr/bin/env python3
"""Run ours over the golden cases and compare with the saved genuine results.

    run_golden.py [CASEFILE...]

This does not need a simulator. The results come from the genuine M80 by way
of "compare.py --record". The environment variable M80 names the program.
"""
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor

from compare import case_files, check, expected, load


def main():
    bad = total = 0
    for path in sys.argv[1:] or case_files():
        cases = load(path)
        with open(expected(path)) as fh:
            saved = json.load(fh)
        if [f"{n} {s}".rstrip() for n, s, _ in cases] != [
                x["case"] for x in saved]:
            print(f"{path}: the cases changed; run compare.py --record")
            bad += 1
            continue

        def one(k):
            want = {n: t.encode("latin-1")
                    for n, t in saved[k]["files"].items()}
            lines = []
            try:
                ok = check((saved[k]["console"], want), *cases[k],
                           say=lines.append)
            except Exception as e:  # report it against the case
                lines.append(f"  {type(e).__name__}: {e}")
                ok = False
            return ok, lines

        with ThreadPoolExecutor(4) as pool:
            for k, (ok, lines) in enumerate(pool.map(one, range(len(cases)))):
                total += 1
                bad += not ok
                if not ok:
                    print("\n".join(lines + [f"FAIL {os.path.basename(path)} "
                                             f"{saved[k]['case']}"]))
    print(f"{total} golden cases, {bad} failed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
