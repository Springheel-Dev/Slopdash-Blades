# New Xbox Experience (NXE) theme: plan

## Status (kept current)

The user (2026-11-04): work through to a fully functional NXE build, stopping only for a console test that decides the way on, or a real blocker.

**Done**
- The 9199 files read; the schema from dash.xex's own code (`tools/xuicode.py`); all 312 scenes decode.
- `nxe.pak` (`tools/nxepak.py`); `LoadDashboardNxePack`; `controlpack://`.
- XuiPerspectiveScene, checked on the console (test 1: the floor recedes).
- XuiVariable.
- XuiShader, single-shader path (`388f004`, `48b78b9`): checked on the console in test 3. The ripple rings draw and animate in perspective where the white wedge was.
- main merged in (442a8f6).

**Read, not built yet (2026-11-04)**
- **The home page.** DashBkgnd's XM_INIT (`921433E8`) creates it through the epix manager (a singleton at `92838B10`). `922CD088` parses `emb_homepage.xml` and loads `homepage#homepage.xur`, whose scene is `CEpixHomePageScene` (registered at `922C4D80` on MobyRootScene; C++ vtable `920293BC`, messages at `922D8B58`). After that it loads `controlpack://LegendScene.xur` and `DashWaiting.xur`.
- **The channel strip.** MobyRootScene (registered at `924894D0` on XuiPerspectiveScene; vtable `920B0F40`, messages at `9248EDD8`) handles XM_INIT, XM_DESTROY, XM_KEYDOWN / KEYUP, XM_TIMER, XM_TRANSITION_START / END / INTERRUPT and XM_GET_DISCARD_FLAGS.
  - Its XM_INIT (`9248E4C0`) finds AnchorLayer, ChannelLayer and PanelLayer. It loads `MobyChannelScene.xur` and `Variables.xur`, lays the channels and panels out (`9248C8A0`, `9248CED8`) and starts timer 9001.
  - Channels are 2020-byte records and panels 204-byte records (`9248CAA0`, `9248C97C`).
- **Size.** The strip and its siblings (Moby, Rome, Aura, Legend, Panel: `92487000`-`92498000`) are about 17,400 instructions in 301 functions. The epix home page is about 32,800 and the slots about 10,200.

