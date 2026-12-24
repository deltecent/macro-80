"""Make a REL file from a list of items, for streams that M80 cannot write.

One item on a line; numbers are hex:

    bytes 21 00 c9              absolute bytes
    word P 0005                 a word in segment A, P, D or C
    0 NAME                      items 0 to 4: a name
    4 A 03                      item 4: a type, then bytes, as name
    5 A 0010 NAME               items 5 to 7: an address and a name
    9 A 0004                    items 8 to 14: an address
    15                          end of the file
"""


def build(text):
    bits = []

    def put(v, n):
        bits.extend(v >> i & 1 for i in range(n - 1, -1, -1))

    def addr(seg, value):
        put("APDC".index(seg), 2)
        v = int(value, 16)
        put(v & 255, 8)
        put(v >> 8, 8)

    def name(raw):
        put(len(raw), 3)
        for c in raw:
            put(c, 8)

    for line in text.split("\n"):
        w = line.split(";")[0].split()
        if not w:
            continue
        if w[0] == "bytes":
            for x in w[1:]:
                put(0, 1)
                put(int(x, 16), 8)
        elif w[0] == "word":
            put(1, 1)
            addr(w[1], w[2])
        else:
            n = int(w[0])
            put(4, 3)
            put(n, 4)
            if n == 4:
                name(w[1].encode() + bytes(int(x, 16) for x in w[2:])
                     if w[1] != "H" else b"H" + w[2].encode())
            elif n < 4:
                name(w[1].encode())
            elif n < 15:
                addr(w[1], w[2])
                if n < 8:
                    name(w[3].encode())
            if n >= 14:
                put(0, -len(bits) % 8)
    put(0, -len(bits) % 1024)
    return bytes(int("".join(map(str, bits[i:i + 8])), 2)
                 for i in range(0, len(bits), 8))
