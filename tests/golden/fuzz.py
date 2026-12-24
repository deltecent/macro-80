#!/usr/bin/env python3
"""Assemble random programs with the genuine M80 and with ours.

    fuzz.py [-k KIND,...] [-s SEED] [-n COUNT] [-j N] [-t SECONDS] [-o FILE]

Program I of a kind depends only on the seed, the kind and I. A program that
does not match is reduced to its essential lines and printed as a case for
compare.py; -o also appends it to FILE.

Kinds: mutate lines of the golden cases with characters changed
       incl   INCLUDE files
       expr   expressions of every type, in DB, DW, DS, EQU and instructions
       insn   every mnemonic with random operands, in both modes
       pseudo pseudo-operations, segments, conditionals and listing controls
       macro  macros, repeats, LOCAL, EXITM and argument forms
       soup   random words and punctuation
"""
import argparse
import glob
import random
import re
import subprocess
import sys
import threading
import time

import compare
from altair import Guest, crlf

OPS = """* / mod shl shr + - eq ne lt le gt ge and or xor""".split()
UNARY = ["-", "+", "not ", "high ", "low ", "type ", "nul "]
SYMS = ["c1", "c2", "d1", "d2", "k1", "k2", "e1", "e2", "m1", "s1", "p1",
        "fwd", "undef", "e3##", "$"]
SETUP = """\textrn\te1,e2
\tpublic\tp1
k1\tequ\t5
k2\tequ\t1234h
s1\tdefl\t3
\tdseg
d1:\tds\t3
d2:\tdb\t1
\tcommon\t/blk/
m1:\tds\t4
\tcseg
c1:\tnop
c2:\tnop
p1:\tnop"""
MACH = {0: [], 1: []}
WORDS = []
LINES = []


def tables():
    """Read the assembler's own mnemonics and the lines of the cases."""
    with open(compare.ROOT + "/src/m80_tables.c") as fh:
        for name, pseudo, idx in re.findall(
                r'\{"([^"]+)", (\d), (\d+), 0x', fh.read()):
            WORDS.append(name.lower())
            if pseudo == "0":
                MACH[int(idx) >= 10].append(name.lower())
    for f in sorted(glob.glob(compare.ROOT + "/tests/golden/cases/*.txt")):
        for _, _, files in compare.load(f):
            LINES.extend(x for t in files.values() for x in t.split("\n")
                         if x.strip() and not re.match(r"\s*end\b", x))


def number(r):
    v = r.choice([0, 1, 2, 3, 7, 8, 9, 10, 127, 128, 255, 256, 257, 0x7FFF,
                  0x8000, 0xFFFF, r.randrange(65536), r.randrange(300)])
    k = r.randrange(9)
    if k < 4:
        return str(v)
    return [f"0{v:x}h", f"{v:b}b", f"{v:o}o", f"x'{v:x}'", f"{v:o}q"][k - 4]


def atom(r):
    k = r.random()
    if k < .40:
        return r.choice(SYMS)
    if k < .85:
        return number(r)
    return r.choice(["'a'", "'ab'", '"Z"', "''", "'abc'", "''''", '"a""b"',
                     "a", "b", "hl", "(hl)", "nop", "mvi", "psw"])


def expr(r, depth=3):
    k = r.random()
    if depth == 0 or k < .25:
        return atom(r)
    if k < .35:
        return r.choice(UNARY) + expr(r, depth - 1)
    if k < .50:
        return "(" + expr(r, depth - 1) + ")"
    if k < .53:                                 # damaged on purpose
        return r.choice([expr(r, depth - 1) + " " + r.choice(OPS),
                         r.choice(OPS) + " " + expr(r, depth - 1),
                         "(" + expr(r, depth - 1), expr(r, depth - 1) + ")",
                         atom(r) + " " + atom(r), ""])
    return f"{expr(r, depth - 1)} {r.choice(OPS)} {expr(r, depth - 1)}"


def items(r, f, most=4):
    return ",".join(f(r) for _ in range(r.randint(1, most)))


