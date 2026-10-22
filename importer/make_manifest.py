"""Writes slopdash_importer/manifest.json: every file the SlopDash Importer
recognises, by SHA-1 and size, with what it's for. Made from a known-good set
(ImporterAssets/input, the layout its README describes). The manifest holds
hashes and descriptions only: nothing of the files themselves.

    python importer/make_manifest.py [ImporterAssets/input]
"""
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "ImporterAssets", "input")

# (set, folder in the known-good set, file, need, what it's for). need:
# "required" (its theme can't be built without it), "recommended" (some screens
# won't open without it), "optional" (only for its theme, which is optional).
FILES = [
    ("1888", "1888", "dash.xex", "required", "The dashboard: the blades, their screens and skin"),
    ("1888", "1888", "xam.xex", "required", "Gamer cards, notifications, shared pictures; the Guide's frame"),
    ("1888", "1888", "hud.xex", "required", "The Guide's screens"),
    ("1888", "1888", "huduiskin.xex", "required", "The Guide's skin"),
    ("1888", "1888", "signin.xex", "required", "Sign In"),
    ("1888", "1888", "createprofile.xex", "required", "Create Gamer Profile"),
    ("1888", "1888", "gamerprofile.xex", "required", "Gamer Profile and gamer pictures"),
    ("1888", "1888", "vk.xex", "required", "The on-screen keyboard"),
    ("1888", "1888", "deviceselector.xex", "required", "Choosing a storage device"),
    ("1888", "1888", "xenonclatin.xtt", "recommended", "The 2005 dashboard's font (else the console's own)"),
    ("1888", "1888", "minimediaplayer.xex", "recommended", "The music player's screens"),
    ("1888", "1888", "friends.xex", "recommended", "Friends"),
    ("1888", "1888", "voicemail.xex", "recommended", "Voice messages"),
    ("1888", "1888", "quickchat.xex", "recommended", "Quick chat"),
    ("1888", "1888", "feedback.xex", "recommended", "Player feedback"),
    ("1888", "1888", "marketplace.xex", "recommended", "Marketplace screens"),
    ("1888", "1888", "updater.xex", "recommended", "System update screens"),
    ("6717", "6717", "dash.xex", "required", "The Marketplace blade (2.0.6717's dashboard)"),
    ("OriginalXbox", "OriginalXbox", "xboxdash.xbe", "optional", "The Original Xbox dashboard"),
    ("OriginalXbox", "OriginalXbox", "Xbox.xtf", "optional", "Its heading font"),
    ("OriginalXbox", "OriginalXbox", "XBox Book.xtf", "optional", "Its body font"),
]

SETS = {
    "1888": "Xbox 360 dashboard 2.0.1888 (2005)",
    "6717": "Xbox 360 dashboard 2.0.6717 (2006)",
    "OriginalXbox": "Original Xbox dashboard (5960)",
}


def sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    files = []
    for s, folder, name, need, what in FILES:
        path = os.path.join(SRC, folder, name)
        files.append({"set": s, "name": name, "need": need, "for": what,
                      "size": os.path.getsize(path), "sha1": [sha1(path)]})
    # The Original Xbox dashboard's archives: every .xip it has.
    xips = os.path.join(SRC, "OriginalXbox", "xboxdashdata.185ead00")
    for name in sorted(os.listdir(xips)):
        if name.lower().endswith(".xip"):
            path = os.path.join(xips, name)
            files.append({"set": "OriginalXbox", "name": name, "need": "optional",
                          "for": "Original Xbox dashboard archive", "folder": "xboxdashdata.185ead00",
                          "size": os.path.getsize(path), "sha1": [sha1(path)]})
    out = os.path.join(HERE, "slopdash_importer", "manifest.json")
    json.dump({"sets": SETS, "files": files}, open(out, "w"), indent=1)
    print("%s: %d files" % (out, len(files)))


if __name__ == "__main__":
    main()
