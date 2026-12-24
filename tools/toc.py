#!/usr/bin/env python3
"""Rewrite the contents page of a guide from its headings and its PDF.

    usage: toc.py GUIDE.md GUIDE.pdf

Finds the page of each # and ## heading with pdftotext and puts the list into
the .toc block of the Markdown file. Prints the number of the physical page on
which the body starts. Exit status 0 if the contents were right, 3 if they were
changed (make the PDF again), 1 for an error.
"""
import html
import re
import subprocess
import sys


def plain(text):
    return re.sub(r"[`*\\]", "", text)


def squeeze(text):
    return re.sub(r"\s+", "", text)


def headings(body):
    fence = False
    for line in body.split("\n"):
        if line.startswith("```"):
            fence = not fence
        m = None if fence else re.match(r"(##?) (.*)", line)
        if m:
            yield len(m[1]) - 1, plain(m[2].strip())


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    path, pdf = sys.argv[1:]
    with open(path, encoding="utf-8") as fh:
        text = fh.read()
    start = text.index('<div class="body">')
    pages = subprocess.run(["pdftotext", "-layout", pdf, "-"], check=True,
                           capture_output=True, text=True).stdout.split("\f")
    # Every line of a page, and every two lines, for headings that wrap.
    lines = []
    for page in pages:
        one = [squeeze(x) for x in page.split("\n") if x.strip()]
        lines.append(set(one) | {a + b for a, b in zip(one, one[1:])})

    items = list(headings(text[start:]))
    # The contents show the same words, followed by a page number.
    at = first = next((i for i, x in enumerate(lines)
                       if squeeze(items[0][1]) in x), None)
    toc = []
    for level, title in items:
        while at is not None and at < len(lines) and \
                squeeze(title) not in lines[at]:
            at += 1
        if at is None or at == len(lines):
            sys.exit(f"toc: heading not found in the PDF: {title}")
        label = re.sub(r"^(APPENDIX \w+\.|[\d.]+)\s+", r"\1  ", title)
        toc.append(f'<div class="toc-line l{level}"><span>'
                   f'{html.escape(label, quote=False)}</span>'
                   f'<span class="pg">{at - first + 1}</span></div>')
    new = re.sub(r'(<span class="toc-h">Page</span></div>\n\n).*?\n(\n</div>)',
                 lambda m: m[1] + "\n".join(toc) + "\n" + m[2], text,
                 count=1, flags=re.S)
    print(first + 1)
    if new != text:
        with open(path, "w", encoding="utf-8") as fh:
            fh.write(new)
        sys.exit(3)


if __name__ == "__main__":
    main()