def gen_expr(r):
    out = [SETUP]
    if r.random() < .3:
        out[0] = "\t.z80\n" + SETUP
    for i in range(30):
        k = r.randrange(12)
        if k < 5:
            out.append("\tdw\t" + items(r, expr))
        elif k < 8:
            out.append("\tdb\t" + items(r, expr))
        elif k == 8:
            out.append(f"q{i}\tequ\t{expr(r)}\n\tdw\tq{i}")
        elif k == 9:
            out.append(r.choice(["\tmvi\ta,", "\tlxi\th,", "\tjmp\t",
                                 "\tcall\t", "\tadi\t", "\trst\t", "\tif\t"])
                       + expr(r))
            if "if" in out[-1]:
                out.append("\tnop\n\tendif")
        elif k == 10:
            out.append(r.choice(["\tdc\t", "\torg\t$+", "\t.radix\t"])
                       + r.choice([expr(r, 1), "'abc'", "16", "10", "8", "2"]))
        else:
            out.append(r.choice(["\tcseg", "\tdseg", "\taseg",
                                 "\tcommon\t/blk/", "\tcommon\t/other/"]))
    out.append("fwd:\tnop\n\tend" + r.choice(["", "\tc1", "\t" + expr(r, 1)]))
    return "\n".join(out)


REGS = ["a", "b", "c", "d", "e", "h", "l", "m", "sp", "psw", "bc", "de", "hl",
        "ix", "iy", "af", "af'", "i", "r", "nz", "z", "nc", "po", "pe", "p"]


def operand(r):
    k = r.random()
    if k < .50:
        return r.choice(REGS)
    if k < .62:
        return "(" + r.choice(REGS) + ")"
    if k < .72:
        return (f"({r.choice(['ix', 'iy', 'hl', 'bc'])}"
                f"{r.choice('+-')}{expr(r, 1)})")
    if k < .80:
        return "(" + expr(r, 1) + ")"
    if k < .84:
        return "$" + r.choice("+-") + str(r.choice([0, 2, 5, 126, 130, 131]))
    if k < .92:
        return str(r.randrange(10))
    return expr(r, 1)


def gen_insn(r):
    z80 = r.random() < .7
    out = [("\t.z80\n" if z80 else "") + SETUP]
    for _ in range(45):
        op = r.choice(MACH[z80] if r.random() < .97 else MACH[not z80])
        n = r.choices([0, 1, 2, 3], [2, 4, 8, .3])[0]
        out.append(f"\t{op}\t" + ",".join(operand(r) for _ in range(n)))
    out.append("fwd:\tnop\n\tend")
    return "\n".join(out)


NAMES = ["n1", "n2", "n3", "alongname1", "alongname2", "a.b", "$q", "?x",
         "_y", "@z", "n1##", "c1", "d1", "e1", "k1", "set", "a", "hl"]


def name(r):
    return r.choice(NAMES)


