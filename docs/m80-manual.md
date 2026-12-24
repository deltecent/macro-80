<div class="cover">
<div class="cover-pub">DELTEC ENTERPRISES LLC</div>
<div class="cover-title">MACRO-80 ASSEMBLER (M80)<br>USER'S GUIDE</div>
<div class="cover-copy">COPYRIGHT (c) 2026<br>DELTEC ENTERPRISES LLC</div>
</div>

<div class="notice">

Copyright (c) 2026 by Deltec Enterprises LLC. All rights reserved. No part of
this publication may be reproduced, transmitted, transcribed, stored in a
retrieval system, or translated into any language or computer language, in any
form or by any means, electronic, mechanical, magnetic, optical, chemical,
manual, or otherwise, without the prior written permission of Deltec
Enterprises LLC.

<div class="notice-head">Disclaimer</div>

Deltec Enterprises LLC makes no representations or warranties with respect to
the contents hereof and specifically disclaims any implied warranties of
merchantability or fitness for any particular purpose. Further, Deltec
Enterprises LLC reserves the right to revise this publication and to make
changes from time to time in the content hereof without obligation to notify
any person of such revision or changes.

<div class="notice-head">Compatibility</div>

M80 assembles 8080 and Z80 source programs into relocatable object modules and is
designed to reproduce the behavior of Microsoft MACRO-80, version 3.44, exactly.
Except for the way the assembler is started on a modern operating system (Section
1 and Appendix A), the language, the listing, and the object modules described in
this guide are those of MACRO-80.

MACRO-80, LINK-80, LIB-80 and CREF-80 are products of Microsoft. This program and
this guide are independent of Microsoft.

</div>

<div class="toc">

<div class="toc-title">Table of Contents</div>

<div class="toc-cols"><span class="toc-h">Section</span><span class="toc-h">Page</span></div>

<div class="toc-line l0"><span>1.  INTRODUCTION</span><span class="pg">1</span></div>
<div class="toc-line l0"><span>2.  PROGRAM FORMAT</span><span class="pg">3</span></div>
<div class="toc-line l1"><span>2.1.  Symbols</span><span class="pg">3</span></div>
<div class="toc-line l1"><span>2.2.  Numbers</span><span class="pg">4</span></div>
<div class="toc-line l1"><span>2.3.  Strings</span><span class="pg">4</span></div>
<div class="toc-line l0"><span>3.  EXPRESSIONS</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>3.1.  Operators</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>3.2.  Relocation</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>3.3.  External Symbols</span><span class="pg">7</span></div>
<div class="toc-line l1"><span>3.4.  Instructions as Operands</span><span class="pg">7</span></div>
<div class="toc-line l1"><span>3.5.  The TYPE Operator</span><span class="pg">7</span></div>
<div class="toc-line l0"><span>4.  MACHINE INSTRUCTIONS</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>4.1.  8080 Mode</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>4.2.  Z80 Mode</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>4.3.  Values of One Byte</span><span class="pg">9</span></div>
<div class="toc-line l0"><span>5.  DIRECTIVES</span><span class="pg">10</span></div>
<div class="toc-line l1"><span>5.1.  Segments and Location</span><span class="pg">12</span></div>
<div class="toc-line l1"><span>5.2.  Data</span><span class="pg">12</span></div>
<div class="toc-line l1"><span>5.3.  Values of Symbols</span><span class="pg">13</span></div>
<div class="toc-line l1"><span>5.4.  Modules</span><span class="pg">13</span></div>
<div class="toc-line l1"><span>5.5.  Including Other Files</span><span class="pg">13</span></div>
<div class="toc-line l1"><span>5.6.  Conditional Assembly</span><span class="pg">14</span></div>
<div class="toc-line l1"><span>5.7.  The Listing</span><span class="pg">14</span></div>
<div class="toc-line l1"><span>5.8.  Other Directives</span><span class="pg">15</span></div>
<div class="toc-line l0"><span>6.  MACROS</span><span class="pg">16</span></div>
<div class="toc-line l1"><span>6.1.  Defining and Calling</span><span class="pg">16</span></div>
<div class="toc-line l1"><span>6.2.  Arguments</span><span class="pg">16</span></div>
<div class="toc-line l1"><span>6.3.  Local Labels</span><span class="pg">17</span></div>
<div class="toc-line l1"><span>6.4.  Repeated Blocks</span><span class="pg">17</span></div>
<div class="toc-line l1"><span>6.5.  Leaving Early</span><span class="pg">18</span></div>
<div class="toc-line l1"><span>6.6.  Stack</span><span class="pg">18</span></div>
<div class="toc-line l1"><span>6.7.  The NUL Operator</span><span class="pg">18</span></div>
<div class="toc-line l0"><span>7.  OUTPUT</span><span class="pg">19</span></div>
<div class="toc-line l1"><span>7.1.  The Listing</span><span class="pg">19</span></div>
<div class="toc-line l1"><span>7.2.  The Object Module</span><span class="pg">19</span></div>
<div class="toc-line l1"><span>7.3.  Error Letters</span><span class="pg">19</span></div>
<div class="toc-line l1"><span>7.4.  Messages</span><span class="pg">20</span></div>
<div class="toc-line l0"><span>8.  A SAMPLE SESSION</span><span class="pg">21</span></div>
<div class="toc-line l0"><span>APPENDIX A.  INVOCATION ON A MODERN HOST</span><span class="pg">23</span></div>
<div class="toc-line l1"><span>A.1. The Host Form</span><span class="pg">23</span></div>
<div class="toc-line l1"><span>A.2. The CP/M Command</span><span class="pg">23</span></div>
<div class="toc-line l1"><span>A.3. The Prompt</span><span class="pg">24</span></div>
<div class="toc-line l1"><span>A.4. Files</span><span class="pg">24</span></div>
<div class="toc-line l1"><span>A.5. Exit Status</span><span class="pg">24</span></div>
<div class="toc-line l1"><span>A.6. Differences</span><span class="pg">24</span></div>

