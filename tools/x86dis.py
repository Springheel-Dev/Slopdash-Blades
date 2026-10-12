"""A small 32-bit x86 disassembler, enough to read compiled C++ of the
original Xbox era (integer ops, x87 and scalar SSE floats, D3D calls).
Written for reading the dashboard's material render code; anything it
doesn't know comes out as "db xx".

    python tools/x86dis.py <file> <file offset hex | va hex with --xbe> [count]
    python tools/x86dis.py --xbe <xboxdash.xbe> <va hex> [count]

dis(code, va) -> (length, text) for one instruction.
"""
import struct
import sys

R32 = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
R16 = ["ax", "cx", "dx", "bx", "sp", "bp", "si", "di"]
R8 = ["al", "cl", "dl", "bl", "ah", "ch", "dh", "bh"]
XMM = ["xmm%d" % i for i in range(8)]
CC = ["o", "no", "b", "ae", "e", "ne", "be", "a", "s", "ns", "p", "np", "l", "ge", "le", "g"]
ALU = ["add", "or", "adc", "sbb", "and", "sub", "xor", "cmp"]
SHIFT = ["rol", "ror", "rcl", "rcr", "shl", "shr", "sal", "sar"]


class Insn:
    def __init__(self, code, va):
        self.c = code
        self.p = 0
        self.va = va
        self.opsize = 4
        self.seg = ""
        self.rep = ""

    def u8(self):
        v = self.c[self.p]
        self.p += 1
        return v

    def s8(self):
        v = self.u8()
        return v - 256 if v & 0x80 else v

    def u16(self):
        v = struct.unpack("<H", self.c[self.p:self.p + 2])[0]
        self.p += 2
        return v

    def u32(self):
        v = struct.unpack("<I", self.c[self.p:self.p + 4])[0]
        self.p += 4
        return v

    def s32(self):
        v = self.u32()
        return v - (1 << 32) if v & 0x80000000 else v

    def imm(self, size):
        return self.u8() if size == 1 else self.u16() if size == 2 else self.u32()

    def modrm(self, size=None, regs=None):
        """-> (reg field, r/m text)."""
        m = self.u8()
        mod, reg, rm = m >> 6, (m >> 3) & 7, m & 7
        size = size or self.opsize
        if mod == 3:
            names = regs or (R32 if size == 4 else R16 if size == 2 else R8)
            return reg, names[rm]
        if rm == 4:
            sib = self.u8()
            scale, index, base = 1 << (sib >> 6), (sib >> 3) & 7, sib & 7
            parts = []
            if base == 5 and mod == 0:
                disp = self.s32()
                parts.append(None)
            else:
                parts.append(R32[base])
                disp = None
            if index != 4:
                parts.append("%s*%d" % (R32[index], scale) if scale > 1 else R32[index])
            parts = [x for x in parts if x]
            if disp is None:
                disp = self.s8() if mod == 1 else self.s32() if mod == 2 else 0
        elif rm == 5 and mod == 0:
            parts, disp = [], self.u32()
        else:
            parts = [R32[rm]]
            disp = self.s8() if mod == 1 else self.s32() if mod == 2 else 0
        s = "+".join(parts)
        if disp or not parts:
            if parts:
                s += ("+%Xh" % disp) if disp >= 0 else ("-%Xh" % -disp)
            else:
                s = "%Xh" % (disp & 0xFFFFFFFF)
        ptr = {1: "byte", 2: "word", 4: "dword", 8: "qword", 10: "tbyte", 16: "xmmword"}.get(size, "")
        return reg, "%s ptr %s[%s]" % (ptr, self.seg, s)


def rel(insn, disp):
    return "%08X" % ((insn.va + insn.p + disp) & 0xFFFFFFFF)


