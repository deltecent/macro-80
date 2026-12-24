<div class="cover">
<div class="cover-pub">DELTEC ENTERPRISES LLC</div>
<div class="cover-title">LIB-80 LIBRARY MANAGER (LIB80)<br>USER'S GUIDE</div>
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

LIB80 makes and lists libraries of relocatable object modules and is designed to
reproduce the behavior of Microsoft LIB-80 exactly. Except for the way the program
is started on a modern operating system (Section 1 and Appendix A), the libraries
and listings are those of LIB-80.

MACRO-80, LINK-80, LIB-80 and CREF-80 are products of Microsoft. This program and
this guide are independent of Microsoft.

</div>

<div class="toc">

<div class="toc-title">Table of Contents</div>

<div class="toc-cols"><span class="toc-h">Section</span><span class="toc-h">Page</span></div>

<div class="toc-line l0"><span>1.  INTRODUCTION</span><span class="pg">1</span></div>
<div class="toc-line l0"><span>2.  SELECTING MODULES</span><span class="pg">2</span></div>
<div class="toc-line l0"><span>3.  THE ORDER OF MODULES</span><span class="pg">3</span></div>
<div class="toc-line l0"><span>4.  THE LISTING</span><span class="pg">4</span></div>
<div class="toc-line l0"><span>5.  MESSAGES</span><span class="pg">5</span></div>
<div class="toc-line l0"><span>APPENDIX A.  INVOCATION ON A MODERN HOST</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>A.1. The Host Form</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>A.2. The CP/M Command</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>A.3. The Prompt</span><span class="pg">7</span></div>
<div class="toc-line l1"><span>A.4. Exit Status</span><span class="pg">7</span></div>
<div class="toc-line l1"><span>A.5. Differences</span><span class="pg">7</span></div>

</div>

<div class="body">

# 1. INTRODUCTION

LIB80 makes and lists libraries. A library is a file that holds many object
modules, as written by the assembler M80. The loader L80 can search a library
and load only the modules that a program needs.

A library is made with

```
lib80 -o LIB FILE FILE ...
```

where each `FILE` names an object module or another library. The file type `.REL`
is assumed for all of them. The modules are copied to `LIB.REL` in the order
given. For example,

```
lib80 -o IOLIB PDEC PRINT
```

makes the library `IOLIB.REL` of the modules in `PDEC.REL` and `PRINT.REL`. The
order matters; see Section 3.

One of these options must be given:

```
lib80 [options] FILE[.REL]['<MODULES>']...
```

| Option | Effect |
|--------|--------|
| `-o FILE` | make a library, `FILE.REL` |
| `-l` | list the modules and their symbols (Section 4) |
| `-u` | list the symbols that one search would leave undefined (Section 3) |

These may be added:

| Option | Effect |
|--------|--------|
| `-O` | show addresses in octal, with `-l` |
| `--top HEX` | the top of memory, as in L80; must come first |

> **The one difference from CP/M LIB-80 is here.** Under CP/M the program was
> given a command such as `LIB80 IOLIB=PDEC,PRINT/E`. That command is still
> accepted and is described in Appendix A. The library and the listing are those
> of the original.

# 2. SELECTING MODULES

A file name alone stands for all modules of the file. To take only some of them,
write their names in angle brackets after the file name. The brackets have a
meaning for the command shell, so the argument must be put in quotes:

```
lib80 -o NEW 'IOLIB<PRINT>' 'MATH<SIN,COS,TAN>'
```

The name of a module is the one given with the `NAME` directive of M80, or the
first word of its title, or the name of its source file. `lib80 -l` shows it.

| Form | Meaning |
|------|---------|
| `SIN` | the module `SIN` |
| `SIN+1` | the first module after `SIN` |
| `SIN-1` | the module before `SIN` |
| `+3` | the third module of the file |
| `SIN..COS` | `SIN`, `COS`, and all modules between them |
| `..SIN` | all modules up to and including `SIN` |
| `SIN..` | `SIN` and all modules after it |
| `SIN+1..COS-1` | the modules between `SIN` and `COS` |

An offset is at most 255. `<1>` is a module with the *name* `1`; the first
module of a file is `<+1>`.

There is no command that deletes or replaces a module. Instead a new library is
made from the parts that are wanted. This replaces the module `COS`:

```
lib80 -o MATH 'MATH<..COS-1>' COS 'MATH<COS+1..>'
```

The new library may have the name of one of the input files, as here. It is
written at the end, and if there is an error the old file stays as it was.