</div>

<div class="body">

# 1. INTRODUCTION

M80 reads an assembly language source file for the 8080 or the Z80 and produces
a relocatable object module and, on request, a listing. It has conditional
assembly, macros, and separate segments for code, data, and common storage. The
object module is not yet a program: the linking loader L80 joins one or more
modules, gives them their final addresses, and writes the file that runs.

The assembler is started from the command line by typing

```
m80 SOURCE
```

where `SOURCE` names a source file. The file type `.MAC` is assumed, so `m80
SORT` reads `SORT.MAC` and writes the object module `SORT.REL` beside it. If
the program has no errors, M80 prints

```
No Fatal error(s)
```

Three commands turn a source file into a program and run it under CP/M:

```
m80 SORT
l80 SORT
SORT
```

M80 writes no listing unless one is asked for. These options control the output
files and the assembly:

```
m80 [options] SOURCE[.MAC]
```

| Option | Effect |
|--------|--------|
| `-o FILE` | write the object module to `FILE` instead of `SOURCE.REL` |
| `-n` | write no object module |
| `-l` | write a listing, `SOURCE.PRN` |
| `-L FILE` | write the listing to `FILE`; `-` sends it to the console |
| `-c` | write a listing with cross-reference data, `SOURCE.CRF`, for CREF80 |
| `-8` | start with 8080 mnemonics (the default) |
| `-z` | start with Z80 mnemonics |
| `-O` | show addresses and code in octal in the listing |
| `-x` | do not list the lines of false conditionals (Section 5.7) |
| `-m` | fill the areas reserved by `DS` with zeros |
| `-p` | give macros another 256 bytes of stack; may be repeated |
| `-I DIR` | also look for `INCLUDE` files in `DIR`; may be repeated |

> **The one difference from CP/M MACRO-80 is here.** Under CP/M the assembler
> was started as `M80 object,listing=source/switches`. A modern operating system
> has long file names and paths, so M80 also accepts the options shown above.
> The original command is still accepted and is described in Appendix A.
> The language, the listing, and the object module are those of MACRO-80
> version 3.44.

# 2. PROGRAM FORMAT

A source file is a sequence of statements, one on each line, of the form

```
label:   operation   operand   ;comment
```

Any of the fields may be absent. A statement need not begin in column one, and
any number of blanks and tabs may stand between the fields. A line may hold up
to 130 characters.

The **label** is a symbol followed by a colon. It is given the current value of
the location counter. With two colons the label is also made public, so that
other modules can refer to it:

```
FOO::   RET
```

is the same as

```
        PUBLIC  FOO
FOO:    RET
```

The **operation** is a machine instruction, a directive, or the name of a macro.
M80 looks for a macro first, so a macro may replace an instruction. If the first
word of a statement is none of these, M80 treats the whole statement as the
operand of a `DB` directive. The statement

```
        1,2,3
```

is therefore correct and produces three bytes. A misspelled operation is
treated in the same way, and usually shows up as an undefined symbol, with the
error letter `U`.

The **comment** begins with a semicolon and runs to the end of the line. The
`.COMMENT` directive (Section 5.8) begins a comment of several lines.

The program ends with an `END` statement. If it is missing, M80 prints `%No END
statement` and assembles what it has read.

## 2.1. Symbols

A symbol is formed from letters, digits, and the characters

```
$   .   ?   @   _
```

and may not begin with a digit. Lower case letters are treated as upper case.
A symbol may be of any length, but only the first sixteen characters are
significant.

