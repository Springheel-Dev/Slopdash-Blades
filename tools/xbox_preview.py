"""PC preview of the original Xbox dashboard's main menu (5960): reads the
user's xboxdashdata.*\\default.xip and mainmenu5.xip, places every mesh as
the scene scripts do, and writes one self-contained WebGL page.

    python tools/xbox_preview.py <xboxdashdata folder> <out.html>

The page holds the meshes (Microsoft's): it's for local viewing only and is
never committed or published. Materials are shown as flat colours for now
(see MATERIAL_COLOURS); the real effects come from xboxdash.xbe.
"""
import base64
import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xap  # noqa: E402
import xip  # noqa: E402
import xpr  # noqa: E402
import xbox_materials  # noqa: E402

# Stand-in colours until the materials are read from xboxdash.xbe.
MATERIAL_COLOURS = {
    "FlatSrfc/PodParts": (0.10, 0.30, 0.05), "FlatSurfaces": (0.20, 0.45, 0.08),
    "FlatSurfaces2sided": (0.20, 0.45, 0.08), "GameHilite": (0.75, 0.95, 0.20),
    "MenuCell": (0.15, 0.45, 0.10), "CellEgg/Parts": (0.12, 0.35, 0.06), "Tubes": (0.20, 0.55, 0.10),
    "EggGlow": (0.55, 0.95, 0.15), "EggGlowPulse": (0.55, 0.95, 0.15), "MainMenuOrb": (0.60, 0.95, 0.20),
    "XBoxGreen": (0.40, 0.80, 0.10), "TextBacking": (0.10, 0.30, 0.05), "NavType": (0.55, 0.95, 0.25),
    "HilightedType": (0.05, 0.20, 0.02), "InnerWall_01": (0.05, 0.30, 0.05), "InnerWall_02": (0.0, 0.05, 0.0),
}


# --- maths (column vectors, 4x4 row-major lists) ---------------------------------
def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def ident():
    return [[float(i == j) for j in range(4)] for i in range(4)]


def trans(x, y, z):
    m = ident()
    m[0][3], m[1][3], m[2][3] = x, y, z
    return m


def scale(x, y, z):
    m = ident()
    m[0][0], m[1][1], m[2][2] = x, y, z
    return m


def rot(x, y, z, a):
    n = math.sqrt(x * x + y * y + z * z) or 1.0
    x, y, z = x / n, y / n, z / n
    c, s, t = math.cos(a), math.sin(a), 1 - math.cos(a)
    return [[t * x * x + c, t * x * y - s * z, t * x * z + s * y, 0],
            [t * x * y + s * z, t * y * y + c, t * y * z - s * x, 0],
            [t * x * z - s * y, t * y * z + s * x, t * z * z + c, 0],
            [0, 0, 0, 1]]


def transform_matrix(f):
    """The dashboard's own Transform, not VRML97's: T * R * S.

    xboxdash.xbe 4DBB0 builds it on D3DX's row-vector matrices as scaling
    (CF977, only when the scale isn't 1,1,1), then the rotation's quaternion
    (CFA2F, skipped when its w is exactly 0; the quaternion is the rotation
    made at 4DA40 with D3DXQuaternionRotationAxis), then the translation
    (CF9D3): S * R * T, which is T * R * S for column vectors. Its center
    (+54h) and scaleOrientation (+60h) are read from the scripts but never
    used: with them, the Settings label's scale 7 0 7 under its active
    scaleOrientation collapsed it (the user's console, 2026-10-17)."""
    t = f.get("translation", [0, 0, 0])
    r = f.get("rotation", [0, 0, 1, 0])
    s = f.get("scale", [1, 1, 1])
    m = trans(*t)
    if math.cos(r[3] / 2) != 0:
        m = mul(m, rot(*r))
    return mul(m, scale(*s))


