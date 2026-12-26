# macro80

A native macOS/Linux reimplementation of Microsoft's MACRO-80 tools for CP/M:
the relocatable 8080/Z80 macro assembler `M80`, the linking loader `L80`, the
library manager `LIB80` and the cross-reference program `CREF80`. The output is
meant to be **byte-for-byte identical** to that of the originals (M80 and L80
version 3.44), including their quirks.

## Build

```sh
cmake -B build && cmake --build build     # -> build/m80, l80, lib80, cref80
# or:
make                                        # -> build-make/...
```

C11 and the standard library are all that is needed. The golden tests need
Python 3.

## Usage

```sh
m80 -l HELLO                  # HELLO.MAC -> HELLO.REL, HELLO.PRN
m80 PRINT
m80 PDEC
lib80 -o IOLIB PDEC PRINT     # -> IOLIB.REL
l80 HELLO -l IOLIB            # -> HELLO.COM
m80 -c HELLO                  # -> HELLO.CRF
cref80 HELLO                  # -> HELLO.PRN with a cross reference
```

These source files are in `docs/examples`. Each program explains its options
with `--help`.

The original CP/M commands work too, and so does the `*` prompt, which appears
when a program is started without arguments:

```sh
m80 =HELLO/L
lib80 IOLIB=PDEC,PRINT/E
l80 HELLO,IOLIB/S,HELLO/N/E
cref80 =HELLO
```

Drive letters are ignored, and files are found without regard to upper and lower
case.

| Exit status | `m80` | `l80` | `lib80` | `cref80` |
|---|---|---|---|---|
| 0 | no errors | linked | done | done |
| 1 | errors in the source | undefined names or warnings (host form) | `-u` found undefined names | |
| 2 | failed | failed | failed | failed |

## Differences from the originals

The programs differ only where the originals crash, hang, or show random memory,
and in a few limits. The last part of Appendix A in each guide lists them. Known
bugs of the originals that affect valid programs are copied, because old sources
may depend on them; the guides point them out. Two are worth knowing:

- `DW 2*TABLE` and other arithmetic on relocatable words gives a wrong value
  without an error (M80 guide, Section 3.2).
- `/M` in an L80 command cancels its `/E`, so nothing is written (L80 guide,
  Appendix A). The option `-m` works.

## Testing

```sh
make test                     # or: ctest --test-dir build
```

This runs the unit tests and compares 332 M80 cases and 340 cases of the other
programs with saved results of the genuine programs. No simulator is needed.

The saved results were made by running the originals under
[altairsim](https://github.com/deltecent/altairsim). To repeat that, `altairsim`
must be in the path, and `MACRO80_MACHINE` must name a directory with a machine
file and a CP/M disk that has the four programs on it:

```sh
python3 tests/golden/compare.py --record tests/golden/cases/*.txt   # M80
python3 tests/golden/link.py --record                      # L80, LIB80, CREF80
```

Random tests run both versions on generated input: `fuzz.py` (M80),
`link_fuzz.py` (L80), `lib_fuzz.py` and `cref_fuzz.py`, all in `tests/golden`.

The microcomputer BASIC interpreter MBASIC 5.21, assembled and linked with these
programs, is identical to Microsoft's `MBASIC.COM`.

## Documents

- `docs/m80-manual.pdf`, `docs/l80-manual.pdf`, `docs/lib80-manual.pdf` and
  `docs/cref80-manual.pdf` — the **User's Guides** (also as `.md`). Rebuild one
  with `sh tools/build-docs.sh l80-manual`. This needs pandoc and a Chromium
  browser; poppler checks the contents page and the fonts, and
  `pip3 install reportlab pypdf` adds page numbers.
- `M80-SPEC.md` — the specification: how the originals work, their quirks, and
  how the C version is organized.

The Microsoft programs and manuals are not part of this project.

## License

The code is under [0BSD](LICENSE): do whatever you like with it, no attribution
required. The manuals in `docs` carry their own copyright notice, and the DejaVu
fonts in `docs/fonts` are under [their own license](docs/fonts/LICENSE-DejaVu.txt).