> **Public and external names are shorter.** An object module holds only the
> first six characters of a name. `STRINGIN` and `STRINGOUT` are different
> symbols inside one module, but L80 sees both as `STRING`.

The dollar sign on its own is the current value of the location counter, at the
beginning of the statement or, in a `DB` or `DW` with several operands, at the
operand itself.

The names of the 8080 and Z80 registers are reserved.

## 2.2. Numbers

A number is a sixteen-bit unsigned value. It begins with a digit. A letter at
the end tells its base:

| Form | Base |
|------|------|
| `nnnnB` | binary |
| `nnnnO` or `nnnnQ` | octal |
| `nnnnD` | decimal |
| `nnnnH` | hexadecimal |
| `X'nnnn'` | hexadecimal |
| `nnnn` | the current radix: decimal, unless `.RADIX` has changed it |

A hexadecimal number that would begin with a letter needs a zero in front, as in
`0FFH`. If a number is too large, only its low-order sixteen bits are kept.

When the current radix is 12 or more, a final `B` is a digit, and when it is 14
or more, a final `D` is a digit.

## 2.3. Strings

A string is enclosed in apostrophes or in quotation marks. The same mark is
included in the string by writing it twice, or by using the other mark around
the string:

```
        DB      'It''s'
        DB      "It's"
```

Within an expression a string may have one or two characters. One character has
the value of its ASCII code. With two characters, the first becomes the
high-order byte and the second the low-order byte, so that `'ab'` is `6162H`.
Longer strings are allowed only in `DB` and `DC`.

> **Note.** The CP/M assembler ASM and M80 put the characters of a two-character
> string in opposite orders.

# 3. EXPRESSIONS

An operand is an expression formed from symbols, numbers, and strings of one or
two characters, together with operators and parentheses. The arithmetic is done
on sixteen-bit values, and overflow is ignored.

## 3.1. Operators

The operators are listed from highest precedence to lowest. Operators on the
same line of the table have equal precedence and are applied from left to right.

| Operators | Meaning |
|-----------|---------|
| `LOW` `HIGH` `TYPE` unary `-` | low byte, high byte, kind of an operand, negative |
| `*` `/` `MOD` `SHL` `SHR` | multiply, divide, remainder, shift left, shift right |
| `+` `-` | add, subtract |
| `EQ` `NE` `LT` `LE` `GT` `GE` | comparisons |
| `NOT` | each bit inverted |
| `AND` | bit-by-bit AND |
| `OR` `XOR` | bit-by-bit OR and exclusive OR |

Thus `1+2 SHL 3` is `1+(2 SHL 3)`, or 17, and `NOT A EQ B` is `NOT (A EQ B)`.
Parentheses change the order. An operator that is a word must be separated from
its operands by a blank.

A comparison has the value `0FFFFH` if it is true and zero if it is false. It
compares unsigned values, so `0FFFFH GT 1` is true. Division, in contrast, is
signed: `-7/2` is `-3`. Division by zero is an error, `O`. A shift of more than
15 places gives zero.

`NUL` is a further operator, for use in macros. It is described in Section 6.7.

## 3.2. Relocation

The final address of a relocatable segment is not known to the assembler. M80
therefore notes for every value the segment to which it belongs. A value is
*absolute*, or relative to the *code* segment, to the *data* segment, or to a
*common* block. The listing shows this with a mark after the value (Section
7.1).

The following rules always give the expected result:

- An absolute value may be added to, or subtracted from, a relocatable value.
  The result is relocatable in the same segment.
- The difference between two values of the same segment is absolute.
- Two values of the same segment may be compared.
- All other operations are done on absolute values.

M80 accepts more than this. In two cases it puts the whole expression in the
object module and leaves the arithmetic to L80, which works it out when the
addresses are known:

- The value is a single byte, as in `MVI A,HIGH TABLE` or `DB LOW TABLE`.
- The expression has an external symbol, as in `DW 3*SIZE##` or `DW
  TABLE-SIZE##`.

The operators `+ - * / MOD HIGH LOW NOT` and unary minus may be used in this way.
`AND`, `OR`, `XOR`, `SHL` and `SHR` cannot be left to the loader. With a
relocatable operand they give the error `R`.

> **Caution.** For a *word* without an external symbol M80 does the arithmetic
> itself, before the address is known, and then relocates the result once. In
> `DW 2*TABLE`, `DW TABLE+OTHER`, `DW -TABLE`, `DW TABLE/2` and `LXI H,HIGH
> TABLE` the value in the finished program is wrong, and there is no error.
> Keep to the four rules above for words. To get the high byte of an address,
> use it as a byte.
>
> In a multiplication only the kind of the *right* operand counts. Write
> `3*SIZE##`; in `SIZE##*3` the external symbol is lost.
>
> This is how the original behaves, and M80 does the same.

## 3.3. External Symbols

