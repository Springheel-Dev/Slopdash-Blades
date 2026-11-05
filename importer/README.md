# SlopDash Importer

One portable Windows program (`SlopDash Importer.exe`, no installer) that puts SlopDash on your console's USB stick, built from **your own** Xbox dashboard files. SlopDash can't include Microsoft's files, so you bring them and the importer does the rest on your PC. It doesn't need the console, and nothing is downloaded or sent anywhere.

## What you bring

| | Files | |
|---|---|---|
| Xbox 360 dashboard 2.0.1888 | `dash`, `xam`, `hud`, `huduiskin`, `signin`, `createprofile`, `gamerprofile`, `vk`, `deviceselector` (.xex) | required |
| | `xenonclatin.xtt`, `minimediaplayer`, `friends`, `voicemail`, `quickchat`, `feedback`, `marketplace`, `updater` (.xex) | recommended: some screens won't open without them |
| Xbox 360 dashboard 2.0.6717 | `dash.xex` | required (the Marketplace blade) |
| Original Xbox dashboard | `xboxdash.xbe`, `Xbox.xtf`, `XBox Book.xtf`, `xboxdashdata.185ead00\*.xip` | optional: the Original Xbox theme |

Files are recognised by their contents (SHA-1, `slopdash_importer/manifest.json`), not their names. They can sit in any folders or zips. Use files from hardware you own.

## The steps

1. **Your files:** add folders or zips; the checklist shows what was found.
2. **Your USB stick:** a FAT32 removable drive.
3. **Build:** the importer
   - upgrades the 2005 scenes,
   - builds the five-blade tab strip, the Marketplace blade and the 1888 Guide,
   - packs the Original Xbox theme,
   - copies everything to `\Apps\SlopDash` and checks each file.
4. **launch.ini:** it shows what to change in DashLaunch's `launch.ini`. It never edits that file itself.

## Checking it

The importer is open source (GPL v3, `LICENSE`), so you don't have to take any of the above on trust. [`REVIEW.md`](REVIEW.md) lists what it reads and writes, and what it never does, with where in the code. It also says what it's built from: one list, `sources.py`. The tests check those claims:

```
python -m unittest discover -s importer/tests -v
```

`python importer/export_public.py <empty folder>` copies the importer's complete source, and nothing else, into a folder of its own: the importer, the SlopDash tools and C++ it's built from, and the licence, with `SOURCES.sha1` listing every file. It refuses Microsoft files.

## Building it (developers)

```
./importer/build.sh [release folder]
```

This needs Git Bash with MinGW g++ and Python 3, and for the web core, emcc or Docker. It builds:
- `build/upgrade_scenes.exe`: SlopDash's own `core/xur`, built with g++. No XDK.
- `web/core.wasm` and `web/core.js`: the same C++ (`native/web_api.cpp`) as WebAssembly for the web page, with emcc, or else in Docker's `emscripten/emsdk` image. `web/core-api.js` wraps it.
- the manifest,
- `dist/SlopDash Importer.exe`, which holds SlopDash's tools (`tools/`) and the release it installs (`SlopDash.xex`, `SlopGuide.xex`; `ImporterAssets/release` by default).

For testing, `python -m slopdash_importer.cli <files> --out <folder>` does the same without the window.

To check the web core against the importer on the test set (`ImporterAssets/input`):

```
python importer/web/core_reference.py
MSYS_NO_PATHCONV=1 docker run --rm -v "$(pwd -W):/src" -w /src emscripten/emsdk:3.1.74 node importer/web/core_check.mjs
```

The first writes `build/core_reference.json` (each module's resources and upgraded scenes as SHA-1s, from `xexres.py` and `upgrade_scenes.exe`); the second runs `web/core.wasm` on the same files and compares. With Node installed, run `node importer/web/core_check.mjs` directly.