X87_MEM = {
    0xD8: ["fadd", "fmul", "fcom", "fcomp", "fsub", "fsubr", "fdiv", "fdivr"],
    0xD9: ["fld", None, "fst", "fstp", "fldenv", "fldcw", "fnstenv", "fnstcw"],
    0xDA: ["fiadd", "fimul", "ficom", "ficomp", "fisub", "fisubr", "fidiv", "fidivr"],
    0xDB: ["fild", "fisttp", "fist", "fistp", None, "fld", None, "fstp"],
    0xDC: ["fadd", "fmul", "fcom", "fcomp", "fsub", "fsubr", "fdiv", "fdivr"],
    0xDD: ["fld", "fisttp", "fst", "fstp", "frstor", None, "fnsave", "fnstsw"],
    0xDE: ["fiadd", "fimul", "ficom", "ficomp", "fisub", "fisubr", "fidiv", "fidivr"],
    0xDF: ["fild", "fisttp", "fist", "fistp", "fbld", "fild", "fbstp", "fistp"],
}
X87_SIZE = {0xD8: 4, 0xD9: 4, 0xDA: 4, 0xDB: 4, 0xDC: 8, 0xDD: 8, 0xDE: 2, 0xDF: 2}
D9_REG = {0xE0: "fchs", 0xE1: "fabs", 0xE4: "ftst", 0xE5: "fxam", 0xE8: "fld1", 0xE9: "fldl2t", 0xEA: "fldl2e",
          0xEB: "fldpi", 0xEC: "fldlg2", 0xED: "fldln2", 0xEE: "fldz", 0xF0: "f2xm1", 0xF1: "fyl2x", 0xF2: "fptan",
          0xF3: "fpatan", 0xF8: "fprem", 0xFA: "fsqrt", 0xFB: "fsincos", 0xFC: "frndint", 0xFD: "fscale",
          0xFE: "fsin", 0xFF: "fcos", 0xC9: "fxch"}

SSE = {  # 0F xx, by prefix (None, 66, F3, F2)
    0x10: ("movups", "movupd", "movss", "movsd"), 0x11: ("movups", "movupd", "movss", "movsd"),
    0x28: ("movaps", "movapd", None, None), 0x29: ("movaps", "movapd", None, None),
    0x2A: ("cvtpi2ps", "cvtpi2pd", "cvtsi2ss", "cvtsi2sd"), 0x2C: ("cvttps2pi", None, "cvttss2si", "cvttsd2si"),
    0x2D: ("cvtps2pi", None, "cvtss2si", "cvtsd2si"), 0x2E: ("ucomiss", "ucomisd", None, None),
    0x2F: ("comiss", "comisd", None, None), 0x51: ("sqrtps", "sqrtpd", "sqrtss", "sqrtsd"),
    0x52: ("rsqrtps", None, "rsqrtss", None), 0x53: ("rcpps", None, "rcpss", None),
    0x54: ("andps", "andpd", None, None), 0x55: ("andnps", "andnpd", None, None),
    0x56: ("orps", "orpd", None, None), 0x57: ("xorps", "xorpd", None, None),
    0x58: ("addps", "addpd", "addss", "addsd"), 0x59: ("mulps", "mulpd", "mulss", "mulsd"),
    0x5C: ("subps", "subpd", "subss", "subsd"), 0x5D: ("minps", "minpd", "minss", "minsd"),
    0x5E: ("divps", "divpd", "divss", "divsd"), 0x5F: ("maxps", "maxpd", "maxss", "maxsd"),
    0x14: ("unpcklps", "unpcklpd", None, None), 0x15: ("unpckhps", "unpckhpd", None, None),
    0xC6: ("shufps", "shufpd", None, None), 0x12: ("movlps", "movlpd", None, None),
    0x13: ("movlps", "movlpd", None, None), 0x16: ("movhps", "movhpd", None, None),
    0x17: ("movhps", "movhpd", None, None),
}


def dis(code, va):
    i = Insn(code, va)
    pre = None
    while True:
        b = code[i.p]
        if b == 0x66:
            i.opsize = 2
            pre = 0x66
        elif b in (0xF2, 0xF3):
            pre = b
            i.rep = "rep " if b == 0xF3 else "repne "
        elif b in (0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65):
            i.seg = {0x26: "es:", 0x2E: "cs:", 0x36: "ss:", 0x3E: "ds:", 0x64: "fs:", 0x65: "gs:"}[b]
        elif b == 0xF0:
            pass
        else:
            break
        i.p += 1
    try:
        t = one(i, pre)
    except (IndexError, struct.error):
        t = None
    if t is None:
        i.p = 1
        t = "db %02X" % code[0]
    return i.p, t


