# Bring your own dashboard files

SlopDash's look comes from Microsoft's own dashboard files. SlopDash can't include them, so you bring your own and the SlopDash Importer puts them together with SlopDash on your USB stick. Everything happens on your PC: nothing is downloaded or sent anywhere, and the importer doesn't need the console.

Use files from hardware you own.

## What you need

- **SlopDash Importer.exe**, from the SlopDash release. It's one portable program: there's nothing to install.
- **Your dashboard files** (below).
- **The USB stick your console starts from**: FAT32, with 200 MB free. That's your BadUpdate or ABadAvatar stick (with XeUnshackle), or your Peer Pressure stick.

## Your dashboard files

The importer only takes these exact versions. It recognises each file by its contents, not its name, so a renamed file is still found and a file from another version isn't. They can sit in any folders, or inside zips.

### Xbox 360 dashboard 2.0.1888 (2005): needed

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

These are recommended. Without them SlopDash still builds, but the screens they're for won't open:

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

<!-- TODO: how a user gets these off their own hardware. -->

### Xbox 360 dashboard 2.0.6717 (2006): needed

| File | What SlopDash uses it for |
|---|---|
| `dash.xex` | The Marketplace blade |

It has the same name as 1888's `dash.xex`, so keep the two in separate folders or zips. The importer tells them apart.

<!-- TODO: how a user gets this off their own hardware. -->

### Original Xbox dashboard (5960): optional

For the Original Xbox theme. Without it, everything else still builds.

All of these are on the `C:` drive of an Original Xbox:

- `xboxdash.xbe`
- `Xbox.xtf` and `XBox Book.xtf` (its fonts)
- the `xboxdashdata.185ead00` folder (24 `.xip` files)

Copy the whole of `C:` off your Xbox over FTP if that's easiest, and point the importer at it: it picks out what it needs.

## Running the importer

1. **Welcome.** Read it and press Next.

   ![The importer's Welcome step](docs/images/importer-1-welcome.png)

2. **Your dashboard files.** Press **Add a folder...** or **Add a zip...** for each place your files are. The checklist shows each file:
   - ✔ found, and where
   - ✘ required, and missing
   - ○ recommended or optional, and missing

   Below the checklist, the importer says whether Blades is ready and whether the Original Xbox theme will be included. Next stays greyed out until every required file is found.

   Here only the 1888 folder has been added, so the 6717 `dash.xex` is missing and Next is greyed out:

   ![The checklist with 6717's dash.xex missing](docs/images/importer-2-files-missing.png)

   With all three folders added, everything is found:

   ![The checklist with every file found](docs/images/importer-2-files-ready.png)

3. **Your USB stick.** Plug in your stick and choose it (press **Refresh** if it's not listed). The importer checks that it's FAT32 and has room. SlopDash goes in `\Apps\SlopDash` and nothing else on the stick is changed.

   ![Choosing the USB stick](docs/images/importer-3-usb.png)

4. **Build.** The importer builds SlopDash from your files, copies it to the stick and reads each file back to check it.

   ![The build, finished](docs/images/importer-4-build.png)

5. **launch.ini.** The importer never edits `launch.ini`. It reads the one on your stick and tells you what to change. Press **Copy** to copy those instructions, then make the changes yourself:

   ![What to change in launch.ini](docs/images/importer-5-launch-ini.png)

   - **BadUpdate or ABadAvatar stick (XeUnshackle):** in `launch.ini` at the stick's root, set `Default = Usb:\Apps\SlopDash\SlopDash.xex` under `[Paths]`, and add `Usb:\Apps\SlopDash\SlopGuide.xex` as a plugin under `[Plugins]`. The importer says which plugin line to use.
   - **Peer Pressure stick:** Peer Pressure doesn't use `launch.ini`. In its Softmod Settings app, on the Dashboard tab, set the homebrew dashboard to `Usb:\Apps\SlopDash\SlopDash.xex`. Keep the stick plugged in. Peer Pressure doesn't run DashLaunch plugins, so SlopGuide won't run: no 1888 Guide, Trainer panel or screenshots.

Press **Finish**. Leave **Keep the build folder** unticked unless you need it. That folder holds your dashboard files, decrypted.

## If something's wrong

- **A file stays ✘ after you've added it:** it's from a different dashboard version, or it's damaged. Only the versions above are recognised.
- **"It's exFAT: the Xbox 360 needs FAT32"** (or NTFS): format the stick as FAT32, or use the stick your console already starts from.
- **"This stick has no BadUpdatePayload folder":** that isn't the stick your console starts from. SlopDash is still copied, but the console only starts it from your softmod stick.
- **The build stops:** the window says why, and the log above it shows how far it got.

## Don't share your files

Your dashboard files, and anything the importer builds from them (including the stick's `\Apps\SlopDash` folder), are Microsoft's. Keep them to yourself.
