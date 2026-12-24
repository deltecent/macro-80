# MACRO-80 toolchain: build specification

Native host versions of M80, L80, LIB80 and CREF80, with output that matches
the originals byte for byte. Same approach as `../drasm`: C11, CMake and Make,
unit tests, and golden tests against the genuine programs under altairsim.

**Status:** see "Plan and compact points" at the end. Update the checkboxes there
as work finishes.

## Decisions

- Target versions: M80 3.44 and L80 3.44 (both 09-Dec-81), plus the LIB80 and
  CREF80 in `~/src/altairsim-machines/staged/asm`.
- The binaries are authoritative. The manuals date from 1979 and omit later
  features.
- **altairsim is the only oracle.** A separate CP/M runner (cpmrun) was written
  and scrapped at the user's request. Do not bring it back.
- Match the originals' errors and quirks by default.
- `avwohl/um80_and_friends` is GPL-3 Python that departs from M80 on purpose.
  Use it only for facts to check. Do not copy code from it.
- `work/` is git-ignored: Microsoft binaries, manuals and disassembly.

## Tools for research

| File | Use |
|---|---|
| `tests/golden/altair.py` | `Guest().job(files, commands)` runs the real tools; a session starts in 0.15 s |
| `tests/golden/compare.py FILE...` | Runs cases through the real M80 and ours and compares. `--record` also saves the genuine results in `expected/`; do this after changing any case |
| `tests/golden/run_golden.py` | Compares ours with the saved results; no simulator |
| `tests/golden/fuzz.py -s SEED -n COUNT` | Random programs through both; reduces each failure to its essential lines |
| `tests/golden/prompt.py` | A session at the `*` prompt, through both |
| `tools/reldump.py` | Prints the items in a `.REL` file |
| `work/probe.py [-r] [-f] [-c]` | Assembles `=== NAME [/switches]` sources from stdin with the real M80. `-r` REL items, `-f` exact listing, `-c` console |
| `work/dis8080.py FILE` | Disassembler; env `DATA=lo-hi,...` marks data ranges |
| `work/m80.dis` | M80.COM listing. Made with `DATA=0106-010a,0505-0519,058a-0aeb`. A `*` after an address marks a branch target |
| `work/ref/M80.txt`, `L80.txt`, `LIB80.txt` | **Commented disassemblies** (Werner Cirsovius, via Konamiman/M80dotNet), whitespace squeezed. The matching `.COM` files are identical to ours by SHA-1. Labels are addresses (`l2083` = 2083H). Lines marked `>>>` are M80dotNet additions, not in the originals. Use these before `m80.dis`. Third-party text with no licence: reference only, never commit or copy |
| `work/l80/probe.py ['L80 COMMAND'...]` | Links small modules (A, B, C, D, Q) with the real L80; shows console and files |
| `work/l80/mbasic.py`, `fill.py`, `top.py` | MBASIC through the real L80: normal, with memory filled, with a lower top of memory |
| `tests/golden/link.py`, `link_fuzz.py`, `relmake.py` | The same for L80: cases, random links, REL files from a list of items |
| `work/ref/XX80.LIB` | Constants used by the above |
| `work/manuals/` | M80 and L80 manuals; `cref_lib_scan.pdf` is images only, so read it by page |

Reference corpus: `~/src/mbasic2025/mbasic_521/mbasic_src/*.mac` with genuine
output in `../altairsim/*.{PRN,REL}`. For the linked file use `../com/mbasic.com`
(see "L80: findings"). The link command is
`L80 MBASIC/N/Y,/P:100,/D:6000,BINTRP,F4,BIPTRG,BIEDIT,BIPRTU,BIO,BIMISC,BISTRS,BINLIN,FIVEO,DSKCOM,DCPM,FIVDSK,INIT,/E`.

## M80 variables

| Address | Meaning |
|---|---|
| 3CEA | 1 = 8080 mode, 0 = Z80 |
| 3CEC | Pass: 0 first, 1 second |
| 3CED, 3CEF | Fatal error count, warning count |
| 3CF1 | Radix; 3CF2 forces decimal (used by `.RADIX`) |
| 3CF3, 3CF4, 3CF5 | IF depth, false depth, ELSE seen; 3CF6+ is the saved ELSE-seen stack (50 deep) |
| 3D28 | Condition true flag; 3D29 list-this-IF flag; 3D2A list false conditionals (`/X`, `.xFCOND`) |
| 3D2C | Inside INCLUDE; 3D2D `.CREF` on; 3D2E 0 = .SALL, 1 = .XALL, FF = .LALL; 3D2F `.LIST` on |
| 3D32, 3D33 | Page length (default 60), current line |
| 3D34, 3D36 | Page number, sub-page number |
| 3D38, 3D39 | Source line-number text at the start of a line |
| 3D48 | Source line (132 characters); 3D46 scan pointer |
| 3DD1, 3DD2 | Current segment (0 A, 1 C, 2 D, 3 common), location |
| 3DD4, 3DD6, 3DD8 | Highest location of ASEG, CSEG, DSEG |
| 3DDA, 3DDE | Current common block, common block of the operand |
| 3DE2 | String-length marker from the scanner; 3DE4 to 3DE7 `.PHASE` state |
| 3DE9, 3DEA | Token length and text (18 characters scanned, 16 kept) |
| 3E11 | Error letter; 3E13 address; 3E1B bytes; 3E2A `C`; 3E2B `+`; 3E31 title; 3E81 subtitle |
| 3EBD to 3ED5 | Expression state: external+offset, mode, link-item buffer (max 63 bytes) at 3ED5 |
| 3EC3, 3EC4 | REL bit accumulator |
| 3FFA, 3FFB | Macro nesting depth, inside a macro body |
| 4088 to 4092 | Switches: Z80/8080 4088, list 4089, octal 408F, `/C` 408C, `/X` 408D, object 408B, `/M` 4091 |

