"""Downloads the Xbox Live Marketplace's own art from Microsoft's image server
(download.xbox.com, still serving): each game's Marketplace banner (420 x 95,
the strip the Marketplace showed), into the same folder as
tools/wayback_images.py's images, for the same picker.

    python tools/marketplace_art.py <out dir> [banner|background|boxart ...]

The games are x360db's list (github.com/xenia-manager/x360db: title IDs and
names); a game's Marketplace folder is its offer
66acd000-77fe-1000-9115-d802<title id>, its art under 1033/ (English). Games
without that art are skipped. Files go to <out dir>/img/ as
mp_<title id>_<kind>.<ext>; <out dir>/manifest_mp.json lists them. Run again
to resume.
"""
import json
import os
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wayback_images import pixel_size  # noqa: E402
import urllib.request  # noqa: E402

GAMES = "https://raw.githubusercontent.com/xenia-manager/x360db/main/games.json"
ART = "http://download.xbox.com/content/images/66acd000-77fe-1000-9115-d802%s/1033/%s"
FILES = {"banner": "banner.png", "background": "background.jpg", "boxart": "boxartlg.jpg"}


def fetch(url):
    """The file, or None when the server hasn't it."""
    for i in range(3):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "SlopDash-tools/1.0"})
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code in (403, 404):
                return None
            time.sleep(5 * (i + 1))
        except Exception:
            time.sleep(5 * (i + 1))
    return None


def main(out, kinds):
    img = os.path.join(out, "img")
    os.makedirs(img, exist_ok=True)
    man_path = os.path.join(out, "manifest_mp.json")
    manifest = json.load(open(man_path, encoding="utf-8")) if os.path.exists(man_path) else {}
    tried_path = os.path.join(out, "mp_tried.txt")
    tried = set(open(tried_path).read().split()) if os.path.exists(tried_path) else set()
    games = json.loads(fetch(GAMES))
    todo = [(g, k) for g in games for k in kinds if "%s_%s" % (g["id"], k) not in tried]
    print("%d games, %d to try" % (len(games), len(todo)), flush=True)
    lock = threading.Lock()

    def worker():
        while True:
            with lock:
                if not todo:
                    return
                g, kind = todo.pop(0)
            tid = g["id"].upper()
            b = fetch(ART % (tid.lower(), FILES[kind]))
            with lock:
                tried.add("%s_%s" % (g["id"], kind))
                if b and b[:4] in (b"\x89PNG", b"\xff\xd8\xff\xe0", b"\xff\xd8\xff\xe1", b"\xff\xd8\xff\xdb") or \
                        (b and b[:2] == b"\xff\xd8"):
                    local = "mp_%s_%s.%s" % (tid, kind, FILES[kind].rsplit(".", 1)[1])
                    open(os.path.join(img, local), "wb").write(b)
                    w, h = pixel_size(b)
                    manifest[local] = {"url": ART % (tid.lower(), FILES[kind]),
                                       "time": (g.get("release_date") or "2006").replace("-", "")[:8].ljust(14, "0"),
                                       "type": "image/" + FILES[kind].rsplit(".", 1)[1], "bytes": len(b),
                                       "width": w, "height": h, "title": "%s (Marketplace %s)" % (g["title"], kind)}
                if len(tried) % 25 == 0:
                    json.dump(manifest, open(man_path, "w", encoding="utf-8"))
                    open(tried_path, "w").write("\n".join(sorted(tried)))
                    print("%d tried, %d images" % (len(tried), len(manifest)), flush=True)
            time.sleep(0.25)

    threads = [threading.Thread(target=worker) for _ in range(4)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    json.dump(manifest, open(man_path, "w", encoding="utf-8"))
    open(tried_path, "w").write("\n".join(sorted(tried)))
    print("done: %d images" % len(manifest))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:] or ["banner"])
