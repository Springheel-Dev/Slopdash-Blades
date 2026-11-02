# Decisions

SlopDash is a working name, to be renamed later.

## Goal
A homebrew dashboard for the Xbox 360 that does Aurora's job: scan the game library, show it, launch games. Its look comes from swappable themes that recreate the classic Xbox dashboards with an authentic feel and in HD. Blades (2005) comes first; NXE, Metro/Kinect and the original Xbox orb come later.

## Architecture
```
Themes (data + Lua)           Blades 2005 first, then NXE / Metro / Xbox 1
Theme engine                  scene graph, tweens, text, sound, input
Library core (portable C++)   parsers (GOD/XBLA STFS, .xex, .xbe), scanner,
                              SQLite database, artwork cache, pruning of missing games
Platform (XDK)                D3D9 at 720p/1080p, XInput, XAudio2, mounts, launch
```
- The engine is our own, built on D3D9 and HLSL, and doesn't use XUI. XUI can't do the Blades or NXE motion.
- The library core must build both with the XDK compiler (cl 16.00, i.e. VS2010: `auto`, lambdas and `nullptr` are fine; no range-for, variadic templates or `enum class`) and with MinGW g++ on the PC. Unit tests run on the PC against real files.
- Pruning missing games is part of every scan. Aurora's rescan only ever adds games.
- HD rendering needs predicated tiling, because the 10 MB eDRAM can't hold a 720p frame with MSAA. This is designed into the renderer from the start.

## Finding (2026-10-07): Blades is XUI, so we render it with XUI
The user's console has the Blades dashboard 2.0.6717 at `Hdd:\Apps\6717\dash.xex` (with `shrdres.xzp`). Its 29 resources are XUI packages (`XUIZ`): compiled scenes (`.xur`), string tables (`.xus`), PNG/JPG images and XMA sounds. Examples: `dashmain` (the main blades scene plus the `dash_BladeSwitch_*` and `dash_2ndLevelOpen` sounds), `gamesbla`, `mediabla`, the skins `dashuisk`, `dashskn1` and `dashskn2`, and `neon`. This revises the architecture above. The Blades theme should load these scenes with the XDK's own XUI runtime (`xuirun`/`xuirender`), which is the most authentic option. SlopDash registers its own versions of the dashboard's custom classes (`DashScene`, `CTitleListCtrl`, `CBladeMOTD` ...) to fill in the game library. The custom D3D engine is still the route for themes that aren't XUI-based.

How the file is laid out (proven by `tools/xexres.py`): the XEX2 image key is AES-ECB-decrypted with the retail key, then the image with AES-CBC (zero IV). It has hash-chained blocks of LZX chunks (32 KB window), and the resources come from header 0x2FF (name, address - load address, size). `tools/xzp.py` lists XUIZ packages: header 22 bytes, then entries `u32 size, u32 offset, u8 nameLen, UTF-16BE name`. The data sits at 22 + the header-size field.

## Blades test 0.0.2 on hardware (2026-10-07)
- The console reads and unpacks dash.xex: 148 ms to read, **6.7 s to unpack**. That's the naive AES; switch to table AES or the kernel's XeCrypt.
- Fonts are on flash: `flash:\xenonclatin.xtt` (Convection), `xenonjklatin.xtt` and `SegoeXbox-Light.xtt`. Prefer xenonclatin for "ConvectionUI" (0.0.2 picked Segoe by mistake).
- **The Blades skin (`dashuisk#skin.xur`) loads** in the XDK 21256 XUI runtime. Its XUIB is version 5, tool version 0x000C, the same as XUI_VERSION.
- `dashmain.xur` fails with XUI_ERR_FILE_INVALID once `DashScene` is replaced by a stand-in. The cause: a custom class's properties are stored by position, so stand-ins must declare the same properties in the same order (XDK doc "XML Extensions (XUI)").
- After launching `Hdd:\Apps\6717\dash.xex` with magicboot, XBDM stopped answering.

## XUIB (.xur) format, learned from xui2bin.exe as an oracle
Header: `XUIB`, u32 version (5), u32 flags (bit 0: 40 more bytes of counts follow), u16 tool version, u32 size, u16 section count. Each section entry is 4-byte name, u32 offset, u32 size (STRN, VECT, QUAT, CUST, DATA ...). STRN entries are a u16 length plus UTF-16BE text; references to them are 1-based. Each DATA object is u16 class (STRN index), then u8 flags (1 = properties, 2 = children, 4 = timelines). With properties: u16 total count, then one block per class from XuiElement down to the object's class. A block is `0` when empty, otherwise `u8 ((n-1)<<3 | maskLen)`, a big-endian mask (bit 0 = first property) and the values in order. With children: u32 count, then the children. Depths below XuiElement: Canvas/Control/Image/Group/Text/Visual/presenters 1; Scene, Label, Button, List, Edit, SoundXAudio 2; TabScene, NavButton, BackButton, CommonList, ListItem 3. xui2bin needs `MSYS_NO_PATHCONV=1` under Git Bash.

