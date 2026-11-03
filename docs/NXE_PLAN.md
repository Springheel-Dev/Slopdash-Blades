# New Xbox Experience (NXE) theme: plan

SlopDash's third theme: the Xbox 360 dashboard of November 2008, the New Xbox Experience. Written 2026-11-03, before any NXE file has been looked at. Everything below that is about NXE itself is either from a file in the project folders (cited) or listed as an open question at the end. The rules are Blades' (docs/BLADES1888.md): the look and behaviour come only from the user's own NXE files, read by the importer; SlopDash ships none of them; nothing is invented.

## 1. What's in the project folders (searched 2026-11-03)

Searched: `RetroDash` (with `Assets/` and `ImporterAssets/`) and `360Sync` (with `xdk/`).

- **No NXE dashboard file.** There's no NXE-era `dash.xex`, `xam.xex`, skin, `.xzp`, system update or font. What is there:
  - 2.0.1888: `Assets/2.0.1888.0FS/1888.FS`, `Assets/MicrosoftMajorDevBuild 2.0.1888.0`, `ImporterAssets/input/1888`;
  - 2.0.6717: the system update `Assets/2.0.6717.0/2.0.6717.0/$SystemUpdate/su20076000_00000000` and `ImporterAssets/input/6717/dash.xex`;
  - 2.0.17559 (Metro, not NXE): `createprofile.xex`, `gamerprofile.xex`, `vk.xex` and scenes in `Assets/17559`;
  - the Original Xbox 5960 dashboard (`Assets/XboxDashboard5960`).