def one(i, pre):
    op = i.u8()
    sz = i.opsize
    # ALU r/m,r ; r,r/m ; al/eax,imm
    if op < 0x40 and (op & 7) < 6 and op not in (0x0F,):
        name = ALU[op >> 3]
        k = op & 7
        if k == 0:
            r, m = i.modrm(1)
            return "%s %s, %s" % (name, m, R8[r])
        if k == 1:
            r, m = i.modrm()
            return "%s %s, %s" % (name, m, (R32 if sz == 4 else R16)[r])
        if k == 2:
            r, m = i.modrm(1)
            return "%s %s, %s" % (name, R8[r], m)
        if k == 3:
            r, m = i.modrm()
            return "%s %s, %s" % (name, (R32 if sz == 4 else R16)[r], m)
        if k == 4:
            return "%s al, %02Xh" % (name, i.u8())
        if k == 5:
            return "%s %s, %Xh" % (name, "eax" if sz == 4 else "ax", i.imm(sz))
    if 0x40 <= op < 0x48:
        return "inc %s" % R32[op - 0x40]
    if 0x48 <= op < 0x50:
        return "dec %s" % R32[op - 0x48]
    if 0x50 <= op < 0x58:
        return "push %s" % R32[op - 0x50]
    if 0x58 <= op < 0x60:
        return "pop %s" % R32[op - 0x58]
    if op == 0x60:
        return "pushad"
    if op == 0x61:
        return "popad"
    if op == 0x68:
        return "push %Xh" % i.u32()
    if op == 0x6A:
        return "push %Xh" % (i.s8() & 0xFFFFFFFF)
    if op in (0x69, 0x6B):
        r, m = i.modrm()
        v = i.u32() if op == 0x69 else i.s8()
        return "imul %s, %s, %Xh" % (R32[r], m, v & 0xFFFFFFFF)
    if 0x70 <= op < 0x80:
        d = i.s8()
        return "j%s %s" % (CC[op - 0x70], rel(i, d))
    if op in (0x80, 0x81, 0x83):
        s = 1 if op == 0x80 else sz
        r, m = i.modrm(s)
        v = i.u8() if op == 0x80 else (i.imm(sz) if op == 0x81 else i.s8() & (0xFFFFFFFF if sz == 4 else 0xFFFF))
        return "%s %s, %Xh" % (ALU[r], m, v)
    if op in (0x84, 0x85):
        s = 1 if op == 0x84 else sz
        r, m = i.modrm(s)
        return "test %s, %s" % (m, (R8 if s == 1 else R32 if s == 4 else R16)[r])
    if op in (0x86, 0x87):
        s = 1 if op == 0x86 else sz
        r, m = i.modrm(s)
        return "xchg %s, %s" % (m, (R8 if s == 1 else R32)[r])
    if 0x88 <= op <= 0x8B:
        s = 1 if op in (0x88, 0x8A) else sz
        r, m = i.modrm(s)
        rn = (R8 if s == 1 else R32 if s == 4 else R16)[r]
        return "mov %s, %s" % ((m, rn) if op in (0x88, 0x89) else (rn, m))
    if op == 0x8D:
        r, m = i.modrm()
        return "lea %s, %s" % (R32[r], m.split(" ptr ")[-1])
    if op == 0x8F:
        r, m = i.modrm()
        return "pop %s" % m
    if op == 0x90:
        return "nop"
    if 0x91 <= op < 0x98:
        return "xchg eax, %s" % R32[op - 0x90]
    if op == 0x98:
        return "cwde"
    if op == 0x99:
        return "cdq"
    if op == 0x9B:
        return "fwait"
    if op == 0x9C:
        return "pushfd"
    if op == 0x9D:
        return "popfd"
    if op == 0x9E:
        return "sahf"
    if op == 0x9F:
        return "lahf"
    if 0xA0 <= op <= 0xA3:
        a = i.u32()
        s = 1 if op in (0xA0, 0xA2) else sz
        rn = "al" if s == 1 else "eax"
        return "mov %s, [%Xh]" % (rn, a) if op < 0xA2 else "mov [%Xh], %s" % (a, rn)
    if op in (0xA4, 0xA5, 0xAA, 0xAB, 0xAC, 0xAD, 0xA6, 0xA7, 0xAE, 0xAF):
        n = {0xA4: "movsb", 0xA5: "movsd", 0xAA: "stosb", 0xAB: "stosd", 0xAC: "lodsb", 0xAD: "lodsd",
             0xA6: "cmpsb", 0xA7: "cmpsd", 0xAE: "scasb", 0xAF: "scasd"}[op]
        return i.rep + n
    if op == 0xA8:
        return "test al, %02Xh" % i.u8()
    if op == 0xA9:
        return "test eax, %Xh" % i.imm(sz)
    if 0xB0 <= op < 0xB8:
        return "mov %s, %02Xh" % (R8[op - 0xB0], i.u8())
    if 0xB8 <= op < 0xC0:
        return "mov %s, %Xh" % ((R32 if sz == 4 else R16)[op - 0xB8], i.imm(sz))
    if op in (0xC0, 0xC1, 0xD0, 0xD1, 0xD2, 0xD3):
        s = 1 if op in (0xC0, 0xD0, 0xD2) else sz
        r, m = i.modrm(s)
        cnt = i.u8() if op in (0xC0, 0xC1) else (1 if op in (0xD0, 0xD1) else "cl")
        return "%s %s, %s" % (SHIFT[r], m, cnt)
    if op == 0xC2:
        return "ret %Xh" % i.u16()
    if op == 0xC3:
        return "ret"
    if op in (0xC6, 0xC7):
        s = 1 if op == 0xC6 else sz
        r, m = i.modrm(s)
        return "mov %s, %Xh" % (m, i.imm(s))
    if op == 0xC9:
        return "leave"
    if op == 0xCC:
        return "int3"
    if op == 0xCD:
        return "int %02Xh" % i.u8()
    if 0xD8 <= op <= 0xDF:
        m = i.c[i.p]
        if m >> 6 == 3:
            i.p += 1
            st = m & 7
            reg = (m >> 3) & 7
            if op == 0xD9:
                if m in D9_REG:
                    return D9_REG[m]
                if reg == 0:
                    return "fld st(%d)" % st
                if reg == 1:
                    return "fxch st(%d)" % st
                return "fpu D9 %02X" % m
            if op in (0xD8, 0xDC, 0xDE):
                names = ["fadd", "fmul", "fcom", "fcomp", "fsub", "fsubr", "fdiv", "fdivr"]
                if op == 0xD8:
                    return "%s st, st(%d)" % (names[reg], st)
                if op == 0xDE:
                    if m == 0xD9:
                        return "fcompp"
                    swap = {4: "fsubrp", 5: "fsubp", 6: "fdivrp", 7: "fdivp"}
                    return "%s st(%d), st" % (swap.get(reg, names[reg] + "p"), st)
                swap = {4: "fsubr", 5: "fsub", 6: "fdivr", 7: "fdiv"}
                return "%s st(%d), st" % (swap.get(reg, names[reg]), st)
            if op == 0xDD:
                return "%s st(%d)" % (["ffree", "?", "fst", "fstp", "fucom", "fucomp", "?", "?"][reg], st)
            if op == 0xDF and m == 0xE0:
                return "fnstsw ax"
            if op == 0xDB and reg in (5, 6):
                return "%s st, st(%d)" % ("fucomi" if reg == 5 else "fcomi", st)
            if op == 0xDA and m == 0xE9:
                return "fucompp"
            return "fpu %02X %02X" % (op, m)
        reg = (m >> 3) & 7
        size = X87_SIZE[op]
        if op == 0xDB and reg in (5, 7):
            size = 10
        if op == 0xDF and reg in (5, 7):
            size = 8
        if op == 0xD9 and reg in (5, 7):
            size = 2
        r, mm = i.modrm(size)
        n = X87_MEM[op][reg] or "fpu?"
        return "%s %s" % (n, mm)
    if op == 0xE8:
        d = i.s32()
        return "call %s" % rel(i, d)
    if op == 0xE9:
        d = i.s32()
        return "jmp %s" % rel(i, d)
    if op == 0xEB:
        d = i.s8()
        return "jmp %s" % rel(i, d)
    if op in (0xE0, 0xE1, 0xE2, 0xE3):
        d = i.s8()
        return "%s %s" % (["loopne", "loope", "loop", "jecxz"][op - 0xE0], rel(i, d))
    if op in (0xF6, 0xF7):
        s = 1 if op == 0xF6 else sz
        r, m = i.modrm(s)
        names = ["test", "test", "not", "neg", "mul", "imul", "div", "idiv"]
        if r < 2:
            return "test %s, %Xh" % (m, i.imm(s))
        return "%s %s" % (names[r], m)
    if op in (0xFE, 0xFF):
        s = 1 if op == 0xFE else sz
        r, m = i.modrm(s)
        names = ["inc", "dec", "call", "callf", "jmp", "jmpf", "push", "?"]
        return "%s %s" % (names[r], m)
    if op in (0xF5, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD):
        return {0xF5: "cmc", 0xF8: "clc", 0xF9: "stc", 0xFA: "cli", 0xFB: "sti", 0xFC: "cld", 0xFD: "std"}[op]
    if op == 0x0F:
        return two(i, pre)
    return None


