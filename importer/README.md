# SlopDash Importer

## What this does

SlopDash is a faithful remastering of the Xbox 360's original Blades dashboard from 2005. Its look comes from Microsoft's own dashboard files, which SlopDash isn't allowed to include. So you bring those files, and this program turns them into the assets SlopDash needs: the Blades themselves, their screens and sounds, the Marketplace blade and the matching Guide.

It's one Windows program, `SlopDash Importer.exe`, with nothing to install. Point it at your files and pick your console's USB stick. It builds everything on your PC, puts it in `\Apps\SlopDash` on the stick, and then shows you the lines to change in your stick's `launch.ini`. It never changes that file itself. It doesn't need the console, and nothing is downloaded or sent anywhere.

## What you need

**Files from two versions of the Xbox 360's own system software.** The importer recognises them by their contents, so their names and folders don't matter and zips are fine.

**17 files from the original 2005 dashboard, version 2.0.1888:** `dash.xex`, `xam.xex`, `hud.xex`, `huduiskin.xex`, `signin.xex`, `createprofile.xex`, `gamerprofile.xex`, `vk.xex`, `deviceselector.xex`, `xenonclatin.xtt`, `minimediaplayer.xex`, `friends.xex`, `voicemail.xex`, `quickchat.xex`, `feedback.xex`, `marketplace.xex` and `updater.xex`.

*Where they come from:* the file system in the console's internal flash memory. These are the files an Xbox 360 shipped with at launch, in November 2005. Take a backup (dump) of the flash memory of a console still on that first software, and unpack its file system. You get a folder of about 20 system files, and the 17 above are among them. Point the importer at that folder.

**1 file from version 2.0.6717:** `dash.xex`.

*Where it comes from:* the 2.0.6717 system update. Give the importer the update as it is: the file `su20076000_00000000`, in the update's `$SystemUpdate` folder. You don't need to unpack it, because the importer reads `dash.xex` straight out of it, where it's stored as `$flash_dash.xex`. Most of the update's other files are patches to the 2.0.1888 files, which is why only this one comes from 2.0.6717.

You don't need XexTool or any other tool: the importer decrypts and unpacks these files itself.

**A FAT32 USB stick**: the one your console starts from.

Use files from your own console and system updates. SlopDash ships nothing of Microsoft's.

For how the importer works, what it reads and writes, and how to build and check it yourself, see [`REVIEW.md`](REVIEW.md).
