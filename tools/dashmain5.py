"""Builds dashmain5.xzp: the launch dashboard's (2.0.1888) own tab strip,
dashmain.xur, with a fifth blade, the Marketplace, at the far left (the
user's choice: 1888's sizes, text and positions; 6717's Marketplace blade).

    python tools/dashmain5.py <upgraded 1888 dashmain.xur> <out dashmain5.xzp>

The input is 1888's dashmain.xur as RetroDash upgrades it (src/core/xur.cpp,
Upgrade1888). The output is a package holding the new dashmain.xur alone,
written in version 5 (tools/xur5w.py: RetroDash's XUI runtime refuses 8);
RetroDash loads it from the theme folder ahead of every other package named
dashmain (src/platform/resources.cpp), so the scene's images still come from
1888's own.

How the five blades are laid out (numbered as 6717's dashmain numbers them,
which RetroDash's code follows: Tab1 Marketplace, Tab2 Xbox Live .. Tab5
System, Tab6 the first-run setup; frames "1To2", "2Open"...):
  * Xbox Live .. System selected: everything as 1888 has it with that blade
    selected, moved one tab to the right (LEFT_SLOT, the spacing of 1888's
    left tabs), and the Marketplace's tab in the left slot that frees.
  * Marketplace selected: 1888's Xbox Live layout with every blade one place
    along (the Marketplace in Xbox Live's place, Xbox Live in Games'...) and
    System's tab in a new outermost right slot (1888's right spacing).
  * Every animation is 1888's own for the matching blade, moved or renamed
    the same way; its first and last keys are set to the resting layouts
    above, so nothing jumps between them.
New parts (none of 1888's file is lost): the Marketplace's label, its tab
shapes (left and right), its top piece, its colour parts (drawn with 6717's
skin, which RetroDash loads under the prefix M6: they're given it at run
time), its wallpaper and Tab1 (6717's Marketplace scene class, DashMPScene,
laid out as 1888's Xbox Live blade).
"""
import copy
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xur  # noqa: E402
import xur5to8  # noqa: E402
import xur5w  # noqa: E402
import xurlearn  # noqa: E402
import xzp  # noqa: E402

SCHEMA = xur.Schema(os.path.join(HERE, "xui_schema.txt"))
EXTRA = {}
for name in ("blades1888_classes.json", "blades_classes.json"):
    for c, v in json.load(open(os.path.join(HERE, name))).items():
        EXTRA.setdefault(c, (v["base"], xurlearn.props(v["types"])))

# 1888's spacing: its left tab shapes sit at 25.6, 70.3, 114.1 (44.25 apart on
# average), its right ones at 804.6, 855.1, 905.1 (50.25), and the selected
# blade's parts step about 45 right for each tab to their left.
LEFT_SLOT = 44.25
RIGHT_SLOT = 50.25

# 1888's resting frames for blades 1..4 (Xbox Live .. System selected).
REST_FRAME = {1: 0, 2: 30, 3: 90, 4: 150}

# What stays where it is when the strip moves: the full-screen layers, the
# wings and edge highlights at the screen's sides, and the boot effects.
FIXED = {"Background", "black_cover", "white_cover", "WhiteBootCover", "bootGradient", "OOBE_background",
         "wing_left", "wing_rt_back", "wing_rt_front", "wing_left_front", "color_highlight_left",
         "color_highlight_rt", "bootshadowLT", "bootshadowRT", "bootburst1", "bootburst2", "bootburst3",
         "WingBootLeft", "WingBootRT", "blade_topshadow_left"}

# Each blade's own parts in 1888's file (1 Xbox Live .. 4 System); the
# Marketplace's (0) are new.
LABEL = {0: "blade_0_txt", 1: "blade_1_txt", 2: "blade_2_txt", 3: "blade_3_txt", 4: "blade_4_txt"}
TOP = {0: ["bladeMP_top_back", "bladeMP_top_jewel", "bladeMP_top_face "],
       1: ["blade_top_back", "blade_top_jewel", "blade_top_face "],
       2: ["blade2_top_back", "blade2_top_jewel1", "blade2_top_face "],
       3: ["blade3_top_back", "blade3_top_jewel", "blade3_top_face "],
       4: ["blade4_top_back", "blade4_top_jewel", "blade4_top_face "]}
