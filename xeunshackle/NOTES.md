# XeUnshackle in the dashboard (exploration branch)

**Private branch only.** XeUnshackle (github.com/Byrom90/XeUnshackle, v1.03,
commit b36046f) has no licence, so its author keeps all rights. It is here to
explore an idea, never to be published without his permission. `Common/` is
Microsoft's ATG sample framework; `Media/` holds cOz's DashLaunch builds.

## The problem

After XeUnshackle's screen (the CPU key etc.) is closed with Back, it calls
`XLaunchNewImage(XLAUNCH_KEYWORD_DEFAULT_APP)`. Between that and DashLaunch
starting the next title (its plugins load "on the next executable load") the
screen is black for 12-16 s when Back is pressed straight away. SlopDash's own
part after that is about 4 s to its loading screen, 8 s to the menu. Pressing
Back late (the screen left up for a minute) gives 4 s / 8 s from the press.

Tried, no change: SlopDash's title ID, its XEX packing, the plugins at boot
(Xbdm, ThreeSixty), XeUnshackle's exit moved to its own thread with its audio
stopped first.

## The idea

One program instead of two: XeUnshackle's exploit set-up, then its video and
info screen while SlopDash's start-up (theme pack, scenes, library) loads
behind them, then the dashboard straight away on Back, with no title switch.

## Open questions, in order

1. Is the 12-16 s the title switch itself? Stamp the moment Back is pressed
   (GetTickCount to a file) and compare with SlopGuide's and the loader's logs.
   If the time is the system's own start-up, a merge wouldn't remove it.
2. Plugins: with no title switch DashLaunch doesn't load them (SlopGuide,
   ThreeSixty, 360Sync). Can the merged program load SlopGuide itself? From
   SlopDash it failed (a title's XexLoadImage of the system DLL failed; a
   system thread it created never ran). XeUnshackle has the hypervisor patched.
3. The title: XeUnshackle runs as the dashboard (title ID FFFE07D1, version
   2.0.17559); SlopDash is FFFF07D1 and SlopGuide waits for that ID.
4. Size and memory: SlopDash's image is 5.3 MB (0x82000000 up); XeUnshackle's
   video is a 3 MB section. Both in one image.
5. Returning from games: DashLaunch's Default must still start the dashboard
   (the normal SlopDash) without running the exploit again.

## What's built (2026-11-10)

`xeunshackle/build-merged.sh`: one XEX, `build-merged/payload/default.xex`.

- XeUnshackle v1.03 + the ATG framework, as `build.sh`.
- SlopDash's sources (RetroDash/src/*.cpp), compiled with `-Dmain=SlopDashMain`
  so the merged XEX's entry point stays XeUnshackle's `main`.
- `integration.cpp`: a pre-load thread that reads the theme pack and library
  cache from disk while the video plays (the system's disk cache keeps them,
  so SlopDash's start-up reads them from memory).
- `AtgApp.cpp` patched: `Application::Run()` checks `g_atgExitRequested` and
  releases the D3D device before returning (so SlopDash can make its own).
- `XeUnshackle.cpp`: Back sets `g_atgExitRequested` instead of calling
  `XLaunchNewImage`. After Run returns, `main` calls `SlopDashMain()` in the
  same process — no title switch.

The merged XEX keeps XeUnshackle's `AppConf_SectRes.xml` (title ID FFFE07D1,
version 2.0.17559): the exploit needs them.

## Open

1. First console test: does the ATG → SlopDash hand-over work at all? If it
   does, is the Back → dashboard time under 5 s? (If so, the 12-16 s black
   really was the title switch.)
2. SlopGuide, ThreeSixty and 360Sync aren't loaded: DashLaunch only loads
   plugins on a title switch, and there isn't one. SlopDash would need to
   load SlopGuide itself (it couldn't before: a title can't XexLoadImage a
   sysdll. XeUnshackle runs with the HV patched — may succeed now).
3. The merged XEX is `BadUpdatePayload/default.xex`. When SlopDash later
   launches a game and the game exits, DashLaunch's `Default` fires: it
   still points at the normal `SlopDashLoader.xex`, so the exploit isn't
   re-run. Good. But if a user sets `Default` to this merged XEX, the video
   and info screen replay every exit — don't.
4. The pre-load reads `hdd:\SlopDash\cache\blades1888.upgraded.pak` and the
   library cache. With no HDD symlink made yet (SlopDash does it in main),
   `hdd:\...` would fail. integration.cpp sets the symlink itself first. (To
   check it still does on the merged build.)

## Build

`bash xeunshackle/build-merged.sh` (the XDK beside the repo, as for SlopDash).
