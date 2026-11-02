# Installing SlopDash

SlopDash's look comes from Microsoft's own dashboard files, and SlopDash doesn't include them. **You supply your own copies of the files listed below**, and the SlopDash Importer builds SlopDash from them on your PC and puts it on your USB stick. Nothing is downloaded or sent anywhere, and the importer doesn't need the console.

## What you need

- **An Xbox 360 on system software 2.0.17559**, softmodded with BadUpdate or ABadAvatar (with XeUnshackle), or with Peer Pressure.
- **The USB stick your console starts from**: FAT32, with 200 MB free.
- **A Windows PC** to run the importer.
- **SlopDash Importer.exe**, from the SlopDash release. It's one portable program, with nothing to install.
- **Your own copies of the dashboard files** below.

## The files you supply

The importer only accepts these exact versions. It recognises each file by its contents, not its name, so a renamed file is still found and a file from another version isn't. The files can be in any folders, or inside zips.

### Xbox 360 dashboard 2.0.1888 (2005): required

The 2005 Blades dashboard. These nine are required:

| File | What SlopDash uses it for |
|---|---|
| `dash.xex` | The dashboard: the blades, their screens and skin |
| `xam.xex` | Gamer cards, notifications, shared pictures; the Guide's frame |
| `hud.xex` | The Guide's screens |
| `huduiskin.xex` | The Guide's skin |
| `signin.xex` | Sign In |
| `createprofile.xex` | Create Gamer Profile |
| `gamerprofile.xex` | Gamer Profile and gamer pictures |
| `vk.xex` | The on-screen keyboard |
| `deviceselector.xex` | Choosing a storage device |

These eight are recommended. Without them SlopDash still builds, but the screens they're for won't open:

| File | What SlopDash uses it for |
|---|---|
| `xenonclatin.xtt` | The 2005 dashboard's font (without it, the console's own) |
| `minimediaplayer.xex` | The music player's screens |
| `friends.xex` | Friends |
| `voicemail.xex` | Voice messages |
| `quickchat.xex` | Quick chat |
| `feedback.xex` | Player feedback |
| `marketplace.xex` | Marketplace screens |
| `updater.xex` | System update screens |

### Xbox 360 dashboard 2.0.6717 (2006): required

| File | What SlopDash uses it for |
|---|---|
| `dash.xex` | The Marketplace blade |

It has the same name as 1888's `dash.xex`, so keep the two in separate folders or zips. The importer tells them apart.

### Original Xbox dashboard (5960): optional

Only for the Original Xbox theme. Without these, everything else still builds.