def pseudo_line(r, i):
    if r.random() < .03:
        return r.choice("$*") + r.choice(["", " ", "\t"]) + r.choice(
            ["eject", "title('s')", "set\t5", "5", "a:", "nop", "k1", ""])
    e = lambda: expr(r, r.choice([0, 0, 1, 2]))  # noqa: E731
    lab = r.choice(["", "", "", f"l{i}:", f"g{i}::", f"l{i}", name(r) + ":"])
    return lab + "\t" + r.choice([
        lambda: "org\t" + r.choice(["100h", "c1+20h", "d1+5", "$+3", e()]),
        lambda: "ds\t" + r.choice(["3", "0", "2,5", "300", "k1", "k1,e1"]),
        lambda: "ds\t" + r.choice([number(r) + " and 0ffh", "s1", "fwd"]),
        lambda: r.choice(["aseg", "cseg", "dseg", "cseg x", "common\t/blk/",
                          "common\t//", "common\t/other/", "common\t/ /",
                          "common", "common\t/n1", "dseg"]),
        lambda: r.choice(["cseg", "dseg", "aseg"]),
        lambda: r.choice([".phase\t", ".phase\t"]) + r.choice(
            ["100h", "c1", "d1+3", "e1", e()]),
        lambda: ".dephase",
        lambda: r.choice(["public\t", "entry\t", "global\t", "extrn\t",
                          "ext\t", "external\t"]) + items(r, name),
        lambda: r.choice(["title\tNew Title", "title", "subttl\tSub heading",
                          "subttl", "$title('quoted')", "$title(x)",
                          "title\t" + "long " * 20]),
        lambda: r.choice(["name\t('mod')", "name\tmod", "name\t('longname9')",
                          "name\t(mod)", "name\t('')"]),
        lambda: r.choice(["page", "page\t20", "page\t9", "page\t60", "$eject",
                          "$eject\t12", "page\t255", "page\t300"]),
        lambda: r.choice([".list", ".xlist", ".list", ".sall", ".lall",
                          ".xall", ".lfcond", ".sfcond", ".tfcond", ".cref",
                          ".xcref", ".xcref\tn1", ".cref\tn1"]),
        lambda: ".radix\t" + r.choice(["10", "16", "2", "8", "10", "1", "17",
                                       "10", e()]),
        lambda: r.choice([".printx\t*text*", ".printx\tno end", ".printx",
                          ".printx\t/a/ b", ".request\tlib1",
                          ".request\tlib1,longlibrary", ".request",
                          ".request\t1x"]),
        lambda: r.choice([".z80", ".8080", ".z80", ".8080", ".pass2"]),
        lambda: r.choice(["dc\t'text'", "dc\t'a','bc'", "dc\t''", "dc\t5",
                          "dc\t'ab'+1", "dc"]),
        lambda: "db\t" + items(r, lambda r: r.choice(
            ["'some text'", "5", "'it''s'", '"q"', e(), ""])),
        lambda: "dw\t" + items(r, lambda r: r.choice([e(), "$", "fwd"])),
        lambda: "byte\t" + e(),
        lambda: r.choice(["nop", "jmp\tfwd", "call\te1", "lxi\th,d1", "xyz",
                          "ld\ta,5", "mvi\ta,k1", "ret z", "foo\tbar"]),
        lambda: "nop\t; " + r.choice(["comment", "tab\there", "'"]),
    ])()


def cond_line(r):
    e = expr(r, r.choice([0, 1, 1, 2]))
    arg = lambda: r.choice(["<>", "<a>", "< >", "<a b>", "a", "", "<A>",  # noqa
                            "<b", "<a><b>"])
    return "\t" + r.choice([
        "if\t" + r.choice(["0", "1", e]), "ife\t" + r.choice(["0", "1", e]),
        "ift\t" + e, "iff\t" + e, "cond\t1", "cond\t0", "if1", "if2",
        "ifdef\t" + name(r), "ifndef\t" + name(r), "ifb\t" + arg(),
        "ifnb\t" + arg(), f"ifidn\t{arg()},{arg()}",
        f"ifdif\t{arg()},{arg()}", "ifidn\t" + arg()])


def gen_pseudo(r):
    out, depth = [SETUP], 0
    for i in range(45):
        k = r.random()
        if k < .10:
            out.append(cond_line(r))
            depth += 1
        elif k < .14:
            out.append("\telse")
        elif k < .24 and depth:
            out.append("\t" + r.choice(["endif", "endif", "endc", "endif x"]))
            depth -= 1
        elif k < .30:
            n = r.choice(["v1", "v2", name(r)])
            out.append(f"{n}\t{r.choice(['equ', 'set', 'aset', 'defl'])}\t"
                       + expr(r, 1))
        elif k < .32:
            out.append("\t.comment\t" + r.choice(["*one line*", "/first\n"
                       " second line\n third / rest", "+a\n\tnop\n+"]))
        else:
            out.append(pseudo_line(r, i))
    out += ["\tendif"] * (depth - (r.random() < .1))
    out.append("fwd:\tnop\n\tend" + r.choice(["", "", "\tc1", "\te1"]))
    return "\n".join(out)


def margs(r, params):
    def one(r):
        return r.choice([
            "1", "2", "ab", "'x,y'", "<1,2>", "<a b>", "<<n>,m>", "%k1",
            "%s1+1", "%c1", "", " ", "!<", "a!,b", "<!>>", "'it''s'", "x y",
            "<>", "nul", "%", "a;b", "&", "<a", ">", "%(1,2)", "a&b", "\t",
            r.choice(params) if params else "q"])
    n = r.choice([0, 1, 1, 2, 2, 3, 4])
    return r.choice([",", ",", ",", " , ", ", "]).join(
        one(r) for _ in range(n))


