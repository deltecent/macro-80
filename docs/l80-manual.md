<div class="cover">
<div class="cover-pub">DELTEC ENTERPRISES LLC</div>
<div class="cover-title">LINK-80 LINKING LOADER (L80)<br>USER'S GUIDE</div>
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

L80 links relocatable object modules into a program for CP/M and is designed to
reproduce the behavior of Microsoft LINK-80, version 3.44, exactly. Except for the
way the loader is started on a modern operating system (Section 1 and Appendix
A), the files that it reads and writes are those of LINK-80.

MACRO-80, LINK-80, LIB-80 and CREF-80 are products of Microsoft. This program and
this guide are independent of Microsoft.

</div>

<div class="toc">

<div class="toc-title">Table of Contents</div>

<div class="toc-cols"><span class="toc-h">Section</span><span class="toc-h">Page</span></div>

<div class="toc-line l0"><span>1.  INTRODUCTION</span><span class="pg">1</span></div>
<div class="toc-line l0"><span>2.  MEMORY</span><span class="pg">2</span></div>
<div class="toc-line l1"><span>2.1.  The Start of the Program</span><span class="pg">2</span></div>
<div class="toc-line l1"><span>2.2.  Common Blocks</span><span class="pg">2</span></div>
<div class="toc-line l1"><span>2.3.  Special Symbols</span><span class="pg">2</span></div>
<div class="toc-line l0"><span>3.  LIBRARIES</span><span class="pg">4</span></div>
<div class="toc-line l0"><span>4.  OUTPUT</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>4.1.  The Totals</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>4.2.  The Map</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>4.3.  Files</span><span class="pg">5</span></div>
<div class="toc-line l0"><span>5.  MESSAGES</span><span class="pg">6</span></div>
<div class="toc-line l0"><span>6.  THE TOP OF MEMORY</span><span class="pg">7</span></div>
<div class="toc-line l0"><span>7.  A SAMPLE SESSION</span><span class="pg">8</span></div>
<div class="toc-line l0"><span>APPENDIX A.  INVOCATION ON A MODERN HOST</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>A.1. The Host Form</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>A.2. The CP/M Command</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>A.3. The Prompt</span><span class="pg">10</span></div>
<div class="toc-line l1"><span>A.4. Exit Status</span><span class="pg">10</span></div>
<div class="toc-line l1"><span>A.5. Differences</span><span class="pg">10</span></div>
<div class="toc-line l0"><span>APPENDIX B.  THE OBJECT MODULE</span><span class="pg">11</span></div>

</div>

<div class="body">

# 1. INTRODUCTION

L80 joins relocatable object modules, as written by the assembler M80 and by
Microsoft's compilers, and makes a program that runs under CP/M. It gives every
module its place in memory, connects the symbols that the modules share, and
takes missing modules from libraries.

The loader is started from the command line by typing

```
l80 FILE FILE ...
```

where each `FILE` names an object module or a file of several modules. The file
type `.REL` is assumed. All modules of these files are loaded, in the order
given, and the program is written to a file with the name of the first one and
the type `.COM`. With

```
l80 HELLO PRINT PDEC
```

the program is `HELLO.COM`.

These options control the link:

```
l80 [options] FILE[.REL]...
```

| Option | Effect |
|--------|--------|
| `-o FILE` | write the program to `FILE` |
| `-l LIB` | search the library `LIB` for symbols that are still undefined |
| `-m` | print a map of all symbols |
| `-y` | also write the symbols to a file of type `.SYM`, for a debugger |
| `-x` | write Intel HEX, type `.HEX`, instead of a command file |
| `-p HEX` | load the files that follow at this address |
| `-d HEX` | load data and common blocks at this address |
| `-e NAME` | start the program at this public symbol |
| `--top HEX` | the top of memory; see Section 6 |

`-l`, `-p` and `-d` act at the place where they stand among the files. A library
belongs after the modules that need it. `--top`, if used, must be the first
option.

