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

## Building it (developers)

```
./importer/build.sh [release folder]
```

This needs Git Bash with MinGW g++ and Python 3. It builds:
- `build/upgrade_scenes.exe`: SlopDash's own `core/xur`, built with g++. No XDK.
- the manifest,
- `dist/SlopDash Importer.exe`, which holds SlopDash's tools (`tools/`) and the release it installs (`SlopDash.xex`, `SlopGuide.xex`; `ImporterAssets/release` by default).

For testing, `python -m slopdash_importer.cli <files> --out <folder>` does the same without the window.