# --- meshes ----------------------------------------------------------------------
class Archive:
    def __init__(self, path):
        self.d = open(path, "rb").read()
        self.entries = {}
        self.raw = {}
        import struct as st
        magic, data_off, nfiles, nnames, size = st.unpack("<4sIHHI", self.d[:16])
        E = [st.unpack("<IIII", self.d[16 + 16 * i:32 + 16 * i]) for i in range(nfiles)]
        for name, typ, off, sz in xip.read(self.d):
            self.entries[name.lower()] = (typ, off, sz)
        # Raw entry fields for meshes (their offset/size aren't byte ranges).
        nt = 16 + 16 * nfiles
        names_at = nt + 4 * nnames
        for i in range(nnames):
            idx, noff = st.unpack("<HH", self.d[nt + 4 * i:nt + 4 * i + 4])
            name = self.d[names_at + noff:self.d.index(b"\0", names_at + noff)].decode("latin-1")
            self.raw[name.lower()] = E[idx]

    def blob(self, name):
        typ, off, sz = self.entries[name.lower()]
        return self.d[off:off + sz]


def unpack_normal(v):
    """Xbox NORMPACKED3: x 11 bits, y 11 bits, z 10 bits, signed."""
    def sx(val, bits):
        if val & (1 << (bits - 1)):
            val -= 1 << bits
        return val / float((1 << (bits - 1)) - 1)
    return sx(v & 0x7FF, 11), sx((v >> 11) & 0x7FF, 11), sx((v >> 22) & 0x3FF, 10)


def read_vertices(d, at, count, fvf, stride):
    """Vertices by their FVF: position, then the normal (D3DFVF_NORMAL 0x10:
    three floats; 0x20000000, the Xbox's NORMPACKED3: one packed word), then
    a uv with D3DFVF_TEX1 (0x100). The dashboard's buffers use 0x20000002
    (16 bytes), 0x20000102 (24), 0x12 (24) and 0x112 (32)."""
    pos, nrm, uv = [], [], []
    for i in range(count):
        o = at + i * stride
        pos += struct.unpack("<fff", d[o:o + 12])
        o += 12
        if fvf & 0x10:
            nrm += struct.unpack("<fff", d[o:o + 12])
            o += 12
        elif fvf & 0x20000000:
            nrm += unpack_normal(struct.unpack("<I", d[o:o + 4])[0])
            o += 4
        else:
            nrm += [0, 0, 1]
        uv += struct.unpack("<ff", d[o:o + 8]) if fvf & 0x100 else (0, 0)
    return pos, nrm, uv