An external symbol is defined in another module. It is declared with `EXTRN`, or
by writing `##` after its name:

```
        CALL    PRINT##
```

An external symbol may be used in an expression, alone or with a constant added
to it or subtracted from it. The larger expressions of Section 3.2 are possible
as well. Division by an external symbol is an error.

## 3.4. Instructions as Operands

In 8080 mode an instruction may stand in an expression. Its value is the first
byte of its code:

```
        MVI     B,(PUSH B)        ;C5H
        MVI     A,(JMP)           ;C3H
        DB      RST 3,INX H       ;DFH, 23H
```

Only the operands that are part of the first byte may be given, so `(CPI 5)` is
an error. `MOV` and `MVI` produce the correct byte, but M80 also marks the line
with the error `O`.

## 3.5. The TYPE Operator

`TYPE` gives a byte that describes its operand. It is useful in macros.

| Bits | Meaning |
|------|---------|
| 0 and 1 | 0 absolute, 1 code, 2 data, 3 common |
| 5 (`20H`) | the operand is defined in this module |
| 7 (`80H`) | the operand is external |

An undefined symbol has the type zero. It may be tested with `IF`, but a `DB` or
`DW` that stores the type of an undefined symbol gives the error `E`.

# 4. MACHINE INSTRUCTIONS

M80 starts in 8080 mode, with the Intel mnemonics. The `.Z80` directive, or the
`-z` option, selects the Zilog mnemonics, and `.8080` returns to those of Intel.
A program may change between them as often as it likes.

## 4.1. 8080 Mode

```
ACI  ADC  ADD  ADI  ANA  ANI  CALL CC   CM   CMA  CMC  CMP
CNC  CNZ  CP   CPE  CPI  CPO  CZ   DAA  DAD  DCR  DCX  DI
EI   HLT  IN   INR  INX  JC   JM   JMP  JNC  JNZ  JP   JPE
JPO  JZ   LDA  LDAX LHLD LXI  MOV  MVI  NOP  ORA  ORI  OUT
PCHL POP  PUSH RAL  RAR  RC   RET  RIM  RLC  RM   RNC  RNZ
RP   RPE  RPO  RRC  RST  RZ   SBB  SBI  SHLD SIM  SPHL STA
STAX STC  SUB  SUI  XCHG XRA  XRI  XTHL
```

`RIM` and `SIM` are instructions of the 8085.

## 4.2. Z80 Mode

```
ADC  ADD  AND  BIT  CALL CCF  CP   CPD  CPDR CPI  CPIR CPL
DAA  DEC  DI   DJNZ EI   EX   EXX  HALT IM   IN   INC  IND
INDR INI  INIR JP   JR   LD   LDD  LDDR LDI  LDIR NEG  NOP
OR   OTDR OTIR OUT  OUTD OUTI POP  PUSH RES  RET  RETI RETN
RL   RLA  RLC  RLCA RLD  RR   RRA  RRC  RRCA RRD  RST  SBC
SCF  SET  SLA  SRA  SRL  SUB  XOR
```

In Z80 mode `SET` is the instruction that sets a bit. Use `DEFL` or `ASET` to
give a symbol a new value; they work in both modes.

## 4.3. Values of One Byte

An operand of one byte must lie between 0 and 255, or between -256 and -1.
Any other value gives the error `A`, and the low-order byte is used.

# 5. DIRECTIVES

Directives control the assembly. This is the complete list. Names on the same
line of the table are synonyms.

| Directive | Purpose | Section |
|-----------|---------|---------|
| `ASEG` `CSEG` `DSEG` | select the absolute, code, or data segment | 5.1 |
| `COMMON` | select a common block | 5.1 |
| `ORG` | set the location counter | 5.1 |
| `.PHASE` `.DEPHASE` | assemble code that will run elsewhere | 5.1 |
| `DB` `DEFB` `DEFM` | define bytes | 5.2 |
| `DC` | define characters, the last with its high bit set | 5.2 |
| `DW` `DEFW` | define words | 5.2 |
| `DS` `DEFS` | reserve storage | 5.2 |
| `EQU` | give a symbol a permanent value | 5.3 |
| `SET` `DEFL` `ASET` | give a symbol a value that may change | 5.3 |
| `PUBLIC` `ENTRY` `GLOBAL` | make symbols known to other modules | 5.4 |
| `EXTRN` `EXT` `EXTERNAL` | declare symbols of other modules | 5.4 |
| `BYTE EXT` | declare external symbols of one byte | 5.4 |
| `NAME` | name the module | 5.4 |
| `.REQUEST` | ask the loader to search a library | 5.4 |
| `END` | end the program | 5.4 |
| `INCLUDE` `$INCLUDE` `MACLIB` | read another source file | 5.5 |
| `IF` and others | conditional assembly | 5.6 |
| `TITLE` `SUBTTL` `$TITLE` | headings of the listing | 5.7 |
| `PAGE` `$EJECT` | start a new page | 5.7 |
| `.LIST` `.XLIST` | turn the listing on and off | 5.7 |
| `.SFCOND` `.LFCOND` `.TFCOND` | listing of false conditionals | 5.7 |
| `.LALL` `.XALL` `.SALL` | listing of macros | 5.7 |
| `.CREF` `.XCREF` | control the cross-reference data | 5.7 |
| `.8080` `.Z80` | select the instruction set | 4 |
| `.RADIX` | set the base of numbers | 5.8 |
| `.COMMENT` | comment of several lines | 5.8 |
| `.PRINTX` | print a message during assembly | 5.8 |
| `MACRO` and others | macros and repeated blocks | 6 |

