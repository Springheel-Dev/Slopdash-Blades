# NXE slots and the game library: working notes

Branch `nxe-slots` (worktree `.worktrees/nxe-slots`). Code: `src/theme/nxe/nxe_slots.{h,cpp}`, `src/theme/nxe/nxe_library.{h,cpp}`. Every address is in the user's 2.0.9199 dash.xex (load address 92000000); the code comments cite them step by step. Nothing from the 9199 files is in git: the strings are read from the user's pack at run time (`dashcomm#dashStrings.xus`, `arcade#Strings.xus`, by index, `XuiLookupStringTableByIndex`).

## How to read dash.xex again (scratch only, delete afterwards)
1. `tools/xexres.py` `xex_image` on `Assets/SystemUpdate_9199/Files/$flash_dash.xex`; set every PE section's PointerToRawData to its VirtualAddress (and SizeOfRawData to max(virtual, raw)); write it out as an .exe.
2. `MSYS_NO_PATHCONV=1 dumpbin /disasm /section:.text <exe>` (from Git Bash the `/` switches need MSYS_NO_PATHCONV).
3. Helpers worth rebuilding: a lis+addi / lis+load reference map (dumpbin prints `addi r3,r11,-25440 ; 9CA0h`: take the decimal, it's signed); the XuiRegisterClass (92184738) calls with the XUIClass stores at +64h name, +68h base, +70h proc, +74h create, +78h destroy; import thunks: the thunk's first word is 01LLOOOOh (lib 0/2 xam, 1/3 xboxkrnl, ordinal), names from `dumpbin /headers` on the XDK's xapilib.lib / xboxkrnl.lib.

## The C++ class pattern
Every dash class registers the same object proc (9213D298): it calls the C++ object's vtable slot 1, the message handler. CreateInstance: `operator new` (92144098), the constructor (sets the vtable), +4 = the XUI handle.

| Class | Registered | Create | Size | Vtable | Handler |
|---|---|---|---|---|---|
| GamerCardSlotContainerScene | 922DEAAC | 922DE510 | 16 | 92029E44 | |
| GamerCardSlotScene | 922DEB44 | 922DE590 | 2128 | 92029F04 | 922E0688 |
| GamesSlotScene | 922DEBDC | 922DE610 | 72 | 9202A0C8 | 922E0D60 |
| HdDvdTraySlotScene | 922DEC74 | 922DE690 | 24 | 9202A128 | 922E1118 |
| SettingsSlotScene | 922DED0C | 922DE710 | 148 | 9202A16C | 922E1430 |
| TraySlotScene | 922DEDA4 | 922DE790 | 1088 | 9202A1C0 | 922E1D90 |
| VideoSlotScene | 922DEE3C | 922DE810 | 544 | 9202A1FC | 922E2088 |
| MediaCenterSlotScene | 922DEED4 | 922DE890 | 24 | 9202A25C | 922E2248 |
| MediaroomSlotScene | 922DF05C | 922DE950 | 16 | 9202A2E4 | 922E2818 |
| MusicSlotScene | 922DF124 | 922DEEF8 | 16 | 92029DBC | 922DE138 |
| PhotosSlotScene | 922DF1BC | 922DEF70 | 16 | 92029DC4 | 922DE1B8 |
| SolutionsSlotScene | 922DF2CC | 922DF1E0 | 20 | | |
| ArcadeFilterScene (on RomeRootScene) | 9226A6C4 | 92269E08 | 3224 | 92020400 | 922694E8 |
| TitleDetailsRomeScene (on RomeRootScene) | 9226A874 | 92269F90 | 4432 | 92020468 | 922694E8 |
| Arcade::CollectionFilterPanel | 9226A464 | 92269C18 | 3272 | 920212B8 | 922694E8 |
| CollectionFilterList (XuiList) | 9226A4FC | 92269C98 | 16 | | |
| RecentGamesPanel | 9226A594 | 92269D10 | 3252 | 92021410 | 922694E8 |
| RecentGamesList (XuiList) | 9226A62C | 92269D90 | 16 | 920203D4 | 92269440 |

The arcade switch 922694E8 calls virtuals: +10 GET_SOURCE_TEXT, +14 INIT, +1C MSG_RETURN, +20 press, +24 / +28 notifies 4 / 2, +2C TIMER, +30 / +34 TRANSITION_START / END.

## What the strip / epix side must do (not this area)
- **Create each slot scene** with init data `NxeSlotInit` (nxe_slots.h: +0 a pointer, open; +4 description; +8 description2, when the scene file's flags have 20h, 922D2F18).
- **Send `kNxeSlotFocus` (08000100h) / `kNxeSlotKillFocus` (08000101h)** to the slot scene when the strip's focus comes to it and leaves (922D24A0, via 922D4350).
- **A on GAMES_LIBRARY** (EcNavToGamesLibrary): call `NxeNavToGamesLibrary(from)` (nxe_library.h).
- **A on the KeyDown slots** (Disc in Tray, Gamer Card): the key goes to the slot scene as XM_KEYDOWN (TraySlotScene handles A / START / FAh).
- **The Rome strip's panel insert** (92491330): `SetNxeRomeInsertPanel(fn)`. Until then the library's panels are plain children of the Rome scene, unlaid out (logged "no Rome strip yet").
- **The legend** (A/X/Y texts): TraySlotScene sets it through 922C3BC8 (A 97 "Select", X 125 "Eject", Y 126 "Game Details"). Not done: the legend is the strip's.

## Built
- Base slot (922E25C8...): background / icon brushes from slots.xzp, GET_SOURCE_IMAGE 0 / 20 / 21, Focus timelines, DESTROY.
- MusicSlotScene, PhotosSlotScene, VideoSlotScene (images and description only), MediaCenterSlotScene, SettingsSlotScene ("%s free"), GamesSlotScene (the profile's last-played games' box art from the fetcher's covers), TraySlotScene (disc kinds, tray, texts, nxeslot.jpg from the disc's `NXEArt`, A).
- The library: `NxeNavToGamesLibrary`, ArcadeFilterScene (panels 0 Recent Games, 1 Collections), RecentGamesPanel and RecentGamesList over `Games()`; Y (legend_y) plays through `LaunchGame`; A opens TitleDetailsRomeScene (a stand-in yet).
- Test hook: `nxe.test.scene=<package>#<file>` in SlopDash.ini (with `nxe.test=1`).

## Open (carry on here)
1. TraySlotScene: X (922E16D0) and Y (TitleDetailsRomeScene for the disc, 922E1BBC); audio CDs (kind 7) and DVD video (4-6; A starts kind 5 through 921F68C0); the meaning of xam export 419's kinds is taken from the strings 9199 shows for them; the init's +0 word.
2. GamesSlotScene: 92271C50-like "on the console" check is SlopDash's library by title ID; the sign-in notifications aren't listened to (a changed XUID is).
3. SettingsSlotScene: what the device record's first field (formatted into "%s free") is; here SlopDash's free space of hdd: / usb:.
4. VideoSlotScene: the newest video download (timer 100, 922E1F60) not rebuilt.
5. Not rebuilt at all (stand-ins): GamerCardSlotScene (922E0688, avatar, Latest Games, gamerscore), GamerCardSlotContainerScene (922DF650), HdDvdTraySlotScene, MediaroomSlotScene, SolutionsSlotScene (the last three are conditional and hidden offline).
6. Library: CollectionFilterPanel / CollectionFilterList; TitleDetailsRomeScene and its panels (TitleActionsPanel, 250x_metaAchievements, TitleLeaderboardPanel); RecentGamesList text iData 1 (vtable +28) and the arcade check 92278EA0; what 92271C50 admits.
7. 9199's active user (92800DF8) is taken as the first signed-in profile.
