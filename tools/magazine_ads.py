"""Pulls the advert pages out of Xbox-era (2001-2009) magazine scans on the
Internet Archive (Xbox Nation, the Official Xbox Magazines...) into the same
folder as tools/wayback_images.py's images, for the same picker.

    python tools/magazine_ads.py <out dir>

Which pages are adverts comes from each issue's own OCR text (its hOCR search
text and page index): a page with little text (under 260 words: adverts,
covers, full-page art) or with an advert's marks (ESRB ratings, "www.", TM,
copyright lines) and under 450 words. Leaning towards too many: the picker
decides. Each page comes 1200 pixels wide (the Archive's page service) to
<out dir>/img/ as mag_<issue>_p<NNN>.jpg; <out dir>/manifest_mags.json lists
them. Run again to resume.
"""
import gzip
import json
import os
import re
import sys
import time
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wayback_images import get, pixel_size  # noqa: E402

SEARCH = "https://archive.org/advancedsearch.php"
TITLES = ('"official xbox magazine"', '"xbox magazine"', '"xbox nation"', '"xbox world"', '"xbox 360 magazine"',
          '"revista oficial xbox"', '"xbox gamer"', '"official xbox 360 magazine"')
AD = re.compile(r"esrb|rated by|rating pending|blood|violence|mature 17|\bteen\b|\beveryone\b|www\.|\.com\b|"
                r"available now|in stores|™|®|copyright|©|all rights reserved|trademark", re.I)


def issues():
    q = "mediatype:texts AND (%s) AND year:[2001 TO 2009]" % " OR ".join("title:(%s)" % t for t in TITLES)
    params = [("q", q), ("fl[]", "identifier"), ("fl[]", "title"), ("fl[]", "year"), ("rows", "1000"),
              ("sort[]", "year asc"), ("output", "json")]
    return json.loads(get(SEARCH + "?" + urllib.parse.urlencode(params)))["response"]["docs"]


def ad_pages(text, index):
    out = []
    for n, entry in enumerate(index):
        s = text[entry[0]:entry[1]]                   # (each: the page's text start and end, then more)
        words, marks = len(s.split()), len(AD.findall(s))
        if words == 0:
            continue                                    # (blank pages)
        if words < 260 or (marks >= 2 and words < 450):
            out.append(n)
    return out


def main(out):
    img = os.path.join(out, "img")
    os.makedirs(img, exist_ok=True)
    man_path = os.path.join(out, "manifest_mags.json")
    manifest = json.load(open(man_path, encoding="utf-8")) if os.path.exists(man_path) else {}
    done_path = os.path.join(out, "mags_done.txt")
    done = set(open(done_path).read().split()) if os.path.exists(done_path) else set()
    found = issues()
    print("%d issues" % len(found), flush=True)
    for d in found:
        ident, title, year = d["identifier"], str(d.get("title", "")), str(d.get("year") or "2004")[:4]
        if ident in done:
            continue
        try:
            meta = json.loads(get("https://archive.org/metadata/" + urllib.parse.quote(ident)))
            base = "https://%s%s/" % (meta["server"], meta["dir"])
            names = [f["name"] for f in meta.get("files", [])]
            st = [n for n in names if n.endswith("_hocr_searchtext.txt.gz")]
            pi = [n for n in names if n.endswith("_hocr_pageindex.json.gz")]
            if not st or not pi:
                print("  %s: no OCR text" % ident, flush=True)
                continue
            text = gzip.decompress(get(base + urllib.parse.quote(st[0]))).decode("utf-8", "replace")
            index = json.loads(gzip.decompress(get(base + urllib.parse.quote(pi[0]))))
        except Exception as e:
            print("  %s: %s" % (ident, e), flush=True)
            continue
        pages = ad_pages(text, index)
        got = 0
        for n in pages:
            local = "mag_%s_p%03d.jpg" % (re.sub(r"[^A-Za-z0-9._-]+", "_", ident)[:100], n)
            if local in manifest:
                continue
            try:
                b = get("https://archive.org/download/%s/page/n%d_w1200.jpg" % (urllib.parse.quote(ident), n))
            except Exception:
                continue
            if b[:2] != b"\xff\xd8":
                continue                                # (not a picture: an error page)
            open(os.path.join(img, local), "wb").write(b)
            w, h = pixel_size(b)
            manifest[local] = {"url": "https://archive.org/details/%s/page/n%d" % (ident, n),
                               "time": year + "0101000000", "type": "image/jpeg", "bytes": len(b),
                               "width": w, "height": h, "title": "%s, page %d" % (title, n + 1)}
            json.dump(manifest, open(man_path, "w", encoding="utf-8"))
            got += 1
            time.sleep(1.0)
        open(done_path, "a").write(ident + "\n")
        print("  %s (%s): %d of %d pages look like adverts, %d fetched" % (ident, year, len(pages), len(index), got),
              flush=True)
    print("done: %d pages" % len(manifest))


if __name__ == "__main__":
    main(sys.argv[1])
