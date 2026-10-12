"""Checks src/core/xur.cpp's 1888 upgrade (tests/test_xur.cpp writes its output):
each original scene read with 1888's XuiControl must equal the upgraded one
read with the runtime's own schema, element for element and key for key.

    python tools/xur1888check.py <xui_schema.txt> <classes.json> <test_xur out dir> <module resource .bin>...
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import xur  # noqa: E402
import xurlearn  # noqa: E402


def tree(n):
    return {"class": n["class"], "props": n["props"], "frames": n.get("frames"),
            "timelines": n.get("timelines"), "children": [tree(c) for c in n["children"]]}


def main():
    schema_path, classes, outdir = sys.argv[1:4]
    new = xur.Schema(schema_path)
    old = xur.Schema(schema_path)
    old.props["XuiControl"] = [p for p in old.props["XuiControl"] if not p.name.startswith("NavTab")]
    extra = {c: (v["base"], xurlearn.props(v["types"])) for c, v in json.load(open(classes)).items()}
    same = differ = missing = 0
    for path in sys.argv[4:]:
        pkg = os.path.splitext(os.path.basename(path))[0]
        for name, data in xurlearn.read_xurs(path):
            out = os.path.join(outdir, pkg + "#" + name.split("#", 1)[1])
            if not os.path.exists(out):
                print("missing", out); missing += 1; continue
            a = tree(xur.Reader(data, old, dict(extra)).obj())
            b = tree(xur.Reader(open(out, "rb").read(), new, dict(extra)).obj())
            if a == b:
                same += 1
            else:
                differ += 1; print("DIFFERS", name)
    print("%d same, %d differ, %d missing" % (same, differ, missing))
    sys.exit(1 if differ or missing else 0)


if __name__ == "__main__":
    main()
