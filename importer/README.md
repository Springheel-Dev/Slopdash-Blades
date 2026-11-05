# SlopDash Importer

## What this does

SlopDash is a faithful remastering of the Xbox 360's original Blades dashboard from 2005. Its look comes from Microsoft's own dashboard files, which SlopDash isn't allowed to include. So you bring those files, and this program turns them into the assets SlopDash needs: the Blades themselves, their screens and sounds, the Marketplace blade and the matching Guide.

It's one Windows program, `SlopDash Importer.exe`, with nothing to install. Point it at your files and pick your console's USB stick. It builds everything on your PC, puts it in `\Apps\SlopDash` on the stick, and then shows you the lines to change in your stick's `launch.ini`. It never changes that file itself. It doesn't need the console, and nothing is downloaded or sent anywhere.

## What you need

**Files from two versions of the Xbox 360's own system software.** The importer recognises them by their contents, so their names and folders don't matter and zips are fine.

**From the original 2005 dashboard, version 2.0.1888:**
- **Required:** `dash.xex`, `xam.xex`, `hud.xex`, `huduiskin.xex`, `signin.xex`, `createprofile.xex`, `gamerprofile.xex`, `vk.xex` and `deviceselector.xex`.
- **Recommended:** `xenonclatin.xtt` (the 2005 font) and `minimediaplayer.xex`, `friends.xex`, `voicemail.xex`, `quickchat.xex`, `feedback.xex`, `marketplace.xex` and `updater.xex`. Without these, a few screens won't open.

These are the files an Xbox 360 shipped with at launch, in November 2005, stored in the console's internal flash memory. You get them from a backup (dump) of the flash memory of a console still on that first software.

**From version 2.0.6717:** `dash.xex` only. SlopDash takes the Marketplace blade from it. It comes from that version's system update package.

**A FAT32 USB stick**: the one your console starts from.

Use files from your own console and system updates. SlopDash ships nothing of Microsoft's.

For how the importer works, what it reads and writes, and how to build and check it yourself, see [`REVIEW.md`](REVIEW.md).