## Assets (user's decision, 2026-10-07)
The user wants the **authentic** Microsoft look rather than look-alikes. Microsoft's art, sounds and fonts can't be shipped with SlopDash, so:
- an **importer** extracts the authentic assets from dashboard files the user supplies, and SlopDash ships none of them;
- the Blades and NXE assets aren't on a current console, because 17559 runs the Metro dashboard. Those themes need the user to supply that era's dashboard files;
- until assets are imported, a theme falls back to a plain neutral placeholder, not a look-alike.

## Toolchain
- XDK at `../360Sync/xdk`. On 2026-10-07 the extra libraries (d3d9, d3dx9, xgraphics, xinput2, xaudio2, x3daudio, xmcore, xmahal, xnet, xhttp, xjson, libcpMT, xbdm and others), the samples (`xdk/Source/Samples`) and the docs (`xdk/doc`) were extracted from the installer with 7-Zip (`7z e -t#` splits off the cabinets).
- `./build.sh` → `build/SlopDash.xex`. It uses title ID 0xFFFF07D1 (placeholder).

## Blades scene loads (0.0.5-0.0.7, 2026-10-07)
- The .xur format, including timelines, is fully decoded in `tools/xur.py`. Learned on top of the earlier notes:
  - every named frame is u16 name, u32 time, u8 command, u16 target;
  - an element stores a u32 timeline count only if it has children;
  - a timeline is u16 target, then u32 property count;
  - each property path is u8 n (bit 7 means a u32 array index follows), then u8 level (0 = the element's own class), u8 index, and (n-1) sub-indexes;
  - each keyframe is u32 time, u8 interpolation, 3 ease bytes, then the values.
- `tools/xurlearn.py` decodes **all 263 Blades scenes**. It found 14 custom classes with stored properties plus 289 ClassOverride classes. An override class must derive from the element's class, or XUI fails with XUI_ERR_CAST_FAILED. The 303 classes are in `tools/blades_classes.json`; `tools/gen_classes.py` turns them into `src/theme/blades_classes.inc`, which `src/platform/stand_ins.cpp` registers.
- Dashboard transports: `common://` is the dashcomm resource and `sharedres://` is `Hdd:\Apps\6717\shrdres.xzp`. Both are redirected in the hook, and also in the texture loader, which gets some locators without the hook rewriting them.
- Blades' design canvas is 1120x770. SlopDash renders to 1280x720 (4:3 modes: 640x480) and scales the canvas uniformly to cover the screen.
- **XBDM `screenshot` crashed the console** ("Fatal Crash intercepted") while SlopDash was running. Don't use it; the user takes photos instead.

## Milestone: Blades runs full screen and navigates (0.0.12, 2026-10-07)
- 0.0.12 renders the user's own Blades dashboard full screen at **native 1920x1080**. XUI's own device (`CXuiModule::Init`) picks the display resolution. The blades are fully navigable with the controller. The log is clean: no XUI errors.
- What broke 0.0.6-0.0.10: our own D3D device with XUI in shared mode (`InitShared`, 1280x720) and/or `XuiRenderSetViewTransform`. The result was a black screen, and crashes once animations ran. Keep XUI's own device. Scale by setting the scene element's pivot (0,0), scale and position, uniformly to cover the screen (1.714 at 1080p, cropping 120 px top and bottom).
- Each post-0.0.5 change sits behind a switch at the top of `src/platform/main.cpp`: kOwnDevice, kScaleToScreen, kPlayBoot and kSilentSounds are off; kScaleScene is on.
- Method that worked: when something breaks, go back to the last build that worked and bring changes back one at a time.

## The Guide (system level), 2026-10-08

- The user supplied the launch system files (2.0.1888) in `Assets/2.0.1888.0FS/1888.FS/` (git-ignored: Microsoft files). `hud.xex` holds the 2005 Guide's XUI scenes (MainMenuSignedIn/Out, Options*, Status, CommunityBar, SkinSelect, TileSelect, MiniMediaPlayer, and the Guide skins Pearl, Carbon, Bubbles, Sahara, H2O, Fiber, Wood). `huduiskin.xex` is its skin (skin.xur, panels, glass, highlights).
- The current system (flash) still loads its Guide from `flash:\hud.xex` and `flash:\huduiskin.xex`, so a plugin can swap the Guide's skin (and later its scenes) as those load. It does this in memory only; the flash is never written.
- LZX: the system files switch on E8 ("Intel call") translation, which dash.xex doesn't. Both decoders (tools/xexres.py and src/core/xex.cpp) now undo it per 32 KB frame, as libmspack does. Before this fix, hud.xex came out with corrupted bytes after each 0xE8. The C++ and Python decoders match byte for byte on hud.xex.
- `xam.xex` (1888) doesn't unpack yet: block hash mismatch (a different layout). It isn't needed for the Guide's scenes.
- **Built from 6717, not 1888 (user's choice, 2026-10-08; 1888 may come back later).** `Assets/2.0.6717.0/.../su20076000_00000000` is the 6717 system update: an STFS package (`tools/stfs.py`) of XEX delta patches against 1888 (`tools/xexpatch.py`). The patch data's key is the patch's own key field decrypted with the *target's* session key. hud and huduiskin patch cleanly (every PNG's CRC checks); xam, createprofile, minimediaplayer and mfgbootlauncher still fail (a header or LZX-delta case not handled yet).
- **Reading the skins:** XuiNineGrid's layout came from the console (0.0.79's schema dump), and the Guide's own scene class HUDScene was worked out from the 28 hud scenes: an int (1-3) then four strings (the A, B, X and Y legends). The 6717 skin and 28 of the 29 hud scenes then read to the last byte (MainMenuSignedIn needs XuiGamerCard, which isn't in the schema).
- **The Blades 6717 skin** (`tools/guideskin.py`): the 6717 skin.xur plus copies of its nearest visuals under the 13 names the 17559 Guide uses and 6717 lacks (to be checked on screen), packed back into an XZP (`tools/xzp.py build`, which round-trips the original byte for byte).
- **How 17559 loads it (xam):** a start-up work item on the Guide's thread loads `\SystemRoot\huduiskin.xex`, builds `section://<module>,skin#skin.xur` (builder at 0x816C8A48, called at 0x816CEA2C), loads that skin and unloads the module, once. Replacing huduiskin.xex doesn't work: it loads before plugins, and it has a fixed 0x39000 slot. `media:` is xam's own drive (fonts), so it's left alone.
- **SlopGuide.xex (`plugin/`):** a DashLaunch plugin at 0x81E80000, within a bl's reach of xam. If every word it relies on is 17559's, it makes one aligned store: the builder call becomes a call to its own builder, which gives `file://SlopGuide:/skin.xzp#skin.xur` (SlopGuide: = Usb:\Apps\SlopDash\Guide) when that file exists, and otherwise calls xam's builder. It logs to SlopGuide.log, including whether the Guide's skin had already loaded before it (then it only works if DashLaunch loads it earlier: to find out on the first test).
- **Per theme:** each theme's Guide skin is at `Guide\<theme>\skin.xzp`; SlopDash copies the default theme's skin to `Guide\skin.xzp` (or removes it when that theme's Guide is set to System, Blades > Y > Guide). It applies from the next start.

## Name and the homebrew store (2026-10-12)

- **SlopDash** is the name everywhere: the repo (code, text, docs, `build/SlopDash.xex`) and, since 2026-10-22 (the user: "SlopDash names everywhere, including my console"), the console's files too: `Usb0:\Apps\SlopDash\SlopDash.xex` (launch.ini's Default), `Hdd:\SlopDash` (Themes, Screenshots, Plugins.ini...), `SlopDash.ini`/`.log` and the Guide's `SlopDashPics:` / `SlopDashCache:` links. Before then the console's names stayed SlopDash (2026-10-12).
- **The Marketplace blade is a homebrew store**, reading the same repo files as Aurora's Homebrew Store script (Derf / Cheato, XboxUnity/AuroraScripts): a repo .ini (`[update] repourl`, then sections with `name`, `iniurl`, `type`, `reload`) and per-category listings (`itemTitle`, `itemVersion`, `itemAuthor`, `itemSize`, `itemDescription`, `path`, `dataurl`, `dataurlpartN`/`partNpath`; `.7z` archives are unpacked). Tiles: Homebrew Games, Homebrew Apps, Emulators, Dashboards, SlopDash Themes (a SlopDash repo of its own), Other. Links: Add Repo, Active Downloads, File Manager.
- **Aurora-only items are listed, not hidden** (user's decision): an item that installs into Aurora's own folders (its skins, its scripts) shows a red warning saying why it can't be downloaded, and can't be installed. The "Aurora Scripts" category is shown the same way.
- **Where store items install** (2026-10-14): as Aurora's store with no scan paths, on the hard drive (`hdd:\Apps`, `hdd:\Emulators`, `hdd:\Content\0000000000000000`, a profile's `Content\<XUID>`), except homebrew games, which go in `hdd:\Games` where the Game Library looks (Aurora: `Homebrew`). Absolute paths keep their drive (`Usb0:`/`Hdd1:`); `Game:` (Aurora's own folder) is Aurora-only and `Hddx:` (the system partition) isn't written. Downloads wait in `game:\StoreDownloads` while they're unpacked. Where each shelf shows up (2026-10-14): Homebrew Games and LIVE homebrew (`Content\0000000000000000`) in the Game Library; Homebrew Apps and Dashboards in **Media > Applications**; Emulators in **Games > Emulators** (the user's request). Applications and Emulators list the `Apps` and `Emulators` folders on HDD and USB: per folder its `default.xex`, else the `.xex` named like the folder, else its only one; never a DLL (DashLaunch plugins), SlopDash itself, or a retail `dash.xex`.
- **What's installed** (2026-10-14): the store records each install it finishes (settings `store.installed.N` = `<folder>|<version>`). An item is "Update" when the recorded version differs from the repo's (any difference: repos list one version, the newest). Without a record, an item whose own folder exists (two levels below the drive, e.g. `hdd:\Games\360sweeper\`; never a shared one like `hdd:\Apps\`) is "Installed".
- **Red store warnings are short** (user, 2026-10-14): "Cannot Download. Aurora Only" (and the same form for the system partition, an unknown drive, sign in first).
- **HTTPS:** the console's own TLS (xhttp.lib) fails with today's servers, so SlopDash uses BearSSL 0.6 (`third_party/bearssl`, MIT) with Mozilla's root store (`tools/trust_anchors.py`).
- **User agent `SlopDash (Aurora compatible)`** (user's decision): ConsoleMods' Cloudflare lets through clients naming Aurora and challenges the rest.

## Console management (2026-10-14)

- **System Info** starts as 1888's did (dash 92121000: "Console Serial Number" from key 0x14, "Console ID" from XeKeysGetConsoleID's own text), then adds what SlopDash can see: IP address, the debug connection (xbdm.xex loaded), temperatures (SMC command 0x07, as libxenon reads them; 1888 never showed them), drives, video, language, the dashboard's build date and the system version. 1888's legal text is left out.
- **Power menu** on System Info's Y (its scene has an unused Y legend): one box, Restart Dashboard / Restart Console / Turn Off Console. The values are 1888 xam's: HalReturnToFirmware(1) to restart (818DFC84), (5) to turn off (818EA440, after its own Turn Off box). A restart drops a softmod; the box says nothing about it.
- **Low space** means under 2 GB free on the hard drive: one toast (xam's sad-face notification) when it goes low, again only after it has recovered.
- **SlopDash's xex has the no-force-reboot privilege** (`<privilege id="0"/>`): without it xam exits the running title when the tray opens (1888 xam 818C2C54, the flag from XexCheckExecutablePrivilege(0) at launch), and DashLaunch then started SlopDash again.

## RetroAchievements (2026-10-15)

- **One sign-in, the EmuDeck/RetroDECK way**: the Connect API's `login2` (RetroAchievements' Standalones Integration Guide), sent as a POST form so the password isn't in a URL; only the username, the token and the points are kept (settings `ra.user`, `ra.token`, `ra.points`, `ra.softcore`; `ra.lastuser` offers the name next time). The password is wiped from memory once sent. The token is refreshed (login2 with `t=`) each time the screen opens; a refused token signs out.
- **User agent** `SlopDash/0.0.80 (Xbox 360)`: RetroAchievements asks every caller for one in that form.
- **Where**: the Xbox Live blade's Connect to Xbox Live / Join Xbox Live (no Xbox Live here) became RetroAchievements; Recover Gamertag still says SlopDash runs offline.
- **No emulator to hand it to yet**: none of the store's 42 Xbox 360 emulators supports RetroAchievements, so nothing is written into emulator settings.

## Trainers (2026-10-15)

- **Aurora's form, so existing trainer packs work**: worked out from Aurora 0.7b's own code (its trainer discovery 82265DC0, parser 824641F8, launch 822957A0). A trainer is a system DLL .xex (module flags 0x8|0x2) with an XEX resource "aurora" (JSON: header, execinfo, metadata, cheats) and optionally "icon". Before the game starts it's loaded from memory (`XexLoadImageFromMemory`, name "dll.aurora.trainer", flags 8) and its export 2 called with 'AUOA' and the cheats' mask (bit n = cheat n); zero back means export 3, then unload. One stays loaded until the console restarts.
- **The load runs on a system thread**, made suspended (ExCreateThread flag 2) and started on hardware thread 3 at priority 15, as Aurora's 82361AA8 does. From SlopDash's own thread the load was refused (C0000022); a thread made with flag 2 and not resumed never ran.
- **SlopDash's own folder**: `game:\Trainers\<TitleID>\` (it relies on no other dashboard's), a trainer pack's `Trainers` folder copied in as it is. The chosen trainer is setting `trainer.<TitleID>`, its cheats `trainer.<TitleID>.<file>.cheats` (hex mask; the trainer's own defaults until changed).
- **Not run on anyone's behalf**: trainers are third-party code; SlopDash's tests use its own test trainer (tests/trainer), which only records what it's given.

## Game content (2026-10-14)

- **Switched-off DLC and title updates** wait in `<drive>:\SlopDash\Disabled\Content\<XUID>\<TID>\<type>\`, on the drive they were on: moving there and back is a rename, however big the package. It is SlopDash's own folder (it relies on no other dashboard's); the system only looks in `Content`.
- **Copying a save** (Y in Saved Games) puts it at the same `Content\<XUID>\<TID>\00000001\` path on the other drive; replacing a save already there takes a second press.

## Guiding rules for every theme (2026-10-15)

- **The blade's shape is a mask.** What's drawn inside a blade (library views, covers, lists, pictures) is clipped to the blade's face and never spills over its curved sides, its tab or the other blades (the user, on Cover Flow's outer covers running over the blades: "Looks poor"). The Game Library's views draw inside one clipping group the size of the face (library_views.inc, measured on the console from 1888's Games blade).
- **Optimisation comes last**, after everything else: later changes can bring new lag. Lag found meanwhile goes in ROADMAP's Optimisation section.

## The store's repos (2026-10-15)

- **Nothing plumbed in.** ConsoleMods' repo is offered on the Add Repo page, unticked until the user ticks it; the shelves read only ticked repos. Every repo there has a tickbox (1888's checked list, the `List_Check` visual music's Rip CD uses); X removes an added one.

## A conclusive library: the second look (2026-10-15)

- Microsoft's catalog knows Xbox 360 and Arcade titles by title ID; it knew none of the 14 Original Xbox games on the user's console, nor homebrew. For those, a second look: **xemu's xdb** (github.com/xemu-project/xdb, from Redump) for Original Xbox official names and front covers by title ID (12 of the 14), then **XboxUnity's public lists** for a cover by title ID or, for homebrew without one, by name (all 14 Original Xbox games, Aurora, XM360, Simple 360 NAND Flasher). XboxUnity's names are typed in by its users ("jedi knight II") and aren't used; its covers are whole case wraps, cropped to the front (53% across) when first shown, then kept.
- **Names, in order:** the user's Rename; xdb's official name; an Original Xbox game's `.xiso` folder name tidied ("Splinter Cell - Chaos Theory.xiso" to "Splinter Cell: Chaos Theory"); the game's own.

## Theme packs (2026-11-02)

- The user: the loose theme files were "clunky" to move between sticks. The importer now writes Blades as **one pack**, `Themes\blades1888.pak` (`src/core/pak.h`, `tools/themepak.py`): each 1888 module's resource packages, 6717's `dashmain`, `blademp` and `dashuisk`, `dashmain5.xzp` and `xenonclatin.xtt`, already out of their .xex files. That's 48 entries and 7.3 MB, against 19 files and 11 MB.
- The packages go in **as the .xex holds them**: SlopDash still upgrades the scenes as it loads them (`resources.cpp` `LoadDashboard1888Pack`), the same path as before, so nothing about the scenes changes. Only the decrypting and LZX are gone from start-up.
- **Where it's looked for:** `ThemePack` checks `game:\Themes\blades1888.pak`, then `hdd:\SlopDash\Themes\blades1888.pak`. A pack wins over a folder; without one, the folder works as before. The font is registered straight from the pack (`memory://<address>,<size>`, an XDK locator), falling back to the folder's or the flash's copy if XUI refuses it.
- **First run on the console (0.0.111, 2026-11-02):** the pack was read from the stick in 389 ms. It gave 45 packages and 3469 file names, with every module's scene and control-block counts the same as the folder run before it, and the font loaded from memory (00000000). The stick had no `Themes` folder before: until then, its Blades came from `Hdd:\SlopDash\Themes\blades1888`, which is why a copy of the stick didn't work without that hard drive.
