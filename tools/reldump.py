#!/usr/bin/env python3
"""Print the LINK-80 items in a .REL file, one per line."""
import sys

NAMES = ["entry", "select-common", "program", "library", "ext4", "common-size",
         "chain-external", "define-entry", "minus-offset", "plus-offset",
         "data-size", "set-loc", "chain-address", "program-size", "end-program",
         "end-file"]
SEG = "ACDB"  # absolute, code, data, common block


def dump(data, out=sys.stdout):
    bits = "".join(f"{b:08b}" for b in data)
    pos = 0

    def take(n):
        nonlocal pos
        if pos + n > len(bits):
            raise EOFError
        v = int(bits[pos:pos + n], 2)
        pos += n
        return v

    def addr():
        t = take(2)
        lo = take(8)
        return f"{SEG[t]}:{lo | take(8) << 8:04X}"

    run = []

    def flush():
        if run:
            print("  bytes " + " ".join(run), file=out)
            run.clear()

    try:
        while True:
            if not take(1):
                run.append(f"{take(8):02X}")
                continue
            t = take(2)
            if t:
                lo = take(8)
                run.append(f"{SEG[t]}:{lo | take(8) << 8:04X}")
                continue
            flush()
            c = take(4)
            s = f"{c:2d} {NAMES[c]}"
            if 5 <= c <= 14:
                s += " " + addr()
            if c <= 7:
                n = take(3)
                raw = bytes(take(8) for _ in range(n))
                s += f" {raw!r}" if c == 4 else " " + raw.decode("latin-1")
            print(s, file=out)
            if c == 14:
                pos = (pos + 7) // 8 * 8
            if c == 15:
                print(f"end at byte {(pos + 7) // 8} of {len(data)}", file=out)
                return
    except EOFError:
        flush()
        print("** truncated", file=out)


if __name__ == "__main__":
    for name in sys.argv[1:]:
        with open(name, "rb") as fh:
            dump(fh.read())
