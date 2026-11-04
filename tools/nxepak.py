"""The New Xbox Experience's theme pack (nxe.pak, "SDPK": src/core/pak.h),
from the user's own 2.0.9199 files (docs/NXE_PLAN.md):

    python tools/nxepak.py <$flash_dash.xex> <$flash_huduiskin.xex> <out nxe.pak>

It holds:
  dash/<resource>        each of 9199 dash.xex's resource packages, unchanged
                         (their scenes are the XDK runtime's own XUIB version)
  huduiskin/<resource>   huduiskin.xex's (skin, xam, gamercrd, shrdres)
  classes                the classes SlopDash needs stand-ins for, one a line:
                         "<name>\\t<base>\\t<type>,<type>..." (XUI_EPT numbers),
                         bases first

The class table is made here, on the user's PC, from their dash.xex: 9199's
own XUI classes the XDK's runtime lacks, by name and type, from the
registrations in its code (tools/xuicode.py), then the dashboard's scene
classes, learned from its scenes (tools/xurlearn.py). Like the packages it's
derived from Microsoft's files: the pack stays the user's and is never
committed or shipped.
"""
import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import themepak  # noqa: E402
import xexres  # noqa: E402
import xuicode  # noqa: E402
import xur  # noqa: E402

DASH_LOAD = 0x92000000          # 9199 dash.xex's load address (its security info)


def class_table(dash_image, packages):
    """The "classes" entry's text."""
    xdk = xur.Schema(os.path.join(HERE, "xui_schema.txt"))
    with tempfile.TemporaryDirectory() as tmp:
        schema_path = os.path.join(tmp, "nxe_schema.txt")
        with open(schema_path, "w", encoding="latin-1", newline="\n") as f:
            f.write(xuicode.schema_text(dash_image, DASH_LOAD, os.path.join(HERE, "xui_schema.txt"), False))
        own = xur.Schema(schema_path)
        paths = []
        for name, data in packages:
            p = os.path.join(tmp, name + ".bin")
            open(p, "wb").write(data)
            paths.append(p)
        learned_path = os.path.join(tmp, "learned.json")
        subprocess.run([sys.executable, "-I", os.path.join(HERE, "xurlearn.py"), schema_path, learned_path] + paths,
                       check=True, stdout=subprocess.DEVNULL)
        learned = json.load(open(learned_path))
    classes = {}
    # 9199's XUI's own classes the XDK's runtime doesn't have.
    for c, base in own.bases.items():
        if c in xdk.bases or base is None:
            continue
        classes[c] = (base, [p.type for p in own.props.get(c, [])])
    # The dashboard's scene classes (class overrides and its own).
    for c, v in learned.items():
        if c not in classes and c not in xdk.bases:
            classes[c] = (v["base"], v["types"])
    order, seen = [], set()

    def visit(c):
        if c in seen or c not in classes:
            return
        seen.add(c)
        visit(classes[c][0])
        order.append(c)
    for c in sorted(classes):
        visit(c)
    return "".join("%s\t%s\t%s\n" % (c, classes[c][0], ",".join(str(t) for t in classes[c][1])) for c in order)


def main(args):
    if len(args) != 3:
        print(__doc__)
        return 1
    dash_bytes = open(args[0], "rb").read()
    with contextlib.redirect_stdout(io.StringIO()):
        image, _, res = xexres.xex_image(dash_bytes)
    dash = [(name, bytes(image[off:off + size])) for name, off, size in res if image[off:off + 4] == b"XUIZ"]
    skin = [(name, data) for name, data in themepak.resources(open(args[1], "rb").read()) if data[:4] == b"XUIZ"]
    table = class_table(bytes(image), dash)
    entries = [("dash/" + n, d) for n, d in dash] + [("huduiskin/" + n, d) for n, d in skin]
    entries.append(("classes", table.encode("ascii")))
    open(args[2], "wb").write(themepak.write(entries))
    print("%s: %d dash packages, %d huduiskin packages, %d classes" % (
        args[2], len(dash), len(skin), table.count("\n")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