- **The XDK's own documentation of NXE** (`360Sync/xdk/doc/x/GPDoc_594631502_Xbox360DevelopmentKit_20_en-us/xlast_content_packages_newxboxexp_assets.htm`): every game made after the November 2008 XDK carries, at its disc's root, a PIRS content package named `nxeart` holding `nxeslot.jpg` (420x320, the "Disc-in-Tray slot" image) and `nxebg.jpg` (1920x1080, the title's background), shown in the "My Xbox" channel of the NXE dashboard. These are the games' files, not the dashboard's: SlopDash can read them from the user's own games (`src/core/stfs.cpp` already reads STFS packages).
- **Avatars in the XDK:** the docs describe the title-side avatar API (`XAvatarInitialize`, `XAvatarCreateRenderer`, `XAvatarGetMetadataLocalUser`...), but the extracted libraries (`360Sync/xdk/lib/xbox`) have no avatar library yet.

## 2. Which NXE build

The theme should come from one NXE build. 2.0.7357 is the November 2008 release; later NXE builds exist. Which one the theme recreates is the user's choice (question 1). What it takes depends on how the user has it:

- **As a system update package** (`$SystemUpdate\su20076000_00000000`, as 6717's): 6717's package, opened with `tools/stfs.py`, holds `$flash_dash.xex` whole (4.4 MB), every other module as an XEX delta (`$flash_xam.xexp`, `$flash_hud.xexp`, `$flash_huduiskin.xexp`, ... 21 of them) against 2.0.1888, the fonts as deltas (`$flash_XenonCLatin.xttp`), and the kernel (`xboxupd.bin`). If an NXE package has the same shape (not checked: question 2), its dash.xex comes out as it is, and its xam / hud / huduiskin from 1888's with `tools/xexpatch.py`. The user already supplies 1888's. Known gap: `xexpatch.py` patches hud and huduiskin cleanly but still fails on 6717's xam (DECISIONS, The Guide).
- **As loose files** (a console's or a backup's flash): `dash.xex`, `xam.xex`, `hud.xex`, `huduiskin.xex` ... directly, read as 1888's are.

## 3. Files the user supplies (for the importer's checklist)

Provisional: the names are 1888's, since NXE's own module list hasn't been seen. The list is fixed once the files are in hand (`importer/make_manifest.py` FILES, a new set `nxe`, its SHA-1s from the known-good copy in `ImporterAssets/input/nxe`).

| File | Need | What for |
|---|---|---|
| `dash.xex` (NXE build) | required | The dashboard: its channels, scenes, skin, sounds |
| `xam.xex` (NXE build) | required | Shared images and sounds the dashboard's scenes name (1888's used `sharedres://` from xam), the Guide's frame |
| `hud.xex`, `huduiskin.xex` (NXE build) | recommended | The NXE Guide (the console's Guide, as SlopGuide does for 1888) |
| the NXE system update package | instead of the above | when the user has the update rather than loose files (section 2) |
| fonts (if the NXE build's differ from 1888's) | recommended | as `xenonclatin.xtt` for Blades |
| any other module the NXE dash.xex loads (avatar editor, sign-in...) | to find out | from dash.xex's imports and locators |

The importer keeps the same rules: recognised by content, any folders or zips, never edits launch.ini, ships nothing. NXE would be optional, like the Original Xbox theme: without its files, everything else still builds.

## 4. How Blades is built, and what carries over

| Blades piece | What it does | For NXE |
|---|---|---|
| `src/core/xex.cpp`, `tools/xexres.py` | Decrypts and unpacks a retail .xex (AES, LZX with E8 translation) and lists its resources (header 0x2FF) | Should work as it is: 1888's system modules and 6717's dash.xex both read. To check on NXE's files. |
| `tools/stfs.py`, `tools/xexpatch.py` | Opens a system update; applies its XEX deltas to 1888's | Reusable if NXE comes as an update (section 2). xam's delta is the known gap. |
| `src/core/xzp.cpp`, `tools/xzp.py` | Reads XUIZ packages (the resources inside dash.xex) | Reusable if NXE's resources are XUIZ packages too (question 4). |
| `src/core/xur.cpp` `Upgrade1888` | Renumbers 1888's XuiControl properties (1888 lacks NavTabForward / NavTabBackward) | Probably not needed: 6717's scenes (2006) already load in the XDK's XUI runtime unchanged (`LoadDashboard`, DECISIONS "Blades test 0.0.2": XUIB version 5, tool version 0x000C = the XDK's `XUI_VERSION`). NXE is later still. To confirm by reading NXE's scenes with `tools/xur.py`. |
| `tools/xurlearn.py`, `tools/gen_classes.py`, `src/platform/stand_ins.cpp` | Learns every custom class's stored properties from the scenes, generates stand-ins so XUI can load them | Reusable as it is: run on NXE's scenes gives `tools/nxe_classes.json` and `src/theme/nxe_classes.inc`. |
| `src/core/pak.cpp`, `tools/themepak.py` | One theme pack per theme (`Themes\<id>.pak`), looked for by `ThemePack(id)` | Reusable: `Themes\nxe.pak`, entries `<module>/<resource>`. |
| `src/platform/resources.cpp` | Holds the packages in memory; resolves `section://`, `common://`, `sharedres://` and `memory://` locators | The core is reusable. The transports NXE's scenes use have to be read from them (question 5). Today it holds one dashboard's globals (`g_modules`, `g_pack`); fine, since SlopDash runs one theme per run. |
| `src/theme/blades1888.cpp` | The dashboard's own classes with behaviour (DashScene, the blades, the library lists) | Not reusable as code: NXE's classes are its own. The library, scanner, launcher, settings, store and file manager underneath (`src/platform/*`, `src/core/*`) are theme-independent and are reused as they are. |
| `plugin/` (SlopGuide), `tools/guide1888.py`, `tools/xur5to8.py` | The 1888 Guide inside the console's own 17559 Guide: scenes converted to XUIB version 8 (the only one 17559 xam reads), its skin per theme (`game:\Guide\<theme>\skin.xzp`, `platform/themes.cpp`) | The mechanism is reusable for an NXE Guide. The conversion works on version 5 scenes; NXE's version is to be read from its files. |
| `src/theme/xbox/` | The Original Xbox theme: its own D3D engine, its own loop, run from `main.cpp` before XUI starts | The model for the folder layout only. If NXE is XUI (likely, as 1888 and 6717 are: question 3), it runs in `main.cpp`'s XUI host as Blades does, not in an engine of its own. |

Also reusable without change: the game library (`core/library`, `platform/scanner`), covers and names (`platform/fetcher`, `core/catalog`), launching, profiles, achievements, settings, the theme switch (`platform/themes.cpp`), and the games' own `nxeart` packages (section 1) for the library's tiles.

## 5. Architecture

```
src/theme/nxe/
  nxe_dash.h / .cpp     the theme's entry point; later its custom classes with behaviour
                        (what blades1888.cpp is for Blades)
  nxe_classes.inc       generated stand-ins (tools/gen_classes.py on tools/nxe_classes.json)
  *.inc                 screens, as Blades' are split (library, settings, ...)
src/platform/resources.cpp   LoadDashboardNxePack(): the pack's packages, scenes upgraded only if needed
src/platform/main.cpp        "nxe": load the pack, register its classes, run its first scene in the XUI host
tools/nxepak.py (or themepak.py --nxe)   the importer's step: NXE's modules -> Themes\nxe.pak
importer/                    a new optional set "nxe" in make_manifest.py / manifest.json / pipeline.py
```

The theme id stays `nxe` (`platform/themes.cpp`), marked unavailable until its dashboard runs. If its files aren't there, SlopDash says so and runs Blades, as the Original Xbox theme does.

## 6. Screens, in order

Each named only as far as the files are known; the scenes' real names come from NXE's dash.xex.

1. **Load and show the first scene.** NXE's main scene and skin from the pack, with stand-ins, on screen, controller navigating. The first milestone, as Blades' 0.0.12 was.
2. **The channels and their tiles** (the "My Xbox" channel the XDK names): the main navigation, with the disc-in-tray slot filled from the game's own `nxeslot.jpg` and its `nxebg.jpg` behind.
3. **The game library** (NXE's own game list screen, whichever scene dash.xex has for it): filled from SlopDash's library, launching through `platform/launcher`.
4. **System settings**: NXE's own screens over the same settings Blades' Console Settings change (`platform/xconfig`), with System > Themes back to Blades.
5. **The Guide**: NXE's hud / huduiskin in the console's Guide, through SlopGuide, after the dashboard works.
6. **Avatars**: in the first version (the user, 2026-11-03: "Avatars are a functional aspect of NXE, they should be included"). After the channels work; how they're drawn depends on what NXE's files and the console's system code provide (the XDK has the XAvatar* docs but no avatar library).

## 7. Risks

- **NXE may not be all XUI scenes.** Its channel motion or avatars may be code in dash.xex or xam, as the Original Xbox dashboard's 3D was code. What's code has to be read from the disassembly (as Blades' view transform was from 1888's), which is slower than scenes.
- **XUI version.** If NXE's scenes use a version or class layout the XDK's runtime (21256) refuses, they need an upgrade step like `Upgrade1888` (or a down-conversion, the reverse of `xur5to8.py`).
- **Custom classes:** Blades had 303 (14 with stored properties); NXE may have more. The stand-in generator handles any number, but each class with behaviour is work.
- **The system update route** depends on `xexpatch.py` patching NXE's xam, which fails today for 6717's.
- **Memory:** 6717's dash.xex is 4.4 MB; NXE's size is unknown. SlopDash also holds the library and XUI. To measure once the files are in.
- **Avatars:** the title-side API's library isn't in the extracted XDK; the console (17559) has its own avatar system, which may or may not match what NXE drew.
- **Online-only screens** (Marketplace, Netflix, parties...) are shown as shipped and inert offline, as Blades' are.
- **Where the files sit on the PC.** `Assets/` is committed while the repo is private (`.gitignore`); NXE files must not go there. The test copy belongs in `ImporterAssets/input/nxe` (git-ignored), as 1888's and 6717's do.

## 8. Open questions for the user

1. Which NXE build should the theme recreate? The user asked for the most capable, feature-rich one (2026-11-03). Recommended: the last update before the Kinect redesign (2.0.9199, June 2010), unless the user prefers the Kinect-era 2.0.12611+, which keeps NXE's layout but restyles it. Waiting on which files the user has.
2. In what form do you have it: loose files from a console's flash (dash.xex, xam.xex, hud.xex, huduiskin.xex...), a system update package (`$SystemUpdate\su20076000_00000000`), or both? Please put a copy in `RetroDash\ImporterAssets\input\nxe` (git-ignored) so it can be read. Nothing NXE-era is in the project folders now.
3. (Answered by the files once in hand) Is the NXE dashboard's UI XUI scenes inside dash.xex, as 1888's and 6717's are?
4. (Files) Are its resources XUIZ packages, and does it use other packages outside dash.xex (on flash or the hard drive)?
5. (Files) Which locator transports do its scenes use (`common://`, `sharedres://`, others)?
6. The importer's README names `ClaudeApps\Xbox Backup` as the source of 6717's dash.xex. That folder is outside the ones I may open: does it hold an NXE dashboard too? If so, copy it into `ImporterAssets\input\nxe`.
7. ~~Avatars~~ Answered 2026-11-03: included, they're a functional part of NXE.
8. ~~Optional in the importer~~ Answered 2026-11-03: yes, like the Original Xbox theme.
9. ~~Its own Guide~~ Answered 2026-11-03: its own Guide (hud / huduiskin through SlopGuide).