## M80 routines in `work/m80.dis`

| Address | Routine |
|---|---|
| 01DE | Statement loop. 0236 reads a line, 02CC parses a statement, 0452 finishes it (Q if text is left over) |
| 038B | Label definition (`:` and `::`); 0DDB defines a symbol and gives M or P |
| 03CF, 03F1 | Keyword dispatch. Pseudo-op handlers at 0A06, instruction classes at 09E8 |
| 049D to 04E5 | Error letters, in order: A C D E M N O P Q R U V X |
| 04E8 | Records an error. **The first error on a line wins** |
| 0515 | Keyword lookup; index by letter at 0598, `.` words separately, `$` words at 0592 |
| 0AEA, 0BB1, 0B55 | Character class, symbol character, token |
| 0C27 | Symbol lookup. One binary tree per bucket (0CDC): `$ . ? _`, digit-like, then letters |
| 0E74 to 1628 | Z80 instruction classes; the 8080 classes are in the same range |
| 164C, 16D9, 17D5 | Emit byte, emit byte operand, emit word operand |
| 192B, 197E | Write a listing line; decide whether to write it |
| 1A70, 1ADF | Page heading; decimal number |
| 1BA9, 1C46 | Write a REL special item; write one bit |
| 1C5C, 1CC3, 1D07 | Expression token, quoted string, number |
| 2010, 2053 | Operator names (4 characters each) and their codes |
| 2083 | Expression evaluator. Precedence at 22FB, operator dispatch at 2316 |
| 25CC | Appends to the link-item buffer |
| 267E, 26EF, 2708, 271D, 2C8E | ORG, ASEG, CSEG, DSEG, COMMON |
| 278D, 283E, 2883, 28D7 | DB, DC, DS, DW |
| 28EA to 2A32 | ENDIF, ELSE and the IF family |
| 2A89 to 2D27 | PUBLIC, TITLE, SUBTTL, NAME, listing controls, `.RADIX`, PAGE, `.REQUEST`, INCLUDE, EXTRN |
| 2D44, 2D78 | EQU, SET |
| 2DB2 | END: finishes a pass, writes the REL header or trailer, symbol table and totals |
| 2FFE to 3AED | Macro storage and expansion: REPT 3442, IRP 3594, MACRO 37AF, call 3892, LOCAL 381D, EXITM 350E, argument scan 328C |
| 395B, 3986 | `.PHASE`, `.DEPHASE` |
| 3B97 | Symbol table print |
| 4758 to 4AD7 | Command-line parser |
| 4B25 on | File I/O. PRN 512-byte buffer, REL 256, source 512 |

## Findings

- **Pass 1 prints only lines with error M, D, V or X**, to the console. Pass 2
  prints error lines on the console and in the listing.
- Q and similar warnings count separately: `Q` goes to the warning count, all
  other letters to the fatal count.
- Location column marks: space absolute, `'` code, `"` data, `!` common,
  `*` external.
- Modes combine by OR. `data - code` therefore becomes mode 3 (`!`) with an R
  error.
- `defl`, `cond` and other Z80 names work in 8080 mode when no 8080 keyword
  matches.
- A line whose first word is unknown is assembled as `DB`. A symbol name after
  that gives U.
- `ELSE` or `ENDIF` without `IF` gives C. The stray `ELSE` also turned off
  assembly for the rest of the file in probe T2.
- Local symbols are `..0000` upward. A missing macro argument is a single space
  in the expansion, so `ifb < >` is true.
- `DB 'ab'` with 2 or more characters emits text; in an expression, 2
  characters make a 16-bit value with the first character in the high byte.
- DB skips over the 8080 opcode form, so `db mvi` gives 06 with O and
  `mvi a,(jmp)` gives C3 with A.
- `.COMMENT`, false-conditional and macro-body lines follow the listing flags
  in 197E.
- Files are padded with whatever the output buffer held before (PRN and REL).
  The C version must reuse a buffer of the same size to match.
- The PRN ends with CR LF ^Z.

### REL file

