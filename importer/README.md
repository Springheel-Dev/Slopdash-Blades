# SlopDash Importer

In order to comply with the grey area of copyright laws, SlopDash can't distribute Microsoft assets. You'll have to bring your own, but I've tried to make it as easy as possible with the importer tool.

## What this does

`SlopDash Importer.exe` takes the files you provide and builds the dashboard.

**[Download it](https://github.com/Springheel-Dev/Slopdash/releases/latest)**, or [build it yourself](REVIEW.md#building-it-yourself).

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

1. **Make a folder** with a subfolder for each version: the 2.0.1888 files, and the 2.0.6717 update file in `$SystemUpdate`.

   ![Your folder](../docs/images/importer-0-folder.png)
   ![The 2.0.1888 files](../docs/images/importer-0-files-1888.png)

2. **Decrypt `dash.xex`** with XexTool (`-e u` unencrypted, `-c u` uncompressed, `-o` new file), then check it:
   ```
   xextool -e u -c u -o dash_decrypted.xex dash.xex
   xextool dash_decrypted.xex
   ```
   - For 6717, unpack `$flash_dash.xex` from the update file first.
   - Keep the original: the importer only recognises originals.

   ![XexTool](../docs/images/importer-0-xextool.png)

3. **Run `SlopDash Importer.exe`** and add the two subfolders. Every file gets a tick.

   ![Your files, found](../docs/images/importer-2-files-ready.png)

4. **Pick your USB stick**, then **Build and copy**.

   ![Your USB stick](../docs/images/importer-3-usb.png)
   ![Building](../docs/images/importer-4-build.png)

5. **Edit `launch.ini`** on the stick with the lines it shows.

   ![launch.ini](../docs/images/importer-5-launch-ini.png)

6. **Check the stick:** `\Apps\SlopDash` holds `SlopDash.xex`, `SlopGuide.xex`, `Guide` and `Themes`.

   ![On the stick](../docs/images/importer-6-usb.png)

7. **Start your console.**

*Screenshots: personal folders are hidden, and the "USB stick" here is a test copy shown as `E:`.*

How it works and how to check it: [REVIEW.md](REVIEW.md)