def read_buffers(arc, n):
    vb = arc.blob("~%d.vb" % n)
    ib = arc.blob("~%d.ib" % n)
    count, fvf = struct.unpack("<II", vb[:8])
    stride = (len(vb) - 8) // count
    pos, nrm, uv = read_vertices(vb, 8, count, fvf, stride)
    idx = list(struct.unpack("<%dH" % (len(ib) // 2), ib))
    return {"count": count, "fvf": fvf, "stride": stride, "pos": pos, "nrm": nrm, "uv": uv, "idx": idx}


def read_loose_mesh(d):
    """A mesh file of its own (UIX Lite's .xm files, outside the archives'
    shared buffers): u32 4, u32 triangles, u32 FVF, u32 stride, u32 vertices,
    u32 indices, the vertices, then u16 indices (a triangle list)."""
    _, tris, fvf, stride, count, ni = struct.unpack("<6I", d[:24])
    if 24 + count * stride + ni * 2 != len(d):
        raise ValueError("not a loose mesh")
    pos, nrm, uv = read_vertices(d, 24, count, fvf, stride)
    idx = list(struct.unpack("<%dH" % ni, d[24 + count * stride:]))
    return {"count": count, "fvf": fvf, "stride": stride, "pos": pos, "nrm": nrm, "uv": uv, "idx": idx}


# --- walking the scene ---------------------------------------------------------------
class Exporter:
    def __init__(self):
        self.draws, self.spheres, self.labels = [], [], []
        self.wavers = []
        self.nodes, self.defs = [], {}
        self.buffers = {}               # (archive key, n) -> data
        self.archives = {}

    def buffer(self, key, n):
        k = "%s:%d" % (key, n)
        if k not in self.buffers:
            self.buffers[k] = read_buffers(self.archives[key], n)
        return k

    def walk(self, node, m, key):
        if node.fields.get("visible") is False:
            return
        t = node.type
        if t == "Transform":
            m = mul(m, transform_matrix(node.fields))
        if t == "Shape":
            self.shape(node, m, key)
            return
        for c in node.children():
            self.walk(c, m, key)
        if t == "Inline" and getattr(node, "inlined", None):
            for c in node.inlined:
                self.walk(c, m, key)

    def shape(self, node, m, key):
        app = node.fields.get("appearance")
        mat = app.fields.get("material") if app else None
        tex = app.fields.get("texture") if app else None
        material = mat.fields.get("name", "") if mat else ""
        texture = tex.fields.get("url") if tex else None
        geo = node.fields.get("geometry")
        if geo is None:
            return
        flat = [m[i][j] for j in range(4) for i in range(4)]       # column-major for WebGL
        if geo.type == "Mesh":
            url = geo.fields.get("url", "").lower()
            arc = self.archives[key]
            if url not in arc.raw:
                print("missing mesh", url)
                return
            off, prims, typ, _ = arc.raw[url]
            buf = self.buffer(key, off >> 24)
            self.draws.append({"name": url, "material": material, "texture": texture, "m": flat,
                               "buffer": buf, "start": off & 0xFFFFFF, "count": prims * 3})
        elif geo.type == "Sphere":
            self.spheres.append({"m": flat, "r": geo.fields.get("radius", [1])[0], "material": material})
        elif geo.type == "Text":
            self.labels.append({"m": flat, "text": geo.fields.get("text", ""), "material": material,
                                "font": geo.fields.get("font", ""), "translate": geo.fields.get("translate") is True,
                                "justify": geo.fields.get("justify", "left")})


def argb(v):
    if v is None:
        return None
    return [((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, ((v >> 24) & 255) / 255.0]


def materials(folder):
    """The dashboard's own material table (tools/xbox_materials.py), as floats."""
    xbe = os.path.join(os.path.dirname(os.path.abspath(folder)), "xboxdash.xbe")
    out = {}
    for name, m in xbox_materials.table(xbe).items():
        out[name] = {"class": m["class"], "c1": argb(m["c1"]), "c2": argb(m["c2"]), "p": m["p"], "flags": m["flags"],
                     "rgba": [c / 255.0 for c in m["rgba"]] if m["rgba"] else None}
    return out


def english_strings(folder):
    """The dashboard's own English string table (xboxdash.xbe's EnglishXlate
    section: KEY="value" lines, UTF-16). A Text node with translate true shows
    its key's value (MAIN menu "XONLINE" is "Xbox Live")."""
    xbe = open(os.path.join(os.path.dirname(os.path.abspath(folder)), "xboxdash.xbe"), "rb").read()
    out = {}
    i = xbe.find("XONLINE=\"".encode("utf-16-le"))
    if i < 0:
        return out
    start = xbe.rfind(b"\0\0\0\0", 0, i) + 4
    start += (i - start) % 2
    end = xbe.find(b"\0\0\0\0", i)
    text = xbe[start:end + (end - start) % 2].decode("utf-16-le", "replace")
    for line in text.splitlines():
        line = line.split("#", 1)[0].strip()
        if "=" in line:
            k, v = line.split("=", 1)
            v = v.strip()
            if len(v) >= 2 and v[0] == v[-1] == '"':
                out[k.strip()] = v[1:-1]
    return out


def build_scene(folder):
    """The main menu as the dashboard first shows it: (exporter, camera)."""
    ex = Exporter()
    ex.archives["default"] = Archive(os.path.join(folder, "default.xip"))
    ex.archives["mainmenu5"] = Archive(os.path.join(folder, "mainmenu5.xip"))
    menu_text = ex.archives["mainmenu5"].blob("default.xap").decode("latin-1")
    nodes, functions, defs = xap.parse(menu_text)
    ex.nodes, ex.defs = nodes, defs            # the tree, for tools/xboxscene.py
    # The 4-button layout (xodash present) and the default selection (Music),
    # as default.xap's onLoad and Update4ButtonMainMenu set them.
    for name, t in (("Main_memory_ringpin_3", (62.779999, 13.892000, 102.000000)),
                    ("Main_memory_ringpin_2", (56.830002, 33.290001, 101.900002)),
                    ("Main_Online_ringpin", (62.779999, -6.092000, 102.000000)),
                    ("Main_memory_ringpin_4", (57.430000, -24.379999, 101.500000))):
        defs[name].fields["translation"] = list(t)
    for name in ("game_select_pod_inner02", "game_select_pod_inner04", "game_select_pod_inner03"):
        if name in defs:
            defs[name].fields["visible"] = False
    for name, mat in (("MemoryPanelMaterial", "FlatSurfaces2sided"), ("MusicPanelMaterial", "GameHilite"),
                      ("OnlinePanelMaterial", "FlatSurfaces2sided"), ("SettingsPanelMaterial", "FlatSurfaces2sided"),
                      ("MemoryTextMaterial", "NavType"), ("MusicTextMaterial", "HilightedType"),
                      ("OnlineTextMaterial", "NavType"), ("SettingsTextMaterial", "NavType")):
        if name in defs:
            defs[name].fields["name"] = mat
    for n in nodes:
        ex.walk(n, ident(), "mainmenu5")
    # The shell (default.xap's theMainMenu level): the cell wall, scaled 150.
    shell = mul(trans(0, -20, 80), scale(150, 150, 150))
    arc = ex.archives["default"]
    off, prims, typ, _ = arc.raw["inner_cell-faces.xm"]
    flat = [shell[i][j] for j in range(4) for i in range(4)]
    # Both inside default.xap's Waver { rpm 0.75 }: its axis and field are the
    # class's defaults (xboxdash.xbe 4EA20: axis 0 1 0, field pi/4).
    ex.draws.append({"name": "inner_cell", "material": "InnerWall_01", "texture": "cellwall.bmp", "m": flat,
                     "buffer": ex.buffer("default", off >> 24), "start": off & 0xFFFFFF, "count": prims * 3,
                     "waver": 0})
    ex.spheres.append({"m": flat, "r": 1.0, "material": "InnerWall_02", "waver": 0})
    ex.wavers = [{"axis": [0.0, 1.0, 0.0], "rpm": 0.75, "field": math.pi / 4}]

    camera = {"fov": 1.3, "orientation": [-0.177400, -0.983500, -0.036250, -0.045440],
              "position": [11.180000, -32.299999, 174.300003]}
    # The labels' words, as the dashboard shows them (translate true: its table).
    strings = english_strings(folder)
    for l in ex.labels:
        if l.get("translate") and l["text"] in strings:
            l["text"] = strings[l["text"]]
    return ex, camera


def main(folder, out):
    ex, camera = build_scene(folder)
    # Binary: per buffer, float32 pos/nrm/uv and uint16 indices, base64.
    bufs = {}
    for k, b in ex.buffers.items():
        bufs[k] = {
            "pos": base64.b64encode(struct.pack("<%df" % len(b["pos"]), *b["pos"])).decode(),
            "nrm": base64.b64encode(struct.pack("<%df" % len(b["nrm"]), *b["nrm"])).decode(),
            "uv": base64.b64encode(struct.pack("<%df" % len(b["uv"]), *b["uv"])).decode(),
            "idx": base64.b64encode(struct.pack("<%dH" % len(b["idx"]), *b["idx"])).decode(),
            "stride": b["stride"], "fvf": "%08x" % b["fvf"],
        }
    # Textures: the scripts name .bmp/.tga files, stored as .xbx.
    textures = {}
    for item in ex.draws:
        url = item.get("texture")
        if not url or url in textures:
            continue
        stem = os.path.splitext(url)[0].lower() + ".xbx"
        for arc in ex.archives.values():
            if stem in arc.entries:
                w, h, rgba = xpr.decode(arc.blob(stem))
                textures[url] = "data:image/png;base64," + base64.b64encode(xpr.png(w, h, rgba)).decode()
                break
        else:
            print("missing texture", url)
    scene = {"camera": camera, "draws": ex.draws, "spheres": ex.spheres, "labels": ex.labels, "buffers": bufs,
             "wavers": ex.wavers,
             "colours": MATERIAL_COLOURS, "textures": textures, "materials": materials(folder)}
    page = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "xbox_preview.html"),
                encoding="utf-8").read()
    open(out, "w", encoding="utf-8").write(page.replace("/*SCENE*/null", json.dumps(scene)))
    print("%d meshes, %d spheres, %d labels, %d buffers -> %s" % (len(ex.draws), len(ex.spheres),
                                                                   len(ex.labels), len(bufs), out))
    for k, b in ex.buffers.items():
        print("  buffer %s: %d vertices, stride %d, fvf %08x" % (k, b["count"], b["stride"], b["fvf"]))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