def two(i, pre):
    op = i.u8()
    sz = i.opsize
    if 0x80 <= op < 0x90:
        d = i.s32()
        return "j%s %s" % (CC[op - 0x80], rel(i, d))
    if 0x90 <= op < 0xA0:
        r, m = i.modrm(1)
        return "set%s %s" % (CC[op - 0x90], m)
    if 0x40 <= op < 0x50:
        r, m = i.modrm()
        return "cmov%s %s, %s" % (CC[op - 0x40], R32[r], m)
    if op in (0xB6, 0xB7, 0xBE, 0xBF):
        s = 1 if op in (0xB6, 0xBE) else 2
        r, m = i.modrm(s)
        return "%s %s, %s" % ("movzx" if op < 0xBE else "movsx", R32[r], m)
    if op == 0xAF:
        r, m = i.modrm()
        return "imul %s, %s" % (R32[r], m)
    if op in (0xA4, 0xA5, 0xAC, 0xAD):
        r, m = i.modrm()
        cnt = i.u8() if op in (0xA4, 0xAC) else "cl"
        return "%s %s, %s, %s" % ("shld" if op < 0xAC else "shrd", m, R32[r], cnt)
    if op in (0xA3, 0xAB, 0xB3, 0xBB):
        r, m = i.modrm()
        return "%s %s, %s" % ({0xA3: "bt", 0xAB: "bts", 0xB3: "btr", 0xBB: "btc"}[op], m, R32[r])
    if op == 0xBA:
        r, m = i.modrm()
        return "%s %s, %d" % (["?", "?", "?", "?", "bt", "bts", "btr", "btc"][r], m, i.u8())
    if op in (0xBC, 0xBD):
        r, m = i.modrm()
        return "%s %s, %s" % ("bsf" if op == 0xBC else "bsr", R32[r], m)
    if op == 0x31:
        return "rdtsc"
    if op == 0xA2:
        return "cpuid"
    if op == 0x18:
        r, m = i.modrm()
        return "prefetch%d %s" % (r, m)
    if op in SSE:
        k = {None: 0, 0x66: 1, 0xF3: 2, 0xF2: 3}[pre]
        name = SSE[op][k]
        if name is None:
            return None
        scalar = k >= 2
        msize = (4 if k == 2 else 8) if scalar else 16
        if op in (0x2A,):
            r, m = i.modrm(4)
            return "%s %s, %s" % (name, XMM[r], m)
        if op in (0x2C, 0x2D):
            r, m = i.modrm(msize, XMM)
            return "%s %s, %s" % (name, R32[r], m)
        if op in (0x12, 0x13, 0x16, 0x17):
            msize = 8
        r, m = i.modrm(msize, XMM)
        if op == 0xC6:
            return "%s %s, %s, %02Xh" % (name, XMM[r], m, i.u8())
        if op in (0x11, 0x29, 0x13, 0x17):
            return "%s %s, %s" % (name, m, XMM[r])
        return "%s %s, %s" % (name, XMM[r], m)
    if op in (0x6E, 0x7E) and pre in (None, 0x66):
        r, m = i.modrm(4)
        reg = ("xmm%d" if pre == 0x66 else "mm%d") % r
        return "movd %s, %s" % ((reg, m) if op == 0x6E else (m, reg))
    if op == 0x77:
        return "emms"
    if op == 0xAE:
        r, m = i.modrm()
        return "%s %s" % (["fxsave", "fxrstor", "ldmxcsr", "stmxcsr", "?", "lfence", "mfence", "sfence"][r], m)
    return None