**Next**
- XuiTextureSurface (`921AB0E0`: a render target the element's size, its children drawn into it, shown if ShowSurface).
- The compositing path (`921A09E8`).
- The Moby / Rome channel strip.
- DashBkgnd's start-up and home page (`921433E8`).
- Channel navigation.
- The game library channel.
- System settings.
- The NXE Guide.
- Avatars.
- NXE selectable in System > Themes.

SlopDash's third theme: the Xbox 360's New Xbox Experience dashboard, built from **2.0.9199 (June 2010)**, the user's choice (2026-11-03): the most feature-rich release with the classic NXE look. The rules are Blades' (docs/BLADES1888.md): the look and behaviour come only from the user's own files, read by the importer; SlopDash ships none of them; nothing is invented. Where something isn't known from a file, it's an open question (section 9).

The user's answers (2026-11-03): avatars are in the first version ("Avatars are a functional aspect of NXE, they should be included"); NXE is optional in the importer, like the Original Xbox theme; NXE has its own Guide.

## 1. The user's 9199 files

The user's copy of the 9199 system update is read in place and never copied into the repo or committed: `Assets/SystemUpdate_9199/` in the main checkout (excluded locally). `$SystemUpdate_9199/` holds the packages as delivered (`su20076000_00000000`, "System Update", PIRS; `FFFE07DF00000001`-`7`; `584E07D200000000`, "Community Games Player Pack"); `Files/` holds their contents (66 files). Read 2026-11-03 with `tools/xexres.py`, `tools/xzp.py`, `tools/xexpatch.py`, `tools/xur.py` and `tools/xurlearn.py`; all output stayed in a scratch folder outside the repo.

### Whole files and patches
- **Whole:** `$flash_dash.xex` (4.8 MB, image 0x92000000, imports only xam.xex and xboxkrnl.exe), `$flash_huduiskin.xex`, `$flash_systemupdate.xex`, `$flash_ximecore.xex`, `$install_extender.xex`, and from the other packages `AvatarEditor.xex`, `AvatarMiniCreator.xex`, `Friends.xex`, `Party.xex`, `Marketplace.xex`, `Quickchat.xex`, `Voicemail.xex`, `Feedback.xex`, `XMsgr.xex`, `LivePack.xex`, `titlelauncher.xex`, `AvatarAssetPack.toc`, `mediasite.xzp`, `Theme0`-`Theme2`, `runtime/` (the XNA / .NET runtime for community games).
- **Patches** (each patch's delta descriptor, header 0x5FF, gives its target and source version):

| Patch | Target | Source (the base the user must supply) | `tools/xexpatch.py` on 1888's file |
|---|---|---|---|
| `$flash_xam.xexp` | 2.0.9199.0 | 2.0.1888.0 `xam.xex` | **fails**: "block hash mismatch at 0x0" (as 6717's xam does) |
| `$flash_hud.xexp` | 2.0.9199.0 | 2.0.1888.0 `hud.xex` | the image patches; its XUIZ package (165 KB, 17 scenes) is in the image at 0x17000 |
| `$flash_signin.xexp`, `$flash_vk.xexp` | 2.0.9199.0 | 2.0.1888.0 | the image patches; XUIZ at 0x10000 / 0x12000 |
| `$flash_gamerprofile`, `createprofile`, `deviceselector`, `minimediaplayer` `.xexp` | 2.0.9199.0 | 2.0.1888.0 | the image patches; the resource table can't be read (below) |
| `$flash_bootanim`, `updater`, `mfgbootlauncher`, `ximedic` `.xexp` | 2.0.9199.0 | 2.0.1888.0 | not needed |
| `$flash_aac.xexp` | 2.0.9199.0 | 2.0.1888.0 `aac.xex` (not in the 1888 set) | not needed |
| `$flash_nomni.xexp`, `$flash_nomnifwm.xexp` | 2.0.9199.0 | **2.0.8912.0** | not needed |
| `$flash_XenonCLatin.xttp`, `$flash_XenonJKLatin.xttp` | font patches (`xttf` magic, not XEX2) | 1888's fonts | no tool yet |

Every patch SlopDash needs is against **2.0.1888**, whose files the user already supplies for Blades: no other base is needed. Each 9199 patch's source digest matches the 6717 patch for the same module, so the base is the right one.

**What `xexpatch.py` does with them** (2026-11-03): the images patch, and their XUIZ packages read. The patched *headers* don't come out right: the security info's load address is 0, and the resource table at 0x2FF is garbled (hud, vk, gamerprofile...).
- The header delta is one LZX entry: 8 KB decoded against the 4 KB base header (hud: descriptor `old 0, new 0, 8192, 1500`).
- Ruled out as the cause:
  - the reference's placement: it now sits at the end of a zeroed window as in libmspack, and 6717's output is unchanged;
  - a reference of only the source header size;
  - a 16-bit chunk size before each frame (LZX DELTA style), which breaks the stream.
- `xexpatch.py` now takes the load address from the image base (0x10201) and finds the packages by their XUIZ magic.
- xam still fails its block hash: its data key is decrypted with the patched header's session key, so it's likely the same header fault. Open (question 9).

### The dashboard is XUI
`$flash_dash.xex` holds 28 resources: 27 **XUIZ packages (version 1)** and the title's XDBF (FFFE07D1). Every scene in them is **XUIB version 5, tool version 0x000C**: the format and version of 1888's and 6717's scenes, and the XDK's own `XUI_VERSION` (`xuibase.h`). So the format is what SlopDash's XUI (the XDK's `xuirun.lib`, inside SlopDash's own title) already reads, with no upgrade step. 17559's system XUI (xam) reads only version 8; that matters for the Guide (section 3), not the dashboard.

The packages: `dashmain` (DashBkgnd, DashLoading, DashWaiting), `controlp` (the channel navigation: MobyRootScene, MobyChannelScene, RomeRootScene, RomeOverlayScene, AuraScene, PanelScene, LegendScene, Variables; the sounds `snd_channelup/down`, `snd_panelleft/right`, `snd_panelfold/unfold`, `snd_transitioninto/from`, `snd_buttonselect/back`; four `.uxfx` shader effects), `slots` (the tiles: TraySlotScene, GamesSlotScene, GamerCardSlotScene, VideoSlotScene, MusicSlotScene, PhotosSlotScene, SettingsSlotScene, MediaCenterSlotScene, HdDvdTraySlotScene, MediaRoomSlotScene, GamerCardSlotContainerScene), `homepage` (the channel definitions, below), `dashuisk` (the skin, `skin.xur`, 581 KB), `games`, `arcade`, `gamer`, `gamercar`, `consoles`, `memory`, `network`, `music`, `pictures`, `videos`, `dvd`, `iptv`, `messenge`, `accountm`, `download`, `firstrun`, `noobe`, `parental`, `signin`, `signupbo`, `thermal`, `dashcomm`, and `neon` (`modules.ox`, format unknown, and one JPEG). 312 scenes in all.

`$flash_huduiskin.xex` holds four XUIZ packages: `skin` (the Guide's skin), `xam` (`hudbkgnd.xur`, `notifychat.xur`, HUD_open / HUD_close), `gamercrd` (`GamerCard.xur`, `markNXE.png`...) and `shrdres` (the shared images and button sounds behind `sharedres://`).

- **Design canvas: 1280x720** (MobyRootScene and DashBkgnd: Width 1280, Height 720), not Blades' 1120x770.
- **Locator transports in the scenes** (all 312, plus huduiskin's and hud's): `common://` 87, `sharedres://` 45, `xam://` 3, `controlpack://` 2 (DashBkgnd's `controlpack://aurascene.xur`), `file://` 2.
- **What they resolve to** (dash.xex's XUI resource hook, `92140318`, 2026-11-03):
  - `common://X` becomes `dashcommon.xzp` + X, and `controlpack://X` becomes `controlpack.xzp` + X. Both go through `921F4EB0`, which keeps the package name up to its `.` or 8 characters and formats `section://%X,%s#%s` (`92014258`): the module's own resources `dashcomm` and `controlp`. Blades' `common://` works the same way.
  - `sharedres://X` goes to xam's export 796 (0x31C, the import thunk at `92740DD4`). In Blades that's the `shrdres` package (DECISIONS); in 9199 `shrdres` is in `$flash_huduiskin.xex`.
  - `memorykey://` becomes `memory://%.*ws` (`921402B0`).
  - Anything else, `xam://` included, returns E_NOTIMPL (`92140410`): it's left to XUI itself. Which package `xam://` names (3 uses: `PlayTimerIconSmall.png`...) is open; 9199 huduiskin's `xam` package holds `PlayTimerIconSmall.png`.
- **Start-up** (partly read): dash.xex builds `dashmain.xzp`'s locator and creates `DashLoading.xur` first (`92142950`-`92142984`). Later steps load `controlpack://LegendScene.xur` (`92143518`) and `DashWaiting.xur` (`921435B4`). `DashBkgnd` is registered at `9213F0E8` as a class of its own, derived from `XuiPerspectiveScene` (its ObjectProc is at `9213D298`; the name and file sit at `9279F640`). The order after DashLoading isn't traced yet (question 3).
- **The channels are data:** `homepage` holds `emb_homepage.xml` (the channel list: `defaultchannelid` XBOX360; Games, Video, Friends, Inside Xbox and Promotions as offline upsell scenes `EsOffline*`; Welcome), `xbox360channel.xml` (11 slots: DISK_IN_TRAY, GAMER_CARD, GAMES_LIBRARY, VIDEOLIBRARY, MUSICLIBRARY, PICTURELIBRARY, MEDIA_CENTER, MEDIA_ROOM, HDDVD_TRAY, SOLUTIONS, SETTINGS, each with its A action, e.g. `EcNavToGamesLibrary`), `communitychannel.xml`, `welcome.xml` and `config.xml`. dash.xex calls this system "epix" (`epix://xbox360channel.xml`). The channel strip itself (Moby / Rome) is code that reads these files.

### Custom classes: 9199 carries its own XUI
**dash.xex has its own copy of XUI, newer than the XDK's.** It registers its built-in classes itself: XuiElement's children, XuiScene at `9218854C`, XuiShader at `92186310`... It builds every class's property definitions in code (GetPropDef functions, e.g. XuiShader's at `92183C90`, filling `92808938`).

`tools/xuicode.py` (2026-11-03) reads those registrations and definitions into a schema: 9199's own, by name and type. With it, **all 312 scenes decode** (`tools/xur.py`), AuraScene and PanelScene included. The schema is made on the PC from the user's dash.xex and isn't committed.

`xurlearn.py` alone had read 310: it guessed XuiShader's base wrong because its mask has 11 bits, and the learner stopped at 10. The learner now reads masks up to 16 bits, and with the 9199 schema it decodes 312 of 312, learning only the dashboard's own scene classes (148 overrides).

Against the XDK's runtime schema (`tools/xui_schema.txt`), 9199's built-in classes keep the same properties in the same order and add some at the end: XuiButton (Press/Focus animation), XuiImage (`TextureSurfaceElement`), XuiList (`WrapBump`). The classes **the XDK's runtime doesn't have** (checked against `xuirun.lib`'s class names):

| Class | Base | Properties (9199's own definitions) | Defined at |
|---|---|---|---|
| `XuiPerspectiveScene` | XuiScene | ProjectionScale, ProjectionCenterU, ProjectionCenterV (float) | `9217F508` |
| `XuiShader` | XuiElement | Id, ShaderFile, TextureFileName, TextureSurfaceElement (string); WrapX, WrapY, BrushFlags (unsigned); CompositeEdge (float); ForceComposite (bool); EffectParams1-5 (vector) | `92183C90` |
| `XuiTextureSurface` | XuiGroup | ShowSurface (bool) | `92183BD8` |
| `XuiVariable` | XuiElement | Id (string), VectorVariable, FloatVariable, IntegerVariable | `92184168` |
| `XuiAvatar` | XuiControl | UseActiveUserAvatar, EnableUserControl, QueueAnimation, PlayAnimation, UseCustomView, RenderView, CustomViewEyePosition / FocusPosition / UpDirection, ShowSelfShadow, ShowShadow, ShowCarryable, ShowHat | `92485418` |
| `Xui3DScene` | XuiGroup | CameraElement, AmbientLight, SunLightDirection, SunLightColor | `92182E38` |
| `Xui3DElement` | XuiElement | Id, Translation, Rotation, Scale, Pivot | `92183040` |
| `Xui3DCamera`, `Xui3DMesh`, `Xui3DBone`, `Xui3DSkeleton` | Xui3DElement | FOV and Z range; mesh, texture, surface, skeleton; bones | `921832A0`, `921834C8`, `92183818` |
| `XuiHtmlElement`, `XuiHtmlControl`, `XuiHtmlPresenter`, `XuiGamerCard`, `DashVideo`, `AuraControl`, `DashScene`, `Script*` | | | |

A stand-in lets the XDK's XUI load each of these, but what they draw was 9199's own XUI code: perspective projection, compiled shaders (`.uxfx`: a `PC` and an `XB` section), drawing into a texture (XuiTextureSurface), the 3D scene and the avatar. Each has to be read from dash.xex and rebuilt in SlopDash (question 5).

### Avatars
- **In 9199:** `AvatarEditor.xex` (16 MB: the avatar editor, its `.MsLiveAvatarAsset` animations and `Avatar_Music_*` sounds; it reads items from `%s/%08x/avataritems/%s.acp`), `AvatarMiniCreator.xex` (the avatar picker, `AvatarMiniCreator.xur`), `AvatarAssetPack.toc` (13.9 MB: a 20-byte hash, then version 1; the rest not read yet) and the dashboard's `XuiAvatar` element. Both avatar xexes import only xam and the kernel.
- **From the console's own system:** the XDK's `xapilib.lib` imports xam's `XamAvatarInitialize`, `XamAvatarGetAssets`, `XamAvatarGetMetadataLocalUser` / `ByXuid` / `SignedOutProfile` / `Random`, `XamAvatarLoadAnimation`, `XamAvatarGenerateMipMaps` and `XamAvatarShutdown`: xam fetches avatar assets and metadata. The **renderer** (`XAvatarCreateRenderer` and the rest) is in `xavatar2.lib` (XDK docs: "Library: Use xavatar2.lib"). It was extracted 2026-11-03 (the user's go-ahead) from the installer's `6.cab` (`XDK\lib\xbox\xavatar2.lib`, 17,305,792 bytes) into `360Sync/xdk/lib/xbox`. Its headers `xavatar.h` and `xavatartypes.h` were already in `360Sync/xdk/include/xbox`.
- **So the route:** the profile's own avatar from 17559's xam (metadata and assets), drawn by the XDK's renderer, placed where NXE's `XuiAvatar` elements are. That needs none of NXE's avatar files; they're for the editor and the picker. NXE's avatar lighting is in `Theme2/parameters.ini` (`AvatarLightingDirectional`, `AvatarLightingAmbient`).

### Themes
`Theme0` (four JPEG wallpapers), `Theme1` and `Theme2` (layered backgrounds `BackgroundLayer*`, `MidgroundLayer*`, `ForegroundLayer*`, `BannerLayer*`, `ChannelBackgroundBanner.png`, `Wallpaper*`, and `parameters.ini`: `SphereColor=3` / `SphereColor=2`, plus Theme2's avatar lighting) are NXE's built-in themes. How the layers are drawn is in dash.xex.

## 2. Files the user supplies (importer checklist, set `nxe`, optional)

Recognised by SHA-1 from the user's 9199 copy (`importer/make_manifest.py`: a new set `nxe`, its known-good copy in `ImporterAssets/input/nxe`). The names are as the update has them (`Files/`).

| File | Need | What for | Base |
|---|---|---|---|
| `$flash_dash.xex` | required | The dashboard: channels, tiles, skin, every screen | |
| `$flash_huduiskin.xex` | required | `sharedres://` images and sounds, the gamer card, the Guide's skin and frame | |
| `$flash_hud.xexp` | required for the Guide | The Guide's screens | 1888 `hud.xex` (already required for Blades) |
| `$flash_xam.xexp` | recommended | xam's own 9199 scenes and images (`xam://`) | 1888 `xam.xex` (already required). Needs `xexpatch.py` fixed first |
| `$flash_signin.xexp`, `$flash_vk.xexp`, `$flash_gamerprofile.xexp`, `$flash_createprofile.xexp`, `$flash_deviceselector.xexp`, `$flash_minimediaplayer.xexp` | recommended | Sign in, keyboard, profile, device selector, music player | the 1888 files of the same names (already required or recommended) |
| `$flash_XenonCLatin.xttp` | recommended | 9199's font | 1888 `xenonclatin.xtt` (recommended for Blades). Needs a font patcher |
| `AvatarMiniCreator.xex`, `AvatarEditor.xex` | recommended | Choosing and editing an avatar | |
| `Theme0`, `Theme1`, `Theme2` folders | recommended | NXE's built-in themes | |
| `Friends.xex`, `Party.xex`, `Marketplace.xex`, `Quickchat.xex`, `Voicemail.xex`, `Feedback.xex`, `XMsgr.xex` | optional | Xbox LIVE screens, shown as shipped, inert offline | |

Or the update as delivered (`$SystemUpdate\su20076000_00000000` plus the `FFFE07DF0000000x` packages), opened by the importer itself with `tools/stfs.py` (question 1). Not needed: the kernel (`xboxupd.bin`), `runtime/`, `MigrationVideo.wmv`, `LivePack.xex`, `titlelauncher.xex`, the IME files, `nomni`, `aac`, the certificates.

## 3. How Blades is built, and what carries over

| Blades piece | For NXE (from the 9199 files) |
|---|---|
| `core/xex.cpp`, `tools/xexres.py` | Read 9199's dash.xex and huduiskin.xex as they are (2026-11-03). |
| `tools/xexpatch.py` | Patches hud, signin, vk and the rest from 1888; two header faults to fix; xam fails (as 6717's did). |
| `core/xzp.cpp`, `tools/xzp.py` | Read every 9199 package (XUIZ version 1, UTF-16 names, as 1888's). |
| `core/xur.cpp` `Upgrade1888` | Not needed: 9199's scenes are the XDK runtime's own version. |
| `tools/xurlearn.py`, `gen_classes.py`, `platform/stand_ins.cpp` | 310 of 312 scenes as they are; the learner needs float / colour / vector property types for AuraScene and PanelScene. |
| `core/pak.cpp`, `tools/themepak.py` | `Themes\nxe.pak`: `dash/<resource>`, `huduiskin/<resource>`, `hud/hud`... |
| `platform/resources.cpp` | `common://` and `sharedres://` as for Blades; `controlpack://` and `xam://` added once their packages are known. |
| `theme/blades1888.cpp` | Not reusable as code: NXE's classes with behaviour are new (`src/theme/nxe/`). |
| `plugin/` (SlopGuide), `tools/xur5to8.py`, `tools/guide1888.py` | The NXE Guide: 9199's hud and huduiskin scenes are version 5, so they go through `xur5to8.py` as 1888's do. |
| library, launcher, profiles, settings, store, file manager | As they are. |

**Class tables stay out of the repo.** Blades' learned class tables are committed (`tools/blades1888_classes.json`). For NXE nothing extracted from the 9199 files is committed, so the importer learns NXE's classes on the user's PC and writes the table into `nxe.pak` (an entry `classes`), and SlopDash registers its stand-ins from the pack at start-up instead of from a generated `.inc`.

## 4. Architecture

```
src/theme/nxe/
  nxe_dash.h / .cpp     the entry point (a stub, 2026-11-03); later the classes with behaviour
  *.inc                 screens: channels, slots, library, settings
src/platform/resources.cpp   LoadDashboardNxePack(): the pack's packages, the transports above
src/platform/stand_ins.cpp   stand-ins from a table read at run time (the pack's "classes")
src/platform/main.cpp        "nxe": the pack, its stand-ins, its first scene, in the XUI host as Blades
tools/nxepak.py              the importer's step: 9199's files (and 1888's bases) -> Themes\nxe.pak
importer/                    the optional set "nxe"
```

The theme id stays `nxe` (`platform/themes.cpp`), unavailable until its dashboard runs. Without its files SlopDash runs Blades.

## 5. Screens, in order

1. **The first scene on screen.** DashBkgnd (XuiPerspectiveScene, the Aura behind it) and MobyRootScene (legends A, B, X, Y) with stand-ins, at 1280x720. What dash.xex creates first, and in what order, is code (question 3).
2. **The channels and slots** from `emb_homepage.xml` / `xbox360channel.xml`: the Xbox 360 channel's 11 slots, the slot scenes from `slots`, MobyChannelScene's channel names (Prev1, Current, Next1-6), the channel sounds. Disc in Tray uses the game's own `nxeart` (`nxeslot.jpg`, `nxebg.jpg`; XDK `xlast_content_packages_newxboxexp_assets.htm`).
3. **The game library** (`EcNavToGamesLibrary`; `arcade`'s ArcadeFilterScene, TitleDetailsRomeScene...), from SlopDash's library.
4. **Avatars**: the gamer card slot's `XuiAvatar` (section 1, Avatars).
5. **Settings** (the `SETTINGS` slot, `consoles`), with System > Themes back to Blades.
6. **The Guide**: 9199's hud and huduiskin through SlopGuide.
7. **NXE's themes** (Theme0-2).

## 6. Milestone 1: blocked on 9199's own XUI classes (2026-11-03)

Done toward it:
- every scene decodes, with 9199's own class definitions (`tools/xuicode.py`);
- the transports are known (`common://`, `controlpack://`, `sharedres://`, `memorykey://`);
- the first scene created is known (DashLoading);
- `xavatar2.lib` is extracted.

**What blocks a faithful main screen:** the main screen is DashBkgnd (an `XuiPerspectiveScene` holding the Aura: `XuiShader` ripples and rings over figures) under the Moby / Rome channel strip. The strip's panels draw reflections through `XuiTextureSurface` + `XuiShader` (PanelScene). The XDK's XUI that SlopDash runs has none of these classes. Loaded with plain stand-ins, the scene would draw flat, with no perspective, no shader effects and no reflections, and the slots wouldn't be placed, since the Moby / Rome code places them. That's not NXE as it looked, so it isn't built yet.

**What it takes**, each from dash.xex's code, cited as Blades' are:
1. **XuiPerspectiveScene:** how ProjectionScale / CenterU / CenterV project its children. Its render path starts from the class registered at `92186044` (definitions `9217F508`).
2. **XuiShader:** how a `.uxfx` file's `XB` section (compiled Xenon shaders with a D3D constant table) is bound, and what EffectParams1-5, CompositeEdge and ForceComposite feed it. Registered at `92186380`.
3. **XuiTextureSurface:** drawing a group into a texture that XuiImage / XuiShader then use by `TextureSurfaceElement`. Registered at `921862C0`.
4. **XuiVariable**, which the scenes' timelines animate (`Variables.xur`, 40 elements).
5. **Moby / Rome:** the channel strip's layout and navigation over `emb_homepage.xml` (`CEpixHomePageScene`, `MobyRootScene` at `920276FC`, `RomeRootScene`).
6. In SlopDash: stand-ins with behaviour for each class (as Blades' `blades1888.cpp` classes), drawing through D3D in XUI's render pass.

This is the bulk of the NXE work: several sessions, not one. The first piece that can be built and checked alone is (1) + (4) with DashBkgnd's figures and images, but only once (1)'s projection has been read from the code.

**How the files would reach the console for a test (no importer yet):** the theme pack layout of section 4: `Themes\nxe.pak` with the dash.xex packages (`dash/<resource>`) and huduiskin's (`huduiskin/<resource>`), built on the PC from the user's 9199 files by a tool like `themepak.py`. The main session copies it to `Usb:\Apps\SlopDash\Themes\`, and `ThemePack("nxe")` finds it.

### Engineering test 1: XuiPerspectiveScene and DashBkgnd (2026-11-04)

The user's go-ahead (2026-11-04: "Go for it"): rebuild 9199's missing XUI pieces one at a time. Built first:
- **XuiPerspectiveScene** (`src/theme/nxe/nxe_xui.cpp`), from its registration (`92185FD0`), definitions (`9217F508`), instance (`9217D338`: 1, 0.5, 0.5) and its XM_RENDER code (`9219E788`). The code is described step by step in the source.
  - One step is applied differently: 9199 sets the matrix through a DC slot (64h) the XDK's XUI doesn't have. Here it's multiplied onto the view transform instead.
  - The reason: 9199 takes the centre through the view transform first, so its matrix works after it.
  - Nested perspective scenes each work from the plain view, as 9199's slot is replaced, not multiplied.
- **The pack:** `tools/nxepak.py` makes `nxe.pak` on the PC from `$flash_dash.xex` and `$flash_huduiskin.xex`. Its class table comes from `tools/xuicode.py` and `tools/xurlearn.py`, so no class list derived from the files is in the repo. `resources.cpp` `LoadDashboardNxePack` loads it, and `controlpack://` resolves to `controlp`.
- **The test:** `nxe.test=1` in `SlopDash.ini` makes SlopDash open `dashmain#DashBkgnd.xur` instead of a theme, scaled from 1280x720. NXE stays unavailable in System > Themes.
- **What it can show:** DashBkgnd and the AuraScene inside it, drawn through XuiPerspectiveScene. XuiShader and XuiTextureSurface are still plain stand-ins, so the shader effects (ripples, rings, the sphere's sheen) are missing. DashBkgnd's own start-up (XM_INIT at `921433E8`, which builds the home page) isn't rebuilt either. This is an engineering check of the perspective, not NXE as it looked.
- **Known gap:** 9199's XuiImage has a 4th property, `TextureSurfaceElement`, which the XDK's lacks. Only `controlp#PanelScene.xur` uses it, and it will need its own handling.

**On the console (2026-11-04, the main session's test):**
- The pack loaded (174 ms). The scene loaded, with 346 stand-ins plus XuiPerspectiveScene.
- On screen: a green-to-white sky with faint rings, a grey curved floor receding to a horizon at about 55%, and the Xbox orb low right. So the perspective reads plausibly.
- Also a flat white wedge from mid-bottom to the bottom-right corner. It's AuraScene's ring images: `Rings_Pulse` and `Rings_Constant` hold `white.png` XuiImages (820x820, shown), each after an XuiShader using `xenonripple.uxfx`. The groups are rotated in 3D, so under perspective they become a wedge. Expected while XuiShader is a plain stand-in: the shader is what turns the white squares into rings.

**Changed since** (`869fa9f`):
- XuiPerspectiveScene now draws through its base class, as 9199 does (`92178EB0` / `9217FBF8` match the XDK's XuiGetBaseObject / XuiSendMessage), so the scene's own visual is drawn too.
- XuiVariable is registered from its definitions: a value holder with no behaviour (object proc `92436568` returns 0).

**XuiShader, read so far** (object proc `921798B0` passes to `921A05D0`):
- It handles XM_RENDER (0), XM_DESTROY (10), XM_TIMER (39), XM_DISCARD_RESOURCES (40) and XM_INIT_RESOURCES (41).
- On XM_RENDER it draws nothing itself. It loads its effect when flagged (`921A03D8`): it reads ShaderFile and checks the `UXFX` header, version 1 (`92195B30`). It then takes the section tagged `XB` into an effect cache at `92809DA4` (`921CC408`), kept at instance +13Ch. It loads TextureFileName (`921A0560` -> `921C2850`), kept at +148h, and marks the message handled.
- TextureSurfaceElement is linked by Id to an XuiTextureSurface (`921958F0`, class handle at `928070A4`).
- XuiTextureSurface draws its children into a render target the size of the element on XM_RENDER (`921AB0E0`).
- **Not found yet:** where the shader's effect is applied to the white.png images (no code refers to the XuiShader class handle `928070A8` or to its name outside registration). That's the next thing to read.

## 7. Risks

- **NXE's rendering classes are code.** Perspective, shaders (`.uxfx`), texture surfaces and avatars have to be rebuilt from dash.xex's disassembly. This is the bulk of the work.
- **xam's patch:** without it, the `xam://` images and 9199 xam's own scenes are missing.
- **Avatars** depend on `xavatar2.lib` (now extracted) and on 17559's xam serving the profile's avatar to a homebrew title.
- **Memory:** 9199's dash.xex image is 15 MB (0xE63000 bytes); SlopDash would hold only its packages (about 6.4 MB), plus the library and XUI.
- **Online-only screens** are shown as shipped, inert offline.
- **Where the files sit:** `Assets/` is committed while the repo is private; the 9199 copy is only excluded locally (`.git/info/exclude`), so a fresh clone's `git add` or a `git add -f` could pick it up. The importer's test copy belongs in `ImporterAssets/input/nxe` (git-ignored).

## 8. Already built

- `src/theme/nxe/nxe_dash.{h,cpp}`: `RunNxeDash`, a stub that logs and returns -1 so SlopDash runs Blades; called from `main.cpp` for `nxe`, which is never chosen while it's unavailable.
- `tools/xuicode.py`: a module's own XUI classes and property definitions, as a schema.
- `tools/xurlearn.py`: masks up to 16 bits. `tools/xexres.py` / `tools/xexpatch.py`: the LZX reference window, and the 9199 fallbacks.

## 9. Open questions

1. The importer: not now (the user, 2026-11-03).
2. Answered 2026-11-03: building on the 1888 files is fine.
3. (Code) The start-up order after DashLoading, and which package `xam://` names.
4. Answered 2026-11-03 by `tools/xuicode.py`: the property types come from dash.xex's own definitions.
5. (Code) How XuiPerspectiveScene, XuiShader, XuiTextureSurface, XuiVariable and the Moby / Rome strip draw and behave (section 6).
6. Answered 2026-11-03: `xavatar2.lib` extracted.
7. Answered 2026-11-03: the profile's avatar first; the editor waits.
8. Answered 2026-11-03: the build (9199); avatars included; optional in the importer; its own Guide.
9. (Tools) Why 9199's patched headers come out wrong (load address 0, the resource table garbled), and with them xam's data key.
10. For the user: the faithful main screen needs 9199's 3D / shader / perspective XUI rebuilt in SlopDash from dash.xex's code, a multi-session job (section 6). Go ahead on that basis, piece by piece starting with XuiPerspectiveScene? (Running 9199's dash.xex itself on 17559 isn't an option the files support: 6717's dash.xex, launched on the console, stopped XBDM answering; DECISIONS, "Blades test 0.0.2".)