- Pass 1 end writes: program name (2), entry names (0) in definition order,
  common sizes (5), data size (10), program size (13). Pass 2 writes the code.
  The end writes define-entry (7) and chain-external (6) items in symbol table
  order, end-program (14) with the start address, zero bits to a byte boundary,
  then end-file (15).
- Externals form chains: each reference holds the address of the previous one.
- `external + constant` writes item 9 before the word.
- Special item 4 carries expressions that the linker must evaluate. The B field
  starts with a letter:
  - `A` + operator: 1 store byte, 2 store word, 3 HIGH, 4 LOW, 5 NOT, 6 unary
    minus, 7 subtract, 8 add, 9 multiply, 10 divide, 11 MOD
  - `B` + external name
  - `C` + segment byte + 16-bit value, low byte first
- L80 3.44 accepts names of at most 7 characters (from um80's notes; not yet
  checked here).

- **The default is 8080 mode**; `/Z` or `.Z80` selects Z80.
- Mixed modes (`code + data`) make M80 use a code address as a common block; the
  REL file then selects a block named `>ky2W?` (`SYM_JUNK`).
- A missing operand has the value of the evaluator's top stack word, usually
  the operator's own entry (code in the high byte, 20H in the low byte).
- `EXTRN` of a name that is already public or known clears its external flag.
- Not reproduced: `PUBLIC` with no name damages the original's symbol table and
  prints memory contents. Ours gives only the A error.

- `IFDEF` with no name is true, because the original tests the zero length.
- A REPT or IRP body that starts with a `;;` line makes the original store a
  comment of random memory, shown only by `.LALL` (and possibly damaging the
  first arguments). Not reproduced: ours drops the line.
- Calling a macro whose definition was never finished makes the original read
  random memory. Ours treats it as empty.
- After a fatal message the original leaves empty REL and PRN files. Ours
  removes them; `compare.py` allows for this.
- A parameter named like an operation (`name macro q` inside a macro with a
  parameter `name`) hides the MACRO, so the first ENDM ends the outer one.

- **D is never reported.** The only call (1F34) tests a bit that was masked off
  just before.
- `ORG` in a common block, with an address from a different block, leaves a word
  on the stack and jumps to it. The original crashes; ours gives R.
- A quote as the last character after a comma (`db 1,'`) makes the original loop
  forever. Ours gives O and goes on. This is the only hang that the random
  tests found.
- INCLUDE and MACLIB names are not converted to upper case, so the original
  cannot find a file named in lower case. Ours ignores case. A path and `-I`
  directories are host additions.
- An unfinished last line is ignored when ^Z follows it. Ours completes such a
  line only if the file has no ^Z.
- After `.PASS2` in pass 1, new symbols are tested for `.XCREF` in memory that
  was never written. `altair.py` clears memory before each command so that
  results can be repeated.
- `/M` shows in the REL file, not in the listing.
- Command line: a device matches on its first three letters, one drive or
  device is allowed, a drive alone asks for a listing, and `/` may end the
  source. A command error leads to the `*` prompt; ours exits with status 2.
  The prompt keeps old buffer contents, which fill the last records.

## C design for M80

- One `m80_t` holds all state; `include/macro80/m80.h` declares every module
  and gives original addresses in brackets. Files: `m80_scan.c`, `m80_sym.c`
  (written, compile cleanly, untested), then `m80_tables.c`, `m80_expr.c`,
  `m80_insn.c`, `m80_emit.c`, `m80_list.c`, `m80_pseudo.c`, `m80_macro.c`,
  `m80_asm.c`, `m80_io.c`, `m80_cli.c`, `m80_main.c`.
- Port the logic routine by routine; do not redesign it. Error cases depend on
  leftover register values.
- **Expression evaluator** (l2083 to l264c): keep the original's stack of
  16-bit words. An operand is `[common if mode 3] value (0100H+mode)`, an
  operator is `(code<<8)+mode`, the start marker is `0020H`. Port l2166, l218e,
  l22aa and l223f as functions on that stack.
- **Operator codes** (the name table is stored in reverse order of the comments
  in M80.txt): OR 4, XOR 5, AND 6, NOT 7, + 8, - 9, * 0A, / 0B, MOD 0C, SHL 0D,
  SHR 0E, EQ 0F, NE 10, LT 11, LE 12, GT 13, GE 14, LOW 15, HIGH 16, unary
  minus 17, 8080 opcode operands 18 to 1D, TYPE 1E, NUL FF. The handler for a
  code is entry `code-4` of l231a. Comparisons are unsigned.
- **Line sources.** The original keeps return addresses on the CPU stack. In C
  this is an array of `m80_frame_t`, each with a reader (file, REPT, IRP, MACRO)
  and a processor (statement, three definition collectors, .COMMENT, EXITM).
- **Handlers return `result_t`:** `R_CHECK` = l0452 (Q if text is left),
  `R_DONE` = l046b/l046c/l345e, `R_SKIP` = l01de (EXITM skipping, not listed),
  `R_END`.
- **Macro bodies** are growable buffers, mutable because IRP increments the
  argument codes in place (l31ee), and never freed before the pass ends because
  a macro may redefine itself while it runs.
