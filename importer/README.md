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

1. **Decrypt `dash.xex`** with XexTool (`-e u` unencrypted, `-c u` uncompressed, `-o` new file):
   ```
   xextool -e u -c u -o dash_decrypted.xex dash.xex
   ```
   - For 6717, unpack `$flash_dash.xex` from the update file first.
   - Check: `xextool dash_decrypted.xex` shows `Not-Encrypted` and the version.
   - Keep the original: the importer only recognises originals.
2. **Run `SlopDash Importer.exe`** and add your files.
3. **Pick your USB stick** and build.
4. **Edit `launch.ini`** with the lines it shows.
5. **Start your console.**

How it works and how to check it: [REVIEW.md](REVIEW.md)