## 5.1. Segments and Location

A module has an absolute segment, a code segment, a data segment, and any number
of common blocks. Each has its own location counter. Assembly starts in the code
segment.

```
        ASEG
        CSEG
        DSEG
```

select a segment. They have no operand. The location counter goes on from where
that segment was left, or from zero the first time.

The code and data segments are placed in memory by L80, so a program normally
keeps its instructions in `CSEG` and its variables in `DSEG`. Code in `ASEG`
stays at the address at which it was assembled. Follow `ASEG` with an `ORG`: the
absolute segment begins at zero, where CP/M keeps its own data.

```
        COMMON  /name/
```

selects a common block. All modules that use the same name share the same
storage, as in FORTRAN. The location counter is set to the start of the block
each time. The name may be left out, as in `COMMON //`, for blank common.

```
        ORG     expression
```

sets the location counter. The symbols in the expression must have been defined
before. The value must be absolute or belong to the current segment. In a
relocatable segment an absolute value counts from the start of that segment.

```
        .PHASE  expression
        ...
        .DEPHASE
```

assembles code that is loaded in one place but will be moved to another before
it runs. The labels between the two directives have the addresses at which the
code will run, beginning with the value of the expression. The code itself goes
to the current segment as usual.

## 5.2. Data

```
        DB      operand,operand,...
```

stores bytes. Each operand is an expression with a value of one byte or a
string of any length.

```
        DC      'string'
```

stores the characters of a string and sets the high-order bit of the last one.

```
        DW      expression,expression,...
```

stores words, the low-order byte first.

```
        DS      expression
        DS      expression,value
```

reserves the given number of bytes. The symbols in the expression must have been
defined before. The first form leaves the contents undefined, unless the `-m`
option is given, which fills the area with zeros. The second form fills it with
`value`.

## 5.3. Values of Symbols

```
name    EQU     expression
```

gives the symbol a value for the whole program. A second `EQU` with a different
value is the error `M`. The value cannot be external.

```
name    SET     expression
```

gives the symbol a value that a later `SET` may change. `ASET` and `DEFL` have
the same effect.

## 5.4. Modules

```
        PUBLIC  name,name,...
        EXTRN   name,name,...
```

`PUBLIC` makes symbols of this module known to others, and `EXTRN` declares
symbols that another module makes public. A label followed by two colons is
public, and a symbol followed by `##` is external, without a directive.

`BYTE EXT name` declares an external symbol whose value is a single byte, for
use in instructions such as `MVI`.

```
        NAME    ('name')
```

gives the module its name, of which six characters are kept. Without `NAME` the
first word of the title is used, up to six characters, and without a title the
name of the source file.

```
        .REQUEST name,name,...
```

tells L80 to search the library files with these names if any symbols are still
undefined at the end of the link. A name has at most seven characters, with no
drive or file type.

```
        END     expression
```

ends the program. The expression, if present, is the start address. One module
of a program, the main program, should have a start address.

## 5.5. Including Other Files

```
        INCLUDE filename
```

assembles the lines of another file at this place. The type `.MAC` is assumed.
An included file cannot include another. In the listing its lines are marked
with `C`.

M80 looks for the file in the directory of the source file, then in the current
directory, and then in the directories given with `-I`. Upper and lower case
make no difference in the name.

## 5.6. Conditional Assembly

```
        IFxx    argument
        ...
        ELSE
        ...
        ENDIF
```

The first group of lines is assembled if the condition is true, and the second
if it is false. `ELSE` and its lines may be left out. `ENDC` is a synonym of
`ENDIF`. Conditionals may be placed inside one another.

| Condition | True if |
|-----------|---------|
| `IF` *expression*, `IFT`, `COND` | the value is not zero |
| `IFE` *expression*, `IFF` | the value is zero |
| `IF1` | this is the first pass |
| `IF2` | this is the second pass |
| `IFDEF` *symbol* | the symbol is defined, external, or the name of a macro |
| `IFNDEF` *symbol* | it is none of these |
| `IFB <`*text*`>` | there is nothing between the brackets |
| `IFNB <`*text*`>` | there is something between the brackets |
| `IFIDN <`*text*`>,<`*text*`>` | the two texts are identical |
| `IFDIF <`*text*`>,<`*text*`>` | the two texts differ |

