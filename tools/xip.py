"""Reads the original Xbox dashboard's .xip archives (xboxdashdata.*\\*.xip):
the scenes' scripts (.xap), meshes, textures and sounds.

    python tools/xip.py list <file.xip>...
    python tools/xip.py extract <file.xip> <out dir>

Layout (little-endian): "XIP0", u32 data offset, u16 file count, u16 name
count, u32 data size; then a 16-byte entry per file {u32 offset, u32 size,
u32 type, u32 time}; then a name table {u16 entry, u16 name offset}; then the
names (NUL-terminated); then the data from the data offset.
The files are Microsoft's, from the user's own console: local only.
"""
import os
import struct
import sys

TYPES = {0: "file", 4: "texture", 5: "vertex buffer", 6: "index buffer", 7: "mesh"}


def read(d):
    magic, data_off, nfiles, nnames, data_size = struct.unpack("<4sIHHI", d[:16])
    assert magic == b"XIP0", magic
    entries = [struct.unpack("<IIII", d[16 + 16 * i:32 + 16 * i]) for i in range(nfiles)]
    nt = 16 + 16 * nfiles
    names_at = nt + 4 * nnames
    out = []
    for i in range(nnames):
        idx, noff = struct.unpack("<HH", d[nt + 4 * i:nt + 4 * i + 4])
        end = d.index(b"\0", names_at + noff)
        name = d[names_at + noff:end].decode("latin-1")
        off, size, typ, time = entries[idx]
        out.append((name, typ, data_off + off, size))
    return out


if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "list":
        for f in sys.argv[2:]:
            d = open(f, "rb").read()
            es = read(d)
            print("%s: %d files" % (os.path.basename(f), len(es)))
            for name, typ, off, size in es:
                print("  %-40s %-14s %8d  %r" % (name, TYPES.get(typ, "type %d" % typ), size, d[off:off + 8]))
    elif cmd == "extract":
        d = open(sys.argv[2], "rb").read()
        os.makedirs(sys.argv[3], exist_ok=True)
        for name, typ, off, size in read(d):
            open(os.path.join(sys.argv[3], name.replace("\\", "_").replace("/", "_")), "wb").write(d[off:off + size])
