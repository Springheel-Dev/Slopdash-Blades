"""Decodes original Xbox (NV2A) vertex shader microcode into readable
assembly: a program is a u32 header (0x2078 | count << 16) followed by
16-byte instructions, each a MAC op and an ILU op working on the same inputs.
Field layout as the open emulators (xemu, Cxbx-Reloaded) document it.

    python tools/nv2a_vsh.py --xbe <xboxdash.xbe> <va hex>
"""
import struct
import sys

MAC = ["nop", "mov", "mul", "add", "mad", "dp3", "dph", "dp4", "dst", "min", "max", "slt", "sge", "arl"]
ILU = ["nop", "mov", "rcp", "rcc", "rsq", "exp", "log", "lit"]
OREG = {0: "oPos", 3: "oD0", 4: "oD1", 5: "oFog", 6: "oPts", 7: "oB0", 8: "oB1", 9: "oT0", 10: "oT1", 11: "oT2",
        12: "oT3"}
INPUTS = ["v0(pos)", "v1(weight)", "v2(normal)", "v3(diffuse)", "v4(specular)", "v5(fog)", "v6", "v7",
          "v8"] + ["v%d" % i for i in range(9, 16)]
SW = "xyzw"


def field(w, word, shift, bits):
    return (w[word] >> shift) & ((1 << bits) - 1)


def operand(w, which):
    if which == "a":
        neg = field(w, 1, 8, 1)
        sw = [field(w, 1, s, 2) for s in (6, 4, 2, 0)]
        reg = field(w, 2, 28, 4)
        mux = field(w, 2, 26, 2)
    elif which == "b":
        neg = field(w, 2, 25, 1)
        sw = [field(w, 2, s, 2) for s in (23, 21, 19, 17)]
        reg = field(w, 2, 13, 4)
        mux = field(w, 2, 11, 2)
    else:
        neg = field(w, 2, 10, 1)
        sw = [field(w, 2, s, 2) for s in (8, 6, 4, 2)]
        reg = (field(w, 2, 0, 2) << 2) | field(w, 3, 30, 2)
        mux = field(w, 3, 28, 2)
    if mux == 1:
        name = "r%d" % reg if reg != 12 else "oPos"
    elif mux == 2:
        name = "v%d" % field(w, 1, 9, 4)
    elif mux == 3:
        c = field(w, 1, 13, 8)
        name = "c[%d%s]" % (c - 96, "+a0" if field(w, 3, 1, 1) else "")
    else:
        name = "?"
    s = "".join(SW[i] for i in sw)
    if s != "xyzw":
        s = s.rstrip(s[-1]) + s[-1] if len(set(s)) > 1 else s[0]
        name += "." + s
    return ("-" if neg else "") + name


def mask(m):
    return "." + "".join(c for i, c in enumerate("xyzw") if m & (8 >> i)) if m != 15 else ""


def decode(words):
    out = []
    for k in range(0, len(words), 4):
        w = words[k:k + 4]
        ilu = field(w, 1, 25, 3)
        mac = field(w, 1, 21, 4)
        out_mac = field(w, 3, 24, 4)
        out_r = field(w, 3, 20, 4)
        out_ilu = field(w, 3, 16, 4)
        out_o = field(w, 3, 12, 4)
        orb = field(w, 3, 11, 1)
        addr = field(w, 3, 3, 8)
        out_mux = field(w, 3, 2, 1)     # 0: the MAC result goes to the output, 1: the ILU result
        final = field(w, 3, 0, 1)
        a, b, c = operand(w, "a"), operand(w, "b"), operand(w, "c")
        oname = (OREG.get(addr, "o%d" % addr) if orb else "c[%d]" % (addr - 96))
        lines = []
        if mac:
            args = {1: [a], 2: [a, b], 3: [a, c], 4: [a, b, c], 5: [a, b], 6: [a, b], 7: [a, b], 8: [a, b],
                    9: [a, b], 10: [a, b], 11: [a, b], 12: [a, b], 13: [a]}.get(mac, [a, b, c])
            dests = []
            if out_mac:
                dests.append("r%d%s" % (out_r, mask(out_mac)))
            if out_o and out_mux == 0:
                dests.append(oname + mask(out_o))
            for dst in dests or ["(none)"]:
                lines.append("%-4s %s, %s" % (MAC[mac] if mac < len(MAC) else "mac%d" % mac, dst, ", ".join(args)))
        if ilu:
            dests = []
            if out_ilu:
                dests.append("r1%s" % mask(out_ilu))       # ILU writes go to r1 when paired with a MAC
            if out_o and out_mux == 1:
                dests.append(oname + mask(out_o))
            for dst in dests or ["(none)"]:
                lines.append("%-4s %s, %s" % (ILU[ilu], dst, c))
        out.append((k // 4, lines, final))
        if final:
            break
    return out


def read_program(img, va):
    head = struct.unpack("<I", img.bytes_at(va, 4))[0]
    count = head >> 16
    assert head & 0xFFFF == 0x2078, "%08X" % head
    words = struct.unpack("<%dI" % (count * 4), img.bytes_at(va + 4, count * 16))
    return decode(words)


if __name__ == "__main__":
    sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
    import x86dis
    img = x86dis.XbeImage(sys.argv[2])
    for n, lines, final in read_program(img, int(sys.argv[3], 16)):
        for line in lines:
            print("%2d  %s" % (n, line))
