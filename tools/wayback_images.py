"""Downloads the images the Wayback Machine holds for a site, for choosing from
(the Marketplace blade's picture slideshow: xbox.com, 2002 on).

    python tools/wayback_images.py list <host prefix> <from year> <to year> <out dir>
    python tools/wayback_images.py fetch <out dir>

list: asks the Wayback Machine's index (CDX) for every image under the prefix
(e.g. www.xbox.com/) captured in those years, one row per distinct image
(collapsed by content digest), into <out dir>/cdx.txt.
fetch: downloads each one as it was captured (the "id_" form: the original
bytes, no Wayback banner), two at a time and the largest first, to
<out dir>/img/, skipping those already there (the Wayback Machine refuses
connections for a while when asked too fast: four at a time tripped it); <out dir>/manifest.json lists each file with its address,
capture time, type, size and pixel size. Run again to resume.
"""
import json
import os
import re
import struct
import sys
import threading
import time
import urllib.parse
import urllib.request

CDX = "https://web.archive.org/cdx/search/cdx"
UA = "SlopDash-tools/1.0 (image list for a personal project)"


def get(url, tries=4):
    for i in range(tries):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read()
        except Exception as e:                  # (throttled or dropped: wait and again)
            if i == tries - 1:
                raise
            time.sleep(60 * (i + 1))


def list_images(prefix, y0, y1, out):
    q = urllib.parse.urlencode([("url", prefix), ("matchType", "prefix"), ("from", y0), ("to", y1),
                                ("filter", "mimetype:image/.*"), ("filter", "statuscode:200"),
                                ("collapse", "digest"), ("fl", "timestamp,original,mimetype,length,digest")])
    data = get(CDX + "?" + q).decode("utf-8", "replace")
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "cdx.txt"), "w", encoding="utf-8").write(data)
    print("%d images listed" % len(data.splitlines()))


def pixel_size(b):
    """(width, height) of a JPEG, GIF or PNG, or (0, 0)."""
    try:
        if b[:8] == b"\x89PNG\r\n\x1a\n":
            return struct.unpack(">II", b[16:24])
        if b[:4] in (b"GIF8",):
            return struct.unpack("<HH", b[6:10])
        if b[:2] == b"\xff\xd8":
            i = 2
            while i + 9 < len(b):
                if b[i] != 0xFF:
                    i += 1
                    continue
                m = b[i + 1]
                n = struct.unpack(">H", b[i + 2:i + 4])[0]
                if m in (0xC0, 0xC1, 0xC2, 0xC3):
                    h, w = struct.unpack(">HH", b[i + 5:i + 9])
                    return w, h
                i += 2 + n
    except struct.error:
        pass
    return 0, 0


def file_name(ts, url):
    path = urllib.parse.urlparse(url).path
    base = re.sub(r"[^A-Za-z0-9._-]+", "_", path.strip("/"))[-120:]
    return "%s_%s" % (ts, base or "image")


def fetch(out):
    rows = [l.split() for l in open(os.path.join(out, "cdx.txt"), encoding="utf-8") if l.strip()]
    img = os.path.join(out, "img")
    os.makedirs(img, exist_ok=True)
    man_path = os.path.join(out, "manifest.json")
    manifest = json.load(open(man_path, encoding="utf-8")) if os.path.exists(man_path) else {}
    lock = threading.Lock()
    for r in rows:                              # (fetched before the manifest was saved)
        name = file_name(r[0], r[1]) if len(r) >= 5 else None
        if name and name not in manifest and os.path.exists(os.path.join(img, name)):
            b = open(os.path.join(img, name), "rb").read()
            w, h = pixel_size(b)
            manifest[name] = {"url": r[1], "time": r[0], "type": r[2], "bytes": len(b), "width": w, "height": h}
    todo = [r for r in rows if len(r) >= 5 and file_name(r[0], r[1]) not in manifest]
    todo.sort(key=lambda r: -int(r[3]) if r[3].isdigit() else 0)
    print("%d to fetch, %d already" % (len(todo), len(manifest)))
    failed = []

    def worker():
        while True:
            with lock:
                if not todo:
                    return
                ts, url, mime, length, digest = todo.pop(0)[:5]
            name = file_name(ts, url)
            try:
                b = get("https://web.archive.org/web/%sid_/%s" % (ts, url))
            except Exception as e:
                with lock:
                    failed.append(url)
                continue
            open(os.path.join(img, name), "wb").write(b)
            w, h = pixel_size(b)
            with lock:
                manifest[name] = {"url": url, "time": ts, "type": mime, "bytes": len(b), "width": w, "height": h}
                if len(manifest) % 10 == 0:
                    json.dump(manifest, open(man_path, "w", encoding="utf-8"))
                    print("%d fetched" % len(manifest), flush=True)
            time.sleep(2.0)

    threads = [threading.Thread(target=worker) for _ in range(2)]      # (two: four tripped the block)
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    json.dump(manifest, open(man_path, "w", encoding="utf-8"))
    print("done: %d fetched, %d failed" % (len(manifest), len(failed)))
    if failed:
        open(os.path.join(out, "failed.txt"), "w", encoding="utf-8").write("\n".join(failed))


if __name__ == "__main__":
    if sys.argv[1] == "list":
        list_images(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5])
    else:
        fetch(sys.argv[2])