def body(r, params, depth, macs):
    out = []
    p = lambda: r.choice(params + ["zz"]) if params else "zz"  # noqa: E731
    first = True
    if params and r.random() < .3:
        loc = [f"lo{depth}{x}" for x in "ab"[:r.randint(1, 2)]]
        out.append("\tlocal\t" + ",".join(loc))
        for x in loc:
            if r.random() < .8:
                out.append(f"{x}:\tdw\t{x}")
        first = False
    for _ in range(r.randint(1, 5)):
        k = r.random()
        if k < .12 and depth < 3:
            out.append(block(r, params, depth + 1, macs))
        elif k < .20:
            out.append("\t" + r.choice(["if", "ife"]) + "\t"
                       + r.choice(["s1 gt 3", p(), "0", "1", f"nul {p()}"]))
            out.append(r.choice(["\texitm", "\tnop", f"\tdb\t{p()}",
                                 "\tnop\n\telse\n\thlt"]))
            out.append("\tendif")
        elif k < .25:
            out.append(f"\t{r.choice(['ifb', 'ifnb'])}\t<{p()}>\n\tdb\t1\n"
                       "\tendif")
        elif k < .30:
            out.append(f"\tifidn\t<{p()}>,<{r.choice(['1', 'ab', p()])}>\n"
                       "\tdb\t2\n\tendif")
        elif k < .40:
            out.append("s1\tdefl\ts1+1")
        elif k < .50 and macs and depth == 1:
            out.append(f"\t{r.choice(macs)}\t{margs(r, params)}")
        elif k < .55 and not first:
            out.append(r.choice([";; dropped", "; kept " + p(),
                                 f"\tnop\t;; x {p()}", f"\tnop ; &{p()}"]))
        else:
            out.append("\t" + r.choice([
                f"db\t{p()}", f"db\t'{p()}'", f"db\t'&{p()}'", f"dw\t{p()}",
                f"db\t'{p()}&&{p()}'", f"db\t\"a&{p()}&b\"", "dw\t$",
                f"db\tx&{p()}", f"dw\t{p()}&&1", "nop", f"db\t{p()},{p()}",
                f"db\t^{p()}", f"{p()}\t{p()}", f"dw\t{p()}+s1", "xyz"]))
        first = False
    return "\n".join(out)


def block(r, params, depth, macs):
    k = r.randrange(5)
    x = f"p{depth}"
    lab = r.choice(["", "", "", f"r{r.randrange(999)}:"])
    if k < 2:
        n = r.choice(["0", "1", "2", "3", "s1 and 3", "fwd", "2 3"])
        return f"{lab}\trept\t{n}\n{body(r, params, depth, macs)}\n\tendm"
    if k < 4:
        a = r.choice([f"<{margs(r, params)}>", "<1,2,3>", "<a,,b>", "<>",
                      "<<1,2>,3>", "1", "<%s1,%k1>"])
        return (f"{lab}\tirp\t{x},{a}\n{body(r, params + [x], depth, macs)}"
                "\n\tendm")
    a = r.choice(["abc", "<a b>", "123", "<>", "", "'q'", "a,b", "<1,2>"])
    return f"{lab}\tirpc\t{x},{a}\n{body(r, params + [x], depth, macs)}\n\tendm"


def gen_macro(r):
    out = [SETUP, r.choice(["\t.lall", "\t.xall", "\t.sall", ""])]
    macs = []
    for i in range(r.randint(2, 4)):
        params = ["a1", "xx", "par3", "q"][:r.randrange(5)]
        out.append(f"mac{i}\tmacro\t{r.choice([',', ', '])}".rstrip(", ")
                   + "\t" + ",".join(params))
        out.append(body(r, params, 1, macs) + "\n\tendm")
        macs.append(f"mac{i}")
    for i in range(r.randint(5, 10)):
        k = r.random()
        if k < .7:
            lab = r.choice(["", "", f"u{i}:", f"u{i}"])
            out.append(f"{lab}\t{r.choice(macs)}\t{margs(r, [])}"
                       + r.choice(["", "", "\t; note", ";;x"]))
        elif k < .9:
            out.append(block(r, [], 1, macs))
        else:
            out.append(r.choice(["\t.lall", "\t.xall", "\t.sall", "\t.lfcond",
                                 "\t.sfcond"]))
    out.append("fwd\tequ\t2\n\tend")
    return "\n".join(out)


