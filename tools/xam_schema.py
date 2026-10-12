"""Reads XUI's property definitions out of a system module's image (e.g.
xam.xex 17559, decrypted and decompressed): runs of XUIElementPropDef (48
bytes: flags, id, offset, extra, name (UTF-16 pointer), type, default, custom
handler, get, set, get-sub-definitions, get-count), printed in the
xui_schema.txt style, one run per class.

    python tools/xam_schema.py <image.bin> <load address hex>

The runs aren't named here (the class registrations point at them); match
them by their property names.
"""
import struct
import sys


def main(path, base):
    d = open(path, "rb").read()
    end = base + len(d)

    def wstr(va):
        o = va - base
        if not 0 <= o < len(d) - 2 or o % 2:
            return None
        e = o
        while e < len(d) - 1 and d[e:e + 2] != b"\0\0" and e - o < 128:
            e += 2
        try:
            s = d[o:e].decode("utf-16-be")
        except UnicodeDecodeError:
            return None
        return s if s and all(32 <= ord(c) < 127 for c in s) else None

    def rec(o):
        f = struct.unpack(">12I", d[o:o + 48])
        ok = base <= f[4] < end and 1 <= f[5] <= 10 and f[0] < 0x10000
        return f, (wstr(f[4]) if ok else None)

    o = 0
    while o < len(d) - 48:
        f, nm = rec(o)
        if not nm:
            o += 4
            continue
        run = []
        p = o
        while p < len(d) - 48:
            g, n = rec(p)
            if not n:
                break
            run.append((g, n))
            p += 48
        print("array %08X n=%d" % (base + o, len(run)))
        for g, n in run:
            print("  %d\t%s\ttype=%d\tflags=%#x\tsub=%08X" % (g[1], n, g[5], g[0], g[10]))
        o = p


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main(sys.argv[1], int(sys.argv[2], 16))
