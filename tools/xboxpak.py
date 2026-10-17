"""Imports the original Xbox dashboard (5960) for SlopDash's Xbox theme, for
the console's own script engine (src/theme/xbox/xs_*.cpp), which runs the
dashboard's scene scripts as they are:

    python tools/xboxpak.py <xboxdashdata folder> <out folder>

It writes one .xpk per .xip archive (the scripts word for word, the meshes and
textures in the 360's form) and dash.xpk (the fonts, the English strings and
the materials, from xboxdash.xbe). They are made from the user's own files,
uploaded to their console (hdd:\\RetroDash\\Themes\\xbox) and never committed
or shipped: they hold Microsoft's meshes, textures, glyphs and scripts.

Layout ("XPK1", every number big-endian, every block 4-byte aligned; a name is
u16 length, bytes, padded; a text is u16 length, UTF-16, padded):
  an archive's .xpk:
    header    "XPK1", u32 kind (1: an archive)
    files     u32 n; each: a name (lower case), u32 bytes, the bytes, padded:
              its scripts (.xap)
    buffers   u32 n; each: u32 vertices, f32[vertices * 8] (position, normal,
              uv), u32 indices, u16[indices] (+2 bytes if odd)
    meshes    u32 n; each: a name (lower case), u32 buffer, u32 start index,
              u32 indices (a triangle list)
    textures  u32 n; each: a name (lower case, without its extension: the
              scripts name .bmp and .tga files, stored as .xbx), u32 width,
              u32 height, u8[w * h * 4] (A, R, G, B)
  dash.xpk:
    header    "XPK1", u32 kind (2: the dashboard's own)
    fonts     u32 n (0 heading, 1 body); each as tools/xboxscene.py writes them
    strings   u32 n; each: key (name), value (text): the xbe's English table
    materials u32 n; each: a name, then 4 rows (contexts 0 plain, 1 textured,
              2 a sphere, 3 text): u8 mode, u8 translucent, u8 cull, u8 kind,
              f32 c1[4], f32 c2[4], u32 rank, u32 known (as xboxscene.py's)
"""
import glob
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xbox_preview  # noqa: E402
import xboxscene  # noqa: E402
import xpr  # noqa: E402

SCRIPT_TYPES = (".xap",)


def archive(path):
    a = xbox_preview.Archive(path)
    o = xboxscene.Out()
    o.b += b"XPK1"
    o.u32(1)
    scripts = sorted(n for n in a.entries if os.path.splitext(n)[1] in SCRIPT_TYPES)
    o.u32(len(scripts))
    for n in scripts:
        data = a.blob(n)
        o.name(n)
        o.u32(len(data))
        o.b += data
        o.pad()
    buffers = sorted(int(n[1:-3]) for n in a.entries if n.startswith("~") and n.endswith(".vb"))
    o.u32(len(buffers))
    for k in buffers:
        b = xbox_preview.read_buffers(a, k)
        o.u32(b["count"])
        flat = []
        for i in range(b["count"]):
            flat += list(b["pos"][3 * i:3 * i + 3]) + list(b["nrm"][3 * i:3 * i + 3]) + list(b["uv"][2 * i:2 * i + 2])
        o.f32(*flat)
        o.u32(len(b["idx"]))
        o.b += struct.pack(">%dH" % len(b["idx"]), *b["idx"])
        o.pad()
    meshes = sorted(n for n in a.raw if n.endswith(".xm"))
    o.u32(len(meshes))
    for n in meshes:
        off, prims, typ, _ = a.raw[n]
        o.name(n)
        o.u32(buffers.index(off >> 24), off & 0xFFFFFF, prims * 3)
    textures = sorted(n for n in a.entries if n.endswith(".xbx"))
    o.u32(len(textures))
    for n in textures:
        w, h, rgba = xpr.decode(a.blob(n))
        o.name(os.path.splitext(n)[0])
        o.u32(w, h)
        argb = bytearray(len(rgba))
        argb[0::4], argb[1::4], argb[2::4], argb[3::4] = rgba[3::4], rgba[0::4], rgba[1::4], rgba[2::4]
        o.b += argb
    return o.b, len(scripts), len(buffers), len(meshes), len(textures)


def dash(folder):
    root = os.path.dirname(os.path.abspath(folder))
    o = xboxscene.Out()
    o.b += b"XPK1"
    o.u32(2)
    fonts = [xboxscene.xtf_glyphs(os.path.join(root, name)) for key, name in xboxscene.FONTS]
    o.u32(len(fonts))
    for glyphs in fonts:
        chosen = sorted(c for c in glyphs if ord(c) <= xboxscene.GLYPHS_UP_TO)
        o.u32(len(chosen))
        for c in chosen:
            adv, v, ix = glyphs[c]
            o.u32(ord(c))
            o.f32(adv)
            o.u32(len(v) // 2, len(ix))
            o.f32(*v)
            o.b += struct.pack(">%dH" % len(ix), *ix)
            o.pad()
    strings = xbox_preview.english_strings(folder)
    o.u32(len(strings))
    for k, v in sorted(strings.items()):
        o.name(k)
        o.text(v)
    mats = xbox_preview.materials(folder)
    o.u32(len(mats))
    for n in sorted(mats):
        m = mats[n]
        o.name(n)
        for ctx in (xboxscene.PLAIN, xboxscene.TEXTURED, xboxscene.SPHERE, xboxscene.TEXT):
            lk = xboxscene.look(m, ctx == xboxscene.TEXTURED)
            known = lk is not None
            if not known:
                lk = (2, [1, 0, 1, 1], [0, 0, 0, 0], False, 0)      # magenta: a material not read yet
            cull = 0
            if not (m["flags"] & 2) and m["class"] != "00028B6C" and ctx != xboxscene.TEXT:
                cull = 2 if ctx == xboxscene.SPHERE else 1
            rank = 1 if n == "InnerWall_02" else 2 if n == "InnerWall_01" else 0
            mode, c1, c2, translucent, kind = lk
            o.u8(mode, 1 if translucent else 0, cull, kind)
            o.f32(*c1)
            o.f32(*c2)
            o.u32(rank, 1 if known else 0)
    return o.b, len(fonts), len(strings), len(mats)


def main(folder, out):
    os.makedirs(out, exist_ok=True)
    b, nf, ns, nm = dash(folder)
    open(os.path.join(out, "dash.xpk"), "wb").write(bytes(b))
    print("dash.xpk: %d bytes: %d fonts, %d strings, %d materials" % (len(b), nf, ns, nm))
    for path in sorted(glob.glob(os.path.join(folder, "*.xip"))):
        name = os.path.splitext(os.path.basename(path))[0].lower() + ".xpk"
        try:
            b, nsc, nb, nme, nt = archive(path)
        except AssertionError:
            print("%s: not an XIP archive, skipped" % os.path.basename(path))
            continue
        open(os.path.join(out, name), "wb").write(bytes(b))
        print("%s: %d bytes: %d scripts, %d buffers, %d meshes, %d textures" % (name, len(b), nsc, nb, nme, nt))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