class XbeImage:
    def __init__(self, path):
        self.d = open(path, "rb").read()
        d = self.d
        self.base = struct.unpack("<I", d[0x104:0x108])[0]
        nsec, shdr = struct.unpack("<II", d[0x11C:0x124])
        self.secs = []
        for k in range(nsec):
            o = shdr - self.base + 56 * k
            flags, va, vs, raw, rs = struct.unpack("<IIIII", d[o:o + 20])
            self.secs.append((va, vs, raw, rs))

    def off(self, va):
        for v, vs, raw, rs in self.secs:
            if v <= va < v + rs:
                return raw + va - v
        return None

    def bytes_at(self, va, n):
        o = self.off(va)
        return self.d[o:o + n]

    def u32(self, va):
        return struct.unpack("<I", self.bytes_at(va, 4))[0]

    def f32(self, va):
        return struct.unpack("<f", self.bytes_at(va, 4))[0]


def listing(img, va, count=200, stop_at_ret=True):
    out = []
    for _ in range(count):
        code = img.bytes_at(va, 16)
        if not code:
            break
        n, t = dis(code + b"\0" * 16, va)
        out.append((va, code[:n], t))
        va += n
        if stop_at_ret and t.startswith("int3"):
            break
    return out


if __name__ == "__main__":
    args = sys.argv[1:]
    if args[0] == "--xbe":
        img = XbeImage(args[1])
        va = int(args[2], 16)
        n = int(args[3]) if len(args) > 3 else 200
        for a, b, t in listing(img, va, n):
            print("%08X  %-24s %s" % (a, b.hex(" "), t))
