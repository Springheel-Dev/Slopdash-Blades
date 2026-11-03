# SlopDash roadmap

Agreed with the user on 2026-10-13. Nothing here is built yet unless marked.

## Next, when the user says (2026-10-15)

- **Nothing left of 17559** (the user's words: "completely vet the entire application for 17559 related code ... I don't want to find any dark corners where it still persists"). Audit everything the user can see, in SlopDash and SlopGuide, for 17559's own scenes, visuals, text or behaviour, and replace each with 1888's (its system files are in `Assets/2.0.1888.0FS/1888.FS`). Found so far:
  - **The keyboard** (XShowKeyboardUI: RetroAchievements' sign-in, Add Repo, Rename) is 17559's, dropped into the 1888 Guide blade: tiny, its right column spilling out of the blade. 1888's own is `vk.xex`; SlopGuide already swaps Create Profile and the device selector for 1888's scenes the same way.

## Now: the user's list (2026-10-15, from using the console)

1. Games blade: remove Played Games. *(done)*
2. Marketplace blade: images on the buttons. *(done: 1888 icons on the tiles; pictures still empty)*
3. Xbox Live > Marketplace: the "xbox live" text in the blade moves slightly. *(done: eased while it moves, not after it lands)*
4. Marketplace > Xbox Live: the blades on the right shift slightly. *(done: right tabs turn 0.2 degrees a tab, as 1888's)*
5. Into Console Settings: images overlap, slightly mangled. *(done: the current-setting text drawn twice is gone; the description starts at the top)*
6. Into Display (and every screen one level down): the blades take a few seconds to peel away. Fix for all. *(done)*
7. Console Settings: remove the "Current Setting" text. *(done)*
8. Into HDTV Settings the blades come back: blades only on the main menu, every sub-menu keeps the previous one's look. *(done)*
9. Into Family Settings: mangled transition. *(done: clean on the console; likely the stand-in handle bug below)*
10. Into Memory: transition not right. *(done: clean on the console, no hitches)*
11. Storage devices pane: higher-definition hard drive and USB icons. *(done)*
12. Network Settings: Join a Service (was Join a VPN) above Edit Settings. *(done)*
13. Network Settings: remove Restore to Factory Defaults. *(done)*
14. Network Settings: Edit Settings' network details in the Network Settings screen's text panel. *(done)*
15. Media blade: Applications above Music. *(done)*
16. Media blade: Pictures and Video as one entry, "Media". *(done)*
17. Media > Applications: icons for the applications (fetch them). *(done: XboxUnity icons)*
18. Games > My Arcade Games: the blades peel away too slowly. *(done)*
19. My Arcade Games: remove the last-played game. *(done)*
20. Emulators with none installed: "No emulators found." only. *(done)*
21. Games blade: the emulators' description wraps badly, using too little of the space. *(done)*
22. The gamer card (A on it, any blade) opens 17559's: replace with 1888's or 6717's (the user's go-ahead for this part of the 17559 purge). *(done: 1888's Gamer Profile in the Guide; B closes it, no bare X / Y)*

Also from the user (2026-10-15): the selected blade's label hides while a screen opens or closes over the blades *(done)*.

## Next: the user's list (2026-11-03)

1. **Trainers on and off, simply.** Switching a trainer on and off is awkward. In the game menu's Trainers, Y ("start with the game") should just say On / Off for the trainer and switch it, nothing more. *(done 2026-11-03, checked on the console: every trainer row says (On) or (Off), Y reads Turn On / Turn Off for the highlighted one and switches it)*
2. **Launch games straight from the Game Library.** Games can't be launched at present without going into another menu. One button in the library (whatever the view) starts the highlighted game; the game menu stays on its own button. *(built 2026-11-03: A starts the game in every view, X opens its menu, Back refreshes; the legends say so. Still to check on the console: A starting a game)*
3. **File Manager names title ID folders.** A folder named by a title ID (`Content\0000000000000000\<TID>`, `Cache`, `Trainers\<TID>`, `cache\<TID>` and so on) shows the game's name beside it, from SlopDash's library and the catalog, so it's clear which game's folder you're opening.
4. **The "xbox live" label on its blade tab sits too high** (the user, 2026-11-02), compared with the other tabs' labels: to check against 1888's own files before moving it, then retake the README's blade screenshots (01-05).

## Bugs

- **RetroAchievements screen: the way back.** *(fixed in code 2026-10-15, blades1888.cpp Returning / ReturnFocus: still to check on the console)* B from it put the focus on the gamer card first, the blade closed, then the focus jumped back to RetroAchievements (blades1888.cpp: g_openedFocus and kRefocusTimer); the store's and the game menu's list screens open the same way (OpenFromBlades) and likely do the same. 1888's own screens (Console Settings) come back to their button directly.
- **Leaked system threads** *(fixed 2026-10-15)*: SlopDash's own Guide automation made a system thread at each start, suspended and never run; system threads outlive the title, so each relaunch left one more (20 by the afternoon). The automation never worked (the tools use SlopGuide's): removed.
- **Stand-in properties dropped after a while** *(fixed 2026-10-15)*: stand_ins.cpp told XUI handles from instance pointers by size (< 0x00100000); a handle's reuse count passed that after a few dozen screens, and every new screen lost its properties (Console Settings came up without its descriptions).
- **Cover Flow, a game with no cover and no icon** (homebrew 360sweeper): the middle is empty. *(fixed in code 2026-10-22: every view's game icon falls back to a picture beside the game, then the title's tile from another of its packages, then 1888's games icon (arcade: its joystick one); still to check on the console)*

## In progress

- **Built 2026-10-15, checked on the console:** the Add Repo page's tickboxes (ConsoleMods' repo off until ticked, nothing plumbed in); the Game Library views clipped to the blade's face (the blade-as-mask rule); the library's second look (xdb and XboxUnity: Original Xbox official names and covers, homebrew covers; parsers tested on the PC against real responses).
- **Homebrew store (Marketplace blade):** HTTPS, 7z unpacker, and the store screens (2026-10-14): each tile's shelf with item details, install (A twice), Active Downloads with cancel, Add Repo (keyboard) / remove, Aurora-only and unsupported items with a red warning. Still to do: test an install on the console (needs the user's go-ahead), SlopDash's own themes repo, update checks for installed items.
- **File Manager** (the Marketplace's third link): browsing drives and folders works (2026-10-14, also from System > Memory). Copy, move, rename and delete built 2026-10-22 (Y: Options on an entry; X: Paste into the folder on screen; a thread of their own with the percentage shown; the softmod's BadUpdatePayload, launch.ini, SlopDash's own folder and files and the BadAvatar profile's content protected). Still to check on the console.

## Getting into games faster

- **Jump by letter** in the Game Library (LT / RT to the previous / next letter).
- **Favourites:** Y on a game pins it; a Favourites entry at the top of the Games blade.
- **Resume last game:** one press from the Games blade (SlopDash already keeps the last-played title).
- **Sort and filter** the library: name, last played, recently added, type (360, Original Xbox, Arcade, homebrew).
- **Remove Played Games from the Games blade** (user, 2026-10-14).

## Console management

- **Power menu** *(done 2026-10-14)*: System > Console Settings > System Info, Y Power: Restart Dashboard, Restart Console, Turn Off Console (the console's own box).
- **Temperatures** in System Info *(done 2026-10-14)*: CPU, GPU and memory, live (every 2 s). The fan isn't shown: no documented way to read its speed.
- **Low-space warning** *(done 2026-10-14)*: a toast when the hard drive has under 2 GB free (10 s after start, then every 10 minutes); System Info says "(Almost Full)".
- **Network info** *(done 2026-10-14)*: IP address and the debug connection (XBDM) in System Info. FTP isn't shown (no FTP server runs alongside SlopDash).
- **Join a Service** in Network Settings (renamed from Join a VPN, 2026-10-17): the placeholder entry is in *(2026-10-14: 1888's unused Windows Connect Now row, "Coming Soon")*; XLink Kai only (Insignia taken out 2026-10-22: original Xbox only); pressing it says "XLink Kai: In Progress" until it works end to end. Still to do: find Kai's engine on the network, test a system link game through it (see the notes below).

## Content

- **Updates for installed homebrew** *(done 2026-10-14)*: the store records each install's version; a shelf marks items (Installed) or (Update) when the repo has another version, counts the updates, and A says "update". Items installed before the records (or by hand) show as Installed when their own folder is there, without a version.
- **Rescan when storage is plugged in** *(done 2026-10-14)*: when the USB drive comes or goes, the library is scanned again in the background (an open Game Library follows) and a toast says "3 New Games Found". Still to check with a real stick: the notification and the toast on screen.
- **Title updates and DLC per game** *(done 2026-10-14)*: the game menu's Downloadable Content and new Title Updates list both drives' packages, (On) or (Off); A switches one (moved to SlopDash's own folder on the same drive and back), X deletes. Tested with a dummy file (the console has no title updates or DLC): still to see a game pick up a real title update.
- **Screenshot browser** (Media > Pictures) *(browsing done 2026-10-15)*: 1888's own Pictures screens work: the sources (a Screenshots row added; Computer can't connect), a source's thumbnail grid with "1 of 3", and the full-screen viewer (LB/RB, slideshow, shuffle, repeat, rotate; the controls fade after 4 s), each picture whole at its own shape. Pictures load no bigger than shown. Taking screenshots in a game built 2026-10-22: the Guide keeps the screen as it opens, the recorder panel's Screenshot tile (after Stop) saves it full size as a JPEG to Hdd:\SlopDash\Screenshots\<TID>\, read by Media > Pictures > Screenshots and the game's own Screenshots. Still to check on the console: whether the kept screen is clean of the Guide.
- **Game saves and trainers in the Game Library** work: Saved Games *(done 2026-10-14)* list both drives (HDD / USB), Y copies a save to the other drive (asking before replacing one), X deletes. Trainers: still only listed and switched on or off (loading them is the Guide item below).
- **Trainers / cheats in game from the Guide** (SlopGuide is already loaded system-wide): a Guide panel with a tick box per cheat, driving the trainer directly (never through Aurora: the user, 2026-10-22), and the trainer's own Start + Back menu kept from opening. *(built 2026-10-22: plugin/Trainers.inc, Guide1888.inc TrainerScreen, Trainer.xur; export 6's cheat list, the same in all 28 XYZEngine trainers; still to check on the console)*
- **Plugins from the Guide** *(built 2026-10-22)*: SlopGuide loads the other plugins from Hdd:\SlopDash\Plugins.ini; Personal Settings > Plugins switches each (Performance / Debug / Debug Tools). Still to do: the screen checked on the console, Xbdm moved out of launch.ini, per-plugin options (360Sync's start-up toast).
- **Trainers (Aurora's kind)** *(done 2026-10-15, apart from a real trainer in a real game)*: the game menu's Trainers lists the game's trainers (from SlopDash's Trainers\<TitleID> folder; Aurora's packs work as they are), A shows a trainer's cheats to switch, Y has it start with the game. Before the game starts SlopDash loads it as Aurora does (core/trainer.h, platform/trainers.h). Tested on the console with SlopDash's own test trainer: listed, cheats switched, loaded and handed the right cheats. Still to see: a real trainer working in a game (the user's own trainers).
- **Memory scans to make trainers** (user, 2026-10-21): search a running game's memory from the Guide (SlopGuide), as Cheat Engine does: an exact value, then narrow it down as the value changes (bigger, smaller, unchanged, changed); then freeze or set the addresses found, and save them as a trainer for the game (the kind the Trainers list above loads). Built into 360Sync instead (its Trainer tab and plugin 0.6.0, 2026-10-21; SlopTrainer archived). Still to do: results showing on the real console, a fast scan checked with the game paused.
- **RetroAchievements** *(sign-in done 2026-10-15)*, built in the way EmuDeck does it: one RetroAchievements sign-in in SlopDash (Xbox Live blade > RetroAchievements: username and password once, a token kept, never the password), the account's points shown and updated. Handing the sign-in to emulators waits for one that supports it: none of the 42 in the store does (RetroArch's 360 builds are 1.0.0.2, before its RetroAchievements support). Still to do: the profile on the dashboard itself (avatar, points on the gamer card), recent achievements (needs the user's Web API key); a sign-in test with the user's account.
- **Spotify sign-in from the Guide:** an authorisation flow in the homebrew Guide's music area (Spotify's own OAuth, approved on a phone or PC). A full Spotify app is a bigger, later piece.

## Input

- **Keyboard and mouse** (user, 2026-10-21): a USB keyboard to type wherever the virtual keyboard opens (and arrow keys / Enter / Esc to move around), and a USB mouse to point and click on the dashboard and in the Guide.

## Look

- **Customise the blades:** colours, backgrounds (each blade already has a wallpaper slot, Picture_blade), and more.
- **A simulated Original Xbox Guide** (user, 2026-10-18): the original Xbox had no Guide, so make one in its dashboard's style for when the Original Xbox theme is in use: the Guide button opens a green, 2001-style panel (its pods, panels, fonts and sounds, the hilite pulse) instead of 1888's Guide blade. To work out: SlopGuide draws the Guide inside xam with XUI, so either XUI scenes styled like the original's, or the theme's own 3D engine drawn over the game (harder: it runs in the dashboard's title). The same items as the homebrew Guide (sign-in, gamer card, friends, music, the SlopDash items).
- **Marketplace icons** (user, 2026-10-14): thematic icons on the Marketplace blade's buttons and banners: the six shelf tiles (Homebrew Games, Homebrew Apps, Emulators, Dashboards, SlopDash Themes, Other) and the links (Add Repo, Active Downloads, File Manager).

## Optimisation (last, after everything else)

The user, 2026-10-15: optimisation comes at the very end, since later changes can bring new lag. Found so far, to pick up then:

- **Opening a screen from the blades stutters** (the user's report: going into RetroAchievements "lags and its slow"). Its first frame takes about 50 ms, then a few more of 25-40 ms every third frame. Measured 2026-10-15 with D3D's block callback and GPU callbacks: the CPU, inside XUI's drawing, not the GPU. Most screens opened from the System blade do it, 1888's own as well (Console Settings, Network, Themes); System > Memory (the device selector) doesn't. Hiding everything on the opened screen changed nothing, so the cost is in the blades while their "<n>Open" animation starts: suspected, XUI rebuilding the blades' gradient-filled shapes (outline and gradient texture, on the CPU) as they change size. Ruled out: the list screens' own set-up (12 ms, in an earlier frame), the log (now written by its own thread).
- **The blades' background redraws a gradient texture every frame** (BladeSkin's BG_animation animates its stops): XUI frees the old texture each frame, which waits for the GPU to finish the frame before. Harmless at 60 fps today; worth knowing.

## Dropped

- Clock on the blades, tray from anywhere, remember the last blade (2026-10-13).
- Higher-resolution dashboard assets (2026-10-13, for now).
- "Link" in the VPN list (2026-10-13, for now).

## Notes on the harder items

- **Trainers in game:** a plugin that patches the running game's memory, as Aurora's trainer support does. Offline or single-player only: patching a game on a live service risks a ban.
- **Services (Join a Service):** checked 2026-10-17.
  - *XLink Kai* tunnels system link: its engine runs on a PC, Mac or Raspberry Pi on the same wired network and picks up the console's system-link traffic; the console only needs a wired connection (the 360's wireless adapter isn't supported for system link) and, for anyone over 30 ms away, DashLaunch's `pingpatch` (Network section). Arenas are joined in the engine's web UI; in the game, System Link. The engine isn't something the 360 can run: SlopDash can check the console is ready (wired, pingpatch) and guide the setup. Aurora's Nova LiNK must be off (it interferes); SlopDash has nothing like it. (teamxlink.co.uk Xbox 360 / RGH setup guides)
  - *Insignia* (Xbox Live 1.0 revival, DNS redirect to its servers) is original Xbox only. In Sept. 2025 it began researching original Xbox titles played on a 360, and native 360 titles only after Microsoft ends 360 Live; it advises against pointing a 360's DNS at it. Nothing to connect yet: a Coming Soon entry. (insignia.live/guide/connect, Wikipedia)
  - *Tailscale* has no Xbox 360 client: a WireGuard implementation on the console (large) or a subnet router on the user's network.
- **RetroAchievements:** it has no Xbox 360 support of its own. Building it, as EmuDeck does, means the sign-in is SlopDash's and the achievements come from the emulators that integrate rcheevos.
- **Spotify:** Spotify has no device-code sign-in, so the flow is OAuth with PKCE: the Guide shows a link / QR code, the user approves on a phone or PC, and the console receives the token. Playing audio on the console in a later full app needs Spotify's playback SDK terms to allow it: to check when that work starts.
