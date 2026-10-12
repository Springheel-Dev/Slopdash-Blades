"""Minimal STFS (CON/LIVE/PIRS) extractor, e.g. for a $SystemUpdate package:

    python tools/stfs.py <package> <out dir>

The files it writes are the package owner's (Microsoft's for an update): local only.
"""
import os, struct, sys, hashlib

d = open(sys.argv[1], "rb").read()
out = sys.argv[2]
assert d[:4] in (b"CON ", b"LIVE", b"PIRS"), d[:4]
header_size = struct.unpack(">I", d[0x340:0x344])[0]
vd = 0x379
flags = d[vd + 2]
ft_blocks = struct.unpack("<H", d[vd + 3:vd + 5])[0]
ft_start = int.from_bytes(d[vd + 5:vd + 8], "little")
read_only = flags & 1
shift = 0 if (((header_size + 0xFFF) & 0xB000) == 0xB000 or read_only) else 1
first = (header_size + 0xFFF) & ~0xFFF


def off(b):
    blk, base = b, 170
    for _ in range(3):
        blk += ((b + base) // base) << shift
        if b < base:
            break
        base *= 170
    return first + (blk << 12)


def hash_entry(b):
    # level-0 hash table holding block b: the block right before its group
    group = b // 170
    blk = group * 171 if shift == 0 else group * 172
    # add the higher-level tables that precede it
    if b >= 170:
        blk += ((b // 28900) + 1) << shift
    if b >= 28900:
        blk += 1 << shift
    return first + (blk << 12) + (b % 170) * 24


def blocks(start, count, contiguous):
    b = start
    for i in range(count):
        yield b
        if contiguous:
            b += 1
        else:
            e = hash_entry(b)
            b = int.from_bytes(d[e + 21:e + 24], "big")


table = b"".join(d[off(b):off(b) + 4096] for b in blocks(ft_start, ft_blocks, False))
entries = []
for i in range(len(table) // 64):
    e = table[i * 64:i * 64 + 64]
    nl = e[0x28] & 0x3F
    if nl == 0:
        continue
    name = e[:nl].decode("latin-1")
    isdir = e[0x28] & 0x80
    contig = e[0x28] & 0x40
    nblk = int.from_bytes(e[0x29:0x2C], "little")
    start = int.from_bytes(e[0x2F:0x32], "little")
    parent = struct.unpack(">h", e[0x32:0x34])[0]
    size = struct.unpack(">I", e[0x34:0x38])[0]
    entries.append((name, isdir, contig, nblk, start, parent, size))


def path(i):
    p, parent = entries[i][0], entries[i][5]
    while parent != -1 and 0 <= parent < len(entries):
        p = entries[parent][0] + "/" + p
        parent = entries[parent][5]
    return p


for i, (name, isdir, contig, nblk, start, parent, size) in enumerate(entries):
    p = os.path.join(out, path(i))
    if isdir:
        os.makedirs(p, exist_ok=True)
        continue
    os.makedirs(os.path.dirname(p), exist_ok=True)
    data = b"".join(d[off(b):off(b) + 4096] for b in blocks(start, nblk, contig))[:size]
    open(p, "wb").write(data)
    print("%9d %s%s" % (size, path(i), "" if contig else "  (chained)"))
