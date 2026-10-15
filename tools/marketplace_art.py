"""Downloads the Xbox Live Marketplace's own art for the Xbox 360 games of the
Blades dashboard's years (first released November 2005 - December 2008): each
game's Marketplace background (1280 x 720 promotional key art; promotional
art only, no screenshots: the user's choice), from Microsoft's image server
(download.xbox.com, still serving),
for the Marketplace blade's slideshow (chosen with tools/pick_images.py).

    python tools/marketplace_art.py <out dir>

Which games: Wikipedia's lists of Xbox 360 games (each game's earliest
release date) matched by name to x360db's (github.com/xenia-manager/x360db:
title IDs, names, each game's Marketplace art); the Marketplace's name may be
shorter than Wikipedia's ("Oblivion"), never longer (a sequel). The list is
kept as <out dir>/era_titles.json. Files go to <out dir>/img/ as
mp_<title id>_background.jpg; <out dir>/manifest_mp.json lists
them. Run again to resume.
"""
import io
import json
import os
import re
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

from PIL import Image, ImageChops

UA = "SlopDash-tools/1.0"
X360DB = "https://raw.githubusercontent.com/xenia-manager/x360db/main/"
WIKI = "https://en.wikipedia.org/w/api.php"
LISTS = ("List of Xbox 360 games (A–L)", "List of Xbox 360 games (M–Z)")
FIRST, LAST = (2005, 11), (2008, 12)
MON = {m: i for i, m in enumerate("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split(), 1)}
ALIAS = {"pgr": "project gotham racing", "cod": "call of duty", "gta": "grand theft auto", "nfs": "need for speed"}


def fetch(url, tries=3):
    """The file, or None when the server hasn't it."""
    for i in range(tries):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code in (403, 404):
                return None
            time.sleep(5 * (i + 1))
        except Exception:
            time.sleep(5 * (i + 1))
    return None


def words(name):
    s = re.sub(r"\(.*?\)|[^a-z0-9]+", " ", name.lower().replace("&", "and"))
    out = []
    for w in s.split():
        out += ALIAS.get(w, w).split()
    return out


def era_titles():
    """{title id: {title, date}} for the games first released in the years wanted."""
    era = []
    for page in LISTS:
        q = urllib.parse.urlencode({"action": "parse", "page": page, "prop": "wikitext", "format": "json"})
        text = json.loads(fetch(WIKI + "?" + q))["parse"]["wikitext"]["*"]
        for row in text.split("\n|-"):
            m = re.search(r"''\[\[([^\]|]+)(?:\|([^\]]+))?\]\]''", row)
            dates = [(int(y), MON.get(mo[:3], 1)) for y, mo in re.findall(r"\{\{dts\|(\d{4})\|([A-Za-z]+)", row)]
            if m and dates and FIRST <= min(dates) <= LAST:
                era.append((words(m.group(2) or m.group(1)), m.group(2) or m.group(1), "%d-%02d" % min(dates)))
    out = {}
    for g in json.loads(fetch(X360DB + "games.json")):
        w = words(g["title"])
        if len(" ".join(w)) < 4:
            continue
        best = None
        for ew, title, date in era:
            if w == ew:
                best = (0, title, date)
                break
            if len(w) < len(ew) and ew[-len(w):] == w and len(" ".join(w)) >= 6:
                if best is None or len(ew) - len(w) < best[0]:
                    best = (len(ew) - len(w), title, date)
        if best:
            out[g["id"]] = {"title": best[1], "date": best[2]}
    return out


def trim(data):
    """A screenshot without the Marketplace's frame around it (JPEG bytes)."""
    im = Image.open(io.BytesIO(data)).convert("RGB")
    bg = Image.new("RGB", im.size, im.getpixel((2, 2)))
    diff = ImageChops.difference(im, bg).convert("L").point(lambda v: 255 if v > 24 else 0)
    box = diff.getbbox()
    if box and (box[2] - box[0]) * (box[3] - box[1]) < im.size[0] * im.size[1] * 0.97:
        im = im.crop(box)
    out = io.BytesIO()
    im.save(out, "JPEG", quality=92)
    return out.getvalue(), im.size


def main(out):
    img = os.path.join(out, "img")
    os.makedirs(img, exist_ok=True)
    era_path = os.path.join(out, "era_titles.json")
    if os.path.exists(era_path):
        era = json.load(open(era_path, encoding="utf-8"))
    else:
        era = era_titles()
        json.dump(era, open(era_path, "w", encoding="utf-8"), indent=0)
    print("%d games of %d-%02d to %d-%02d" % ((len(era),) + FIRST + LAST), flush=True)
    man_path = os.path.join(out, "manifest_mp.json")
    manifest = json.load(open(man_path, encoding="utf-8")) if os.path.exists(man_path) else {}
    done_path = os.path.join(out, "mp_done.txt")
    done = set(open(done_path).read().split()) if os.path.exists(done_path) else set()
    todo = sorted(t for t in era if t not in done)
    lock = threading.Lock()

    def worker():
        while True:
            with lock:
                if not todo:
                    return
                tid = todo.pop(0)
            info = fetch(X360DB + "titles/%s/info.json" % tid)
            art = json.loads(info).get("artwork", {}) if info else {}
            wanted = [("background", art.get("background"))]
            name, date = era[tid]["title"], era[tid]["date"]
            for kind, url in wanted:
                if not url:
                    continue
                local = "mp_%s_%s.jpg" % (tid, kind)
                if local in manifest:
                    continue
                b = fetch(url)
                if not b or b[:2] != b"\xff\xd8":
                    continue
                try:
                    if kind == "background":
                        w, h = Image.open(io.BytesIO(b)).size
                    else:
                        b, (w, h) = trim(b)
                except Exception:
                    continue
                open(os.path.join(img, local), "wb").write(b)
                with lock:
                    manifest[local] = {"url": url, "time": date.replace("-", "") + "01000000", "type": "image/jpeg",
                                       "bytes": len(b), "width": w, "height": h,
                                       "title": "%s (%s) - Marketplace %s" % (name, date[:4],
                                                                              "background" if kind == "background"
                                                                              else "screenshot")}
            with lock:
                done.add(tid)
                json.dump(manifest, open(man_path, "w", encoding="utf-8"))
                open(done_path, "w").write("\n".join(sorted(done)))
                print("%d / %d games, %d pictures" % (len(done), len(era), len(manifest)), flush=True)

    threads = [threading.Thread(target=worker) for _ in range(4)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    print("done: %d pictures" % len(manifest))


if __name__ == "__main__":
    main(sys.argv[1])
