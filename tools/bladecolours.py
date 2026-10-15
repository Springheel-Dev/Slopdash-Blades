"""Finds where the Blades (launch) dashboard's colours are stored, for the
Themes screen's colour options (src/theme/blade_colours.inc, which this
writes): every colour value in the skin visuals that colour a blade, its
frames, or the background behind them, with the file offset of each, so
SlopDash can recolour the skins in memory before XUI loads them.

    python tools/bladecolours.py <1888 dashuisk skin.xur> <6717 dashuisk skin.xur> <out .inc>

Inputs: 1888's skin as SlopDash holds it (upgraded in place, the same size:
tests/test_xur.cpp writes "dashuisk#skin.xur"), and 6717's (its Marketplace
blade's visuals, which SlopDash loads under the prefix M6). Offsets are
within each skin.xur file. SlopDash checks each original value before
changing it, so a different build of either file is simply left alone.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import json  # noqa: E402

import guide1888  # noqa: E402
import xur  # noqa: E402
import xurlearn  # noqa: E402

# 6717's own classes too (XuiHtmlPresenter...), as tools/marketplace5.py reads them.
EXTRA = dict(guide1888.EXTRA)
for c, v in json.load(open(os.path.join(HERE, "blades_classes.json"))).items():
    EXTRA.setdefault(c, (v["base"], xurlearn.props(v["types"])))

# Each colour option and the visuals it recolours (1888's blades 1-4: Xbox
# Live, Games, Media, System; 6717's blade 5: the Marketplace).
GROUPS_1888 = {
    "live": ("blade_1_bgcolor", "blade_1_jewel", "blade_1_highlight"),
    "games": ("blade_2_bgcolor", "blade_2_jewel", "blade_2_highlight"),
    "media": ("blade_3_bgcolor", "blade_3_jewel", "blade_3_highlight"),
    "system": ("blade_4_bgcolor", "blade_4_jewel", "blade_4_highlight"),
    "frames": ("blade_grey_left", "blade_grey_rt", "blade_top_face", "blade_straight_tween",
               "blade_rt_bend_tween", "blade_left_bend_tween", "wing", "WingCover"),
    "background": ("BG_animation",),
}
GROUPS_6717 = {"marketplace": ("blade_5_bgcolor", "blade_5_jewel", "blade_5_highlight")}
ORDER = ("marketplace", "live", "games", "media", "system", "frames", "background")


def colours(path, groups):
    """[(group, offset, ARGB)] for every colour value in the groups' visuals."""
    data = open(path, "rb").read()
    found = []
    real = xur.Reader.scalar

    def scalar(self, t):
        if t == xur.COLOR:
            found.append((self.pos, int.from_bytes(self.d[self.pos:self.pos + 4], "big")))
        return real(self, t)
    xur.Reader.scalar = scalar
    try:
        r = xur.Reader(data, guide1888.SCHEMA, dict(EXTRA))
        root = r.obj()
    finally:
        xur.Reader.scalar = real
    # Each top-level visual's bytes run from its start to the next one's.
    tops = sorted((v["at"], v["props"].get("Id", "")) for v in root["children"])
    want = {name: g for g, names in groups.items() for name in names}
    out = []
    for at, argb in found:
        owner = None
        for start, vid in tops:
            if start <= at:
                owner = vid
            else:
                break
        if owner in want:
            assert int.from_bytes(data[at:at + 4], "big") == argb
            out.append((want[owner], at, argb))
    return out


def main():
    rows = [("1888", g, at, c) for g, at, c in colours(sys.argv[1], GROUPS_1888)] + \
           [("6717", g, at, c) for g, at, c in colours(sys.argv[2], GROUPS_6717)]
    lines = ["// Written by tools/bladecolours.py: where the Blades (launch) skins keep",
             "// the colours the Themes screen's colour options change. {skin (0: 1888's",
             "// dashuisk, 1: 6717's), group, offset in skin.xur, the original ARGB}.",
             "enum BladeColourGroup { " + ", ".join("kColour%s" % g.capitalize() for g in ORDER) +
             ", kColourGroups };",
             "struct BladeColourSpot { unsigned char skin, group; unsigned offset, argb; };",
             "const BladeColourSpot kBladeColourSpots[] = {"]
    for skin, g, at, c in rows:
        lines.append("    { %d, kColour%s, 0x%06X, 0x%08X }," % (0 if skin == "1888" else 1, g.capitalize(), at, c))
    lines.append("};")
    open(sys.argv[3], "w", newline="\n").write("\n".join(lines) + "\n")
    counts = {}
    for _, g, _, _ in rows:
        counts[g] = counts.get(g, 0) + 1
    print(len(rows), "colours:", counts)


if __name__ == "__main__":
    main()
