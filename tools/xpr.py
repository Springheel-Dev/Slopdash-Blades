"""Decodes original Xbox textures (.xbx, "XPR0" resources) to PNG: DXT1/DXT3/
DXT5, and swizzled or linear 32-bit A8R8G8B8 / X8R8G8B8.

    python tools/xpr.py <file.xbx>... <out dir>

decode(data) -> (width, height, rgba bytes) for the top mip level.
The textures are Microsoft's, from the user's own console: local only.
"""
import os
import struct
import sys
import zlib

FORMATS = {0x0C: "DXT1", 0x0E: "DXT3", 0x0F: "DXT5", 0x06: "A8R8G8B8", 0x07: "X8R8G8B8",
           0x12: "A8R8G8B8 linear", 0x1E: "X8R8G8B8 linear"}


def header(d):
    magic, total, hsize = struct.unpack("<4sII", d[:12])
    assert magic == b"XPR0", magic
    common, data, lock, fmt, size = struct.unpack("<IIIII", d[12:32])
    kind = (fmt >> 8) & 0xFF
    w = 1 << ((fmt >> 20) & 0xF)
    h = 1 << ((fmt >> 24) & 0xF)
    if size:                                    # linear textures give their size here
        w = (size & 0xFFF) + 1
        h = ((size >> 12) & 0xFFF) + 1
    mips = (fmt >> 16) & 0xF
    return kind, w, h, mips, hsize + data


def rgb565(c):
    r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def dxt_colours(block, dxt1):
    c0, c1, bits = struct.unpack("<HHI", block)
    a, b = rgb565(c0), rgb565(c1)
    if c0 > c1 or not dxt1:
        cols = [a + (255,), b + (255,), tuple((2 * x + y) // 3 for x, y in zip(a, b)) + (255,),
                tuple((x + 2 * y) // 3 for x, y in zip(a, b)) + (255,)]
    else:
        cols = [a + (255,), b + (255,), tuple((x + y) // 2 for x, y in zip(a, b)) + (255,), (0, 0, 0, 0)]
    return [cols[(bits >> (2 * i)) & 3] for i in range(16)]


def decode_dxt(d, w, h, kind):
    out = bytearray(w * h * 4)
    bsize = 8 if kind == 0x0C else 16
    p = 0
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            blk = d[p:p + bsize]
            p += bsize
            if kind == 0x0C:
                px = dxt_colours(blk, True)
            else:
                px = dxt_colours(blk[8:16], False)
                if kind == 0x0E:
                    abits = struct.unpack("<Q", blk[:8])[0]
                    alphas = [((abits >> (4 * i)) & 15) * 17 for i in range(16)]
                else:
                    a0, a1 = blk[0], blk[1]
                    abits = int.from_bytes(blk[2:8], "little")
                    table = [a0, a1] + ([((6 - i) * a0 + (i + 1) * a1) // 7 for i in range(6)] if a0 > a1 else
                                        [((4 - i) * a0 + (i + 1) * a1) // 5 for i in range(4)] + [0, 255])
                    alphas = [table[(abits >> (3 * i)) & 7] for i in range(16)]
                px = [c[:3] + (al,) for c, al in zip(px, alphas)]
            for i, c in enumerate(px):
                x, y = bx + (i & 3), by + (i >> 2)
                if x < w and y < h:
                    o = (y * w + x) * 4
                    out[o:o + 4] = bytes(c)
    return bytes(out)


def unswizzle_index(x, y, w, h):
    """Morton order for a power-of-two texture (as XGUnswizzleRect)."""
    o, bit, sx, sy = 0, 0, x, y
    mw, mh = w, h
    while mw > 1 or mh > 1:
        if mw > 1:
            o |= (sx & 1) << bit
            sx >>= 1
            bit += 1
            mw >>= 1
        if mh > 1:
            o |= (sy & 1) << bit
            sy >>= 1
            bit += 1
            mh >>= 1
    return o


def decode(d):
    kind, w, h, mips, at = header(d)
    body = d[at:]
    if kind in (0x0C, 0x0E, 0x0F):
        return w, h, decode_dxt(body, w, h, kind)
    if kind in (0x06, 0x07, 0x12, 0x1E):
        out = bytearray(w * h * 4)
        swz = kind in (0x06, 0x07)
        for y in range(h):
            for x in range(w):
                i = unswizzle_index(x, y, w, h) if swz else y * w + x
                b, g, r, a = body[4 * i:4 * i + 4]
                o = (y * w + x) * 4
                out[o:o + 4] = bytes((r, g, b, a if kind in (0x06, 0x12) else 255))
        return w, h, bytes(out)
    raise ValueError("texture format %#x not handled yet" % kind)


def png(w, h, rgba):
    raw = b"".join(b"\0" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))

    def chunk(t, data):
        return struct.pack(">I", len(data)) + t + data + struct.pack(">I", zlib.crc32(t + data) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    out = sys.argv[-1]
    os.makedirs(out, exist_ok=True)
    for f in sys.argv[1:-1]:
        d = open(f, "rb").read()
        kind, w, h, mips, at = header(d)
        try:
            W, H, rgba = decode(d)
        except ValueError as e:
            print("%s: %s" % (os.path.basename(f), e))
            continue
        name = os.path.splitext(os.path.basename(f))[0] + ".png"
        open(os.path.join(out, name), "wb").write(png(W, H, rgba))
        print("%s: %s %dx%d, %d mips" % (os.path.basename(f), FORMATS.get(kind, hex(kind)), W, H, mips))