def gen_soup(r):
    out = []
    words = [w for w in WORDS if w not in (
        "end", "macro", "rept", "irp", "irpc", "endm", ".comment", "include",
        "maclib", "$include", "public", "entry", "global")]
    for _ in range(40):
        line = r.choice(["", "\t", "\t", "lab" + str(r.randrange(20)) + ":",
                         r.choice(SYMS)])
        for _ in range(r.randint(1, 6)):
            line += r.choice(["", " ", " ", "\t"]) + r.choice([
                lambda: r.choice(words), lambda: r.choice(SYMS + REGS),
                lambda: number(r), lambda: atom(r),
                lambda: r.choice(",,,()+-*/<>'\"&%!:;=.#?@$^[]{}\\|~`"),
                lambda: r.choice(NAMES)])()
        out.append(line)
    return "\n".join(out + ["\tend"])


def gen_mutate(r):
    """Lines of the golden cases, some with characters changed."""
    out, i = [SETUP], r.randrange(len(LINES))
    for _ in range(45):
        i = (i + 1 if r.random() < .8 else r.randrange(len(LINES))) % len(
            LINES)
        x = LINES[i]
        for _ in range(r.choice([0, 0, 1, 1, 2])):
            a = r.randrange(len(x) + 1)
            b = min(len(x), a + r.choice([0, 1, 1, 3]))
            x = x[:a] + r.choice(["", "", ",", "'", "(", ")", " ", "\t", "<",
                                  ">", "&", "%", "!", ";", "1", "a", ":", "+",
                                  "-", '"', r.choice(SYMS)]) + x[b:]
        if not re.search(r"\bmacro\b", x, re.I) or r.random() < .5:
            out.append(x)
    return "\n".join(out + ["\tend"])


def gen_incl(r):
    """A main file and two included ones."""
    def lines(n):
        return [pseudo_line(r, r.randrange(900)) if r.random() < .6 else
                r.choice(["\tinclude\tSUB1", "\tmaclib\tSUB2.MAC",
                          "\t$include\tSUB1.MAC", "\tinclude\tA:SUB2",
                          "\tinclude\tSUB1", "\tinclude\tSUB1 ; note",
                          "\tinclude", "\tif\t0\n\tinclude\tSUB1\n\tendif",
                          "\trept\t2\n\tinclude\tSUB1\n\tendm",
                          "\tinclude\tNONE", "im\tmacro\tx\n\tdb\tx\n\tendm",
                          "\tim\t5", "\tim\t<6>", "\tinclude\tSUB1,SUB2"][
                          :14 if r.random() < .15 else 13])
                for _ in range(n)]
    return {"F.MAC": "\n".join([SETUP] + lines(12) + ["\tend"]),
            "SUB1.MAC": "\n".join(lines(r.randint(1, 5))),
            "SUB2.MAC": "\n".join(lines(r.randint(1, 5))
                                 + r.choice([[], [], ["\tend"]]))}


KINDS = {"mutate": gen_mutate, "incl": gen_incl, "expr": gen_expr, "insn": gen_insn, "pseudo": gen_pseudo,
         "macro": gen_macro, "soup": gen_soup}
SWITCH = ["", "", "", "", "/O", "/M", "/X", "/Z", "/C", "/P", "/L"]


def program(seed, kind, i):
    r = random.Random(f"{seed}/{kind}/{i}")
    text = KINDS[kind](r)
    files = text if isinstance(text, dict) else {"F.MAC": text}
    # A line that ends with ,' would hang the genuine M80.
    return "F", r.choice(SWITCH), {
        f: "\n".join(re.sub(r",(\s*)['\"]\s*$", r",\1", x[:125])
                     for x in t.split("\n")) + "\n"
        for f, t in files.items()}


def source(name, sw, files):
    """The text of a case for compare.py."""
    return f"=== {name} {sw}\n" + files["F.MAC"] + "".join(
        f"--- {f}\n{t}" for f, t in files.items() if f != "F.MAC")