> **The one difference from CP/M LINK-80 is here.** Under CP/M the loader was
> given a list such as `L80 HELLO,IOLIB/S,HELLO/N/E`. That command is still
> accepted and is described in Appendix A. The program written is that of
> LINK-80 version 3.44.

# 2. MEMORY

Each module may have code, data, common blocks, and absolute parts. L80 places
them as follows.

**Without `-d`**, the modules are loaded one after another from address `0103H`.
The common blocks and data of each module come first, and then its code.

**With `-d`**, data and common blocks of all modules are placed together from
the address given, and the code of all modules from the address of `-p`, or from
`0103H`.

The absolute part of a module is loaded at the address chosen in the source
program, whatever the options say.

## 2.1. The Start of the Program

CP/M starts a program at `0100H`. The place where a program should start is
given by the `END` statement of the main module, or with `-e`. L80 provides for
this in one of three ways:

- If the program is loaded from an address in the range `0103H` to `017FH`, L80
  puts a jump to the start address at `0100H`.
- If it is loaded at `0180H` or higher, the file begins with a short routine
  that moves the program to its address and starts it.
- If it is loaded at `0100H`, there is no room for a jump. The program must then
  begin with its first instruction.

> **Caution.** `-p 100` alone is a common mistake. The data of the first module
> comes before its code, so the program would start in its data. Give an address
> for the data too, as in `-p 100 -d 4000`, make sure that the first module has
> no data, or leave out `-p` and let L80 make the jump.

If no module has a start address and there is no `-e`, no jump is written.

## 2.2. Common Blocks

All modules that name the same common block share it. The first module that
defines a block determines its size. If a later module needs more, L80 prints a
warning; load the module with the largest block first.

## 2.3. Special Symbols

If a module has a public symbol with one of these names, L80 stores a word at its
address at the end of the link:

| Symbol | Word stored there |
|--------|-------|
| `$MEMRY` | the first free address after the program |
| `$$PROG` | the first address of the data, or of the whole program without `-d` |

For example, a program that uses the memory above it can find its beginning with

```
$MEMRY::
        DS      2
```

# 3. LIBRARIES

A library is a file of many modules, made with LIB80. With `-l`, L80 reads
through it once and loads only the modules that define a symbol that is still
undefined.

```
l80 HELLO -l IOLIB
```

Because the library is read once from beginning to end, a module that uses
another module of the same library must come before it. If that is not possible,
give the library twice. `lib80 -u` finds such cases.

A module can ask for a library itself, with the directive `.REQUEST`. L80
searches these libraries at the end of the link.

# 4. OUTPUT

## 4.1. The Totals

At the end of the link L80 prints what it has loaded:

```

Data	0103	017B	<  120>

50091 Bytes Free
[0134	017B	    1]
```

The `Data` line shows the first address, the address after the last byte, and
the size in decimal. If `-d` was used, a second line, `Program`, shows the same
for the code. Without `-d`, everything is counted as data.

The line in brackets shows the start address, the address after the last byte,
and the number of 256-byte pages. The last figure is the one that the CP/M
command `SAVE` needs.

`Bytes Free` is the memory that the original would have had left.

If symbols are undefined, they are listed with a `-` in front and followed by
their number. The program is written nevertheless.

## 4.2. The Map

`-m` prints all public symbols and their addresses in alphabetical order:

```
Data    0103    017B    <  120>

 PCHAR  0172     PDEC   014A     PRINT  0168    

50091 Bytes Free
```

A common block is shown as `/NAME/`, with its size in decimal. Only the first
common block is listed; this is a fault of the original.

## 4.3. Files

The command file, type `.COM`, begins at address `0100H`. Its length is a
multiple of 128.

The HEX file, type `.HEX`, is written with `-x` in place of the command file.
It holds the program only, without a jump at `0100H`. The start address is in
its last record.

The symbol file, type `.SYM`, is written with `-y`. It is a text file with the
address and name of each public symbol, for the debuggers `SID` and `ZSID`:

```
014A PDEC       0168 PRINT      0172 PCHAR      
```

# 5. MESSAGES

A message that begins with `?` ends the link. One that begins with `%` is a
warning.

| Message | Cause |
|---------|-------|
| `?`*file* ` Not Found` | there is no such file |
| `?Loading Error` | a file is not an object module, or is damaged |
| `?Nothing Loaded` | no module was loaded |
| `?Out of memory` | the program and its symbols do not fit in memory (Section 6) |
| `?Start symbol - `*name*` - undefined` | the symbol of `-e` was not found |
| `?No Start Address` | `/G` was given, but no module has a start address |
| `?Intersecting `*area* | the code and data areas overlap |
| `?Illegal Polish Exp` | an expression in an object module is wrong |
| `?Can't save object file` | an output file could not be written |
| `?Command Error` | a CP/M command was not understood (Appendix A) |
| `%2nd COMMON Larger /`*name*`/` | a common block is larger than in an earlier module |
| `%Mult. Def. Global `*name* | two modules define the same symbol; the first counts |
| `%Overlaying `*area* | `-p` or `-d` has placed a part on top of another |

# 6. THE TOP OF MEMORY

LINK-80 builds the program in the memory of the computer on which it runs, and
the size of that memory can be seen in its results. It affects the number of
bytes free, the largest possible program, and the contents of areas that were
reserved with `DS` but never filled: these may hold remains of other parts of
the link. L80 works in the same way so that its files are identical to those of
the original.

`--top` sets the address of the top of memory, which CP/M keeps in the word at
`0006H`. The default, `F006`, is that of a large system. A different value is
needed only to reproduce a file that was made on a particular machine.

# 7. A SAMPLE SESSION

The three modules of the sample program are assembled and linked:

```
m80 HELLO
m80 PRINT
m80 PDEC
l80 HELLO PRINT PDEC
```

L80 prints the totals shown in Section 4.1 and writes `HELLO.COM`. The program
starts at `0134H`, after the 49 bytes of data of the first module, and `0100H`
holds a jump to it. Under CP/M:

```
A>HELLO
HELLO, WORLD
100
A>
```

If the two subroutines are in the library `IOLIB.REL`, the command is

```
l80 HELLO -l IOLIB
```

If the library is forgotten, L80 lists the missing symbols and ends with status
1:

```
Data    0103    014A    <   71>

-PDEC   0145    -PRINT  013B    
    2 Undefined Global(s)
50148 Bytes Free
[0134   014A        1]
```

The address after an undefined symbol is the last place that uses it.

# APPENDIX A. INVOCATION ON A MODERN HOST

L80 has three forms of command.

## A.1. The Host Form

```
l80 [options] FILE[.REL]...
```

is described in Section 1. Names may contain paths, and may be of any length.
An address may have an `H` at the end. `l80 --help` prints a summary.

## A.2. The CP/M Command

An argument that contains a comma, or that ends in `/` and a switch, selects the
original form of the command, unless there is a file of that name:

```
l80 file/switch,file/switch,...
```

A file without a switch is loaded. The names are those of CP/M: up to eight
characters and a type of up to three. A drive letter is accepted and ignored.
The usual command is

```
l80 HELLO,IOLIB/S,HELLO/N/E
```

which loads `HELLO.REL`, searches `IOLIB.REL`, names the program `HELLO.COM`,
writes it, and ends.

| Switch | Effect | Option |
|--------|--------|--------|
| `/N` | the name before it is the output file, not a module | `-o` |
| `/N:P` | the same, but with `/D` only the code area is written | |
| `/E` | write the program and end | |
| `/E:NAME` | the same, with a start address | `-e` |
| `/G`, `/G:NAME` | the same as `/E`; the original then runs the program | |
| `/S` | search the file before it as a library | `-l` |
| `/P:`*address* | address of the program | `-p` |
| `/D:`*address* | address of data and common blocks | `-d` |
| `/M` | print a map | `-m` |
| `/U` | print the totals and the undefined symbols | |
| `/X` | write Intel HEX | `-x` |
| `/Y` | write the symbol file | `-y` |
| `/O`, `/H` | addresses in octal, or in hexadecimal | |
| `/R` | start again and forget all modules | |