PICTURE = {j: "Picture_blade%d" % j for j in range(5)}
OLD_TAB = {j: "Tab%d" % j for j in range(1, 6)}          # 1888: Tab1 Xbox Live .. Tab4 System, Tab5 setup
# The colour parts: shared by the blades, their visual says whose colour.
COLOUR = ["BG_color_1", "BG_color_2", "color_highlight_left", "color_highlight_rt"]
MP_COLOUR = {c: c + "_mp" for c in COLOUR}
MP_VISUAL = {"bgcolor": "blade_5_bgcolor", "highlight": "blade_5_highlight", "jewel": "blade_5_jewel"}


def read(path):
    r = xur.Reader(open(path, "rb").read(), SCHEMA, dict(EXTRA))
    root = r.obj()
    return r, xur5to8.resolve(r, root)


def find(node, id_):
    if node["props"].get("Id") == id_:
        return node
    for c in node["children"]:
        f = find(c, id_)
        if f:
            return f
    return None


def vec(v, dx=0.0, dy=0.0):
    return ("V", v[1] + dx, v[2] + dy, v[3])


class Track:
    """One element's timeline: its properties (path name -> raw path and Prop)
    and keys (time, interpolation, ease, {path name: value})."""

    def __init__(self):
        self.paths = {}
        self.order = []
        self.keys = []

    def add_path(self, name, raw):
        if name not in self.paths:
            self.paths[name] = raw
            self.order.append(name)


class Strip:
    def __init__(self, scene):
        self.scene = scene
        self.nodes = {c["props"].get("Id"): c for c in scene["children"]}
        raw = scene["raw_timelines"]
        self.tracks = {}
        for tl in raw["timelines"]:
            t = Track()
            names = []
            for (rawpath, p) in tl["paths"]:
                name = self.path_name(rawpath, p)
                t.add_path(name, (rawpath, p))
                names.append(name)
            for time, interp, ease, values in tl["keys"]:
                t.keys.append((time, interp, ease, dict(zip(names, values))))
            self.tracks[tl["target"]] = t

    @staticmethod
    def path_name(rawpath, p):
        n, level, i, subs, index = rawpath
        return "%d.%d.%s.%s:%s" % (level, i, ".".join(map(str, subs)), index, p.name)

    def prop_of(self, el, name):
        """A path's property name (its last part) for reading the element's own value."""
        return name.split(":", 1)[1]

    def value_at(self, el, frame):
        """{path name: value} for an element at a frame (its last key at or before
        it, else its own property values)."""
        t = self.tracks.get(el)
        out = {}
        if t:
            for name in t.order:
                v = None
                for time, interp, ease, vals in t.keys:
                    if time <= frame and name in vals:
                        v = vals[name]
                if v is None:
                    v = self.nodes[el]["props"].get(self.prop_of(el, name)) if el in self.nodes else None
                out[name] = v
        return out


