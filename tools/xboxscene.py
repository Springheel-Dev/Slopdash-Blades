"""Imports the original Xbox dashboard for SlopDash's Xbox theme: reads the
user's own 5960 files (xboxdashdata.*\\*.xip, xboxdash.xbe, the fonts) and
writes one file the console runs (big-endian, the 360's order):

    python tools/xboxscene.py <xboxdashdata folder> <out scene.xds>

The scene is the dashboard's own world, level by level (the main menu, then
Settings), kept as its tree so the console moves it as the dashboard does:
Transforms turn, scale and fade over their fade (SetRotation, SetScale,
SetAlpha), materials and textures are swapped and text is re-written by the
menus' scripts (ported in src/theme/xbox), and the camera flies from level to
level (Level.GoTo). The main menu is placed as the PC preview places it
(tools/xbox_preview.py build_scene), which stays the reference for the look.
The file holds Microsoft's meshes, textures and glyphs: it's made from the
user's files, uploaded to their console (hdd:\\RetroDash\\Themes\\xbox\\scene.xds)
and never committed or shipped.

Layout ("XDS1", every number big-endian, every block 4-byte aligned; a name is
u16 length, bytes, padded; a text is u16 length, UTF-16, padded):
  header    "XDS1", u32 version (4)
  wavers    u32 n; each: f32 axis[3], f32 rpm, f32 field (xboxdash.xbe 4EAF0:
            angle = sin(rpm * t * pi/60) * field * 0.5, t in seconds)
  levels    u32 n; each: a name, f32 fov, f32 orientation[4], f32 position[3],
            u32 jump (its path Viewpoint)
  buffers   u32 n; each: u32 vertices, f32[vertices * 8] (position, normal, uv),
            u32 indices, u16[indices] (+2 bytes if odd)
  textures  u32 n; each: a name (the scripts' url), u32 width, u32 height,
            u8[w * h * 4] (A, R, G, B)
  names     u32 n; each: a material name
  materials u32 n = names * 4: row (name * 4 + context), context 0 plain,
            1 textured, 2 a sphere, 3 text; each: u8 mode, u8 translucent,
            u8 cull, u8 kind, f32 c1[4], f32 c2[4], u32 rank, u32 known
  slots     u32 n; each: u32 name, i32 texture, then its material's DEF name
            ("" if none): an Appearance, which the menus may give another
            material name (every Appearance of a DEF'd material at once) or texture
  nodes     u32 n; each: i32 parent (-1: a level's root), u32 level,
            f32 translation[3], f32 rotation[4] (axis, angle), f32 scale[3],
            f32 fade, f32 alpha, u32 visible, i32 waver, then its DEF name
  fonts     u32 n (0 heading, 1 body); each: u32 glyphs; each glyph: u32
            character, f32 advance, u32 vertices, u32 indices, f32[v][2],
            u16[i] (+2 if odd)
  draws     u32 n; each: i32 buffer (-1: the unit sphere, -2: text), u32 start,
            u32 count, u32 slot, u32 kind (0 mesh, 1 sphere, 2 text), i32 node,
            f32 scale (a sphere's radius); a text draw then: u32 font,
            u32 justify (0 left, 1 middle, 2 right), its text
  strings   u32 n; each: key (name), value (text): the xbe's English table
mode: 1 falloff (c1 at the silhouette to c2 face-on), 2 solid c1, 3 texture x c1,
4 texture x falloff. cull: 0 none, 1 the dashboard's own (D3DCULL_CCW as the
xbe sets it), 2 the sphere's (its winding is ours). kind: 0 plain, 1 EggGlow
(its alpha flashes when an item is chosen), 2 EggGlowPulse (alpha pulses).
rank: 0 a level's contents, 1 the backdrop sphere, 2 the cell wall.
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xap  # noqa: E402
import xbox_preview  # noqa: E402
import xpr  # noqa: E402

JUSTIFY = {"left": 0, "middle": 1, "center": 1, "right": 2, "end": 2}  # the XBE knows "end", "middle"
# The scripts' font names (xboxdash.xbe 189F0: "Xbox" heading, "XBox Book" body).
FONTS = (("heading", "Xbox.xtf"), ("body", "XBox Book.xtf"))
# Names and textures the menus' scripts give their appearances (default.xap
# Update4ButtonMainMenu, settings3.xap UpdateSettingsMenu): rows and textures
# for them even where nothing starts with them.
SCRIPT_NAMES = ("GameHilite", "FlatSurfaces2sided", "HilightedType", "NavType", "Material #133")
SCRIPT_TEXTURES = ("GameHilite_01.bmp", "outline.tga")
PLAIN, TEXTURED, SPHERE, TEXT = 0, 1, 2, 3
MESH_KIND, SPHERE_KIND, TEXT_KIND = 0, 1, 2
GLYPHS_UP_TO = 0x17F          # Latin: the menus' English (and the languages' own names)


def xtf_glyphs(path):
    """An XTF0 font (the dashboard's own, on its C: drive): {char: (advance, [x, y]..., [index]...)}.

    Layout (little-endian): "XTF0", u32 32, the name (32 bytes), u32 at 28h,
    u32 0, u32 glyphs, u32 ranges; ranges {u16 first character, u16 count};
    then a 28-byte record per glyph {f32 x4, f32 advance, u32 0, u32 offset};
    each glyph at its offset: u16 indices, u16 vertices, u16[indices] (a
    triangle list), f32[vertices][2]. The glyphs are flat, filled outlines
    already in triangles: the dashboard draws its text as geometry.
    (The copies in fonts are "XTF1", another layout: not read yet.)"""
    d = open(path, "rb").read()
    if d[:4] != b"XTF0":
        raise ValueError("%s: %r, not XTF0" % (path, d[:4]))
    nglyphs, nranges = struct.unpack("<II", d[0x30:0x38])
    chars = []
    for i in range(nranges):
        first, count = struct.unpack("<HH", d[0x38 + 4 * i:0x3C + 4 * i])
        chars += [chr(first + k) for k in range(count)]
    table = 0x38 + 4 * nranges
    out = {}
    for g, ch in enumerate(chars[:nglyphs]):
        rec = struct.unpack("<5fII", d[table + 28 * g:table + 28 * g + 28])
        off = rec[6]
        ni, nv = struct.unpack("<HH", d[off:off + 4])
        idx = list(struct.unpack("<%dH" % ni, d[off + 4:off + 4 + 2 * ni]))
        v = struct.unpack("<%df" % (2 * nv), d[off + 4 + 2 * ni:off + 4 + 2 * ni + 8 * nv])
        out[ch] = (rec[4], v, idx)
    return out


def text_mesh(glyphs, text, justify):
    """A label's triangles in its own space (x along the line, y up, z 0)."""
    width = sum(glyphs[c][0] for c in text if c in glyphs)
    x = -width / 2 if justify == 1 else -width if justify == 2 else 0.0
    verts, idx = [], []
    for c in text:
        if c not in glyphs:
            continue
        adv, v, ix = glyphs[c]
        base = len(verts) // 8
        for i in range(0, len(v), 2):
            verts += [x + v[i], v[i + 1], 0.0, 0.0, 0.0, 1.0, 0.0, 0.0]
        idx += [base + i for i in ix]
        x += adv
    return verts, idx


def look(m, has_tex):
    """(mode, c1, c2, translucent, kind) for a material: xbox_preview.html look()."""
    if not m:
        return None
    k = m["class"]
    if k == "00028B60":         # EggGlow (render 00057000): edge clear, centre FEFFBC; flashes when chosen
        return 1, [0, 0, 0, 0], [254 / 255.0, 1, 188 / 255.0, 0], True, 1
    if k == "00028B68":         # EggGlowPulse (render 00056F80): edge B2D000 clear, centre FFFF80, pulsing
        return 1, [178 / 255.0, 208 / 255.0, 0, 0], [1, 1, 128 / 255.0, 64 / 255.0], True, 2
    if k == "00028BF0" and m["c1"] and m["c2"]:
        return 1, m["c1"], m["c2"], True, 0
    # Chrome (28BE0, render 57AF0: Metal_Chrome, Tvbox): the same falloff
    # constants (c15 colour 1, c16 colour 2 - colour 1) with vertex shader 2,
    # which adds a reflection of an environment texture. Its falloff only, for
    # now: the reflection isn't read yet.
    if k == "00028BE0" and m["c1"] and m["c2"]:
        return 1, m["c1"], m["c2"], True, 0
    # A backing (28BF8, render 56EA0) with flag 4 or 8: its colour through a
    # texture the dashboard makes (562D0, 56470: 256 x 256, by 56110), alpha
    # clamp((1 - r) * a, 0, b), r a pixel's distance from the centre over the
    # half width; flag 4 a = 1, b = 1 (TextBacking, behind the pods: dark in
    # the middle, clear at the rim), flag 8 a = 10, b = 0.8 (DarkenBacking).
    # Mode 5 makes it from the mesh's uv, with a and b in c2.
    if k == "00028BF8" and m["flags"] & 0xC:
        rgba = m["rgba"] or [1, 1, 1, 1]
        a, b = (1.0, 1.0) if m["flags"] & 4 else (10.0, 0.8)
        return 5, rgba, [a, b, 0, 0], True, 0
    # 28BEC (render 56C70: GameHilite, highlight, button...): its colour (x its
    # texture when it has one), alpha pulsing: a * ((1 - |sin(t * pi / 2)|) *
    # 0.25 + 0.75) (t from when what it's on changed). Kind 3.
    if k == "00028BEC":
        rgba = m["rgba"] or [1, 1, 1, 1]
        return (3 if has_tex else 2), rgba, [0, 0, 0, 0], True, 3
    if k in ("00028BF4", "00028BF8"):
        rgba = m["rgba"] or [1, 1, 1, 1]
        return 2, rgba, [0, 0, 0, 0], rgba[3] < 1, 0
    if k == "00028B6C" and has_tex:
        return 4, m["c1"], m["c2"], True, 0
    if has_tex:
        return 3, m["rgba"] or [1, 1, 1, 1], [0, 0, 0, 0], True, 0
    return None


class Out:
    def __init__(self):
        self.b = bytearray()

    def u8(self, *v):
        self.b += struct.pack(">%dB" % len(v), *v)

    def u32(self, *v):
        self.b += struct.pack(">%dI" % len(v), *v)

    def i32(self, *v):
        self.b += struct.pack(">%di" % len(v), *v)

    def f32(self, *v):
        self.b += struct.pack(">%df" % len(v), *v)

    def pad(self):
        self.b += b"\0" * (-len(self.b) % 4)

    def name(self, s):
        raw = (s or "").encode("latin-1", "replace")
        self.b += struct.pack(">H", len(raw)) + raw
        self.pad()

    def text(self, s):
        raw = (s or "").encode("utf-16-be")
        self.b += struct.pack(">H", len(raw) // 2) + raw
        self.pad()


class Tree:
    """The world as nodes (the Transforms and the Wavers) and draws on them."""

    def __init__(self, ex):
        self.ex = ex
        self.nodes, self.draws = [], []
        self.slots, self.slot_of = [], {}           # [(name, texture url, material DEF)], id(Appearance) -> slot

    def node(self, parent, level, fields, name, visible=True, waver=-1):
        self.nodes.append({"parent": parent, "level": level, "t": fields.get("translation", [0, 0, 0]),
                           "r": fields.get("rotation", [0, 0, 1, 0]), "s": fields.get("scale", [1, 1, 1]),
                           "fade": fields.get("fade", [0])[0], "alpha": fields.get("alpha", [1])[0],
                           "visible": visible, "waver": waver, "name": name or ""})
        return len(self.nodes) - 1

    def slot(self, app, name, url, matdef=""):
        key = id(app) if app is not None else ("plain", name, url)
        if key not in self.slot_of:
            self.slot_of[key] = len(self.slots)
            self.slots.append((name, url, matdef or ""))
        return self.slot_of[key]

    def walk(self, n, parent, level, key):
        t = n.type
        visible = n.fields.get("visible") is not False
        if t == "Transform":
            parent = self.node(parent, level, n.fields, n.name, visible)
        elif t == "Waver":
            self.ex.wavers.append({"axis": n.fields.get("axis", [0.0, 1.0, 0.0]),
                                   "rpm": n.fields.get("rpm", [1.0])[0],
                                   "field": n.fields.get("field", [math.pi / 4])[0]})
            parent = self.node(parent, level, {}, n.name, visible, len(self.ex.wavers) - 1)
        elif not visible:
            parent = self.node(parent, level, {}, n.name, False)
        if t == "Shape":
            self.shape(n, parent, key)
            return
        for c in n.children():
            self.walk(c, parent, level, key)

    def shape(self, n, at, key):
        app = n.fields.get("appearance")
        mat = app.fields.get("material") if app else None
        tex = app.fields.get("texture") if app else None
        geo = n.fields.get("geometry")
        if geo is None:
            return
        name = mat.fields.get("name", "") if mat else ""
        url = tex.fields.get("url") if tex else None
        slot = self.slot(app, name, url, mat.name if mat else "")
        if geo.type == "Mesh":
            mesh = geo.fields.get("url", "").lower()
            arc = self.ex.archives[key]
            if mesh not in arc.raw:
                print("missing mesh", mesh)
                return
            off, prims, typ, _ = arc.raw[mesh]
            self.draws.append({"buffer": self.ex.buffer(key, off >> 24), "start": off & 0xFFFFFF,
                               "count": prims * 3, "slot": slot, "kind": MESH_KIND, "node": at, "scale": 1.0})
        elif geo.type == "Sphere":
            self.draws.append({"buffer": None, "start": 0, "count": 0, "slot": slot, "kind": SPHERE_KIND,
                               "node": at, "scale": geo.fields.get("radius", [1])[0]})
        elif geo.type == "Text":
            words = geo.fields.get("text", "")
            if geo.fields.get("translate") is True:
                words = self.ex.strings.get(words, words)
            font = 0 if str(geo.fields.get("font", "")).lower() == "heading" else 1
            self.draws.append({"buffer": "text", "start": 0, "count": 0, "slot": slot, "kind": TEXT_KIND,
                               "node": at, "scale": 1.0, "font": font,
                               "justify": JUSTIFY.get(str(geo.fields.get("justify", "left")).lower(), 0),
                               "text": words})

    def shell(self, level, translation, scale_):
        """A level's shell: the cell wall and the backdrop sphere in a Waver
        { rpm 0.75 } (default.xap's main menu; settings3.xap's TheShell)."""
        shell = self.node(-1, level, {"translation": translation, "scale": [scale_] * 3}, "shell")
        self.ex.wavers.append({"axis": [0.0, 1.0, 0.0], "rpm": 0.75, "field": math.pi / 4})
        waver = self.node(shell, level, {}, "TheShell", waver=len(self.ex.wavers) - 1)
        arc = self.ex.archives["default"]
        off, prims, typ, _ = arc.raw["inner_cell-faces.xm"]
        self.draws.append({"buffer": self.ex.buffer("default", off >> 24), "start": off & 0xFFFFFF,
                           "count": prims * 3, "slot": self.slot(None, "InnerWall_01", "cellwall.bmp"),
                           "kind": MESH_KIND, "node": waver, "scale": 1.0})
        self.draws.append({"buffer": None, "start": 0, "count": 0, "slot": self.slot(None, "InnerWall_02", None),
                           "kind": SPHERE_KIND, "node": waver, "scale": 1.0})


def viewpoint(text, level_def):
    """A Level's path Viewpoint (fov, orientation, position, jump), from its script."""
    nodes, functions, defs = xap.parse(text)
    lv = defs[level_def]
    vp = lv.fields.get("path")
    f = vp.fields
    return {"fov": f.get("fieldOfView", [0.785398])[0], "orientation": f.get("orientation", [0, 0, 1, 0]),
            "position": f.get("position", [0, 0, 10]), "jump": f.get("jump") is True}


def main(folder, out_path):
    ex, cam = xbox_preview.build_scene(folder)
    ex.strings = xbox_preview.english_strings(folder)
    ex.wavers = []
    mats = xbox_preview.materials(folder)
    root = os.path.dirname(os.path.abspath(folder))
    fonts = [xtf_glyphs(os.path.join(root, name)) for key, name in FONTS]
    ex.archives["settings3"] = xbox_preview.Archive(os.path.join(folder, "settings3.xip"))
    scripts = ex.archives["default"]

    tree = Tree(ex)
    # Level 0, the main menu (default.xap theMainMenu: MainMenu5.xip, its shell
    # scale 150 at 0 -20 80, its viewpoint).
    for n in ex.nodes:
        tree.walk(n, -1, 0, "mainmenu5")
    tree.shell(0, [0, -20, 80], 150)
    main_view = {"fov": cam["fov"], "orientation": cam["orientation"], "position": cam["position"], "jump": False}
    # Level 1, Settings (settings3.xap theSettingsMenu: Settings3.xip, its shell
    # scale 75 at 123.2 1.041 -190.3, theSettingsViewpoint).
    settings_text = ex.archives["settings3"].blob("default.xap").decode("latin-1")
    snodes, sfunctions, sdefs = xap.parse(settings_text)
    for n in snodes:
        tree.walk(n, -1, 1, "settings3")
    tree.shell(1, [123.2, 1.041, -190.3], 75)
    settings_view = viewpoint(scripts.blob("settings3.xap").decode("latin-1"), "theSettingsMenu")
    levels = [("theMainMenu", main_view), ("theSettingsMenu", settings_view)]

    o = Out()
    o.b += b"XDS1"
    o.u32(4)
    o.u32(len(ex.wavers))
    for w in ex.wavers:
        o.f32(*w["axis"])
        o.f32(w["rpm"], w["field"])
    o.u32(len(levels))
    for name, v in levels:
        o.name(name)
        o.f32(v["fov"], *v["orientation"])
        o.f32(*v["position"])
        o.u32(1 if v["jump"] else 0)

    keys = list(ex.buffers)
    o.u32(len(keys))
    for k in keys:
        b = ex.buffers[k]
        o.u32(b["count"])
        flat = []
        for i in range(b["count"]):
            flat += list(b["pos"][3 * i:3 * i + 3]) + list(b["nrm"][3 * i:3 * i + 3]) + list(b["uv"][2 * i:2 * i + 2])
        o.f32(*flat)
        o.u32(len(b["idx"]))
        o.b += struct.pack(">%dH" % len(b["idx"]), *b["idx"])
        o.pad()

    # Textures: the scripts name .bmp/.tga files, stored as .xbx.
    urls = []
    for name, url, _ in tree.slots:
        if url and url not in urls:
            urls.append(url)
    for url in SCRIPT_TEXTURES:
        if url not in urls:
            urls.append(url)
    tex_index, tex_data = {}, []
    for url in urls:
        stem = os.path.splitext(url)[0].lower() + ".xbx"
        for a in ex.archives.values():
            if stem in a.entries:
                tex_index[url] = len(tex_data)
                tex_data.append((url, xpr.decode(a.blob(stem))))
                break
        else:
            print("missing texture", url)
    o.u32(len(tex_data))
    for url, (w, h, rgba) in tex_data:
        o.name(url)
        o.u32(w, h)
        argb = bytearray(len(rgba))
        argb[0::4], argb[1::4], argb[2::4], argb[3::4] = rgba[3::4], rgba[0::4], rgba[1::4], rgba[2::4]
        o.b += argb

    # Every name a slot starts with or a script gives one, in each context.
    names = sorted({n for n, _, _ in tree.slots} | set(SCRIPT_NAMES))
    o.u32(len(names))
    for n in names:
        o.name(n)
    unknown = set()
    used = set()
    for d in tree.draws:
        n, url, _ = tree.slots[d["slot"]]
        used.add((n, SPHERE if d["kind"] == SPHERE_KIND else TEXT if d["kind"] == TEXT_KIND else
                  TEXTURED if url else PLAIN))
    o.u32(len(names) * 4)
    for n in names:
        for ctx in (PLAIN, TEXTURED, SPHERE, TEXT):
            m = mats.get(n)
            lk = look(m, ctx == TEXTURED)
            known = lk is not None
            if not known:
                if (n, ctx) in used:
                    unknown.add(n)
                lk = (2, [1, 0, 1, 1], [0, 0, 0, 0], False, 0)      # magenta: a material not read yet
            cull = 0
            if m and not (m["flags"] & 2) and m["class"] != "00028B6C" and ctx != TEXT:
                cull = 2 if ctx == SPHERE else 1
            rank = 1 if n == "InnerWall_02" else 2 if n == "InnerWall_01" else 0
            mode, c1, c2, translucent, kind = lk
            o.u8(mode, 1 if translucent else 0, cull, kind)
            o.f32(*c1)
            o.f32(*c2)
            o.u32(rank, 1 if known else 0)

    o.u32(len(tree.slots))
    for n, url, matdef in tree.slots:
        o.u32(names.index(n))
        o.i32(tex_index.get(url, -1))
        o.name(matdef)

    o.u32(len(tree.nodes))
    for nd in tree.nodes:
        o.i32(nd["parent"])
        o.u32(nd["level"])
        o.f32(*nd["t"])
        o.f32(*nd["r"])
        o.f32(*nd["s"])
        o.f32(nd["fade"], nd["alpha"])
        o.u32(1 if nd["visible"] else 0)
        o.i32(nd["waver"])
        o.name(nd["name"])

    o.u32(len(fonts))
    for glyphs in fonts:
        chosen = sorted(c for c in glyphs if ord(c) <= GLYPHS_UP_TO)
        o.u32(len(chosen))
        for c in chosen:
            adv, v, ix = glyphs[c]
            o.u32(ord(c))
            o.f32(adv)
            o.u32(len(v) // 2, len(ix))
            o.f32(*v)
            o.b += struct.pack(">%dH" % len(ix), *ix)
            o.pad()

    o.u32(len(tree.draws))
    for d in tree.draws:
        o.i32(keys.index(d["buffer"]) if d["buffer"] in keys else -2 if d["kind"] == TEXT_KIND else -1)
        o.u32(d["start"], d["count"], d["slot"], d["kind"])
        o.i32(d["node"])
        o.f32(d["scale"])
        if d["kind"] == TEXT_KIND:
            o.u32(d["font"], d["justify"])
            o.text(d["text"])

    o.u32(len(ex.strings))
    for k, v in sorted(ex.strings.items()):
        o.name(k)
        o.text(v)

    open(out_path, "wb").write(bytes(o.b))
    print("%s: %d bytes: %d levels, %d buffers, %d textures, %d names, %d slots, %d nodes, %d draws, %d strings"
          % (out_path, len(o.b), len(levels), len(keys), len(tex_data), len(names), len(tree.slots),
             len(tree.nodes), len(tree.draws), len(ex.strings)))
    for n in sorted(unknown):
        print("  material not read yet (drawn magenta):", n)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
