"""Finds the user's dashboard files: every file under the folders they point
at, inside the .zip files there, and inside Xbox content packages (a system
update's su..._00000000: stfspkg), matched to the manifest by size, then
SHA-1. Names don't matter; a file that matches nothing is ignored. A file
found as it comes off the console, encrypted (the manifest's "original"), is
decrypted as it's read (xexdecrypt)."""
import hashlib
import json
import os
import zipfile

from . import stfspkg, xexdecrypt

# A content package is looked inside when it has no extension (system updates'
# su20076000_00000000) and is no bigger than this: a whole drive stays quick,
# and a game's large packages aren't read.
PACKAGE_MAX = 64 * 1024 * 1024

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "manifest.json"), encoding="utf-8") as _f:
    MANIFEST = json.load(_f)


class Found:
    """A manifest file found: where (a path, a member of a zip, a file in a
    content package, or a file in a package in a zip)."""

    def __init__(self, entry, path, member=None, inner=None, encrypted=False):
        self.entry = entry
        self.path = path
        self.member = member        # in the zip at path
        self.inner = inner          # in the content package (at path, or the zip's member)
        self.encrypted = encrypted  # the encrypted original: decrypted as it's read

    def read(self):
        if self.member is None:
            with open(self.path, "rb") as f:
                data = f.read()
        else:
            with zipfile.ZipFile(self.path) as z:
                data = z.read(self.member)
        if self.inner:
            data = stfspkg.Package(data).read(self.inner)
        return xexdecrypt.decrypt(data) if self.encrypted else data

    def where(self):
        parts = [self.path] + [p for p in (self.member, self.inner) if p]
        return " > ".join(parts) + (" (encrypted: decrypted here)" if self.encrypted else "")


def might_be_package(name, size):
    return not os.path.splitext(os.path.basename(name))[1] and 0x1000 <= size <= PACKAGE_MAX


def key(entry):
    return "%s/%s" % (entry["set"], entry["name"])


def scan(sources, progress=None):
    """{manifest key: Found} for everything recognised in the given folders,
    files and zips. progress(text) is told what's being looked at."""
    by_size = {}                                # size: [(entry, encrypted)]
    for e in MANIFEST["files"]:
        by_size.setdefault(e["size"], []).append((e, False))
        if "original" in e:
            by_size.setdefault(e["original"]["size"], []).append((e, True))
    found = {}

    def check(size, digest_of, make):
        for e, encrypted in by_size.get(size, ()):
            if key(e) in found:
                continue
            if digest_of() in (e["original"]["sha1"] if encrypted else e["sha1"]):
                f = make(e)
                f.encrypted = encrypted
                found[key(e)] = f
                return

    def look_at_package(data, path, member=None):
        """The files in a content package, if data is one."""
        if not stfspkg.is_package(data):
            return
        try:
            pkg = stfspkg.Package(data)
            for name, size in pkg.sizes().items():
                if size not in by_size:
                    continue
                if progress:
                    progress(name)
                digest = []

                def d(name=name):
                    if not digest:
                        digest.append(hashlib.sha1(pkg.read(name)).hexdigest())
                    return digest[0]
                check(size, d, lambda e, n=name: Found(e, path, member, n))
        except (stfspkg.PackageError, KeyError, IndexError, ValueError):
            pass                                    # (not a package after all, or a damaged one)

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
                    if might_be_package(info.filename, info.file_size):
                        look_at_package(z.read(info), path, info.filename)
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
        if might_be_package(path, size):
            try:
                with open(path, "rb") as f:
                    if stfspkg.is_package(f.read(4)):
                        f.seek(0)
                        look_at_package(f.read(), path)
            except OSError:
                pass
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
    recommended names)}. Blades is the one theme the importer builds."""
    missing_req, missing_rec = [], []
    for e in MANIFEST["files"]:
        if key(e) not in found:
            label = "%s %s" % (e["set"], e["name"])
            (missing_req if e["need"] == "required" else missing_rec).append(label)
    return {"blades": (not missing_req, missing_req, missing_rec)}
