"""A small PowerPC (Xenon, big-endian) disassembler for reading system code:
the common integer, load/store, branch and SPR instructions; anything else
prints as .long. Enough to follow calls and data references.

    python tools/ppcdis.py <image> <base hex> <start hex> [count] [--strings] [--names names.json]

--strings: after each lis/addi or lis/ori pair, the UTF-16 or ASCII string at
that address, when there is one.
"""
import struct
import sys

SPR = {1: "xer", 8: "lr", 9: "ctr", 268: "tb"}


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def r(n):
    return "r%d" % n


def disasm(w, pc):
    op = w >> 26
    rd, ra, rb = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
    imm, uimm = s16(w & 0xFFFF), w & 0xFFFF
    if op == 18:
        li = w & 0x03FFFFFC
        if li & 0x02000000:
            li -= 0x04000000
        tgt = (li if w & 2 else pc + li) & 0xFFFFFFFF
        return ("bl" if w & 1 else "b") + ("a" if w & 2 else "") + " %08X" % tgt, tgt
    if op == 16:
        bd = w & 0xFFFC
        if bd & 0x8000:
            bd -= 0x10000
        tgt = (pc + bd) & 0xFFFFFFFF
        bo, bi = rd, ra
        cond = {12: "t", 4: "f", 16: "dnz", 18: "dz", 20: ""}.get(bo & 0x1E, "?%d" % bo)
        names = ["lt", "gt", "eq", "so"]
        return "b%s%s cr%d.%s, %08X" % (cond, "l" if w & 1 else "", bi // 4, names[bi % 4], tgt), tgt
    if op == 19:
        xo = (w >> 1) & 0x3FF
        if xo == 16:
            return ("blrl" if w & 1 else "blr") if rd == 20 else "bclr %d,%d" % (rd, ra), None
        if xo == 528:
            return ("bctrl" if w & 1 else "bctr") if rd == 20 else "bcctr %d,%d" % (rd, ra), None
        if xo == 150:
            return "isync", None
    if op == 14:
        return ("li %s, %d" % (r(rd), imm)) if ra == 0 else "addi %s, %s, %d" % (r(rd), r(ra), imm), None
    if op == 15:
        return ("lis %s, 0x%X" % (r(rd), uimm)) if ra == 0 else "addis %s, %s, 0x%X" % (r(rd), r(ra), uimm), None
    if op == 24:
        return ("nop" if w == 0x60000000 else "ori %s, %s, 0x%X" % (r(ra), r(rd), uimm)), None
    if op == 25:
        return "oris %s, %s, 0x%X" % (r(ra), r(rd), uimm), None
    if op == 28:
        return "andi. %s, %s, 0x%X" % (r(ra), r(rd), uimm), None
    if op == 11:
        return "cmpwi cr%d, %s, %d" % (rd >> 2, r(ra), imm), None
    if op == 10:
        return "cmplwi cr%d, %s, %d" % (rd >> 2, r(ra), uimm), None
    if op == 7:
        return "mulli %s, %s, %d" % (r(rd), r(ra), imm), None
    if op == 8:
        return "subfic %s, %s, %d" % (r(rd), r(ra), imm), None
    if op == 12:
        return "addic %s, %s, %d" % (r(rd), r(ra), imm), None
    mem = {32: "lwz", 33: "lwzu", 34: "lbz", 35: "lbzu", 36: "stw", 37: "stwu", 38: "stb", 39: "stbu",
           40: "lhz", 41: "lhzu", 42: "lha", 44: "sth", 45: "sthu", 46: "lmw", 47: "stmw", 48: "lfs",
           50: "lfd", 52: "stfs", 54: "stfd"}
    if op in mem:
        reg = ("f%d" % rd) if op >= 48 else r(rd)
        return "%s %s, %d(%s)" % (mem[op], reg, imm, r(ra)), None
    if op == 58:
        ds = s16(w & 0xFFFC)
        return "%s %s, %d(%s)" % (["ld", "ldu", "lwa", "?"][w & 3], r(rd), ds, r(ra)), None
    if op == 62:
        ds = s16(w & 0xFFFC)
        return "%s %s, %d(%s)" % (["std", "stdu", "?", "?"][w & 3], r(rd), ds, r(ra)), None
    if op == 21:
        sh, mb, me = rb, (w >> 6) & 31, (w >> 1) & 31
        return "rlwinm%s %s, %s, %d, %d, %d" % ("." if w & 1 else "", r(ra), r(rd), sh, mb, me), None
    if op == 20:
        return "rlwimi %s, %s, %d, %d, %d" % (r(ra), r(rd), rb, (w >> 6) & 31, (w >> 1) & 31), None
    if op == 30:
        return "rld* %s, %s (%08X)" % (r(ra), r(rd), w), None
    if op == 31:
        xo = (w >> 1) & 0x3FF
        if xo == 444 and rd == rb:
            return "mr %s, %s" % (r(ra), r(rd)), None
        x = {266: "add", 40: "subf", 235: "mullw", 491: "divw", 459: "divwu", 28: "and", 444: "or",
             316: "xor", 124: "nor", 60: "andc", 24: "slw", 536: "srw", 792: "sraw", 23: "lwzx",
             151: "stwx", 87: "lbzx", 215: "stbx", 279: "lhzx", 407: "sthx", 21: "ldx", 149: "stdx",
             104: "neg", 8: "subfc", 10: "addc", 138: "adde", 136: "subfe", 202: "addze", 200: "subfze"}
        if xo == 0:
            return "cmpw cr%d, %s, %s" % (rd >> 2, r(ra), r(rb)), None
        if xo == 32:
            return "cmplw cr%d, %s, %s" % (rd >> 2, r(ra), r(rb)), None
        if xo == 339:
            spr = ((w >> 16) & 31) | (((w >> 11) & 31) << 5)
            return "mf%s %s" % (SPR.get(spr, "spr%d" % spr), r(rd)), None
        if xo == 467:
            spr = ((w >> 16) & 31) | (((w >> 11) & 31) << 5)
            return "mt%s %s" % (SPR.get(spr, "spr%d" % spr), r(rd)), None
        if xo == 824:
            return "srawi %s, %s, %d" % (r(ra), r(rd), rb), None
        if xo == 954:
            return "extsb %s, %s" % (r(ra), r(rd)), None
        if xo == 922:
            return "extsh %s, %s" % (r(ra), r(rd)), None
        if xo == 26:
            return "cntlzw %s, %s" % (r(ra), r(rd)), None
        if xo == 598:
            return "sync", None
        if xo in (54, 86, 278, 1014):
            return "dcb* %s, %s" % (r(ra), r(rb)), None
        if xo in x:
            n = x[xo]
            if n in ("and", "or", "xor", "nor", "andc", "slw", "srw", "sraw"):
                return "%s %s, %s, %s" % (n, r(ra), r(rd), r(rb)), None
            if n in ("neg", "addze", "subfze"):
                return "%s %s, %s" % (n, r(rd), r(ra)), None
            return "%s %s, %s, %s" % (n, r(rd), r(ra), r(rb)), None
    if op in (59, 63):                      # floating point: single (59) and double (63)
        fd, fa, fb, fc = rd, ra, rb, (w >> 6) & 31
        xo5, xo10 = (w >> 1) & 31, (w >> 1) & 0x3FF
        sfx = "s" if op == 59 else ""
        a5 = {18: "fdiv", 20: "fsub", 21: "fadd", 25: "fmul", 28: "fmsub", 29: "fmadd", 30: "fnmsub", 31: "fnmadd"}
        if xo5 in a5:
            if xo5 == 25:
                return "fmul%s f%d, f%d, f%d" % (sfx, fd, fa, fc), None
            if xo5 >= 28:
                return "%s%s f%d, f%d, f%d, f%d" % (a5[xo5], sfx, fd, fa, fc, fb), None
            return "%s%s f%d, f%d, f%d" % (a5[xo5], sfx, fd, fa, fb), None
        if op == 63:
            x = {0: "fcmpu", 12: "frsp", 14: "fctiw", 15: "fctiwz", 40: "fneg", 72: "fmr", 264: "fabs",
                 846: "fcfid", 815: "fctidz", 32: "fcmpo"}
            if xo10 in x:
                if xo10 in (0, 32):
                    return "%s cr%d, f%d, f%d" % (x[xo10], fd >> 2, fa, fb), None
                return "%s f%d, f%d" % (x[xo10], fd, fb), None
    return ".long 0x%08X" % w, None


def string_at(img, base, addr):
    o = addr - base
    if not 0 <= o < len(img) - 2:
        return None
    w = ""
    p = o
    while p + 1 < len(img):
        c = struct.unpack(">H", img[p:p + 2])[0]
        if not 0x20 <= c < 0x7F:
            break
        w += chr(c)
        p += 2
    if len(w) >= 3:
        return 'L"%s"' % w
    a = img[o:o + 64].split(b"\0")[0]
    if len(a) >= 3 and all(0x20 <= c < 0x7F for c in a):
        return '"%s"' % a.decode()
    return None


def main():
    img = open(sys.argv[1], "rb").read()
    base = int(sys.argv[2], 16)
    start = int(sys.argv[3], 16)
    count = int(sys.argv[4]) if len(sys.argv) > 4 and sys.argv[4].isdigit() else 64
    strings = "--strings" in sys.argv
    names = {}
    if "--names" in sys.argv:              # {"ADDR": "name"}: call targets to label (e.g. import thunks)
        import json
        names = {int(k, 16): v for k, v in json.load(open(sys.argv[sys.argv.index("--names") + 1])).items()}
    regs = {}
    for i in range(count):
        pc = start + 4 * i
        o = pc - base
        if not 0 <= o < len(img) - 3:
            break
        w = struct.unpack(">I", img[o:o + 4])[0]
        text, target = disasm(w, pc)
        note = "  ; " + names[target] if target in names else ""
        op = w >> 26
        if op == 15 and ((w >> 16) & 31) == 0:
            regs[(w >> 21) & 31] = (w & 0xFFFF) << 16
        elif op in (14, 24, 32, 36, 48, 52) and regs.get((w >> 16) & 31) is not None:
            val = (regs[(w >> 16) & 31] + (s16(w & 0xFFFF) if op != 24 else (w & 0xFFFF))) & 0xFFFFFFFF
            note = "  ; %08X" % val
            if op in (48, 52) and 0 <= val - base < len(img) - 3:
                note += " = %g" % struct.unpack(">f", img[val - base:val - base + 4])[0]
            if strings:
                s = string_at(img, base, val)
                if s:
                    note += " " + s
            if op in (14, 24):
                regs[(w >> 21) & 31 if op == 14 else (w >> 16) & 31] = None
                if op == 14:
                    regs.pop((w >> 21) & 31, None)
        print("%08X: %08X  %s%s" % (pc, w, text, note))


if __name__ == "__main__":
    main()