| File | What SlopDash uses it for |
|---|---|
| `xboxdash.xbe` | The dashboard's strings and settings |
| `Xbox.xtf`, `XBox Book.xtf` | Its fonts |
| `xboxdashdata.185ead00\` (24 `.xip` files) | Its scenes, meshes and textures |

### Laying them out

Any layout works, but one folder per version is easiest to keep track of:

```
D:\Xbox files\
├─ 1888\           the 17 files from 2.0.1888
├─ 6717\           dash.xex from 2.0.6717
└─ OriginalXbox\   xboxdash.xbe, the two .xtf fonts, xboxdashdata.185ead00\
```

## Running the importer

1. **Welcome.** Read it and press Next.

   ![The importer's Welcome step](docs/images/importer-1-welcome.png)

2. **Your dashboard files.** Press **Add a folder...** or **Add a zip...** for each place your files are. The checklist marks each file:
   - ✔ found, and where
   - ✘ required, and missing
   - ○ recommended or optional, and missing

   Below the checklist, the importer says whether Blades is ready and whether the Original Xbox theme will be included. Next stays greyed out until every required file is found.

   Here only the 1888 folder has been added, so 6717's `dash.xex` is missing and Next is greyed out:

   ![The checklist with 6717's dash.xex missing](docs/images/importer-2-files-missing.png)

   With all three folders added, everything is found:

   ![The checklist with every file found](docs/images/importer-2-files-ready.png)

3. **Your USB stick.** Plug in your stick and choose it (press **Refresh** if it's not listed). The importer checks that it's FAT32 and has room.

   ![Choosing the USB stick](docs/images/importer-3-usb.png)

4. **Build and copy.** The importer builds SlopDash from your files, copies it to the stick and reads each file back to check it. It takes about 20 seconds.

   ![The build, finished](docs/images/importer-4-build.png)

5. **launch.ini.** The importer never edits `launch.ini`. It reads the one on your stick and tells you what to change. Press **Copy** to copy the instructions, then make the changes yourself (see [Starting SlopDash](#starting-slopdash)).

   ![What to change in launch.ini](docs/images/importer-5-launch-ini.png)

Press **Finish**. Leave **Keep the build folder** unticked unless you need it, because that folder holds your dashboard files, decrypted.

## Where it goes on your USB stick

SlopDash goes in one folder, `\Apps\SlopDash`. Nothing else on the stick is changed.

```
<your USB stick>
├─ BadUpdatePayload\              your softmod (not touched)
├─ Content\                       (not touched)
├─ launch.ini                     DashLaunch's settings: you add two lines (below)
└─ Apps\
   └─ SlopDash\
      ├─ SlopDash.xex             SlopDash itself
      ├─ SlopGuide.xex            the 1888 Guide (a DashLaunch plugin)
      ├─ Guide\
      │  └─ blades1888.xzp        the Guide's screens
      └─ Themes\
         ├─ blades1888.pak        the Blades theme, in one file
         └─ xbox\                 the Original Xbox theme (if you gave its files)
```

That folder is everything SlopDash needs, so a copy of `\Apps\SlopDash` works on another stick too. SlopDash adds its settings, log and caches beside these files as it runs. It also keeps some things on the console's hard drive, in `Hdd:\SlopDash` (screenshots, recordings, plugins), and creates that folder itself.

## Starting SlopDash

- **BadUpdate or ABadAvatar stick (XeUnshackle):** in `launch.ini` at the stick's root:
  - under `[Paths]`, set `Default = Usb:\Apps\SlopDash\SlopDash.xex`;
  - under `[Plugins]`, set a free plugin line to `Usb:\Apps\SlopDash\SlopGuide.xex`. The importer says which line is free.

  ```
  [Paths]
  Default = Usb:\Apps\SlopDash\SlopDash.xex

  [Plugins]
  plugin1 = Usb:\Apps\SlopDash\SlopGuide.xex
  ```
- **Peer Pressure:** Peer Pressure doesn't use `launch.ini`. In its Softmod Settings app, on the Dashboard tab, set the homebrew dashboard to `Usb:\Apps\SlopDash\SlopDash.xex`, and keep the stick plugged in. Peer Pressure doesn't run DashLaunch plugins, so SlopGuide won't run: no 1888 Guide, Trainer panel or screenshots.

Then start the console and run your softmod as usual. SlopDash comes up as your dashboard.

## If something's wrong

- **A file stays ✘ after you've added it:** it's from a different dashboard version, or it's damaged. Only the versions above are recognised.
- **"It's exFAT: the Xbox 360 needs FAT32"** (or NTFS): format the stick as FAT32, or use the stick your console already starts from.
- **"This stick has no BadUpdatePayload folder":** that isn't the stick your console starts from. SlopDash is still copied, but the console only starts it from your softmod stick.
- **The build stops:** the window says why, and the log above it shows how far it got.
- **The console starts its usual dashboard instead of SlopDash:** check the `Default =` line in `launch.ini`, and that `\Apps\SlopDash\SlopDash.xex` is on the stick. If SlopDash started and gave up, `\Apps\SlopDash\SlopDash.log` says why.

## Don't share your files

Your dashboard files, and anything the importer builds from them (including the stick's `\Apps\SlopDash` folder), are Microsoft's. Keep them to yourself.