The angle brackets are required. The symbols in the expression must have been
defined before, and the value must be absolute.

> **Notes.** The original has some peculiarities here, and M80 copies them.
> `IFDEF` without a symbol is true. `IFIDN <>,<>` is false, although the texts
> are the same. An `ELSE` without an `IF` gives the error `C` and also turns off
> assembly until the next `ENDIF`.

## 5.7. The Listing

`TITLE` *text* gives the first line of each page, up to 79 characters. `SUBTTL`
*text* gives the second line, up to 59. `$TITLE('text')` also sets the second
line. A title that is on the first line of the program appears on the first
page.

`PAGE` starts a new page, and `PAGE` *expression* also sets the length of the
pages, from 10 to 255 lines. The normal page has 56 lines of the program and
three lines of heading.

`.XLIST` turns the listing off, and `.LIST` turns it on again. Lines with errors
are always listed.

`.SFCOND` suppresses the lines of false conditionals, and `.LFCOND` lists them.
`.TFCOND` changes to the opposite of the initial setting, and each further
`.TFCOND` changes it back. The initial setting is to list them, or, with the
`-x` option, not to list them.

Three directives control the listing of macros and repeated blocks:

| Directive | Effect |
|-----------|--------|
| `.XALL` | list the lines that produce code (the default) |
| `.LALL` | list all lines |
| `.SALL` | list only the call, not the lines that it produces |

`.XCREF` stops the collection of cross-reference data, and `.CREF` starts it
again. `.XCREF` *name,name,...* leaves these symbols out of the symbol table and
the cross reference.

> **Caution.** In Z80 mode, a symbol that was named in `.XCREF` loses the
> low-order byte of its value, and if it is public or external the loader does
> not see it. This is an error of the original, which M80 copies. Do not use
> `.XCREF` with names in Z80 programs.

## 5.8. Other Directives

```
        .RADIX  expression
```

sets the base of numbers that have no letter at the end, from 2 to 16. The
expression itself is always read as decimal.

```
        .COMMENT * any text
        any text *
```

The first character that is not blank marks the end of the comment. All text up
to the line with the next such character is ignored.

```
        .PRINTX /text/
```

prints the text on the console, with its delimiters, in both passes. Place it
between `IF1` or `IF2` and `ENDIF` to print it once.

# 6. MACROS

A macro is a group of statements with a name. When the name is used as an
operation, M80 assembles the statements in its place, with the arguments of the
call put into them.

## 6.1. Defining and Calling

```
name    MACRO   parameter,parameter,...
        ...
        ENDM
```

defines a macro, and

```
        name    argument,argument,...
```

calls it. The macro of the sample program in Section 8 is

```
SAY     MACRO   TEXT            ;;print a line of text
        LOCAL   MSG
        DSEG
MSG:    DB      TEXT,13,10,0
        CSEG
        LXI     H,MSG
        CALL    PRINT
        ENDM
```

and it is called with

```
        SAY     'HELLO, WORLD'
```

Extra arguments are ignored, and missing ones are empty. A macro may call other
macros, may define macros, and may be defined again. A macro must be defined
before it is called.

A parameter is always recognized as such in the body. If a parameter is called
`A`, the register `A` cannot be used in that macro.

## 6.2. Arguments

Arguments are separated by commas. Blanks around an argument are dropped. To
include a comma or a blank, enclose the argument in angle brackets or, for a
string, in quotes:

```
        SEND    <1,2,3>,'A, B'
```

One pair of brackets is removed each time an argument is used. The characters
below have a special meaning:

| Character | Meaning |
|-----------|---------|
| `!` | in an argument: the next character is taken literally, as in `!;` |
| `%` | in an argument: use the value of the expression, as a number in the current radix, instead of its text |
| `&` | in the body: joins text and a parameter |
| `;;` | in the body: begins a comment that is not kept with the macro |

Inside a string a parameter is replaced only if an `&` stands before it:

```
ERRGEN  MACRO   X
ERR&X:  DB      'Error &X',0
        ENDM

        ERRGEN  7
```

produces

```
ERR7:   DB      'Error 7',0
```

## 6.3. Local Labels

```
        LOCAL   name,name,...
```

must come first in the body. Each time the macro is called, every name in the
list is replaced by a new symbol: `..0000`, `..0001`, and so on, in hexadecimal.
A macro with a label can then be called more than once. A program should not use
symbols of this form itself.

## 6.4. Repeated Blocks

```
        REPT    expression
        ...
        ENDM
```

assembles the lines the given number of times.