def main():
    src, out = sys.argv[1], sys.argv[2]
    r, root = read(src)
    scene = root["children"][0]
    s = Strip(scene)

    # ---- the new elements: copies of 1888's own, renamed --------------------------
    children = scene["children"]

    def clone(from_id, new_id, before=None, after=None, **props):
        n = copy.deepcopy(s.nodes[from_id])
        n["props"]["Id"] = new_id
        n["props"].update(props)
        n.pop("raw_timelines", None)
        at = [c["props"].get("Id") for c in children]
        if before:
            children.insert(at.index(before), n)
        else:
            children.insert(at.index(after) + 1, n)
        s.nodes[new_id] = n
        if from_id in s.tracks:          # same class: the source's property paths fit
            t = Track()
            for name in s.tracks[from_id].order:
                t.add_path(name, s.tracks[from_id].paths[name])
            s.tracks[new_id] = t
        return n

    clone("blade_1_grey_Left", "blade_0_grey_left", before="blade_1_grey_Left")
    clone("blade_3_grey_rt", "blade_4_grey_rt", before="blade_3_grey_rt")
    clone("blade_1_txt", "blade_0_txt", after="blade_1_txt", Text="marketplace")
    for old, new in zip(TOP[1], TOP[0]):
        clone(old, new, after="blade4_top_face ")
    s.nodes["bladeMP_top_jewel"]["props"]["Visual"] = MP_VISUAL["jewel"]
    for c in COLOUR:
        clone(c, MP_COLOUR[c], after=c)
    for c in COLOUR:
        kind = "bgcolor" if c.startswith("BG") else "highlight"
        s.nodes[MP_COLOUR[c]]["props"]["Visual"] = MP_VISUAL[kind]
    clone("Picture_blade1", "Picture_blade0", before="Picture_blade1")

    # The tabs: 1888's Tab1..Tab5 become Tab2..Tab6; Tab1 is the Marketplace's,
    # a copy of the Xbox Live blade's (Tab1) with 6717's Marketplace scene class.
    rename = {OLD_TAB[j]: "Tab%d" % (j + 1) for j in range(1, 6)}
    tab_mp = copy.deepcopy(s.nodes["Tab1"])
    for old, new in sorted(rename.items(), key=lambda kv: -int(kv[0][3:])):
        s.nodes[old]["props"]["Id"] = new
    tab_mp["props"]["Id"] = "Tab1"
    tab_mp["props"]["Opacity"] = 0.0
    tab_mp["props"]["Show"] = False
    blade = tab_mp["children"][0]
    blade["props"]["Id"] = "scMarketplace"
    blade["props"]["ClassOverride"] = "DashMPScene"
    header = find(blade, "txt_Header") or find(blade, "labHeader")
    if header:
        header["props"]["Text"] = "Marketplace"
    lx = find(blade, "legend_x")
    if lx:
        lx["props"]["Enabled"] = False
    at = [c["props"].get("Id") for c in children]
    children.insert(at.index("Tab2") + 1, tab_mp)        # 1888's order: Tab5 .. Tab1, then the sounds
    s.nodes = {c["props"].get("Id"): c for c in children}
    tracks = {}
    for k, t in s.tracks.items():
        tracks[rename.get(k, k)] = t
    s.tracks = tracks
    t1 = Track()
    for name in s.tracks["Tab2"].order:
        t1.add_path(name, s.tracks["Tab2"].paths[name])
    s.tracks["Tab1"] = t1
    TAB = {0: "Tab1", 1: "Tab2", 2: "Tab3", 3: "Tab4", 4: "Tab5"}

    # The blades' contents sit in their tabs at fixed places (1888's tabs only
    # fade in and out): Xbox Live .. System's move one tab right with their
    # blades; the Marketplace's stays where Xbox Live's was.
    for n in range(2, 6):
        for c in s.nodes["Tab%d" % n]["children"]:
            p = c["props"].get("Position")
            c["props"]["Position"] = vec(p, LEFT_SLOT) if isinstance(p, tuple) else ("V", LEFT_SLOT, 0.0, 0.0)

    sp = scene["props"]
    sp["TabCount"] = 6
    sp["DefaultFocus"] = "Tab2"

    # ---- resting layouts ----------------------------------------------------------
    old_rest = {j: {el: s.value_at(el, f) for el in s.tracks} for j, f in REST_FRAME.items()}

    def moved(el, vals, dx):
        if el in FIXED or not dx:
            return dict(vals)
        out = {}
        for name, v in vals.items():
            out[name] = vec(v, dx) if name.endswith(":Position") and isinstance(v, tuple) else v
        return out

    def shown(vals, show):
        out = dict(vals)
        for name in out:
            if name.endswith(":Show"):
                out[name] = show
            if name.endswith(":Opacity") and not show:
                out[name] = 0.0 if name.endswith(":Opacity") and False else out[name]
        return out

    def hidden_like(el, j):
        return shown(old_rest[j].get(el, {}), False)

    # Where the Marketplace's label sits as the leftmost tab, for 1..4 tabs on
    # the left: 1888's Xbox Live label there (1, 2, 3), the next one on (4).
    l1 = {k: old_rest[k]["blade_1_txt"] for k in (2, 3, 4)}
    l1[5] = {n: (vec(v, 0, 2 * (l1[4][n][2] - l1[3][n][2]) / 2) if n.endswith(":Position") else v)
             for n, v in l1[4].items()}
    l1[5] = {n: (("V", v[1], l1[4][n][2] + (l1[4][n][2] - l1[3][n][2]), v[3]) if n.endswith(":Position") else v)
             for n, v in l1[4].items()}

    def rest(n):
        """{element: {path: value}} with blade n selected (1 Marketplace .. 5 System)."""
        out = {}
        if n >= 2:
            j = n - 1
            for el in s.tracks:
                if el in old_rest[j]:
                    out[el] = moved(el, old_rest[j][el], LEFT_SLOT)
            out["blade_0_txt"] = dict(l1[n])
            out["blade_0_grey_left"] = shown(old_rest[2]["blade_1_grey_Left"], True)
            out["blade_4_grey_rt"] = moved("blade_4_grey_rt", hidden_like("blade_3_grey_rt", 1), RIGHT_SLOT)
            for el in TOP[0]:
                out[el] = hidden_like(TOP[1][TOP[0].index(el)], 2)
            for c in COLOUR:
                out[MP_COLOUR[c]] = shown(moved(c, old_rest[j][c], LEFT_SLOT), False)
            out["Picture_blade0"] = shown(old_rest[2]["Picture_blade1"], False)
            out["Tab1"] = {nm: (0.0 if nm.endswith(":Opacity") else False if nm.endswith(":Show") else v)
                           for nm, v in old_rest[1]["Tab2"].items()}
            return out
        # The Marketplace selected: 1888's Xbox Live layout, every blade one along.
        base = old_rest[1]
        for el in s.tracks:
            if el in base:
                out[el] = dict(base[el])
        for m in range(0, 4):                    # new blade m (0 Marketplace .. 3 Media) <- 1888's m+1
            out[LABEL[m]] = dict(base[LABEL[m + 1]])
            for a, b in zip(TOP[m], TOP[m + 1]):
                out[a] = {nm: base[b].get(nm, base.get(a, {}).get(nm)) for nm in s.tracks[a].order}
            out[PICTURE[m]] = dict(base[PICTURE[m + 1]])
            out[TAB[m]] = dict(base[TAB[m + 1]]) if TAB[m + 1] in base else out.get(TAB[m])
        # System: its tab in a new outermost right slot, the rest of it hidden.
        sysl = dict(base["blade_4_txt"])
        for nm, v in sysl.items():
            if nm.endswith(":Position"):
                g, m3 = base["blade_4_txt"][nm], base["blade_3_txt"][nm]
                sysl[nm] = ("V", 2 * g[1] - m3[1], 2 * g[2] - m3[2], g[3])
        out[LABEL[4]] = sysl
        for el in TOP[4]:
            out[el] = shown(base[el], False)
        out[PICTURE[4]] = shown(base[PICTURE[4]], False)
        out[TAB[4]] = {nm: (0.0 if nm.endswith(":Opacity") else False if nm.endswith(":Show") else v)
                       for nm, v in base[TAB[4]].items()}
        out["blade_4_grey_rt"] = shown(moved("blade_4_grey_rt", base["blade_3_grey_rt"], RIGHT_SLOT), True)
        out["blade_0_grey_left"] = shown(base["blade_1_grey_Left"], False)
        # Its colours: Xbox Live's in 1888's layout are the Marketplace's here.
        for c in COLOUR:
            vals = base[c]
            vis = [nm for nm in vals if nm.endswith(":Visual")]
            live = vis and str(vals[vis[0]]).startswith("blade_1_")
            out[c] = shown(vals, False) if live else dict(vals)
            out[MP_COLOUR[c]] = shown(vals, bool(live))
            if vis:
                out[MP_COLOUR[c]][vis[0]] = MP_VISUAL["bgcolor" if c.startswith("BG") else "highlight"]
        return out

    REST = {n: rest(n) for n in range(1, 6)}

    # ---- the animations ---------------------------------------------------------------
    # (new name, its end's name, 1888's range, mode, resting layout at the start,
    # at the end); mode: ("move", n) = 1888's own for blade n-1, one tab right;
    # ("along",) = 1888's Xbox Live one with every blade one along.
    old_frames = {a: b for a, b, *_ in scene["raw_timelines"]["frames"]}

    def rng(a, b):
        return (old_frames[a], old_frames[b])

    segs = [("Default", None, (0, 0), ("move", 2), 2, 2)]
    segs.append(("1To2", "1To2End", rng("1To2", "1To2End"), ("along",), 1, 2))
    segs.append(("2To1", "2To1End", rng("2To1", "2To1End"), ("along",), 2, 1))
    for n in (2, 3, 4):
        j = n - 1
        segs.append(("%dTo%d" % (n, n + 1), "%dTo%dEnd" % (n, n + 1),
                     rng("%dTo%d" % (j, j + 1), "%dTo%dEnd" % (j, j + 1)), ("move", n), n, n + 1))
        segs.append(("%dTo%d" % (n + 1, n), "%dTo%dEnd" % (n + 1, n),
                     rng("%dTo%d" % (j + 1, j), "%dTo%dEnd" % (j + 1, j)), ("move", n + 1), n + 1, n))
    for kind, rest_at in (("Open", "start"), ("Close", "end"), ("OpenFull", None), ("CloseFull", None),
                          ("Blink", "both")):
        for n in range(1, 6):
            j = max(n - 1, 1)
            a, b = "%d%s" % (j, kind), "%d%sEnd" % (j, kind)
            mode = ("along",) if n == 1 else ("move", n)
            st = n if rest_at in ("start", "both") else None
            en = n if rest_at in ("end", "both") else None
            segs.append(("%d%s" % (n, kind), "%d%sEnd" % (n, kind), rng(a, b), mode, st, en))
    for a, b, n in (("BootLive", "EndBootLive", 2), ("BootGames", "EndBootGames", 3),
                    ("BootOOBE", "EndBootOOBE", None), ("OOBEDone", "EndOOBEDone", 2),
                    ("BootLiveCmd", "EndBootLiveCmd", 2), ("BootGamesCmd", "EndBootGamesCmd", 3),
                    ("BootMediaCmd", "EndBootMediaCmd", 4), ("BootSystemCmd", "EndBootSystemCmd", 5),
                    ("ReturnGames", "EndReturnGames", 3), ("ReturnMedia", "EndReturnMedia", 4),
                    ("BootSystem", "EndBootSystem", 5)):
        segs.append((a, b, rng(a, b), ("move", n or 2), None, n))

    out_tracks = {el: Track() for el in s.tracks}
    for el, t in s.tracks.items():
        for name in t.order:
            out_tracks[el].add_path(name, t.paths[name])
    frames = []
    t_new = 0

    def source_of(el, mode):
        """The 1888 element whose keys this one takes, and how they change."""
        if mode[0] == "move":
            if el in ("blade_0_txt", "blade_0_grey_left", "blade_4_grey_rt", "Picture_blade0", "Tab1") or \
                    el in TOP[0] or el in MP_COLOUR.values():
                return None
            return el
        for m in range(0, 4):
            if el == LABEL[m]:
                return LABEL[m + 1]
            if el in TOP[m]:
                return TOP[m + 1][TOP[m].index(el)]
            if el == PICTURE[m]:
                return PICTURE[m + 1]
            if el == TAB[m]:
                return TAB[m + 1]
        if el in MP_COLOUR.values():
            return [c for c in COLOUR if MP_COLOUR[c] == el][0]
        if el in (LABEL[4], PICTURE[4], TAB[4], "blade_0_grey_left", "blade_4_grey_rt") or el in TOP[4]:
            return None
        return el

    for name, end_name, (a, b), mode, st, en in segs:
        length = b - a
        frames.append((name, t_new, 1 if end_name is None else 0, None))
        if end_name:
            frames.append((end_name, t_new + length, 1, None))
        for el, t in out_tracks.items():
            src = source_of(el, mode)
            keys = []
            if src and src in s.tracks:
                for time, interp, ease, vals in s.tracks[src].keys:
                    if a <= time <= b:
                        keys.append([time - a, interp, ease, dict(vals)])
            # The layout this segment starts and ends in, where it's a resting one.
            start = REST[st][el] if st and el in REST[st] else None
            end = REST[en][el] if en and el in REST[en] else None
            if not keys or keys[0][0] != 0:
                v = s.value_at(src, a) if src and src in s.tracks else {}
                keys.insert(0, [0, 0, (0, 0, 0), dict(v)])
            if keys[-1][0] != length and length:
                v = s.value_at(src, b) if src and src in s.tracks else {}
                keys.append([length, 0, (0, 0, 0), dict(v)])
            # Moved one tab right ("move"), or the Marketplace's colours ("along").
            for k in keys:
                if mode[0] == "move":
                    k[3] = moved(el, k[3], LEFT_SLOT)
                elif el in MP_COLOUR.values() or el in COLOUR:
                    vis = [nm for nm in k[3] if nm.endswith(":Visual")]
                    if vis:
                        live = str(k[3][vis[0]]).startswith("blade_1_")
                        if el in COLOUR and live:
                            k[3] = shown(k[3], False)
                        if el in MP_COLOUR.values():
                            k[3] = shown(k[3], bool(live))
                            k[3][vis[0]] = MP_VISUAL["bgcolor" if el.startswith("BG") else "highlight"]
                if el == "bladeMP_top_jewel":
                    for nm in list(k[3]):
                        if nm.endswith(":Visual"):
                            k[3][nm] = MP_VISUAL["jewel"]
                for nm in list(k[3]):
                    if nm.endswith(":Visual") and isinstance(k[3][nm], str) and mode[0] == "along" \
                            and el not in MP_COLOUR.values() and el not in COLOUR:
                        v = k[3][nm]
                        if v.startswith("blade_") and v[6:7].isdigit():
                            d = int(v[6]) - 1
                            k[3][nm] = MP_VISUAL["jewel"] if d == 0 else "blade_%d%s" % (d, v[7:])
            # Resting layouts pinned at the ends; parts with no keys of their own
            # hold the resting values throughout.
            if start is not None:
                keys[0][3].update(start)
            if end is not None:
                keys[-1][3].update(end)
            if not src or src not in s.tracks:
                fill = start or end or (REST[2].get(el) if mode[0] == "move" else REST[1].get(el)) or {}
                for k in keys:
                    for nm, v in fill.items():
                        k[3].setdefault(nm, v)
            for time, interp, ease, vals in keys:
                for nm in vals:
                    if nm not in t.paths:
                        # (a path the source has that this element's own timeline didn't)
                        t.add_path(nm, s.tracks[src].paths[nm])
                t.keys.append((t_new + time, interp, ease, vals))
        t_new += length + 1

    # ---- written back -------------------------------------------------------------------
    raw = scene["raw_timelines"]
    raw["frames"] = frames
    tls = []
    for el in [c["props"].get("Id") for c in children]:
        if el not in out_tracks or not out_tracks[el].keys:
            continue
        t = out_tracks[el]
        paths = [t.paths[nm] for nm in t.order]
        keys = []
        held = {}
        for time, interp, ease, vals in t.keys:
            held.update({k: v for k, v in vals.items() if v is not None})
            values = []
            for nm in t.order:
                v = held.get(nm)
                if v is None:
                    v = s.nodes[el]["props"].get(nm.split(":", 1)[1]) if el in s.nodes else None
                if v is None:
                    p = t.paths[nm][1]
                    v = {1: False, 2: 0, 3: 0, 4: 0.0, 5: "", 6: "0x00000000", 7: ("V", 0.0, 0.0, 0.0),
                         8: ("Q", 0.0, 0.0, 0.0, 1.0)}.get(p.type, 0)
                held[nm] = v
                values.append(v)
            keys.append((time, interp, tuple(ease) if not isinstance(ease, tuple) else ease, values))
        tls.append({"target": el, "paths": paths, "keys": keys})
    raw["timelines"] = tls

    data = xur5w.Writer(r).write(root)
    open(out, "wb").write(xzp.build([("dashmain.xur", data)], 1))
    print("%s: %d bytes; %d named frames, %d timelines, %d keys, last frame %d" % (
        out, os.path.getsize(out), len(frames), len(tls), sum(len(t["keys"]) for t in tls), t_new - 1))


if __name__ == "__main__":
    main()