- **Argument lists** keep the original layout in a byte array that grows
  downward (l328c, l3269, l302e). The search for a parameter skips bytes until
  one is below 7, so long parameter names after the first are missed.
- **Stack overflow** is emulated (verified: 72 nested calls, 98 with `/P`, 32
  with an IRP in each): T = 256*(P+2) bytes with P = 1 plus each `/P`; used = 4 + frames (macro
  and REPT 10, IRP 12) + 30 + 4 to 6. The symbol table has no size limit.
- Commands: the CP/M form if an argument contains `=`; otherwise
  `m80 [options] SOURCE` with host paths. No arguments: prompt with `*`. Drive
  letters are ignored. Default extensions are upper case and lookup ignores
  case, as in drasm. Listing only on request, as in M80.
- Host text with LF only is read as CR LF, and a missing last newline is added.
  Text that already has CRs is read unchanged.

### Quirks found in the listing, not all probed yet

- l0236 stores the CR twice, so TITLE's extra scan is harmless on file lines
  but can see stale text on macro lines (l33d8 stores one CR).
- `relocatable * 2` loses the relocation (the multiply loop clears C);
  `2 * relocatable` keeps it.
- LOW and HIGH always set the extension-link flag, even for absolute values.
- `.XCREF name` sets bit 6 of cc1. In Z80 mode that zeroes the low byte of the
  symbol, and the symbol-table print then skips its REL items.
- ELSE after a false IF leaves `else_seen` at 0 (l2931).
- An argument followed by blank and comma gives an extra empty argument.
- After `&param` inside a string, string mode ends (B is overwritten, l3164).
- An empty macro argument puts a NUL in the line; the scanner skips NULs.
- RDR: is always a command error.

## L80: findings

Checked against the real L80 with `work/l80/probe.py`, unless marked (read), which
means taken from the listing only.

- **The output depends on L80's memory layout**, so the port must keep it:
  - One 128-byte buffer (`mDMA`) serves the REL input and the COM, HEX and SYM
    output. The last record of `O1.COM` is padded with bytes of the last REL
    file; the last record of the SYM file is padded with bytes of the COM or HEX.
  - `DS` areas can hold leftovers of code that L80 moved while it linked. They
    depend on the top of memory (the word at 0006). With `/D`, they do not
    depend on what memory held before. With `/P:100` alone they can
    (`~/src/mbasic2025/docs/building.md`); not probed here.
  - `Bytes Free` is the lowest free space seen, so it depends on both.
- **MBASIC reference files.** `~/src/mbasic2025/mbasic_521/com/mbasic.com` is
  Microsoft's file. The real L80 here (0006 = B906) gives the same 24,320 bytes
  except 5D6F and 5D71 to 5D74, inside the `ds 7` at the end of INIT; under
  cpmemu all bytes match, according to `building.md`.
  `altairsim/MBASIC.COM` is **not** a target: 1,213 bytes in its `DS` areas
  differ from the real link, and long runs of them are M80.COM's code.
  The genuine COM and SYM for 0006 = B906 are in `work/l80/genuine/`
  (6,824 bytes free).
- `/N` takes the last file name parsed, also when that name comes before other
  modules (`A,O1/N,B/E`), and that file is not loaded. Without `/E` or `/G`
  nothing is written and L80 returns to `*`.
- Without `/N` nothing is written; `/E` only leaves the program in memory for
  `SAVE`. The last number in `[start end pages]` is the page count for that.
- The rest of a command after `/E` still runs: `A,B/E,C` loads C.
- `/R` in a command starts again from nothing, and drops the rest of the line.
- Blanks inside a name are skipped: `A B` is `AB`. A name is up to 11 characters
  and runs on into the extension (read).
- `A;B` gives `?Command Error`. A missing file gives `?NOFILE  Not Found`
  (name up to the first blank, that blank, then the message).
- `/E` without files: `?Nothing Loaded`. `/G` without a start address:
  `?No Start Address`. `/E:NOPE`: `?Start symbol - NOPE - undefined`.
- `/P` or `/D` that puts the program where L80 runs asks `Origin above loader
  memory, move anyway(Y or N)?` (or `below`). This comes after the files are
  written.
- COM file: starts at 100H. If the program starts at or above 103H and below
  180H, a `JMP start` goes at 100H. At or above 180H, a small mover is written
  at 100H and the program follows at 180H (`/P:200` probe). With no start
  address, or start 100H, the gap is zeros and there is no jump.
- A module larger than the first in a COMMON gives `%2nd COMMON Larger /BLK/`.
  Duplicate names give `%Mult. Def. Global SUB`. Neither stops the link.

### Traps in `work/ref/L80.txt`

- The names `.Xopt` and `.Yopt` are right, but two comments on them are not:
  `/X` writes HEX, `/Y` writes the SYM file.
- `LoadREL` does not load; with `l0bd1` it is the map and totals printer
  (carry set: totals and undefined names; carry clear: full map).