`/P` and `/D` must be written before the files that they are to affect.

Some properties of the original command are easy to miss:

- Without `/N`, nothing is written.
- `HELLO/N` does not load `HELLO`. It must be named twice.
- `/M` cancels an `/E` or `/G` in the same command. The map is printed, no file
  is written, and the prompt appears. Enter `/E` there. The option `-m` of the
  host form does not have this effect.
- After an error the original shows its prompt. L80 ends with status 2 instead.

## A.3. The Prompt

`l80` without arguments prints `*` and waits for a CP/M command. The prompt also
appears after a command without `/E` or `/G`. Modules can thus be loaded with
several commands. `/E` ends the program, and so does control-D, which writes
nothing.

## A.4. Exit Status

| Status | Meaning |
|--------|---------|
| 0 | the program was linked |
| 1 | the program was written, but symbols are undefined or there were warnings (host form only) |
| 2 | wrong command, or the link failed |

In the CP/M form, undefined symbols and warnings do not change the status.

## A.5. Differences

L80 writes the same bytes as LINK-80 3.44. It departs from it in these points:

- `/G` writes the files and prints `[Begin execution]`, but cannot run a CP/M
  program.
- The question `Origin above loader memory, move anyway(Y or N)?` is not asked,
  because nothing is moved into memory.
- A damaged object module, or modules placed on top of one another, can make the
  original overwrite itself. L80 reports an error or goes on.

# APPENDIX B. THE OBJECT MODULE

An object module is a stream of bits, highest bit of each byte first. The fields
are not aligned to bytes. Each item begins with one of these:

| Bits | Meaning |
|------|---------|
| `0` + 8 bits | an absolute byte |
| `1 01` + 16 bits | a word relative to the code of this module |
| `1 10` + 16 bits | a word relative to the data of this module |
| `1 11` + 16 bits | a word relative to the current common block |
| `1 00` + 4 bits | a link item, with the number given by the 4 bits |

The words are written with the low-order byte first. A link item may be followed
by an A field, a B field, or both. The A field is a value: two bits for the
segment (0 absolute, 1 code, 2 data, 3 common) and sixteen for the number. The B
field is a name: three bits for the length and eight for each character.

| Item | Fields | Meaning |
|------|--------|---------|
| 0 | B | a public symbol of this module, for the library search |
| 1 | B | select a common block |
| 2 | B | name of the module |
| 3 | B | search this library |
| 4 | B | an expression item; see below |
| 5 | A, B | size of a common block |
| 6 | A, B | external symbol; A is the last place that uses it |
| 7 | A, B | a public symbol and its value |
| 8 | A | subtract the value from the next word at the end of the link |
| 9 | A | add the value to the next word at the end of the link |
| 10 | A | size of the data segment |
| 11 | A | set the location counter |
| 12 | A | put the location counter into a chain of words |
| 13 | A | size of the code segment |
| 14 | A | end of the module, with the start address; goes on at the next byte |
| 15 | | end of the file |

The places that use an external symbol form a chain: each one holds the address
of the one before, and the first holds zero.

Item 4 is not described in Microsoft's manual. Its first character is a letter.
`A` and a number is an operation, `B` and a name puts the value of an external
symbol on a stack, and `C`, a segment, and two bytes put a value on it. The
operations are:

| Number | Operation | Number | Operation |
|--------|-----------|--------|-----------|
| 1 | store a byte | 7 | subtract |
| 2 | store a word | 8 | add |
| 3 | high byte | 9 | multiply |
| 4 | low byte | 10 | divide |
| 5 | NOT | 11 | remainder |
| 6 | negative | | |

The program `tools/reldump.py` prints the items of an object module.

</div>
