# The SlopDash Importer in the browser: plan

The aim is a web page that does the importer's build. The user drops in one folder, picks the themes they want, and the page builds a `SlopDash` folder from their files and saves it into a folder they choose. Getting that folder onto the console (a stick, a disc, the hard drive) is up to the user; the page doesn't touch sticks or `launch.ini`. Nothing is uploaded, and the site hosts none of Microsoft's files. The draft page is `web/index.html`: it already finds and checks files, but it doesn't build yet.

## What the user does

1. Open the page.
2. **Drop one folder** anywhere on the page. It can be:
   - wherever they keep their dashboard files,
   - their Original Xbox's `C:` copied over FTP,
   - or zips of either.

   There's no per-file step. The page walks every folder and zip, and only reads files whose size matches a manifest entry, so a whole drive stays quick. Each file found is sorted by SHA-1 into 1888, 6717 or Original Xbox. "Choose a folder" does the same for anyone who doesn't drag and drop.
3. The page shows what it found: Blades ready or not, Original Xbox theme in or out, and any recommended files missing. If something required is missing, it says which file and which dashboard version, and the user drops another folder (new files add to what was already found).
4. **Pick what to include.** Blades is always built, because SlopDash needs it. The Original Xbox theme is ticked when all of its files were found, and the user can untick it.
5. **Make SlopDash.** The page asks where to save, builds with a progress bar following the importer's steps, and writes a `SlopDash` folder there. It reads each file back and compares it. The user copies that folder wherever they like.

## How the build runs in the browser

The importer's build (`importer/slopdash_importer/pipeline.py`) uses only SlopDash's own code: no XDK and no Microsoft tools. It has two parts, and both can run in a browser:

| Importer today | In the browser |
|---|---|
| `upgrade_scenes.exe`: `core/xex` (AES and LZX), `core/xzp`, `core/xur` `Upgrade1888`; already built with g++ | **The same C++ compiled to WebAssembly** with Emscripten |
| `tools/xexres.py`: unpacking an .xex's resources, the only user of `cryptography` | **The WebAssembly core's `xex::Load`**: it's faster, and Python no longer needs `cryptography` |
| `tools/marketplace5.py`, `dashmain5.py`, `guide1888.py`, `xboxpak.py` and the modules they import (about 4,500 lines, all standard-library Python) | **Run unchanged in Pyodide** (Python in WebAssembly), in a Web Worker |
| The data files those tools read: `xui_schema*.txt`, `*_classes.json`, `gp17559_parts.json`, `plugin/art`, `src/theme/xbox/*.slopdash.xap` | Bundled with the page, and put into Pyodide's in-memory file system at the same paths |
| The release: `SlopDash.xex`, `SlopGuide.xex` | Downloaded from the site |
| `usb.copy_tree` (to a stick) | Saving to a folder the user picks (File System Access API): write, read back, compare SHA-1. No stick checks and no `launch.ini` advice |

The tools stay one source shared by the desktop importer and the page, so their outputs can't drift apart. The other ways I considered:
- **Porting the tools to JavaScript:** two copies of 4,500 lines to keep in step. No.
- **Porting the tools to C++:** this would leave one small download with no Pyodide. It's a good long-term option, but it's a rewrite, so it comes after the page works.

The cost is the first visit's download: Pyodide plus the core and tools come to roughly 10 MB or more (phase 2 will measure it). It's cached after that. The build holds everything in memory: about 20 MB of input, decrypted images several times that, and 94 MB of output. That's fine on a computer; phones aren't a target.

## Steps

### 1. The core as WebAssembly
- `importer/native/web_api.cpp`: a small C interface over `core/xex`, `core/xzp` and `core/xur`, with two calls:
  - `resources(xex)`: an .xex's packages by name, for what `xexres.xex_image` does now;
  - `upgrade(xex)`: each upgraded scene by `<package>#<file>`, for what `upgrade_scenes.exe` does now.
- Built with `emcc` in `importer/build.sh` as `web/core.wasm` and `web/core.js`.
- **Done when:** a Node script gives byte-identical scenes to `upgrade_scenes.exe` for the importer's test set (`ImporterAssets`).
- **Done (2026-11-02):**
  - The scene upgrade moved into `importer/native/scenes.cpp`, shared by `upgrade_scenes.exe` (output unchanged) and `web_api.cpp`.
  - `build.sh` builds `web/core.wasm` (98 KB) with emcc, or else in Docker (`emscripten/emsdk:3.1.74`).
  - `importer/web/core_check.mjs` matches `core_reference.py` on all 17 test modules (resources, scenes and the 45 expected failures in 6717's `dash.xex`) in under a second.
  - It also loads in the browser through `web/core-api.js`.

### 2. The pipeline on bytes
- Separate `pipeline.Build` from the disk. The steps take a small file store (read, write, list), and the subprocess and `xexres` calls go through a hook, so the desktop importer keeps working as it is.
- `web/worker.js` loads Pyodide and the core, copies the bundled tools and data into Pyodide's file system, and runs `Build` with the WebAssembly hooks. It sends each step and log line back to the page.
- **Done when:** a Node run of the worker on `ImporterAssets/input` gives a listing (`stage.json`) identical to the Python CLI's: every file, size and SHA-1.

### 3. The page
- **One drop:**
  - Walk folders, zips (JSZip) and zips inside zips. Optionally add `.7z` later: `core/sevenzip` and `third_party/lzma` can go into the same WebAssembly build.
  - Skip `System Volume Information` and `$RECYCLE.BIN`.
  - Show progress ("looked at 3,214 files, read 41").
- **Theme choice:** Blades always; the Original Xbox theme when its files are found and ticked. The worker skips `xboxpak` when it's unticked.
- **The build:**
  - Run it in the worker and show its steps as progress.
  - Ask for a folder (`showDirectoryPicker`) and write a `SlopDash` folder into it, the same tree as the importer's `Apps\SlopDash`. Nothing else in the chosen folder is touched.
  - Read each file back and compare SHA-1s, as `copy_tree` does.
  - Write `stage.json` beside the files, so a later update knows what's there.
- **Browsers without the File System Access API** (Firefox, Safari): build the same files into a store-only `SlopDash.zip` download instead.
- **Update:** the page keeps the dropped folder's handle in IndexedDB, with the user's permission. An update then rebuilds from the same folder after one permission prompt, without dropping anything again. Without the handle, the user drops the folder again.

### 4. Publishing
- `importer/build.sh` also produces `web/dist`:
  - the page,
  - the manifest (generated, which ends the hand-copied `web/manifest.json`),
  - the core, the tools and their data,
  - the release.
- Host it on a static host, as SlopDash Link is on GitHub Pages. A service worker caches the large downloads.

## Before going live
A legal review comes before anything is public (the user's). Items for it: the retail XEX key in `core/xex.cpp` and `tools/xexres.py`, the Microsoft-derived `tools/gp17559_parts.json` and `*_classes.json`, and the committed assets still in the repo (see `.gitignore`). The page has no "send us a file" button.

## Open questions
- Where the page is hosted, and under what name.
- Whether the 10 MB-plus first download is acceptable, or whether porting the tools to C++ should come first.
- How users get the 1888 and 6717 files off their own hardware: the TODO in `BRING_YOUR_OWN.md`. The one-drop design works best if that answer is "copy this folder", so the page can take that folder as it is.