- Overlapping instructions: `.ORI` before an `scf` makes a second entry with
  carry clear. `.JPC` before `ld a,n` skips that load, so `l1b00`, `l1b03`,
  `l1b06` and `l1b09` enter `l1b0b` with A = 6, 4, 2 and 0.
- `StartNormalError`, `StartFatalError`, `EndError` and `InteractiveMode` are
  M80dotNet additions, as are the `_MODS` parts. Assemble with V3.43 false in
  mind (two `inc hl` and one `dec de` drop out).
- Labels near the end of the listing are 2 bytes above the binary: the free
  memory starts at **2AD1**, not 2AD3.

## C design for L80

- **Emulate the 64 KB memory.** `l80_t` has `uint8_t mem[65536]`, and all buffer
  pointers are `uint16_t` addresses in it. Port the routines with 16-bit
  arithmetic and return the flags as `bool`. This gives the leftovers, the
  table moves, `?Out of memory` and `Bytes Free` without special cases.
  Only the work areas live in `mem`; variables, FCBs and `mDMA` are C members.
- **Layout constants** are members, not macros: `base` = 2AD1 and `top` = the
  word at 0006. `--top HHHH` sets the second. The golden tests use `--top B906`,
  the simulator's value; the default will be a large CP/M system (choose it when
  MBASIC matches Microsoft's file).
- Files: `include/macro80/l80.h`; `l80_mem.c` (areas, moves, address mapping),
  `l80_rel.c` (bit stream), `l80_sym.c` (symbol table, map, SYM file),
  `l80_link.c` (link items, fixups), `l80_fix.c` (end of module, end of link,
  expressions), `l80_out.c` (COM, HEX, overlay files), `l80_cmd.c` (parser,
  `/P` and `/D`, session), `l80_cli.c`, `l80_main.c`. Use `m80_io.c` helpers for
  finding files without regard to case; move them to a shared file.

### Areas

Four areas, two growing up and two growing down. `end` and `start` are parallel
arrays, indexed by A or C = 0, 2, 4, 6 in the original:

| Index | Area | start | end | Grows |
|---|---|---|---|---|
| 0 | Data; without `/D` also all finished modules | `topw1` | `topw2` | up |
| 2 | Program | `topw3` | `topw4` | up |
| 4 | Fixup entries, 5 bytes each | `TopExpr` | `CurExpr` | down |
| 6 | Symbols | `CurSym` | `SymBase` | down |

At the start: areas 0 and 2 at `base`; `SymBase` = top - 1 - 250; `CurExpr` =
`SymBase` - 2048. `grow(index, limit)` = `l1b0b`. If there is no room, `l1b7e`
shares out the free space (`l1ca0` total, `l1cf7` new sizes) and moves areas;
`l1d73` corrects the pointers into area 2 (`PRGpt`, `ABSpt`, `l20b8`).

Target addresses are separate, also indexed 0 and 2: `_prog`/`resv1` = address
of the start of areas 0 and 2, `resv4`/`resv3` = address of the current module's
data and program. `AddrTab` maps segment to address for relocation (order:
common, data, program, absolute). `l1e21` maps buffer to target,
`l1e5e` target to buffer.

`wrkb12` = 1 once `/D` was given (areas 0 and 2 stay apart). `SegFlg` = 1 from
the start of a module until its size item (10 or 13) when `/D` was not given:
the program part has no final address yet, so all fixups are queued. `l191a`
ends that state, moves the code and runs the queue.

### Fixup entries

Flag byte, value high, low, location high, low, going down in memory. In the
flag, bit 7 = value is final (else add `resv1`), bit 6 = the same for the
location (`l1a4f`); bits 0 to 2 choose the handler (`l190a`):

| Type | Meaning |
|---|---|
| 0 | Store a word, only over FFFF; else `%%Bad fixup offset entry` |
| 1 | Fill a chain |
| 2 | Chain of an external: fill it if known, else join it to the symbol's chain |
| 3 | Define a symbol and fill its chain |
| 4, 5 | External + offset, external - offset: kept to the end of the link |
| 6 | COBOL overlay segment (special item `5`) |
| 7 | Expression step: kept to the end of the link |

Kept entries are written back with flag C0H + type and handled at `l094d`.
Expression steps: 0 push (80H = value at a symbol), 1 store byte, 2 store word,
3 HIGH, 4 LOW, 5 NOT, 6 minus, 7 to 11 subtract, add, multiply, divide, MOD.
Division by zero gives 0. A stack that is too short, or not empty after a store
or at the end, gives `?Illegal Polish Exp`. The original uses the CPU stack; use
an array with the count in `ExprCnt`.

### Symbols

From high to low address: flag byte, value (low byte first going down), name;
a COMMON has 2 more bytes for its size. Flag: bits 0 to 2 length, 40H public,
80H COMMON, 20H library request, 10H already printed. `SaveLabel` finds or
appends; the map prints sorted (`l0d02`), the SYM file in table order, 4 a line.
Names starting with `#` are dropped before each module (`l0eb6`).
`$MEMRY`, `$$PROG` and `$COMNM` are filled in at the end of the link (`l08c3`).

