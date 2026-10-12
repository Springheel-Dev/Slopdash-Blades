"""Lists the original Xbox dashboard's materials (5960 xboxdash.xbe): for each
name the scenes use, its class (the vtable, whose one entry is the material's
render function), its flags, colours and parameter.

    python tools/xbox_materials.py <xboxdash.xbe>

The dashboard builds every material in one long function (0x57CB0-0x5A000 in
5960): new, then stores into the new object: +0 vtable, +4 name, +8 flags
(bit 1: two-sided), +0Ch colour 1, +10h colour 2, +14h parameter (the vertex
shader: 1 falloff, 2 chrome, 3 falloff with texture coordinates). Solid colours
are bytes at +0Ch..+0Fh (R, G, B, A). A derived class may replace the vtable
after its base's constructor. This follows the code with tools/x86dis.py,
tracking the registers the stores use.

What the classes do (read from their render functions):
  28BF0 falloff: vertex colour = c1 + (c2 - c1) * |N.V| (shader 1, constants
        c15 = c1, c16 = c2 - c1; alphas times the global fade at 175CA0)
  28B6C the cell wall: the same falloff, times its texture (modulate)
  28BF4 solid colour
"""
import re
import struct
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import x86dis  # noqa: E402

START, END = 0x57CB0, 0x5A000   # the 5960 function that builds them


class Xbe(x86dis.XbeImage):
    def __init__(self, path):
        super().__init__(path)

    def wstr(self, va):
        o = self.off(va)
        if o is None:
            return None
        e = o
        while e + 1 < len(self.d) and self.d[e:e + 2] != b"\0\0":
            e += 2
        try:
            s = self.d[o:e].decode("utf-16-le")
        except UnicodeDecodeError:
            return None
        return s if s and all(32 <= ord(c) < 127 for c in s) else None


def scan(x):
    regs = {}
    objs = {}           # register -> the material it holds
    out = {}
    va = START
    while va < END:
        n, t = x86dis.dis(x.bytes_at(va, 16) + b"\0" * 16, va)
        va += n
        m = re.match(r"mov (e[a-z]{2}), ([0-9A-F]+)h$", t)
        if m:
            regs[m.group(1)] = int(m.group(2), 16)
            objs.pop(m.group(1), None)
            continue
        m = re.match(r"xor (e[a-z]{2}), \1$", t)
        if m:
            regs[m.group(1)] = 0
            objs.pop(m.group(1), None)
            continue
        m = re.match(r"or (e[a-z]{2}), FFFFFFFFh$", t)
        if m:
            regs[m.group(1)] = 0xFFFFFFFF
            continue
        m = re.match(r"mov (e[a-z]{2}), (e[a-z]{2})$", t)
        if m:
            if m.group(2) in regs:
                regs[m.group(1)] = regs[m.group(2)]
            if m.group(2) in objs:
                objs[m.group(1)] = objs[m.group(2)]
            continue
        if t.startswith("call"):
            for r in ("eax", "ecx", "edx"):
                regs.pop(r, None)
                objs.pop(r, None)
            continue
        m = re.match(r"(?:mov|add|lea) (e[a-z]{2}), ", t)
        if m and not t.startswith("mov dword"):
            regs.pop(m.group(1), None)
            if not t.startswith("add"):
                objs.pop(m.group(1), None)
            continue
        # mov byte ptr [obj+d], imm8 / reg8: solid colours
        m = re.match(r"mov byte ptr \[(e[a-z]{2})\+([0-9A-F]+)h\], (\w+?)h?$", t)
        if m and m.group(1) in objs:
            disp = int(m.group(2), 16)
            v = m.group(3)
            if v in ("al", "bl", "cl", "dl"):
                v = regs.get("e" + v[0] + "x")
                v = v & 0xFF if v is not None else None
            else:
                v = int(v, 16)
            objs[m.group(1)].setdefault("bytes", {})[disp] = v
            continue
        m = re.match(r"mov dword ptr \[(e[a-z]{2})(?:\+([0-9A-F]+)h)?\], (\w+?)h?$", t)
        if not m:
            continue
        base, disp, val = m.group(1), int(m.group(2) or "0", 16), m.group(3)
        v = regs.get(val) if val.startswith("e") else int(val, 16)
        if disp == 4 and v is not None and x.wstr(v):
            name = x.wstr(v)
            cur = out.get(name)
            if cur is None:
                cur = out[name] = {"name": name, "at": va - n}
            objs[base] = cur
            continue
        cur = objs.get(base)
        if cur is None or disp not in (0, 8, 0x0C, 0x10, 0x14):
            continue
        if disp == 0:
            cur["vtable"] = v           # the last one: a derived class replaces its base's
        else:
            cur.setdefault(disp, v)
    return list(out.values())


def rgba_bytes(m):
    """The solid class's colour (bytes at +0Ch..+0Fh: R, G, B, A), or None."""
    by = m.get("bytes", {})
    if all(by.get(k) is not None for k in (0x0C, 0x0D, 0x0E, 0x0F)):
        return tuple(by[k] for k in (0x0C, 0x0D, 0x0E, 0x0F))
    return None


def table(path):
    """{name: {"class", "flags", "c1", "c2", "p", "rgba"}} for the dashboard's materials."""
    x = Xbe(path)
    out = {}
    for m in scan(x):
        if m.get("vtable") is None:
            continue
        out[m["name"]] = {"class": "%08X" % m["vtable"], "flags": m.get(8), "c1": m.get(0x0C), "c2": m.get(0x10),
                          "p": m.get(0x14), "rgba": rgba_bytes(m)}
    return out


def hx(v):
    return "%08X" % v if isinstance(v, int) else "-"


if __name__ == "__main__":
    t = table(sys.argv[1])
    for name, m in t.items():
        print("%-28s class %s  flags %s  c1 %s  c2 %s  p %s  rgba %s" % (
            name, m["class"], hx(m["flags"]), hx(m["c1"]), hx(m["c2"]), hx(m["p"]),
            "%02X%02X%02X%02X" % m["rgba"] if m["rgba"] else "-"))
    print(len(t), "materials")
