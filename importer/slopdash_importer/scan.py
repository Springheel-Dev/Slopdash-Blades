"""Finds the user's dashboard files: every file under the folders (and inside
the .zip files) they point at, matched to the manifest by size, then SHA-1.
Names don't matter; a file that matches nothing is ignored."""
import hashlib
import json
import os
import zipfile

MANIFEST = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "manifest.json")))


class Found:
    """A manifest file found: where (a path, or a member of a zip)."""

    def __init__(self, entry, path, member=None):
        self.entry = entry
        self.path = path
        self.member = member

    def read(self):
        if self.member is None:
            return open(self.path, "rb").read()
        with zipfile.ZipFile(self.path) as z:
            return z.read(self.member)

    def where(self):
        return self.path if self.member is None else "%s > %s" % (self.path, self.member)


def key(entry):
    return "%s/%s" % (entry["set"], entry["name"])


def scan(sources, progress=None):
    """{manifest key: Found} for everything recognised in the given folders,
    files and zips. progress(text) is told what's being looked at."""
    by_size = {}
    for e in MANIFEST["files"]:
        by_size.setdefault(e["size"], []).append(e)
    found = {}

    def check(size, digest_of, make):
        for e in by_size.get(size, ()):
            if key(e) in found:
                continue
            if digest_of() in e["sha1"]:
                found[key(e)] = make(e)
                return

    def look_at_zip(path):
        try:
            with zipfile.ZipFile(path) as z:
                for info in z.infolist():
                    if info.is_dir():
                        continue
                    if progress:
                        progress(info.filename)
                    digest = []

                    def d(info=info):
                        if not digest:
                            digest.append(hashlib.sha1(z.read(info)).hexdigest())
                        return digest[0]
                    check(info.file_size, d, lambda e, m=info.filename: Found(e, path, m))
        except (zipfile.BadZipFile, OSError):
            pass

    def look_at_file(path):
        if path.lower().endswith(".zip"):
            look_at_zip(path)
            return
        try:
            size = os.path.getsize(path)
        except OSError:
            return
        if size not in by_size:
            return
        if progress:
            progress(path)
        digest = []

        def d():
            if not digest:
                h = hashlib.sha1()
                with open(path, "rb") as f:
                    for chunk in iter(lambda: f.read(1 << 20), b""):
                        h.update(chunk)
                digest.append(h.hexdigest())
            return digest[0]
        check(size, d, lambda e: Found(e, path))

    for src in sources:
        if os.path.isdir(src):
            for folder, _, names in os.walk(src):
                for n in names:
                    look_at_file(os.path.join(folder, n))
        elif os.path.isfile(src):
            look_at_file(src)
    return found


def checklist(found):
    """Per set: [(entry, Found or None)], in the manifest's order."""
    sets = {}
    for e in MANIFEST["files"]:
        sets.setdefault(e["set"], []).append((e, found.get(key(e))))
    return sets


def themes(found):
    """What can be built: {"blades": (ready, missing required names, missing
    recommended names), "xbox": (ready, missing names)}."""
    missing_req, missing_rec, xbox_missing = [], [], []
    for e in MANIFEST["files"]:
        have = key(e) in found
        if e["set"] in ("1888", "6717") and not have:
            label = "%s %s" % (e["set"], e["name"])
            (missing_req if e["need"] == "required" else missing_rec).append(label)
        if e["set"] == "OriginalXbox" and not have:
            xbox_missing.append(e["name"])
    return {"blades": (not missing_req, missing_req, missing_rec),
            "xbox": (not xbox_missing, xbox_missing)}
