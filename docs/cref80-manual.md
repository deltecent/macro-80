<div class="cover">
<div class="cover-pub">DELTEC ENTERPRISES LLC</div>
<div class="cover-title">CREF-80 CROSS REFERENCE (CREF80)<br>USER'S GUIDE</div>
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

CREF80 makes cross-reference listings from files written by M80 and is designed to
reproduce the behavior of Microsoft CREF-80 exactly. Except for the way the program
is started on a modern operating system (Section 1 and Appendix A), the listing
is that of CREF-80.

MACRO-80, LINK-80, LIB-80 and CREF-80 are products of Microsoft. This program and
this guide are independent of Microsoft.

</div>

<div class="toc">

<div class="toc-title">Table of Contents</div>

<div class="toc-cols"><span class="toc-h">Section</span><span class="toc-h">Page</span></div>

<div class="toc-line l0"><span>1.  INTRODUCTION</span><span class="pg">1</span></div>
<div class="toc-line l0"><span>2.  THE LISTING</span><span class="pg">2</span></div>
<div class="toc-line l0"><span>3.  CHOOSING WHAT IS SHOWN</span><span class="pg">3</span></div>
<div class="toc-line l0"><span>4.  MESSAGES</span><span class="pg">4</span></div>
<div class="toc-line l0"><span>APPENDIX A.  INVOCATION ON A MODERN HOST</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>A.1. The Host Form</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>A.2. The CP/M Command</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>A.3. The Prompt</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>A.4. Exit Status</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>A.5. Differences</span><span class="pg">6</span></div>
<div class="toc-line l0"><span>APPENDIX B.  THE SOURCE FILE</span><span class="pg">7</span></div>

</div>

<div class="body">

# 1. INTRODUCTION

CREF80 makes a cross reference: a listing with numbered lines, and a table that
shows for every symbol the lines on which it is defined and used.

It works from a file that the assembler M80 prepares. Two commands are needed:

```
m80 -c SOURCE
cref80 SOURCE
```

`m80 -c` writes `SOURCE.CRF`, a listing with additional marks, and `cref80`
turns it into the finished listing, `SOURCE.PRN`. The object module is written
by M80 as usual. The `.CRF` file is not needed afterwards.

```
cref80 [-o FILE] SOURCE[.CRF]
```

| Option | Effect |
|--------|--------|
| `-o FILE` | write the listing to `FILE`; `-` sends it to the console |

> **The one difference from CP/M CREF-80 is here.** Under CP/M the program was
> given a command such as `CREF80 LISTING=SOURCE`. That command is still accepted
> and is described in Appendix A. The listing is that of the original.

# 2. THE LISTING

The listing is that of M80 with a number in front of each line. The numbers
count all lines of the listing, including those that macros produce, so they
differ from the line numbers of the source file.

```
HELLO - A SAMPLE PROGRAM        MACRO-80 3.44   09-Dec-81       PAGE    1

    1                                           TITLE   HELLO - A SAMPLE PROGRAM
    2                                   ; Print a greeting and a sum.
    3                                           EXTRN   PRINT,PDEC
    4     0000                          BOOT    EQU     0               ;return to CP/M
    5                                   
    6                                   SAY     MACRO   TEXT            ;;print a line of text
    7                                           LOCAL   MSG
    8                                           DSEG
    9                                   MSG:    DB      TEXT,13,10,0
   10                                           CSEG
   11                                           LXI     H,MSG
   12                                           CALL    PRINT
   13                                           ENDM
   14                                   
   15     0000'   31 0031"              START:  LXI     SP,STACK
   16                                           SAY     'HELLO, WORLD'
   17     0003'                   +             DSEG
   18     0000"   48 45 4C 4C     +     ..0000: DB      'HELLO, WORLD',13,10,0
   19     0004"   4F 2C 20 57     +     
   20     0008"   4F 52 4C 44     +     
   21     000C"   0D 0A 00        +     
...
```

The table follows on a page of its own:

```
..0000     18#     23
BOOT        4#     29
COUNT      25      32#
PDEC        3#     28
PRINT       3#     24
SAY         6#     16
STACK      15      34#
START      15#     35
```

The symbols are in alphabetical order. `#` marks a line on which the symbol is
defined, declared as external, or given a value. A symbol may have several such
lines. The names of macros are included.

# 3. CHOOSING WHAT IS SHOWN

Two directives in the source program control the cross reference:

| Directive | Effect |
|-----------|--------|
| `.XCREF` | stop collecting references |
| `.CREF` | collect references again |
| `.XCREF` *name,name,...* | leave these symbols out |

See the caution on `.XCREF` in the M80 User's Guide, Section 5.7, before using
the last form in a Z80 program.

# 4. MESSAGES

| Message | Cause |
|---------|-------|
| `?File not found` | the source file does not exist |
| `?Can't enter file` | the listing could not be created |
| `DISK   FULL` | the listing could not be written |
| `?Command error` | a CP/M command was not understood |

# APPENDIX A. INVOCATION ON A MODERN HOST

CREF80 has three forms of command.

## A.1. The Host Form

```
cref80 [-o FILE] SOURCE[.CRF]
```

is described in Section 1. Names may contain paths, and may be of any length.
CREF80 refuses to write the listing over its own source.

## A.2. The CP/M Command

An argument that contains `=` selects the original form of the command:

```
cref80 listing=source
```

The names are those of CP/M, as in M80. `TTY:` is the console, and `LST:`, the
CP/M printer, is also sent to the console.

| Command | Effect |
|---------|--------|
| `cref80 =TEST` | reads `TEST.CRF`, writes `TEST.PRN` |
| `cref80 T=TEST` | writes `T.PRN` |
| `cref80 TTY:=TEST` | listing on the console |

> **Notes.** Microsoft's manual says that the listing has the type `.LST`. The
> program has always used `.PRN`. In this form, `=TEST.PRN` replaces its own
> source, as it did in the original.

## A.3. The Prompt

`cref80` without arguments prints `*` and waits for a CP/M command. After each
listing the prompt comes back. Press control-D to leave.

## A.4. Exit Status

| Status | Meaning |
|--------|---------|
| 0 | the listing was written |
| 2 | wrong command, or a file could not be read or written |

## A.5. Differences

- The size of the program is not limited by memory. Line numbers have sixteen
  bits, as in the original, and begin again after 65535.
- If a listing without symbols is made at the prompt after another listing, the
  original shows a symbol of the earlier one. CREF80 shows an empty table.

# APPENDIX B. THE SOURCE FILE

The `.CRF` file is a listing in which four control characters have a meaning:

| Character | Meaning |
|-----------|---------|
| control-A | the name that follows is used on this line |
| control-B | the name that follows is defined on this line |
| control-C | put the line number here |
| zero | the end of the listing |

A name ends at the next character that cannot be part of it. All other text is
copied to the listing.

</div>
