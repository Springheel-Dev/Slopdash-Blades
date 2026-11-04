"""Reads the XUI classes a module registers in its own code, with each class's
property definitions, and writes them in the xui_schema.txt layout that
tools/xur.py and tools/xurlearn.py read.

    python tools/xuicode.py <image.bin> <load address hex> <out schema.txt> [<base schema.txt>]

With a base schema (tools/xui_schema.txt), the classes the module doesn't
register itself are copied from it, so the output is a whole schema.

For dashboards that carry their own copy of XUI (2.0.9199's dash.xex: its XUI
has 3D classes, shaders and avatars the XDK's runtime lacks), this gives
every class's properties by name and type, from the module itself, where
tools/xurlearn.py can only guess sizes. Found 2026-11-03 on 9199 dash.xex:

  - a class is registered from a stack XUIClass (xuibase.h: cbSize,
    szClassName +4, szBaseClassName +8, szClassDetails +12, Methods +16..+24,
    pPropDefs +28, dwPropDefCount +32), e.g. XuiShader at 92186310: its name
    stored to 84(r1), its base to 88(r1), then `bl <GetPropDef>` and the
    result stored to 108(r1);
  - each GetPropDef fills a static array of XUIElementPropDef (48 bytes:
    flags +0, id +4, offset +8, extra +12, name +16, type +20, default +24,
    custom handler +28, get +32, set +36, get-sub-definitions +40, get-count
    +44) with straight-line stores, e.g. XuiShader's at 92183C90 into
    92808938, the first time it's called.

The image is the user's own (decrypted with tools/xexres.py); what this
writes is derived from it and stays local, like the image.
"""
import struct
import sys


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


class Image:
    def __init__(self, path, base):
        self.d = path if isinstance(path, (bytes, bytearray)) else open(path, "rb").read()
        self.base = base
        n = len(self.d) // 4
        self.W = struct.unpack(">%dI" % n, self.d[:n * 4])

    def word(self, a):
        i = (a - self.base) // 4
        return self.W[i] if 0 <= i < len(self.W) else None

    def wstr(self, va, empty=False):
        o = va - self.base
        if empty and 0 <= o < len(self.d) - 2 and self.d[o:o + 2] == b"\0\0":
            return ""
        if not 0 <= o < len(self.d) - 2 or o % 2:
            return None
        e = o
        while e < len(self.d) - 1 and self.d[e:e + 2] != b"\0\0" and e - o < 160:
            e += 2
        try:
            s = self.d[o:e].decode("utf-16-be")
        except UnicodeDecodeError:
            return None
        return s if s and all(32 <= ord(c) < 127 for c in s) else None


def functions(img):
    """(start, end) of each function. A function starts at an `mflr r12` or
    at the target of a `bl` (leaf functions, like XuiFigure's GetPropDef at
    9217E810, have no mflr), and ends at its `blr` or the next start
    (functions that save registers end with a branch to the restore routine,
    not a blr)."""
    starts = set()
    for i, w in enumerate(img.W):
        a = img.base + 4 * i
        if w == 0x7D8802A6:
            starts.add(a)
        elif w >> 26 == 18 and w & 3 == 1:
            off = w & 0x3FFFFFC
            if off & 0x2000000:
                off -= 0x4000000
            t = (a + off) & 0xFFFFFFFF
            if 0 <= t - img.base < 4 * len(img.W):
                starts.add(t)
    starts = sorted(starts)
    out = []
    for k, s in enumerate(starts):
        nxt = starts[k + 1] if k + 1 < len(starts) else img.base + 4 * len(img.W)
        a = s
        while a < nxt:
            if img.word(a) == 0x4E800020:
                a += 4
                break
            a += 4
        out.append((s, a))
    return out


def simulate(img, lo, hi):
    """Runs a function's straight-line code: known register values (li, lis,
    addi, ori, mr) and the words stored through them. Returns (stores into
    memory {address: value}, the calls [(address, target, the stack offset
    r3 is stored to right after, or None)], the stack stores {offset: value})."""
    regs = {1: ("sp", 0)}
    mem = {}
    stack = {}
    calls = []
    a = lo
    while a < hi:
        w = img.word(a)
        if w is None:
            break
        op = w >> 26
        rd, ra, rb = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        imm = w & 0xFFFF
        if op == 15:                                    # lis / addis
            if ra == 0:
                regs[rd] = (imm << 16) & 0xFFFFFFFF
            elif isinstance(regs.get(ra), int):
                regs[rd] = (regs[ra] + (imm << 16)) & 0xFFFFFFFF
            else:
                regs.pop(rd, None)
        elif op == 14:                                  # addi / li
            if ra == 0:
                regs[rd] = s16(imm) & 0xFFFFFFFF
            elif isinstance(regs.get(ra), int):
                regs[rd] = (regs[ra] + s16(imm)) & 0xFFFFFFFF
            elif isinstance(regs.get(ra), tuple) and regs[ra][0] == "sp":
                regs[rd] = ("sp", regs[ra][1] + s16(imm))
            else:
                regs.pop(rd, None)
        elif op == 24:                                  # ori (rA = rS | imm)
            if isinstance(regs.get(rd), int):
                regs[ra] = regs[rd] | imm
            else:
                regs.pop(ra, None)
        elif op == 31 and (w >> 1) & 0x3FF == 444 and rd == rb:     # mr rA, rS
            if rd in regs:
                regs[ra] = regs[rd]
            else:
                regs.pop(ra, None)
        elif op in (36, 62):                            # stw / std
            disp = s16(imm & (0xFFFC if op == 62 else 0xFFFF))
            base = regs.get(ra)
            v = regs.get(rd)
            if isinstance(base, int):
                t = (base + disp) & 0xFFFFFFFF
                if op == 62:
                    mem[t] = 0 if isinstance(v, int) else None
                    mem[t + 4] = v if isinstance(v, int) else None
                else:
                    mem[t] = v if isinstance(v, int) else None
            elif isinstance(base, tuple) and base[0] == "sp":
                stack[base[1] + disp] = v if isinstance(v, int) else None
        elif op == 18 and w & 1:                        # bl
            off = w & 0x3FFFFFC
            if off & 0x2000000:
                off -= 0x4000000
            target = (a + off) & 0xFFFFFFFF
            nxt = img.word(a + 4)
            after = None
            if nxt is not None and nxt >> 26 == 36 and (nxt >> 21) & 31 == 3 and (nxt >> 16) & 31 == 1:
                after = s16(nxt & 0xFFFF)
            calls.append((a, target, after))
            for r in (0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12):  # volatile registers
                regs.pop(r, None)
            regs[3] = ("ret", target)
            if after is not None:
                stack[after] = ("ret", target)
                a += 4
        elif op in (32, 34, 40, 42, 58):                # loads clobber their target
            regs.pop(rd, None)
        elif op == 31:
            regs.pop(ra if (w >> 1) & 0x3FF in (444, 28, 60, 124, 412, 476, 24, 536, 792, 824) else rd, None)
        elif op in (21, 23, 20, 28, 29):                # rlwinm, rlwnm, rlwimi, andi., andis.
            regs.pop(ra, None)
        elif op in (7, 8, 12, 13):
            regs.pop(rd, None)
        a += 4
    return mem, calls, stack


