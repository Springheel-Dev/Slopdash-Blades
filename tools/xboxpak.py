"""Imports the original Xbox dashboard (5960) for SlopDash's Xbox theme, for
the console's own script engine (src/theme/xbox/xs_*.cpp), which runs the
dashboard's scene scripts as they are:

    python tools/xboxpak.py <xboxdashdata folder> <out folder> [--look <Xip Source folder>]

It writes one .xpk per .xip archive (the scripts word for word, the meshes and
textures in the 360's form) and dash.xpk (the fonts, the English strings and
the materials, from xboxdash.xbe). They are made from the user's own files,
uploaded to their console (hdd:\\RetroDash\\Themes\\xbox) and never committed
or shipped: they hold Microsoft's meshes, textures, glyphs and scripts.

--look: a look made over the dashboard, as UIX Lite is (its "Xip Source"
folder: xboxdash.xbe, and xboxdashdata.185ead00 with a folder per archive it
changes, named as the archive, holding the files it replaces or adds: its
scripts, its own meshes as loose .xm files, its textures; and whole .xip
files for the archives it adds). Its xbe gives dash.xpk.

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
ADDONS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "theme", "xbox")


class Pack:
    """An archive as the console reads it: scripts, buffers, meshes, textures."""

    def __init__(self):
        self.scripts = {}           # name -> bytes
        self.buffers = []           # read_buffers' dicts
        self.meshes = {}            # name -> (buffer, start, count)
        self.textures = {}          # name (no extension) -> (w, h, rgba)

    def add_xip(self, path):
        a = xbox_preview.Archive(path)
        for n in a.entries:
            if os.path.splitext(n)[1] in SCRIPT_TYPES:
                self.scripts[n] = a.blob(n)
        numbers = sorted(int(n[1:-3]) for n in a.entries if n.startswith("~") and n.endswith(".vb"))
        first = len(self.buffers)
        for k in numbers:
            self.buffers.append(xbox_preview.read_buffers(a, k))
        for n in a.raw:
            if n.endswith(".xm"):
                off, prims, typ, _ = a.raw[n]
                self.meshes[n] = (first + numbers.index(off >> 24), off & 0xFFFFFF, prims * 3)
        for n in a.entries:
            if n.endswith(".xbx"):
                self.textures[os.path.splitext(n)[0]] = xpr.decode(a.blob(n))

    def add_folder(self, folder):
        """A look's files for this archive: they replace the archive's own."""
        for path in sorted(glob.glob(os.path.join(folder, "*"))):
            n = os.path.basename(path).lower()
            ext = os.path.splitext(n)[1]
            d = open(path, "rb").read()
            if ext in SCRIPT_TYPES:
                self.scripts[n] = d
            elif ext == ".xm":
                b = xbox_preview.read_loose_mesh(d)
                self.buffers.append(b)
                self.meshes[n] = (len(self.buffers) - 1, 0, len(b["idx"]))
            elif ext == ".xbx":
                self.textures[os.path.splitext(n)[0]] = xpr.decode(d)

    def write(self):
        o = xboxscene.Out()
        o.b += b"XPK1"
        o.u32(1)
        o.u32(len(self.scripts))
        for n in sorted(self.scripts):
            o.name(n)
            o.u32(len(self.scripts[n]))
            o.b += self.scripts[n]
            o.pad()
        o.u32(len(self.buffers))
        for b in self.buffers:
            o.u32(b["count"])
            flat = []
            for i in range(b["count"]):
                flat += list(b["pos"][3 * i:3 * i + 3]) + list(b["nrm"][3 * i:3 * i + 3]) + list(b["uv"][2 * i:2 * i + 2])
            o.f32(*flat)
            o.u32(len(b["idx"]))
            o.b += struct.pack(">%dH" % len(b["idx"]), *b["idx"])
            o.pad()
        o.u32(len(self.meshes))
        for n in sorted(self.meshes):
            o.name(n)
            o.u32(*self.meshes[n])
        o.u32(len(self.textures))
        for n in sorted(self.textures):
            w, h, rgba = self.textures[n]
            o.name(n)
            o.u32(w, h)
            argb = bytearray(len(rgba))
            argb[0::4], argb[1::4], argb[2::4], argb[3::4] = rgba[3::4], rgba[0::4], rgba[1::4], rgba[2::4]
            o.b += argb
        return o.b


def dash(folder, xbe_folder):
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
    strings = xbox_preview.english_strings(xbe_folder)
    o.u32(len(strings))
    for k, v in sorted(strings.items()):
        o.name(k)
        o.text(v)
    mats = xbox_preview.materials(xbe_folder)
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


def _block(t, start):
    """The span of the { ... } that follows start."""
    i = t.index("{", start)
    depth = 0
    for j in range(i, len(t)):
        if t[j] == "{":
            depth += 1
        elif t[j] == "}":
            depth -= 1
            if depth == 0:
                return i, j + 1
    raise ValueError("unbalanced")


def carousel(src, slots=20):
    """SlopDash's Carousel (src/theme/xbox/default.slopdash.xap): the main
    menu's scene (MainMenu5/default.xap) with its four items swapped for
    `slots` copies of its Xbox Live item, evenly round the ring: 18 degrees
    apart, as the original's are (its pins, default.xap's onLoad: Memory 30.4,
    Music 12.5, Xbox Live -5.5, Settings -23 degrees, radius 63 to 66), at
    radius 64, slot k at 12.5 - 18k degrees. Each copy's DEFs (and USEs) end
    "_s<k>", its pod's X ("xbox4.tga") is the image "slopdash:slot:<k>" (the
    game the script gives the slot), its words one line of the body font,
    untranslated, for the game's name; each is wrapped in "SlopDashSlot_<k>"
    (its fade). Made at import: the scene is the dashboard's, not ours."""
    import math
    import re
    t = src.decode("latin-1").replace("\r\n", "\n")
    a, b = _block(t, t.index("DEF theMenuItems Transform"))
    inner = t[a + 1:b - 1]
    lb = inner.index("[", inner.index("children"))
    depth = 0
    for j in range(lb, len(inner)):
        if inner[j] in "[{":
            depth += 1
        elif inner[j] in "]}":
            depth -= 1
            if depth == 0:
                rb = j
                break
    kids = inner[lb + 1:rb]
    blocks = {}
    pos = 0
    while True:
        m = re.search(r"DEF (\S+) Transform", kids[pos:])
        if not m:
            break
        s = pos + m.start()
        x, y = _block(kids, s)
        blocks[m.group(1)] = kids[s:y]
        pos = y
    online = blocks["Main_Online_ringpin"]
    assert 'url "xbox4.tga"' in online and 'text "XONLINE"' in online
    out = [blocks["pod_rotate_structure"]]
    for k in range(slots):
        c = re.sub(r"\b(DEF|USE) ([^\s{]+)", lambda m: "%s %s_s%d" % (m.group(1), m.group(2), k), online)
        c = c.replace('url "xbox4.tga"', 'url "slopdash:slot:%d"' % k)
        c = c.replace('font "Heading" translate true text "XONLINE"', 'font "Body" translate false text ""')
        angle = math.radians(12.5 - 18.0 * k)
        c = c[:c.rindex("}")] + "\ntranslation %.4f %.4f 102.0\n}" % (64 * math.cos(angle), 64 * math.sin(angle))
        out.append("DEF SlopDashSlot_%d Transform\n{\nfade 0.25\nchildren\n[\n%s\n]\n}" % (k, c))
    inner = inner[:lb + 1] + "\n".join(out) + inner[rb:]
    return (t[:a + 1] + inner + t[b - 1:]).encode("latin-1")


