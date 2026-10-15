"""A local page for choosing images (the Marketplace slideshow's, from
tools/wayback_images.py): every image in a grid, grouped by how it fits the
box and filtered by year,
click to include or leave out (the choice is kept in <dir>/selection.json);
Delete moves an image to <dir>/removed/deleted.

    python tools/pick_images.py <dir> [port]

<dir> holds manifest.json (wayback_images.py fetch), manifest_ads.json
(archive_ads.py) and img/. Open
http://localhost:<port>/ (default 8765).
"""
import http.server
import json
import os
import sys
import urllib.parse

ROOT = os.path.abspath(sys.argv[1])
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8765
SEL = os.path.join(ROOT, "selection.json")

PAGE = r"""<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Marketplace Pictures</title>
<style>
:root { --bg: #f4f4f2; --fg: #1d1d1b; --card: #fff; --line: #d6d6d0; --on: #2f8f2f; --off: #b03a2e; --dim: #6b6b66; }
@media (prefers-color-scheme: dark) { :root { --bg: #161615; --fg: #ececea; --card: #222220; --line: #3a3a37; --dim: #9a9a94; } }
body { margin: 0; background: var(--bg); color: var(--fg); font: 14px/1.4 system-ui, sans-serif; }
header { position: sticky; top: 0; z-index: 2; background: var(--bg); border-bottom: 1px solid var(--line);
         padding: 10px 16px; display: flex; flex-wrap: wrap; gap: 10px 16px; align-items: center; }
header h1 { font-size: 16px; margin: 0 8px 0 0; }
label { display: inline-flex; gap: 6px; align-items: center; color: var(--dim); }
select, input { font: inherit; background: var(--card); color: var(--fg); border: 1px solid var(--line); border-radius: 4px; padding: 3px 6px; }
#count { margin-left: auto; color: var(--dim); }
button { font: inherit; padding: 4px 10px; border-radius: 4px; border: 1px solid var(--line); background: var(--card); color: var(--fg); cursor: pointer; }
#grid { display: flex; flex-direction: column; gap: 8px; padding: 12px 16px 40px; max-width: 900px; }
.c { background: var(--card); border: 2px solid var(--line); border-radius: 6px; overflow: hidden; cursor: pointer;
     display: flex; align-items: center; gap: 12px; }
.c.in { border-color: var(--on); }
.c.out { opacity: .45; }
.c .im { width: 320px; flex: none; height: 180px; display: flex; align-items: center; justify-content: center;
         background: repeating-conic-gradient(#8882 0% 25%, transparent 0% 50%) 50% / 16px 16px; }
.c img { max-width: 100%; max-height: 180px; }
.c .m { padding: 8px 10px; font-size: 13px; color: var(--dim); overflow-wrap: anywhere; min-width: 0; }
/* The Marketplace's picture box: 345 x 219 on the dashboard's canvas; shown at that shape, the
   picture cropped to fill it as the slideshow will */
.boxed .c .im { width: 345px; height: 219px; background: #000; }
.boxed .c img { width: 345px; height: 219px; max-width: none; max-height: none; object-fit: cover; }
.c.fresh { animation: fresh 2s ease-out; }
@keyframes fresh { from { box-shadow: 0 0 0 3px #e0a020; } to { box-shadow: none; } }
@media (max-width: 600px) { .c { flex-direction: column; align-items: stretch; } .c .im { width: auto; } }
.c .m b { color: var(--fg); font-weight: 600; }
.c .m { flex: 1; }
.c .del { margin: 0 12px 0 auto; flex: none; color: var(--off); border-color: var(--off); }
</style></head><body>
<header>
  <h1>Marketplace Pictures</h1>
  <label>Year <select id="year"><option value="">All</option></select></label>
  <label>Group <select id="shape"><option value="fit">Fits the box</option><option value="small">Small (needs enlarging)</option>
    <option value="banner">Banners and strips</option><option value="odd">Tall or square</option><option value="all">All</option></select></label>
  <label>Show <select id="show"><option value="all">All</option><option value="in">Included</option>
    <option value="out">Left out</option><option value="new">Not decided</option></select></label>
  <button id="allin">Include all shown</button><button id="allout">Leave out all shown</button>
  <span id="count"></span>
</header>
<div id="grid"></div>
<script>
let items = [], sel = {};
const GROUPS = { fit: 'fits the box', small: 'small', banner: 'banner', odd: 'tall or square' };
const ORDER = { fit: 0, small: 1, banner: 2, odd: 3 };
// Best fit first, the newest first within each group.
function sortItems() {
  items.sort((a, b) => (ORDER[a.group] - ORDER[b.group]) || (b.time < a.time ? -1 : b.time > a.time ? 1 : 0));
}
const grid = document.getElementById('grid');
function save() { fetch('/selection', { method: 'POST', body: JSON.stringify(sel) }); }
function shown() {
  const y = document.getElementById('year').value, s = document.getElementById('show').value,
        g = document.getElementById('shape').value;
  return items.filter(it => (!y || it.time.slice(0, 4) === y) && (g === 'all' || it.group === g) &&
    (s === 'all' || (s === 'new' ? !(it.name in sel) : sel[it.name] === (s === 'in'))));
}
function card(it, fresh) {
  const d = document.createElement('div');
  d.className = 'c' + (it.name in sel ? (sel[it.name] ? ' in' : ' out') : '') + (fresh ? ' fresh' : '');
  d.innerHTML = '<div class="im"><img loading="lazy" src="img/' + encodeURIComponent(it.name) + '"></div>' +
    '<div class="m"><b>' + it.width + '×' + it.height + '</b> · ' + it.time.slice(0, 4) + ' · ' + GROUPS[it.group] + '<br>' +
    (it.title ? '<b>' + it.title.replace(/</g, '&lt;') + '</b><br>' : '') +
    it.url.replace(/^https?:\/\/www\.xbox\.com(:80)?/, '') + '</div>' +
    '<button class="del" title="Moves it to removed/deleted">Delete</button>';
  d.title = it.url;
  d.querySelector('.del').onclick = e => {
    e.stopPropagation();
    fetch('/delete', { method: 'POST', body: JSON.stringify({ name: it.name }) }).then(r => r.json()).then(r => {
      if (!r.ok) return;
      items = items.filter(i => i.name !== it.name);
      delete sel[it.name];
      save();
      d.remove();
      count();
    });
  };
  d.onclick = () => { sel[it.name] = !sel[it.name]; d.className = 'c' + (sel[it.name] ? ' in' : ' out'); save(); count(); };
  return d;
}
function count() {
  document.getElementById('count').textContent = shown().length + ' shown · ' +
    Object.values(sel).filter(v => v).length + ' included · ' + items.length + ' downloaded';
}
function render() {
  document.body.classList.toggle('boxed', document.getElementById('shape').value !== 'banner');
  const list = shown();
  grid.innerHTML = '';
  for (const it of list) grid.appendChild(card(it, false));
  count();
}
function setAll(v) { for (const it of shown()) sel[it.name] = v; save(); render(); }
document.getElementById('allin').onclick = () => setAll(true);
document.getElementById('allout').onclick = () => setAll(false);
for (const id of ['year', 'shape', 'show']) document.getElementById(id).onchange = render;
Promise.all([fetch('/manifest').then(r => r.json()), fetch('/selection').then(r => r.json())]).then(([m, s]) => {
  // (the manifest lists them as they arrived: the newest first here)
  items = Object.entries(m).map(([name, v]) => Object.assign({ name }, v));
  sortItems();
  sel = s;
  const years = [...new Set(items.map(i => i.time.slice(0, 4)))].sort();
  for (const y of years) document.getElementById('year').insertAdjacentHTML('beforeend', '<option>' + y + '</option>');
  render();
  setInterval(poll, 15000);
});
// New arrivals every 15 s: added at the top, nothing else moves.
function poll() {
  fetch('/manifest').then(r => r.json()).then(m => {
    const known = new Set(items.map(i => i.name));
    const fresh = Object.entries(m).filter(([name]) => !known.has(name)).map(([name, v]) => Object.assign({ name }, v));
    if (!fresh.length) return;
    const years = new Set(items.map(i => i.time.slice(0, 4)));
    for (const it of fresh) {
      const y = it.time.slice(0, 4);
      if (!years.has(y)) { years.add(y); document.getElementById('year').insertAdjacentHTML('beforeend', '<option>' + y + '</option>'); }
    }
    items = fresh.reverse().concat(items);
    const keep = new Set(shown().map(i => i.name));
    for (const it of fresh.slice().reverse()) if (keep.has(it.name)) grid.prepend(card(it, true));
    count();
  });
}
</script></body></html>
"""


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k):
        super().__init__(*a, directory=ROOT, **k)

    def log_message(self, *a):
        pass

    def send_json(self, obj):
        b = json.dumps(obj).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path
        if path == "/":
            b = PAGE.encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(b)))
            self.end_headers()
            self.wfile.write(b)
        elif path == "/manifest":
            # xbox.com's (wayback_images.py), the Archive's ads (archive_ads.py), magazine
            # adverts (magazine_ads.py), the Marketplace's own art (marketplace_art.py)
            out = {}
            for name in ("manifest.json", "manifest_ads.json", "manifest_mags.json", "manifest_mp.json"):
                m = os.path.join(ROOT, name)
                if os.path.exists(m):
                    try:
                        out.update(json.load(open(m, encoding="utf-8")))
                    except ValueError:      # (being written just now)
                        pass
            # Only what's still in img/ (duplicates and non-English ones were moved to
            # removed/), each with its group for the 345 x 219 picture box (about 1.58
            # wide per tall): fit (roughly that shape and 250+ wide), small (that shape
            # but under 250: enlarged, soft), banner (more than 2.2 wide per tall),
            # odd (taller than 1.3 wide per tall).
            have = set(os.listdir(os.path.join(ROOT, "img")))
            for name in list(out):
                v = out[name]
                if name not in have or not v.get("width") or not v.get("height"):
                    del out[name]
                    continue
                a = v["width"] / v["height"]
                v["group"] = ("banner" if a > 2.2 else "odd" if a < 1.3 else
                              "fit" if v["width"] >= 250 else "small")
            self.send_json(out)
        elif path == "/selection":
            self.send_json(json.load(open(SEL, encoding="utf-8")) if os.path.exists(SEL) else {})
        elif path.startswith("/img/"):
            super().do_GET()
        else:
            self.send_error(404)

    def do_POST(self):
        if urllib.parse.urlparse(self.path).path == "/delete":
            # Delete: the file goes to removed/deleted (put it back in img/ to undo).
            n = int(self.headers.get("Content-Length", 0))
            name = os.path.basename(json.loads(self.rfile.read(n) or b"{}").get("name", ""))
            src = os.path.join(ROOT, "img", name)
            if not name or not os.path.isfile(src):
                return self.send_json({"ok": False})
            os.makedirs(os.path.join(ROOT, "removed", "deleted"), exist_ok=True)
            os.replace(src, os.path.join(ROOT, "removed", "deleted", name))
            return self.send_json({"ok": True})
        if urllib.parse.urlparse(self.path).path != "/selection":
            return self.send_error(404)
        n = int(self.headers.get("Content-Length", 0))
        sel = json.loads(self.rfile.read(n) or b"{}")
        json.dump({k: bool(v) for k, v in sel.items()}, open(SEL, "w", encoding="utf-8"), indent=0)
        self.send_json({"ok": True})


if __name__ == "__main__":
    print("http://localhost:%d/" % PORT, flush=True)
    http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