### Routines

| Label | Routine |
|---|---|
| `nxdeltst` to `level2` | Command loop: name, switches, then the action for that item |
| `tsttokmore`, `prgorg`, `dataorg` | `/P`, `/D`, `/N` |
| `strtlink`, `rdloop` | Load, or search a library (`/S`) for undefined names |
| `l06e5`, `l058e` | Overlap checks: `%Overlaying`, `?Intersecting` |
| `l083a` | End of link: library requests, totals, special symbols, kept fixups, files |
| `BegLoad` | Start of a module; clears free memory in areas 0 and 2 |
| `RdRELloop`, `LinkTab` | Item loop and the 16 link items |
| `Byt.Seg`, `Adr.Seg` | Store a byte, a relocatable word |
| `LnkItm.E`, `l14a5` | End of module: joins areas 0 and 2 when `/D` was not given |
| `l2113`, `l230b` | Before a move: loader-memory question; swaps areas |
| `PrepFO`, `WriteFO` | COM or HEX, then SYM |
| `Spc???` | Special item `H`: common runtime header file |
| `COBOL`, `l281e`, `l28a5` | Overlay segments, files `MODNAME.Vnn` |

### Host behaviour

- CP/M form, `L80 A,B,OUT/N/E`: used when an argument has a comma or ends in
  `/` and a switch, unless a file of that name exists. File names are found
  without regard to case.
- Host form, `l80 [options] FILE...`: `-o FILE`, `-p HEX`, `-d HEX`, `-l LIB`
  (as `/S`), `-m` map, `-y` SYM, `-x` HEX file, `-e NAME` start, `--top HEX`.
  It calls the same functions as the switches, never through text, so any path
  works. It ends with `/E`; without `-o` the output is named after the first
  file.
- No arguments: the `*` prompt. A CP/M command without `/E` or `/G` also goes on
  to the prompt, as the original does; end of input there exits.
- An error on the command line exits with status 2, as in M80. Warnings
  (`%...`) and undefined names keep status 0 in the CP/M form and give 1 in the
  host form.
- Nothing is put into memory and run: `/G` writes the files, prints
  `[Begin execution]` and exits. The loader-memory question is not asked.

### Tests

- `compare.py` gets an L80 mode: assemble the sources with our M80 (already
  equal to the original), link with both, compare COM, HEX, SYM and console.
- Cases: every switch, every link item (some need REL files made by a script:
  items 3, 4 types `A` `B` `C` `5` `H`, 8), each message, code before data
  sizes, chains across modules, `/S` with a library, `.REQUEST`, several `/P`
  and `/D` in one link, areas that must be moved (large modules).
- Vary the top of memory: `work/l80/top.py` shows how to give the real L80 a
  lower one (patch with `FILL`; `DEPOSIT` changes the program counter).
- MBASIC: equal to `work/l80/genuine/` with `--top B906`, and to Microsoft's
  `com/mbasic.com` with a larger top.
- Random links: random modules, switches and orders, through both.

## L80: status

- MBASIC: `--top B906` equals the real L80 here (COM and SYM). The default
  `--top F006` equals Microsoft's `com/mbasic.com` in all 24,320 bytes. Seven
  variants (no `/D`, no `/P`, HEX, lower tops) also match the real L80.
- `tests/golden/link.py [--genuine | --record] [FILE]`: 340 cases (193 L80, 93 LIB80, 49 CREF80, 5 M80 `LST:`) in
  `tests/golden/link/`; format in its docstring. In `make test` and CTest.
- `tests/golden/link_fuzz.py -s SEED -n SETS -j N -q`: random links. About
  3,700 so far. All match except links that the original damages itself
  (below). `-n 60 -j 6` takes about 25 s.
- `work/l80/damage.py`: damaged REL files through a sanitizer build of ours
  (env `L80`); 300 sets, no crash or hang.

**The three random links that stop the real L80 but not ours are explained**
(`work/l80/open-cases.txt`; seeds 5/57, 5/2, 6/29 of link_fuzz). A broken chain
leads to a stray write, and ours makes the same one: 02BC at CD01, 0112 at 0221,
0131 at CD07. In the simulator that is the BIOS or L80's own code, so the
original then crashes (`Bdos Err On A: Bad Sector`) or hangs. Not a fault of
altairsim. `work/l80/stray.py` shows these addresses before and after the link.
`link_fuzz.py` now builds ours with `-DL80_TRACE`, which reports such writes, and
counts these links apart from failures.

`tests/unit/test_l80.c`: scanner, areas, symbols, expressions, host form, CP/M
form, prompt and exit status.

Quirks found by the tests, all copied:
- The map lists only the first common block (its size overwrites the kind).
- After `/S` with no other switch on, the totals are not printed and undefined
  names are not counted, so `.REQUEST` libraries are not searched.
- `?Out of memory` comes when fewer than 256 bytes would be left.
- In M80: an external in `EXT*3+1` is lost and the word is 1 (`3*EXT` is right),
  and any division by an external gives `O`, but `MOD` does not.

