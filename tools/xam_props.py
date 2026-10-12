"""Lists the XUI property definitions a system module builds in code (xam.xex
17559 builds them at start-up instead of holding static tables): for each
function, the property names it stores, in order, with the type (the value
stored at +14h of the 48-byte XUIElementPropDef), the flags (+0) and whether
it has sub-definitions (+28h).

    python tools/xam_props.py <image.bin> <load hex> <from hex> <to hex>

It follows lis/addi (a name's address), li (constants) and stw into a
definition, within one function at a time; good enough for XUI's own
straight-line definition code.
"""
import struct
import sys


def main(path, base, lo, hi):
    d = open(path, "rb").read()
    n = len(d) // 4
    W = struct.unpack(">%dI" % n, d[:n * 4])

    def wstr(va):
        o = va - base
        if not 0 <= o < len(d) - 2 or o % 2:
            return None
        e = o
        while e < len(d) - 1 and d[e:e + 2] != b"\0\0" and e - o < 100:
            e += 2
        try:
            s = d[o:e].decode("utf-16-be")
        except UnicodeDecodeError:
            return None
        return s if s and all(32 <= ord(c) < 127 for c in s) else None

    def s16(v):
        return v - 0x10000 if v & 0x8000 else v

    func = None
    regs = {}
    cur = None          # the definition being filled: {name, fields}
    out = []
    for i in range((lo - base) // 4, (hi - base) // 4):
        w = W[i]
        a = base + 4 * i
        if w == 0x7D8802A6:                     # mflr r12: a new function
            func = a
            regs = {}
            out.append(("func", a))
            continue
        op = w >> 26
        rd, ra = (w >> 21) & 31, (w >> 16) & 31
        if op == 15 and ra == 0:
            regs[rd] = (w & 0xFFFF) << 16
        elif op == 14:                          # addi / li
            src = regs.get(ra, 0) if ra else 0
            if not isinstance(src, int):
                regs.pop(rd, None)
                continue
            regs[rd] = (src + s16(w & 0xFFFF)) & 0xFFFFFFFF
            s = wstr(regs[rd]) if ra else None
            if s:
                regs[rd] = ("str", s)
        elif op == 24:                          # ori
            if ra in regs or rd in regs:
                v = regs.get(rd)
                if isinstance(v, int):
                    regs[ra] = v | (w & 0xFFFF)
        elif op == 36:                          # stw rS, d(rA)
            disp = s16(w & 0xFFFF)
            v = regs.get(rd)
            if isinstance(v, tuple) and v[0] == "str":
                cur = {"name": v[1], "base": (ra, disp - 16)}
                out.append(("prop", cur))
            elif cur is not None and ra == cur["base"][0]:
                rel = disp - cur["base"][1]
                if rel in (0, 12, 20, 40) and v is not None:
                    cur[rel] = v
    for kind, v in out:
        if kind == "func":
            print("func %08X" % v)
        else:
            sub = v.get(40)
            print("  %-26s type=%s flags=%s extra=%s%s" % (
                v["name"], v.get(20), hex(v[0]) if isinstance(v.get(0), int) else v.get(0),
                v.get(12), " sub" if sub else ""))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main(sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4], 16))
