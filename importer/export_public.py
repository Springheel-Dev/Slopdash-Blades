"""Copies the SlopDash Importer's complete source, and nothing else, into a
folder of its own: what a public repository of the importer would hold. The
files keep their places (importer/, tools/, src/, plugin/art/), so the build
(importer/build.sh) runs in the copy as it does here.

    python importer/export_public.py <empty or new folder>

It refuses to copy anything of the kinds of file the user brings or a build
makes (sources.FORBIDDEN_SUFFIXES), or any file whose SHA-1 is one the
manifest recognises (a Microsoft file), and writes SOURCES.sha1: every file
with its SHA-1, for checking a copy against another.
"""
import hashlib
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import sources  # noqa: E402

ROOT_README = """# SlopDash Importer (source)

The complete source of the SlopDash Importer: the importer (`importer/`), the
parts of SlopDash it's built from (`tools/`, `src/`, `plugin/art/`) and the
licence. No Microsoft files: you bring those, and the importer recognises them
by their SHA-1 (`importer/slopdash_importer/manifest.json`).

- What it does, and the files you need: `importer/README.md`
- What it reads, writes and never does (with where in the code), and how to build and test it: `importer/REVIEW.md`
- Every file here with its SHA-1: `SOURCES.sha1`

Made from the SlopDash repository by `importer/export_public.py`.
"""


def sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def recognised_hashes():
    m = json.load(open(os.path.join(HERE, "slopdash_importer", "manifest.json"), encoding="utf-8"))
    return {h for f in m["files"] for h in f["sha1"]}


def export(out):
    if os.path.exists(out) and os.listdir(out):
        raise SystemExit("%s isn't empty: give an empty or new folder" % out)
    files = sources.all_files(REPO)
    theirs = recognised_hashes()
    for rel in files:
        src = os.path.join(REPO, *rel.split("/"))
        if rel.lower().endswith(sources.FORBIDDEN_SUFFIXES):
            raise SystemExit("refused: %s is a kind of file the source never holds" % rel)
        if sha1(src) in theirs:
            raise SystemExit("refused: %s is a file the manifest recognises (not ours)" % rel)
    for rel in files:
        dst = os.path.join(out, *rel.split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(os.path.join(REPO, *rel.split("/")), dst)
    shutil.copyfile(os.path.join(HERE, ".gitignore"), os.path.join(out, "importer", ".gitignore"))
    with open(os.path.join(out, "README.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write(ROOT_README)
    listed = sorted(files + ["importer/.gitignore", "README.md"])
    with open(os.path.join(out, "SOURCES.sha1"), "w", encoding="utf-8", newline="\n") as f:
        for rel in listed:
            f.write("%s  %s\n" % (sha1(os.path.join(out, *rel.split("/"))), rel))
    return listed


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    n = export(sys.argv[1])
    print("%d files in %s (SOURCES.sha1 lists them)" % (len(n), sys.argv[1]))