Not copied: a wrong chain (data loaded twice into one common, `%Overlaying`,
addresses past FFFF) leads the original into its own code, where it hangs or
leaves stray bytes. Ours follows it through empty memory, and stops with
`?Loading Error` on a ring or `?Out of memory` on a damaged symbol table.
`/X/N:P` without `/D` and without a start address writes CP/M's page zero.
The simulated top must stay below B106: the CCP starts at B100.

## LIB80

**Status: done.** `src/lib80_{io,mod,list,cmd,cli,main}.c`, `lib80.h`. Ported
routine by routine from `work/ref/LIB80.txt`; numbers in brackets in the source
are addresses in `work/lib80.dis`. `mem[]` holds the work memory at the
original's addresses, as in L80. `--top` as in L80.

Tests: `tests/golden/link/lib*.txt` (93 cases; `link.py` picks the program from
the first word of the command), `tests/unit/test_lib80.c`, and
`tests/golden/lib_fuzz.py -s SEED -n SETS -j N` (random files and commands; run
several seeds at the same time, `-n 25 -j 2` each). All 14 MBASIC modules made
into a library match too. The manual is pages 44 to 47 of
`work/manuals/cref_lib_scan.pdf`; OCR text in `cref_lib_scan.txt`.

Host form: `lib80 -o LIB FILE[<MODULES>]...`, or `-l` / `-u` in place of `-o`;
`-O` octal. Quotes are needed around `<` and `>`. Status 1 if `-u` finds
undefined names, 2 for errors. The file is written at the end, so it can be one
of the inputs, and an error leaves the old one alone. An argument with `=`, `,`
or `/X` selects the CP/M form, unless there is a file of that name.

Quirks of the original, all copied in the CP/M form (for the manual):
- `LIB80 X=A,B` without `/E` or `/R` never closes the file: `X.LIB` keeps only
  complete 16 KB extents, usually nothing. Ours also warns on stderr. For the
  same reason the manual's own example, `TRANLIB.LIB/U` before `/E`, reads an
  empty file.
- **Any command without `/L` or `/U` starts a library if none is open.** So `/E`
  after `/R` replaces the finished library with an empty one.
- A new name while a library is open (`X=A`, then `Y=B`) loses everything,
  because CP/M then closes the wrong name. `?Library write error` after 16 KB.
- The delete before the rename forgets the last letter of the extension and
  takes it from the last input file. `X.LIB=A/E` therefore keeps `X.LIB`. With
  an extension that ends in another letter than the input's (`X.ABC=A/E` twice)
  the original leaves two directory entries of the same name; ours replaces the
  file.
- `X=X,B`: after the command's library is named X, the input X counts as already
  open, and is not read from its start.
- Modules are numbered in a byte. More than 255 in a file give a wrong result.
  Ours copies that with a warning; the host form refuses.
- An offset that leads to number 255 (`FIRST-2`) hangs the original. Ours says
  that the module was not found.
- `-` has no effect without a name: `<-2>` is module 2. `<1>` is a module
  *named* 1; the first module is `<+1>`.
- Item 8 (external minus offset) is read as if it had a name.
- The end of a file is not noticed; the last record comes again.
- After an error inside a range the next command goes on with that range.
- A second module of the same name can be read from the wrong address when memory
  is full (`libnum.txt`).

Not copied: in `/L` a module without a name should be shown by its number, but
the original prints parts of its own code. Ours prints the number.

A full disk was seen by accident in the random tests: `?Library write error`,
the same message as ours has.

## CREF80

**Status: done.** `src/cref80.c`, `cref80.h`; numbers in brackets in the source
are addresses in `work/cref80.dis` (made with `dis8080.py CREF80.COM 13a`; code
at 011C to 03D2 and 0A1A to 1015, the rest is data). The command parser and the
output buffer are the same code as in M80, so both programs now use
`src/cpm.c`, `cpm.h`. Tables are not in emulated memory: the result does not
depend on addresses.

Tests: `tests/golden/link/cref.txt` (49 cases), `tests/unit/test_cref80.c`,
`tests/golden/cref_fuzz.py -s SEED -n FILES -j N` (random `.CRF` files). The
MBASIC modules match too; BINTRP and F4 were cut to 100 KB, because their
listings do not fit on the simulated disk. In `link/`, `--- NAME.MAC/C` makes a
`.CRF` file, and `^A` in a `.CRF` file is a control character.

Host form: `cref80 [-o FILE] SOURCE[.CRF]`; `-o -` is the console. Status 0 or 2.
An argument with `=` selects the CP/M form. The manual is pages 34 and 35 of
`cref_lib_scan.pdf`.

The file: 1 and 2 start a name that the line uses or defines, 3 is the place for
the line number, 0 is the end. All else is copied.

For the manual:
- The default extension of the listing is `.PRN`; Microsoft's manual says `.LST`.
- `/L` does nothing; any other switch is an error.
- `=X.PRN` replaces its own source. The CP/M form does it; the host form refuses.
- The table has 12 numbers in a line, but 11 in the first line of the symbol
  that starts a new page, and pages of about 50 lines.
