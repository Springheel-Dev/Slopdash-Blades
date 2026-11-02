"""What the web build's core (core.wasm) must give, from the desktop importer's
own tools: for each .xex of the test set, its resource packages
(tools/xexres.py) and its upgraded scenes (upgrade_scenes.exe), each as a
SHA-1. core_check.mjs runs core.wasm on the same files and compares.

    python importer/web/core_reference.py [ImporterAssets/input] [out.json] [upgrade_scenes.exe]

The output holds only hashes and names, but it's of Microsoft's files: it goes
in the build folder, not the repo.
"""
import contextlib
import hashlib
import io
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(REPO, "tools"))

import xexres  # noqa: E402


def sha1(b):
    return hashlib.sha1(b).hexdigest()


def main(src, out, helper):
    modules = {}
    for set_ in ("1888", "6717"):
        folder = os.path.join(src, set_)
        for name in sorted(os.listdir(folder)):
            if not name.lower().endswith(".xex"):
                continue
            path = os.path.join(folder, name)
            data = open(path, "rb").read()
            with contextlib.redirect_stdout(io.StringIO()):
                image, _, res = xexres.xex_image(data)
            resources = {n: sha1(image[o:o + s]) for n, o, s in res}
            with tempfile.TemporaryDirectory() as tmp:
                r = subprocess.run([helper, tmp, path], capture_output=True, text=True)
                scenes = {n: sha1(open(os.path.join(tmp, n), "rb").read()) for n in sorted(os.listdir(tmp))}
            failures = [l for l in r.stdout.splitlines() if l.startswith("FAIL: ")]
            modules["%s/%s" % (set_, name)] = {"resources": resources, "scenes": scenes, "failures": failures}
            print("%s/%s: %d resources, %d scenes, %d failed" % (set_, name, len(resources), len(scenes),
                                                                  len(failures)))
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    json.dump({"modules": modules}, open(out, "w"), indent=1, sort_keys=True)
    print("wrote", out)


if __name__ == "__main__":
    a = sys.argv[1:]
    main(a[0] if len(a) > 0 else os.path.join(REPO, "ImporterAssets", "input"),
         a[1] if len(a) > 1 else os.path.join(REPO, "importer", "build", "core_reference.json"),
         a[2] if len(a) > 2 else os.path.join(REPO, "importer", "build", "upgrade_scenes.exe"))