TYPES = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}


def prop_defs(img, mem, start):
    """The XUIElementPropDef records from `start`, 48 bytes apart, while they
    have a name and a type."""
    out = []
    a = start
    while True:
        name = mem.get(a + 16)
        typ = mem.get(a + 20)
        nm = img.wstr(name) if isinstance(name, int) else None
        if not nm or typ not in TYPES:
            break
        out.append({"name": nm, "type": typ, "flags": mem.get(a) or 0, "id": mem.get(a + 4) or 0,
                    "extra": mem.get(a + 12) or 0, "sub": mem.get(a + 40)})
        a += 48
    return out


def schema_text(image, base, base_schema=None, verbose=True):
    """The schema as text, from an image (a path or its bytes)."""
    img = Image(image, base)
    funcs = functions(img)
    sims = {}
    for lo, hi in funcs:
        sims[lo] = simulate(img, lo, hi)

    def defs_of(func, depth=0):
        """A GetPropDef function's definitions: its stores' first record."""
        if func not in sims or depth > 4:
            return []
        mem = sims[func][0]
        starts = sorted(a - 16 for a in mem if isinstance(mem.get(a), int) and img.wstr(mem[a])
                        and mem.get(a + 4) in TYPES)
        if not starts:
            return []
        defs = prop_defs(img, mem, starts[0])
        for p in defs:
            if p["type"] == 9 and isinstance(p["sub"], int):
                p["subdefs"] = defs_of(p["sub"], depth + 1)
        return defs

    classes = {}
    for lo, (mem, calls, stack) in sims.items():
        for at, target, after in calls:
            if after is None:
                continue
            name, basecls = stack.get(after - 24), stack.get(after - 20)
            nm = img.wstr(name) if isinstance(name, int) else None
            bn = img.wstr(basecls, True) if isinstance(basecls, int) and basecls else ("" if basecls == 0 else None)
            if nm and bn is not None and nm not in classes:
                classes[nm] = (bn, target, at)
        # Classes without definitions: a NULL pPropDefs next to the names.
        for off, v in stack.items():
            if isinstance(v, int) and img.wstr(v) and off + 4 in stack and isinstance(stack[off + 4], int) \
                    and img.wstr(stack[off + 4]) and stack.get(off + 24, "x") == 0:
                nm, bn = img.wstr(v), img.wstr(stack[off + 4])
                if nm.startswith("Xui") or bn.startswith("Xui"):
                    classes.setdefault(nm, (bn, None, lo))

    def chain(c):
        out = [c]
        seen = {c}
        while c in classes and classes[c][0] not in seen:
            c = classes[c][0]
            out.append(c)
            seen.add(c)
        return out

    lines = []

    def emit(defs, depth):
        for i, p in enumerate(defs):
            lines.append("%s%d\t%s\ttype=%d\tflags=%d\textra=%d" % ("  " * depth, i, p["name"], p["type"],
                                                                   p["flags"], p["extra"]))
            for_sub = p.get("subdefs")
            if for_sub:
                emit(for_sub, depth + 1)
            lines.append("")

    for c in sorted(classes, key=lambda c: (len(chain(c)), c)):
        bn, func, at = classes[c]
        ch = chain(c)
        lines.append("class " + " : ".join(ch))
        lines.append("")
        emit(defs_of(func) if func else [], 1)
        if verbose:
            print("%-32s : %-22s %3d props  (registered at %08X, definitions %s)" % (
                c, bn, len(defs_of(func)) if func else 0, at, "%08X" % func if func else "none"))
    # Classes the module uses but doesn't register itself (XuiElement: its
    # base is NULL, so it isn't picked up), taken whole from another schema.
    if base_schema:
        keep, block = [], False
        for line in open(base_schema, encoding="latin-1"):
            line = line.rstrip("\r\n")
            if line.startswith("class "):
                name = line[6:].split(":")[0].strip()
                block = name not in classes and "not registered" not in line
            if block:
                keep.append(line)
        lines = keep + lines
    return "\n".join(lines) + "\n"


def main(path, base, out_path, base_schema=None):
    open(out_path, "w", encoding="latin-1", newline="\n").write(schema_text(path, base, base_schema))


if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2], 16), sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else None)