```
        IRP     parameter,<argument,argument,...>
        ...
        ENDM
```

assembles the lines once for each argument, with the parameter replaced by it.
An empty list, `<>`, assembles them once with an empty parameter.

```
        IRPC    parameter,string
        ...
        ENDM
```

assembles the lines once for each character of the string.

The following blocks produce the same three bytes:

```
X       SET     0
        REPT    3
X       SET     X+1
        DB      X
        ENDM

        IRP     Y,<1,2,3>
        DB      Y
        ENDM

        IRPC    Z,123
        DB      Z
        ENDM
```

## 6.5. Leaving Early

`EXITM` ends the current macro or repeated block at once. It is normally placed
in a conditional. If the block is inside another one, the outer one goes on.

## 6.6. Stack

Macros that are called by other macros use the stack of the original program,
which is small. M80 has the same limit. Without the option `-p` a macro can be
nested to a depth of about 72 calls, and each `-p` adds about 26. If the limit
is reached M80 stops with

```
?Stack overflow, try more P switches
```

## 6.7. The NUL Operator

`NUL` *argument* is true if nothing follows it on the line. In a macro it tests
whether a parameter is empty:

```
        IF      NUL X
```

`IFB <X>` does the same and is easier to read.

# 7. OUTPUT

## 7.1. The Listing

A line of the listing holds an error letter, the address, up to four bytes of
code, and the source line. If a line produces more than four bytes, the rest are
shown on further lines.

```
  0000'   31 0031"              START:  LXI     SP,STACK
```

Addresses and words are printed with the high-order byte first, although the
low-order byte comes first in memory. The mark after a value shows where it
belongs:

| Mark | Meaning |
|------|---------|
| (blank) | absolute |
| `'` | code segment |
| `"` | data segment |
| `!` | common block |
| `*` | external |

Before the source text, `+` marks a line produced by a macro or a repeated
block, and `C` marks a line of an included file.

The symbol table follows the program. It begins with the names of the macros.
Each symbol is shown after its value and mark. `I` marks a public symbol, `U` an
undefined one, and `C` a common block, whose value is its size. The number shown
with an external symbol is the address of the last place that uses it.

## 7.2. The Object Module

The object module has the type `.REL`. It contains the code together with the
information that L80 needs to move and join it. Its format is described in the
L80 User's Guide.

## 7.3. Error Letters

A line with an error is marked with a letter in the first column. It is also
printed on the console, with the listing or without it. Only the first error of
a line is shown.

| Letter | Meaning |
|--------|---------|
| `A` | argument error: wrong form, or a value out of range |
| `C` | conditional error: `ELSE` or `ENDIF` without `IF`, or a second `ELSE` |
| `E` | an external value where none is allowed |
| `M` | symbol defined more than once |
| `N` | wrong digit in a number |
| `O` | unknown operation, or a mistake in the form of a statement |
| `P` | phase error: a label has a different value in the second pass |
| `Q` | questionable: something is left over on the line |
| `R` | wrong use of relocatable values |
| `U` | undefined symbol |
| `V` | value not known in the first pass, or `INCLUDE` file not found |

`Q` is only a warning. All others are fatal errors: the object module is
written, but it should not be used.

Microsoft's manual also lists the letter `D`, for the use of a symbol that is
defined twice. MACRO-80 3.44 never prints it, and M80 does not either.

## 7.4. Messages

At the end M80 prints the number of errors, for example

```
2 Fatal error(s),1 Warning(s)
```

| Message | Cause |
|---------|-------|
| `%No END statement` | the source file ended without `END` |
| `Unterminated Conditional` | an `ENDIF` is missing |
| `Unterminated REPT/IRP/IRPC/MACRO` | an `ENDM` is missing |
| `?File not found` | the source file does not exist |
| `?Can't enter file` | an output file could not be created |
| `DISK   FULL` | an output file could not be written |
| `?Symbol table full` | the arguments of nested macros are too long |
| `?Stack overflow, try more P switches` | macros are nested too deeply (Section 6.6) |
| `?Command error` | a CP/M command was not understood (Appendix A) |

The last six end the assembly. M80 then removes its unfinished output files.

# 8. A SAMPLE SESSION

The program `HELLO.MAC` prints a greeting and the sum of two numbers. It uses
two subroutines, `PRINT` and `PDEC`, that are in other modules. The three source
files are in the directory `docs/examples`. The L80, LIB80, and CREF80 guides
use the same program.

The command

```
m80 -l HELLO
```

writes `HELLO.REL` and the listing `HELLO.PRN`:

