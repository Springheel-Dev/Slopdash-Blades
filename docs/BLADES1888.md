# Blades (launch) theme: the 2.0.1888 dashboard and Guide

The goal is to recreate the Xbox 360 system as it shipped in November 2005 (2.0.1888): the Blades dashboard, the Guide, and xam's own screens (sign-in, gamer card, notifications...). The user decided this on 2026-10-09.

Rules (the user's):
- **Sources:** only 1888's own files (the user's `Assets/MicrosoftMajorDevBuild 2.0.1888.0`) and the user's xam.xex teardown (`xam.xex UI Teardown.html`, `xam_xui_data/`), which is the design reference for every xam part. **Nothing comes from the 6717 theme**, neither its data nor its behaviour. The 6717 theme stays separate and unchanged.
- RetroDash ships none of these files. On the console they sit in `Hdd:\RetroDash\Themes\blades1888\` (one folder per theme; the user approved it on 2026-10-09).
- Offline first, as for the whole of RetroDash.

## How it runs
- `src/platform/resources.cpp` reads each 1888 module from the theme folder, unpacks it in memory and upgrades every scene for the XDK's XUI runtime (`src/core/xur.cpp`). 1888's XuiControl lacks NavTabForward/NavTabBackward, so its Text, PointSize and ImagePath bits move up by two. The test (`tests/test_xur.cpp` + `tools/xur1888check.py`) shows all 241 scenes identical after conversion.
- The dash skin (`dash.xex#dashuisk/skin.xur`) is the default skin. The Guide family (hud, signin, xam's hudbkgnd/notify, the other xam apps) draws with **huduiskin** (138 visuals, many with the same names as the dash skin's but a different look). It's loaded as a second skin under a visual prefix, and those screens get that prefix (`XuiElementSetVisualPrefix`).
- Classes: `tools/blades1888_classes.json` (learned from all 1888 scenes; HUDScene and XuiGamerCard match the teardown's own registration tables) becomes `src/theme/blades1888_classes.inc` (stand-ins). RetroDash's own versions of the classes with behaviour are in `src/theme/blades1888.cpp`.

## Inventory (1888 module -> scenes -> status)
| Module | What it is | Scenes | Status |
|---|---|---|---|
| dash.xex: dashmain | the blades, boot and open/close animations (`nOpen` 2nd level with `_2ndLevel_Sounds`; `nOpenFull` 3rd level with `_3rdLevel_Sounds`; `nClose`, `nCloseFull`; Boot*, nBlink) | 1 | boot (BootGames) and Open/OpenFull/CloseFull/Close played by RetroDash's DashMainScene (0.0.84-0.0.85); a screen hides the blade's content, header and legends while it's open |
| dash.xex: gamesbla, mediabla, live | blade contents, signed in/out (live: liveSignedInNLUI offline) | 21 | shown (0.0.82) |
| dash.xex: games, arcade, botd | Games: details, achievements, demos/trailers; Arcade library | 21 | opens (XUI); library data: to do |
| dash.xex: consoles | System > Console Settings (display, audio, language, clock...) | 30 | opens; real settings: to do |
| dash.xex: memory | System > Memory | 12 | opens; to do |
| dash.xex: network | System > Network Settings | 27 | opens; to do |
| dash.xex: dashcomm, download | Computers / Media Center setup | 20 | to do |
| dash.xex: music, pictures, videos, dvd | Media blade players, DVD | 36 | to do |
| dash.xex: oobe | Initial Setup (Tab5) | 6 | to do |
| dash.xex: accountm, dashmark, signupbo | Xbox Live account, Marketplace (online only: shown as shipped, inert offline) | 35 | as shipped |
| dash.xex: dashskn1/2, neon | blade skins, neon | 2 | loaded with the skin |
| xam.xex: hudbkgnd | the Guide's blade background and slide-in (ClosedToHalf, HalfToClosed..., HUD_open/HUD_close sounds) | 1 | hosts apps (Closed/Half/Full from the app's HUDScene OpenType; legends from it; clock, gamertag) (0.0.83-0.0.89) |
| xam.xex: gamercrd | the gamer card (Normal/Macro/Mini) | 1 | offline layout; Macro applied after the scene starts (0.0.88: matches the teardown's numbers); gamerscore/games/achievements read fails (1627) |
| xam.xex: notify | notification pop-up (NotifyPopupScene) | 1 | to do |
| xam.xex: mplayer, shrdres | media player sounds; shared images (`sharedres://`) | - | shrdres loaded |
| hud.xex + huduiskin.xex | the Guide: MainMenuSignedIn/Out, Options*, SkinSelect, MiniMediaPlayer... | 17 + skin | to do |
| signin.xex | Sign In (signin1/2/4, UserList, status, passcode, join, inspad) | 8 | signin1 + UserList in the Guide blade; A signs in; X on a blade signs out (0.0.85-0.0.87). To do: status, signin2/4, Create New Profile |
| createprofile.xex | Create Gamer Profile | 3 | to do |
| gamerprofile.xex | gamer profile, gamer tile, preferences | 15 | to do |
| friends.xex, voicemail.xex, quickchat.xex, feedback.xex | Xbox Live social (online only) | 22 | as shipped |
| vk.xex | virtual keyboard | 4 | to do (needed by profile creation) |
| deviceselector.xex | storage device selector | 2 | to do |
| minimediaplayer.xex | Guide's media player | 8 | to do |
| marketplace.xex, updater.xex | online / system update | 29 | as shipped |
| bootanim.xex | boot animation (audio only; the visuals are code) | - | to do |
| mfgbootlauncher.xex | factory launcher | - | doesn't unpack (not needed) |

## The Guide (system-wide, user's decision 2026-10-09)
The console's own Guide code (xam 17559) runs underneath; everything it draws is 1888's. `tools/guide1888.py` builds `Guidelades1888.xzp`: 1888's hudbkgnd (the blade), hud screens, notify, GamerCard, the Guide skin renamed `B8_*`, and 1888's art, all converted to XUIB 8. RetroGuide (0.16+) then:
- loads the skin beside 17559's and rebuilds xam's frame once after start-up (`Rebuild1888`: the frame is made at Guide start-up, before DashLaunch loads the plugin). It destroys `HUDRootScene` and calls xam's own `816929B8` again, so the frame comes from the package;
- in xam's scene creation (`817C4A58`, hooked) hands over 1888's `hudbkgnd`, `notify`, `GamerCard` and, for hud's `GuideMain`, `MainMenuSignedIn/Out`.
17559's frame code needs `DateTimeTextId`, `imgPlayTimerIcon`, `GamerPic`, `Gamertag`, `Legend` (A..Y Button/Text), `Spinner`, `ErrorHUD`/`ErrorHostElement` and `AppHostElementId`. The 17559-only ones are there but off-screen. Its card code needs `richPresenceText` and `consoleTypeImage`, which are added, hidden. Its transitions use 1888's frame names. Test list: `docs/TEST_1888.md`.

## Where the Guide sits on screen (from 1888's own code)
The teardown gives the Guide's layout inside its 1120x770 canvas. How that canvas sits on the TV is 1888 xam's view transform: `sub_818D0248` in the 1888 xam disassembly (`Assets/Guidelines .txt`). It scales uniformly by the render target's height / 770 (the constant at 8187125C is 1/770). It moves x by a value set in `sub_818D0CF0` from `XGetVideoMode`: -40 pixels on widescreen, -60 on 4:3 (constants 818713B0 and 81871388). It doesn't move y. In 17559's 852x480 Guide canvas that's a scale of 480/770 at (-26.7, 0) (`tools/guide1888.py`); RetroDash's own Guide host does the same (`PlaceGuide`).

## Where each value comes from (audit, 2026-10-09)
| What | 1888 source |
|---|---|
| Dashboard on the TV | dash.xex `920A41E0`: x scaled by width / 1120, y by height / 660, moved up 64 px per 720 lines; a 960-wide target gets 960/1120 by 720/770 (`main.cpp FitLaunchDash`) |
| The Guide on the TV | xam `sub_818D0248` / `sub_818D0CF0`: height / 770 uniformly, x -40 px (widescreen) or -60 (4:3) |
| Guide clock | xam `818CFAC0`: `XamFormatTimeString` (export 487) on the local time; 17559 xam does the same (`816932D8`) |
| Boot sequence | dash.xex `920A5800`: retail flags (XConfig user 12): 0x40 clear: BootOOBE; otherwise, with no launch reason, 0x4: BootLive, else BootGames |
| Sign In rows | signin.xex `90107380`, `90102140`, strings 14/15/35: line 1 gamertag; line 2 "Xbox Live" if the profile has an online XUID; line 3 "HDD" or "MU" (USB shows MU: user's choice) |
| Gamer card layout | xam `819A2788`: online or offline base by the profile's status flag (the one naming the "Online"/"Offline" frames) |
| Themes | RetroDash's own (a theme loader): the last entry of Console Settings, a button like 1888's nine (x 146, 44.8 apart); the Themes screen is the 6717 theme's, shared |
