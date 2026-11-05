"""Writes tools/gp17559_parts.json: the outline of 17559's Gamer Profile scenes
(gamerprofile.xex 2.0.17559) that tools/guide1888.py fits 1888's to: for each
scene, its parts as a tree of Id, class and ClassOverride, and nothing else
(guide1888.add_missing uses no more: the parts 1888 lacks become hidden,
off-screen stand-ins of the same class). Names and structure only, no art,
text or layout: so the Guide builds without the user's 17559 files.

    python tools/gp17559_parts.py [17559 gp scenes folder]   (default Assets/17559/gp)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import guide1888  # noqa: E402


def outline(n):
    p = n["props"]
    out = {"class": n["class"]}
    if p.get("Id"):
        out["Id"] = p["Id"]
    if p.get("ClassOverride"):
        out["ClassOverride"] = p["ClassOverride"]
    kids = [outline(c) for c in n["children"]]
    if kids:
        out["children"] = kids
    return out


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "Assets", "17559", "gp")
    scenes = {name: outline(guide1888.read17559(os.path.join(src, name))) for name in guide1888.GAMERPROFILE + tuple(guide1888.ACHIEVEMENTS)}
    out = os.path.join(HERE, "gp17559_parts.json")
    json.dump(scenes, open(out, "w"), indent=1, sort_keys=True)
    print("%s: %d scenes" % (out, len(scenes)))


if __name__ == "__main__":
    main()