```
HELLO - A SAMPLE PROGRAM        MACRO-80 3.44   09-Dec-81       PAGE    1

                                        TITLE   HELLO - A SAMPLE PROGRAM
                                ; Print a greeting and a sum.
                                        EXTRN   PRINT,PDEC
  0000                          BOOT    EQU     0               ;return to CP/M
                                
                                SAY     MACRO   TEXT            ;;print a line of text
                                        LOCAL   MSG
                                        DSEG
                                MSG:    DB      TEXT,13,10,0
                                        CSEG
                                        LXI     H,MSG
                                        CALL    PRINT
                                        ENDM
                                
  0000'   31 0031"              START:  LXI     SP,STACK
                                        SAY     'HELLO, WORLD'
  0003'                   +             DSEG
  0000"   48 45 4C 4C     +     ..0000: DB      'HELLO, WORLD',13,10,0
  0004"   4F 2C 20 57     +     
  0008"   4F 52 4C 44     +     
  000C"   0D 0A 00        +     
  000F"                   +             CSEG
  0003'   21 0000"        +             LXI     H,..0000
  0006'   CD 0000*        +             CALL    PRINT
  0009'   2A 000F"                      LHLD    COUNT
  000C'   11 003A                       LXI     D,58
  000F'   19                            DAD     D               ;HL = 100
  0010'   CD 0000*                      CALL    PDEC
  0013'   C3 0000                       JMP     BOOT
                                
  0016'                                 DSEG
  000F"   002A                  COUNT:  DW      42
  0011"                                 DS      32
  0031"                         STACK:
                                        END     START

HELLO - A SAMPLE PROGRAM        MACRO-80 3.44   09-Dec-81       PAGE    S

Macros:
SAY             

Symbols:
0000"   ..0000          0000    BOOT            000F"   COUNT           
0011*   PDEC            0007*   PRINT           0031"   STACK           
0000'   START           

No Fatal error(s)
```

The address of `STACK` is relative to the data segment, as the mark `"` shows,
and the final address is filled in by L80. The other two modules are assembled
in the same way:

```
m80 PRINT
m80 PDEC
```

The modules are then linked, which is described in the L80 User's Guide.

# APPENDIX A. INVOCATION ON A MODERN HOST

M80 has three forms of command.

## A.1. The Host Form

```
m80 [options] SOURCE[.MAC]
```

is described in Section 1. Names may contain paths, and may be of any length.
The options must be given separately: `-l -z`, not `-lz`. `m80 --help` prints a
summary.

## A.2. The CP/M Command

An argument that contains `=` selects the original form of the command:

```
m80 object,listing=source/switch/switch...
```

The names are those of CP/M: up to eight letters and digits, and a type of up to
three. A drive letter is accepted and ignored. The default types are `.REL`,
`.PRN` or `.CRF`, and `.MAC`.

| Command | Effect |
|---------|--------|
| `m80 =TEST` | object module `TEST.REL` |
| `m80 =TEST/L` | object module and listing `TEST.PRN` |
| `m80 ,=TEST` | errors only, no files |
| `m80 ,TEST=TEST` | listing only |
| `m80 ,TTY:=TEST` | listing on the console |
| `m80 A,B=TEST/Z` | `A.REL` and `B.PRN`, Z80 mode |

`TTY:` is the console. `LST:`, the CP/M printer, is also sent to the console.

| Switch | Effect | Option |
|--------|--------|--------|
| `/L` | write a listing | `-l` |
| `/R` | write an object module | |
| `/C` | write a listing with cross-reference data | `-c` |
| `/Z` | start with Z80 mnemonics | `-z` |
| `/I` | start with 8080 mnemonics | `-8` |
| `/O` | octal listing | `-O` |
| `/X` | do not list false conditionals | `-x` |
| `/M` | fill `DS` areas with zeros | `-m` |
| `/P` | more stack for macros | `-p` |

A program with a path in its name needs the host form, because `/` begins a
switch in this one.

## A.3. The Prompt

`m80` without arguments prints `*` and waits for a CP/M command. After each
assembly the prompt comes back. Press control-D to leave.

## A.4. Files

Upper and lower case make no difference when M80 looks for a source file. Output
files get the type in upper case. The source text may have lines that end with a
line feed only; an unfinished last line is completed.

## A.5. Exit Status

| Status | Meaning |
|--------|---------|
| 0 | no errors; there may be warnings |
| 1 | fatal errors in the source program |
| 2 | wrong command, or a file could not be read or written |

## A.6. Differences

M80 reproduces the output of MACRO-80 3.44 byte for byte, including its errors.
It departs from it only where the original fails:

- The number of symbols is not limited by memory.
- `PUBLIC` without a name gives the error `A`. The original also damages its own
  symbol table.
- `ORG` in one common block with an address of another gives the error `R`. The
  original stops working.
- A quote that is the last character of a line after a comma, as in `DB 1,'`,
  gives the error `O`. The original never ends.
- After a message that ends the assembly the original leaves empty output files,
  which M80 removes.

</div>