def main(folder, out, look=None):
    os.makedirs(out, exist_ok=True)
    # (xbox_preview reads "<folder>\..\xboxdash.xbe": a look's own, if it has one)
    look_data = os.path.join(look, "xboxdashdata.185ead00") if look else None
    xbe_folder = look_data if look and os.path.exists(os.path.join(look, "xboxdash.xbe")) else folder
    b, nf, ns, nm = dash(folder, xbe_folder)
    open(os.path.join(out, "dash.xpk"), "wb").write(bytes(b))
    print("dash.xpk: %d bytes: %d fonts, %d strings, %d materials" % (len(b), nf, ns, nm))
    names = {}
    for path in glob.glob(os.path.join(folder, "*.xip")):
        names.setdefault(os.path.splitext(os.path.basename(path))[0].lower(), []).append(("xip", path))
    if look_data:
        for path in glob.glob(os.path.join(look_data, "*.xip")):
            key = os.path.splitext(os.path.basename(path))[0].lower()
            names.setdefault(key, []).append(("folder" if os.path.isdir(path) else "xip", path))
    for key in sorted(names):
        p = Pack()
        try:
            for kind, path in names[key]:
                if kind == "xip":
                    p.add_xip(path)
                else:
                    p.add_folder(path)
        except AssertionError:
            print("%s: not an XIP archive, skipped" % key)
            continue
        if key == "mainmenu5" and "default.xap" in p.scripts:
            p.scripts["slopdash_carousel.xap"] = carousel(p.scripts["default.xap"])
        if key == "default":
            # SlopDash's own add-ons (src/theme/xbox/<file>.slopdash.xap): the
            # engine runs "+<file>.xap" in that file's scope after it.
            for path in glob.glob(os.path.join(ADDONS, "*.slopdash.xap")):
                p.scripts["+" + os.path.basename(path).replace(".slopdash", "").lower()] = open(path, "rb").read()
        b = p.write()
        open(os.path.join(out, key + ".xpk"), "wb").write(bytes(b))
        print("%s.xpk: %d bytes: %d scripts, %d buffers, %d meshes, %d textures%s" % (
            key, len(b), len(p.scripts), len(p.buffers), len(p.meshes), len(p.textures),
            " (+ the look's)" if len(names[key]) > 1 or names[key][0][0] == "folder" else ""))


if __name__ == "__main__":
    args = sys.argv[1:]
    look = None
    if "--look" in args:
        i = args.index("--look")
        look = args[i + 1]
        del args[i:i + 2]
    main(args[0], args[1], look)
