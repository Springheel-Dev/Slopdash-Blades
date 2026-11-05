# SlopDash Importer

In order to comply with the grey area of copyright laws, SlopDash can't distribute Microsoft assets. You'll have to bring your own, but I've tried to make it as easy as possible with the importer tool.

## What this does

`SlopDash Importer.exe` takes the files you provide and builds the dashboard.

- One Windows exe, nothing to install
- Builds on your PC, copies to `\Apps\SlopDash` on your USB stick
- Shows the `launch.ini` lines to add; never edits it
- No console needed, nothing downloaded or uploaded

## Prerequisites

**Dashboard 2.0.1888** (17 files):
- `dash.xex`
- `xam.xex`
- `hud.xex`
- `huduiskin.xex`
- `signin.xex`
- `createprofile.xex`
- `gamerprofile.xex`
- `vk.xex`
- `deviceselector.xex`
- `xenonclatin.xtt`
- `minimediaplayer.xex`
- `friends.xex`
- `voicemail.xex`
- `quickchat.xex`
- `feedback.xex`
- `marketplace.xex`
- `updater.xex`

**Dashboard 2.0.6717** (1 file):
- `dash.xex`

**A FAT32 USB stick**: the one your console starts from.

## How to get them

- ~~Find them online~~
- **2.0.1888:** dump the flash (NAND) of a console on 2.0.1888 and unpack its file system. All 17 files are in that folder: point the importer at it.
- **2.0.6717:** take the 2.0.6717 system update file `$SystemUpdate\su20076000_00000000` as it is. No unpacking needed: the importer reads `dash.xex` out of it.

Names, folders and zips don't matter: files are recognised by their contents.

## What to do

1. **Decrypt the dashboard file with XexTool.** xorloser's XexTool writes an unencrypted, uncompressed copy of a `.xex`:
   ```
   xextool -e u -c u -o dash_decrypted.xex dash.xex
   ```
   - `-e u`: unencrypted
   - `-c u`: uncompressed
   - `-o`: write a new file. Without it, XexTool changes `dash.xex` itself.

   The 6717 `dash.xex` is encrypted and compressed; the 1888 one is compressed only. XexTool can't open the update file, so for 6717 unpack `$flash_dash.xex` from it first.

   Check the result with `xextool dash_decrypted.xex`: it should show `Not-Encrypted`, `Uncompressed` and `Version: v2.0.1888.0` (or `v2.0.6717.0`).

   Keep the original `dash.xex`: the importer recognises the original files, not decrypted copies.
2. **Run `SlopDash Importer.exe`** and add your folders, zips or the update file. The checklist ticks off each file it finds.
3. **Pick your USB stick** and build. Everything goes to `\Apps\SlopDash`.
4. **Edit `launch.ini`** on the stick with the lines the importer shows.
5. **Start your console.**

How it works and how to check it: [REVIEW.md](REVIEW.md)