# 3. THE ORDER OF MODULES

L80 reads a library once, from beginning to end. A module that uses another
module of the library must therefore come before it. In the sample library
`PDEC` calls the subroutine `PCHAR`, which is in the module `PRINT`. The command

```
lib80 -u PRINT PDEC
```

checks the order:

```
Unsatisfied external request(s):
PCHAR   
```

A program that uses only `PDEC` could not be linked with a library of this
order, because L80 has already passed `PRINT` when it learns that `PCHAR` is
needed. With `PDEC PRINT` the command prints nothing, and the library works for
all programs.

If two modules use each other, no order is right. Combine them into one module,
or have L80 search the library twice.

# 4. THE LISTING

`lib80 -l` shows every module of the files, with the sizes of its segments, its
public symbols (`Entry point(s)`), and the external symbols that it uses. At the
end comes a table of all symbols, with the module that defines each one and
those that use it.

```
Module PDEC      of IOLIB.REL

Length of Program       30
Length of Data area     0

Entry point(s):

PDEC    0000'   

External reference(s):

PCHAR   001C'   

Module PRINT     of IOLIB.REL

Length of Program       19
Length of Data area     0

Entry point(s):

PCHAR   000A'   PRINT   0000'   

Symbol  Value   Defined Referenced

PCHAR   000A'   PRINT   PDEC    
PDEC    0000'   PDEC    
PRINT   0000'   PRINT   
```

The mark after an address shows the segment, as in the listing of M80: `'` for
code, `"` for data, `!` for a common block, and a blank for an absolute value.

# 5. MESSAGES

| Message | Cause |
|---------|-------|
| `?File not found` | an input file does not exist |
| `?Module name/number not found in file` | a selected module is not in the file |
| `?First module in Until clause after last` | the modules of a range are in the wrong order |
| `?More than 255 modules in file` | the file cannot be handled (host form only) |
| `?Can't enter file` | the library could not be created |
| `?Library write error` | the library could not be written |
| `?Out of memory` | there are too many modules or symbols |
| `?Command error` | the command was not understood |

# APPENDIX A. INVOCATION ON A MODERN HOST

LIB80 has three forms of command.

## A.1. The Host Form

```
lib80 [options] FILE[.REL]['<MODULES>']...
```

is described in Sections 1 and 2. Names may contain paths, and may be of any
length. `lib80 --help` prints a summary.

## A.2. The CP/M Command

An argument that contains `=` or a comma, or that ends in `/` and a switch,
selects the original form of the command, unless there is a file of that name:

```
lib80 library=file<modules>,file<modules>,.../switch
```

The names are those of CP/M: up to eight characters and a type of up to three. A
drive letter is accepted and ignored.

| Switch | Effect | Option |
|--------|--------|--------|
| `/E` | finish the library and end | |
| `/R` | finish the library and go on | |
| `/L` | list the modules and symbols | `-l` |
| `/U` | list the undefined symbols | `-u` |
| `/C` | throw away the library made so far and start again | |
| `/O`, `/H` | listing in octal, or in hexadecimal | `-O` |

The library is built in a file of type `.LIB`. `/E` and `/R` change its name to
the type `.REL` and remove an older file of that name. If no library is named,
it is called `FORLIB`.

> **Always finish with `/E` or `/R`.** Without them the library is not
> completed, and the `.LIB` file is normally empty. LIB80 warns when this happens.

The original command has some traps. They are copied, so that old command files
give the results they always did; the host form has none of them.

- Any command without `/L` or `/U` starts a library if none is open. `/E` after
  `/R` therefore replaces the finished library with an empty one. To leave after
  `/R`, press control-D.
- A command with a new library name, while another library is open, loses the
  first one.
- `X.LIB=A/E` keeps the type `.LIB`, because the last letter of the type is
  taken from the last input file.
- With more than 255 modules in a file the wrong ones may be taken. LIB80 prints
  a warning.

## A.3. The Prompt

`lib80` without arguments prints `*` and waits for a CP/M command. A library may
be built with several commands:

```
*IOLIB=PDEC
*PRINT
*/E
```

## A.4. Exit Status

| Status | Meaning |
|--------|---------|
| 0 | the command was carried out |
| 1 | `-u` has found undefined symbols |
| 2 | wrong command, or an error |

## A.5. Differences

- In the listing the original shows a module without a name as a line of
  meaningless characters. LIB80 shows its number.
- An offset that leads to module number 255, counted backwards from the first
  one, stops the original. LIB80 says that the module was not found.

</div>
