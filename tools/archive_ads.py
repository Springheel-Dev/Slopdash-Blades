"""Downloads Xbox-era (2001-2009) advertising from the Internet Archive's own
collections - print ads, flyers, brochures, posters, wallpapers, promo art,
Marketplace themes, trial cards, magazine discs - into the same folder as
tools/wayback_images.py's xbox.com images, for the same picker.

    python tools/archive_ads.py <out dir>

Each item's images (JPEG / PNG / GIF, the originals, under 20 MB) go to
<out dir>/img/ as ads_<item>_<file>; <out dir>/manifest_ads.json lists them
(the picker merges it with manifest.json). Items whose titles are about
something else, or later than 2009, are left out. Run again to resume.
"""
import json
import os
import re
import sys
import time
import urllib.parse
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wayback_images import get, pixel_size  # noqa: E402

SEARCH = "https://archive.org/advancedsearch.php"
WANTED = re.compile(r"advert|\bad\b|\bads\b|flyer|brochure|poster|wallpaper|promo|theme|booklet|trial card|"
                    r"leaflet|panfleto|magazine|revista|kiosk|catalog|insert", re.I)
UNWANTED = re.compile(r"tom and jerry|tom-and-jerry|supertom|elden ring|dark souls|sekiro|"
                      r"playstation|ps2|ps 2|gamecube|game boy|cover, media|disc scans|media scans|manual", re.I)
MAX_BYTES = 20 * 1024 * 1024


def search():
    q = ('mediatype:image AND (xbox OR "x-box") AND year:[2001 TO 2009] AND '
         '(advertisement OR ad OR flyer OR brochure OR poster OR wallpaper OR promo OR theme OR booklet OR '
         'trial OR leaflet OR magazine OR kiosk OR insert)')
    params = [("q", q), ("fl[]", "identifier"), ("fl[]", "title"), ("fl[]", "year"), ("rows", "1000"),
              ("output", "json")]
    docs = json.loads(get(SEARCH + "?" + urllib.parse.urlencode(params)))["response"]["docs"]
    keep = []
    for d in docs:
        title = str(d.get("title", ""))
        if WANTED.search(title) and not UNWANTED.search(title):
            keep.append(d)
    return keep


def main(out):
    img = os.path.join(out, "img")
    os.makedirs(img, exist_ok=True)
    man_path = os.path.join(out, "manifest_ads.json")
    manifest = json.load(open(man_path, encoding="utf-8")) if os.path.exists(man_path) else {}
    items = search()
    print("%d items" % len(items), flush=True)
    for d in items:
        ident, year = d["identifier"], str(d.get("year") or "2005")[:4]
        try:
            meta = json.loads(get("https://archive.org/metadata/" + urllib.parse.quote(ident)))
        except Exception:
            print("  %s: no metadata" % ident, flush=True)
            continue
        for f in meta.get("files", []):
            name = f.get("name", "")
            if not re.search(r"\.(jpe?g|png|gif)$", name, re.I) or f.get("source") == "derivative":
                continue
            if int(f.get("size", 0) or 0) > MAX_BYTES:
                continue
            local = "ads_%s_%s" % (ident, re.sub(r"[^A-Za-z0-9._-]+", "_", name))[:180]
            if local in manifest:
                continue
            url = "https://archive.org/download/%s/%s" % (ident, urllib.parse.quote(name))
            try:
                b = get(url)
            except Exception:
                print("  %s: failed" % url, flush=True)
                continue
            open(os.path.join(img, local), "wb").write(b)
            w, h = pixel_size(b)
            manifest[local] = {"url": "https://archive.org/details/" + ident + " (" + name + ")",
                               "time": year + "0101000000", "type": "image/" + name.rsplit(".", 1)[-1].lower(),
                               "bytes": len(b), "width": w, "height": h, "title": d.get("title", "")}
            json.dump(manifest, open(man_path, "w", encoding="utf-8"))
            time.sleep(1.0)
        print("  %s (%s): done, %d images in all" % (ident, year, len(manifest)), flush=True)
    print("done: %d images" % len(manifest))


if __name__ == "__main__":
    main(sys.argv[1])