class Pair:
    """A simulator that is replaced if a program never ends."""
    def __init__(self):
        self.guest = None

    def check(self, case):
        """True if equal, False if not, None if the genuine M80 died."""
        if self.guest is None:
            self.guest = Guest()
            self.guest.__enter__()
            cmd = self.guest.cmd
            self.guest.cmd = lambda line, timeout_ms=8000: cmd(line,
                                                                timeout_ms)
        self.log = []
        try:
            result = compare.genuine(self.guest, *case)
            if any(re.search(rb"IU?\t {18}", x) for x in result[1].values()):
                raise RuntimeError("PUBLIC with no name damaged its memory")
            return compare.check(result, *case, say=self.log.append)
        except RuntimeError as e:
            self.log.append(f"  {e}"[:300])
            self.close()
        except subprocess.TimeoutExpired:
            self.log.append("  ours did not end")
            return False
        try:                    # ours must cope even so
            rc, out, _ = compare.ours(
                case[0], case[1], {f: crlf(t) for f, t in case[2].items()})
        except subprocess.TimeoutExpired:
            rc, out = -1, "ours did not end"
        if rc in (0, 1, 2):
            return None
        self.log.append(f"  exit status {rc}: {out[-1500:]}")
        return False

    def close(self):
        if self.guest:
            self.guest.__exit__(None, None, None)
        self.guest = None


def reduce(pair, case, deadline):
    """Drop lines while the results still differ."""
    name, sw, files = case
    lines = files["F.MAC"].rstrip("\n").split("\n")

    def bad(ls, s):
        return pair.check((name, s, 
                           {**files, "F.MAC": "\n".join(ls) + "\n"})) is False
    if sw and bad(lines, ""):
        sw = ""
    size = max(1, len(lines) // 2)
    while time.time() < deadline:
        i, cut = 0, False
        while i < len(lines) and time.time() < deadline:
            less = lines[:i] + lines[i + size:]
            if less and bad(less, sw):
                lines, cut = less, True
            else:
                i += size
        if size > 1:
            size = max(1, size // 2)
        elif not cut:
            break
    small = (name, sw, {**files, "F.MAC": "\n".join(lines) + "\n"})
    pair.check(small)
    return small


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-k", default=",".join(KINDS))
    ap.add_argument("-s", type=int, default=1, help="seed")
    ap.add_argument("-n", type=int, default=20, help="programs of each kind")
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("-t", type=float, default=60, help="time limit")
    ap.add_argument("-o", help="append reduced cases to this file")
    ap.add_argument("-p", action="store_true", help="print programs only")
    ap.add_argument("-m", type=int, default=8, help="stop after M failures")
    args = ap.parse_args()
    tables()
    todo = [(k, i) for i in range(args.n) for k in args.k.split(",")]
    if args.p:
        for k, i in todo:
            _, sw, files = program(args.s, k, i)
            print(source(f"{k}{i}", sw, files), end="")
        return 0
    lock, end = threading.Lock(), time.time() + args.t
    done, hung, failed = [], [], []

    def work():
        pair = Pair()
        while time.time() < end and len(failed) < args.m:
            with lock:
                if not todo:
                    break
                k, i = todo.pop(0)
            case = program(args.s, k, i)
            ok = pair.check(case)
            done.append(k)
            if ok is None:      # nothing to compare with
                hung.append(f"{k}{i}")
                with lock:
                    print(f"SKIP {k}{i} (seed {args.s})", *pair.log, sep="\n")
            elif not ok:
                failed.append(f"{k}{i}")
                small = reduce(pair, case, end + 20)
                text = source(f"{k}{i}", *small[1:])
                with lock:
                    print(f"FAIL {k}{i} (seed {args.s})", text.rstrip(),
                          *pair.log, sep="\n", flush=True)
                    if args.o:
                        with open(args.o, "a") as fh:
                            fh.write(text)
        pair.close()

    pool = [threading.Thread(target=work) for _ in range(args.j)]
    for t in pool:
        t.start()
    for t in pool:
        t.join()
    print(f"{len(done)} programs, {len(failed)} differ, {len(hung)} skipped, "
          f"{len(todo)} not run")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