- Line numbers have 16 bits: 1 comes again after 65535 and 0.
- ^Z directly after a name does not end the file.

Not copied:
- At the prompt, a listing without symbols after another listing: the original
  shows a symbol of the one before, with wrong numbers. Ours has an empty table.
- The original does not check its memory, and a large file must destroy CP/M
  (from the listing, not tried). Ours has no limit.

`LST:` output of the original appears on the simulator's console, so it can be
compared. That was done for M80 too (`link/m80lst.txt`).

## Manuals

`docs/{m80,l80,lib80,cref80}-manual.md` and `.pdf`, `README.md`, and the sample
program in `docs/examples` (HELLO, PRINT, PDEC), which all four guides use.
`tools/build-docs.sh NAME` makes a PDF; `tools/toc.py` corrects the contents page
from the headings and the PDF; `tools/paginate.py` adds page numbers. The
listings in the guides are pasted output: if the sample or an output format
changes, paste them again.

Found while the guides were written, all the same in the originals:
- **Arithmetic on relocatable words is wrong without an error.** M80 leaves an
  expression to L80 only if the value is a byte or an external symbol is in it.
  `DW 2*T`, `DW A+B`, `DW -T`, `DW T/2` and `LXI H,HIGH T` are computed before
  the address is known and then relocated once.
- `/M` in an L80 command cancels its `/E` or `/G`: the map is printed, no file is
  written, and the prompt appears.
- `/P:100` without `/D` puts the data of the first module at 0100H, where the
  program starts.
- `MOV` and `MVI` as operands give the right byte and an O, also in Microsoft's
  own example.
- `$MEMRY` and `$$PROG` must be public in a module; L80 stores a word there.

## Plan and compact points

At each compact point: update the checkboxes and Findings here, make sure
everything needed is on disk, then `/compact` and say "continue with
M80-SPEC.md". For each stage read only the listed part of `work/ref/*.txt`
(find a label with `grep -n '^l2083:'`), not the whole file.

- [x] Research, oracle, commented listings
- [x] **1. M80 core.** Tables (l05cc to l0ac6), evaluator (l1c5c to l264c),
  instructions (l0e74 to l1642), emit and REL (l164c to l18c9, l1b83 to l1c5a),
  listing (l192b to l1b6a, l3b97 on), statement loop (l01de to l0500), simple
  pseudo-ops (l267e to l2db2), end of pass (l2db2 to l2fd0), I/O, command line,
  CMake and Make. Done when a file without macros matches PRN and REL.
  **COMPACT**
  **Status: done.** `make` and CMake both build without warnings.
  `tests/golden/compare.py tests/golden/cases/*.txt` (real M80 against ours:
  REL, PRN, console): 64 of 64. All 14 MBASIC modules match the genuine REL
  exactly, and the genuine PRN up to the ^Z (the reference PRN files were cut
  at the ^Z; ours pads the last 128-byte record as M80 does).
- [x] **2. M80 macros and conditionals.** l28ea to l2a88, l2ffe to l3aed.
  The MBASIC modules use no macros, so they do not test this. Done when
  macro cases in `tests/golden/cases/` match the real M80 (conditionals are
  already done). **COMPACT**
  **Status: done.** `cases/macro.txt` and `cases/operand.txt` added; see
  `tests/golden/compare.py`. MBASIC still matches.
- [x] **3. M80 tests.** Golden cases for every feature, error letter and quirk
  above; random differential tests against altairsim; unit tests. **COMPACT**
  **Status: done.** `make test` and CTest run the unit tests and 332 golden
  cases without a simulator. About 7,000 random programs
  were compared in this stage. The last 5,000, on new seeds and with a
  sanitizer build of ours, differ only through the bugs of the original that
  are listed above (`PUBLIC` with no name, `ORG` between common blocks, a quote
  after a comma at the end of a line).
  Not tested against the original: source from `TTY:`, a full disk. `LST:`
  output was tested in stage 6.
- [x] **4. L80.**
  - [x] Read L80.txt, probe the real L80, write the design. **COMPACT**
  - [x] Code (`src/l80_*.c`, `src/host.c`), golden cases, MBASIC targets.
  - [x] The three odd links, unit tests, last random links (1,680 links on seeds
    5, 7 and 8 without a failure). **COMPACT**
  - Original plan for this part: code and tests, following "C design for L80". Port one group of labels at
    a time from L80.txt. Done when MBASIC.COM matches both targets under
    "Tests". **COMPACT**
- [x] **5. LIB80.** LIB80.txt (39 KB) plus the scanned manual. **COMPACT**
  **Status: done.** See "LIB80".
- [x] **6. CREF80.** No listing exists; disassemble the 4 KB binary with
  `dis8080.py`. **COMPACT**
  **Status: done.** See "CREF80".
- [x] **7. Manuals and README** in the drasm house style.
  **Status: done.** See "Manuals". All stages are finished.
