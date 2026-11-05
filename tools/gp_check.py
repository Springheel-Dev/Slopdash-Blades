"""Checks the Guide package's gamer profile scenes against 17559's outline
(tools/gp17559_parts.json): every part 17559's gamerprofile code looks up is
there, under the same parent path, with the same class and ClassOverride.
Reads the built package (XUIB 8) as the console does. Exit 1 on a mismatch.

    python tools/gp_check.py <blades1888.xzp>
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import guide1888  # noqa: E402
import xzp  # noqa: E402


def read_xur8(data):
    """A built scene, read with 17559's schema (as the console reads it)."""
    import guideskin
    import xur
    import xur8
    extra = {"HUDScene": guideskin.HUD_SCENE,
             "XuiGamerCard": ("XuiControl", [xur.Prop(0, "P0", xur.STRING, 0), xur.Prop(1, "P1", xur.STRING, 0)])}
    return xur8.Reader(data, guide1888.SCHEMA_17559, extra).root()[0]


def index(n, path=(), out=None):
    """{Id path: (class, ClassOverride)} for every part with an Id."""
    out = {} if out is None else out
    p = n["props"]
    here = path + ((p.get("Id"),) if p.get("Id") else ())
    if p.get("Id"):
        out[here] = (n["class"], p.get("ClassOverride"))
    for c in n["children"]:
        index(c, here, out)
    return out


def outline_index(o, path=(), out=None):
    out = {} if out is None else out
    here = path + ((o["Id"],) if o.get("Id") else ())
    if o.get("Id"):
        out[here] = (o["class"], o.get("ClassOverride"))
    for c in o.get("children", []):
        outline_index(c, here, out)
    return out


def focus_problems(root):
    """DefaultFocus and Nav* naming a part its scene hasn't (a renamed part:
    nothing gets focus, the console's A goes nowhere)."""
    out = []

    def ids_under(n, acc):
        if n["props"].get("Id"):
            acc.add(n["props"]["Id"])
        for c in n["children"]:
            ids_under(c, acc)
        return acc

    def walk(n, scope):
        p = n["props"]
        for key in ("DefaultFocus", "NavUp", "NavDown", "NavLeft", "NavRight"):
            want = p.get(key)
            if want and want not in scope:
                out.append("%s %s=%s: no such part" % (p.get("Id", n["class"]), key, want))
        for c in n["children"]:
            walk(c, scope)

    scene = root["children"][0]
    walk(scene, ids_under(scene, set()))
    return out


def main(pkg_path):
    data = open(pkg_path, "rb").read()
    files = {n: data[o:o + s] for n, o, s in xzp.entries(data)}
    outline = json.load(open(os.path.join(HERE, "gp17559_parts.json")))
    bad = 0
    for theirs in sorted(outline):
        name = "GP_" + theirs
        if name not in files:
            print("MISSING scene %s" % name)
            bad += 1
            continue
        mine = index(read_xur8(files[name]))
        want = outline_index(outline[theirs])
        problems = []
        for path, (cls, co) in sorted(want.items()):
            got = mine.get(path)
            if not got:
                problems.append("missing %s (%s)" % ("\\".join(path), cls))
            elif got[0] != cls and not (cls not in guide1888.SCHEMA.bases and got[0] == "XuiControl"):
                problems.append("%s is %s, 17559's is %s" % ("\\".join(path), got[0], cls))
            elif co and got[1] != co:
                problems.append("%s class %s, 17559's %s" % ("\\".join(path), got[1], co))
        problems += focus_problems(read_xur8(files[name]))
        print("%-32s %3d parts checked: %s" % (name, len(want), "ok" if not problems else "%d PROBLEMS" % len(problems)))
        for p in problems:
            print("    " + p)
        bad += len(problems)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
