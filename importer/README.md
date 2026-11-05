# SlopDash Importer

In order to comply with the grey area of copyright laws, SlopDash can't distribute Microsoft assets. You'll have to bring your own, but I've tried to make it as easy as possible with the importer tool.

## What this does

Builds SlopDash's Blades assets from your own Xbox 360 files.

- One Windows exe, nothing to install
- Builds on your PC, copies to `\Apps\SlopDash` on your USB stick
- Shows the `launch.ini` lines to add; never edits it
- No console needed, nothing downloaded or uploaded

## What you need

- **17 files from 2.0.1888**, the 2005 launch dashboard:
  `dash.xex`, `xam.xex`, `hud.xex`, `huduiskin.xex`, `signin.xex`, `createprofile.xex`, `gamerprofile.xex`, `vk.xex`, `deviceselector.xex`, `xenonclatin.xtt`, `minimediaplayer.xex`, `friends.xex`, `voicemail.xex`, `quickchat.xex`, `feedback.xex`, `marketplace.xex`, `updater.xex`
  - From: a flash (NAND) dump of a console on 2.0.1888, its file system unpacked. Point the importer at that folder.
- **1 file from 2.0.6717**: `dash.xex`
  - From: the 2.0.6717 system update file `$SystemUpdate\su20076000_00000000`, as it is. No unpacking needed.
- **A FAT32 USB stick**: the one your console starts from

Names, folders and zips don't matter: files are recognised by their contents. No XexTool needed.

How it works and how to check it: [REVIEW.md](REVIEW.md)
