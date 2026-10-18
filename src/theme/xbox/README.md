# Original Xbox theme

SlopDash's second theme: the original Xbox dashboard as it was after Xbox Live
arrived (the 5960 era): the green orb, the four pods (Memory, Music, Xbox
Live, Settings) and the green cell wall behind. It's selected in System >
Themes like Blades.

## How it's built

The original dashboard isn't 2D art: it's a real-time 3D scene, and its menus
are scripts. Each `.xip` archive holds a scene script (`.xap`: VRML97 with
the dashboard's own node classes, plus JavaScript) and the meshes and
textures it names. So this theme doesn't use XUI as Blades does, and it
doesn't re-create the menus by hand: it runs the dashboard's own scripts.

As with Blades, the art and the scripts are the user's own. They are never
committed or shipped, and there are no look-alikes.

1. **On the PC**, `tools/xboxpak.py` reads the user's 5960 files
   (`Assets/XboxDashboard5960`: `xboxdash.xbe`, `xboxdashdata.185ead00/*.xip`,
   `Xbox.xtf`, `XBox Book.xtf`) and writes one `.xpk` per archive (its
   scripts word for word, its meshes and textures in the 360's form) and
   `dash.xpk` (the fonts, the xbe's English strings and its material table).
2. **The upload**: the `.xpk` files go to `hdd:\RetroDash\Themes\xbox\`.
3. **On the console**:
   - `xs.cpp`: the scripts' language (the keywords the xbe knows: var function
     return if else for while do break continue new null this sleep; DEF and
     USE), with the built-ins the xbe lists (Math, Array, Date, the strings'
     methods, eval, log, alert).
   - `xs_dash.cpp`: the dashboard's world: its node classes (fields and
     defaults from the xbe's own tables at 1743D8-17623C), the Inlines that
     load other scripts, the Levels and their switch, the camera, the pad's
     focus, and the dashboard's own objects (`theConfig`, `theTranslator`...)
     with the 360's answers.
   - `xbox_dash.cpp`: loads the `.xpk` files as the scripts ask for them and
     draws the world every frame, as the dashboard does.

`tools/xstest` runs the same world on the PC (MinGW g++), with pad presses,
for finding faults without the console: `world_test <xpk folder> ddda.b`.

## Looks: UIX Lite

The theme can also run a look made over the dashboard: UIX Lite
(github.com/OfficialTeamUIX/UIX-Lite, cloned to `Assets/UIX-Lite`, never
committed). It is the dashboard's own scripts edited, with its own meshes and
textures, so it runs on the same engine: `tools/xboxpak.py <5960 folder>
<out> --look "Assets/UIX-Lite/Xip Source"` lays its files over the 5960
archives (its scripts and textures replace theirs; its loose `.xm` meshes,
each its own vertex and index list, are added), adds its own archives
(controlpanel, uix_settings, skin) and takes dash.xpk from its xbe. It goes to
`hdd:\RetroDash\Themes\xbox\uix\`, its `UIX Configs` (config.ini, xlate.ini)
under `uix\files\c\`. It's picked in the theme's own Settings (below), kept as
`RetroDash.ini` `xbox.look=uix`; the original is the default.

## Games (the main menu's Xbox Live)

Xbox Live has no service on a 360, so in the original look its button is
**Games** (`default.slopdash.xap`, run in default.xap's scope after it): the
library in one of three views, Settings > Library View (`RetroDash.ini`
`xbox.libraryview`: none, `grid`, `carousel`):

- **List** (the default): a level of SlopDash's with its own copy of the
  Settings screen's scene (Settings3/default.xap), the games by name six rows at
  a time, the chosen one's icon where Settings shows its clock (a Box, its image
  `slopdash:shown`), its kind on the meta panel.
- **Categories**: Memory's files screen (`memory3.slopdash.xap`), its grid on
  unit 16: a title for each kind (Xbox 360, Xbox Live Arcade, Xbox), its games
  the icons under it; A on a kind goes to its first game. The grid is the xbe's
  CSavedGameGrid, built from its code (xs_dash.h SavedGrid, xbox_dash.cpp
  Painter::Grid): titles down the screen, each a pod with its image and a
  header with its name, its items in rows of four; the scroll, the dimming of
  the others and the navigation are the xbe's.
- **Carousel**: the main menu turning through the games: its scene with 20
  copies of its Xbox Live item round the ring, 18 degrees apart (made at import,
  `tools/xboxpak.py` carousel(), as MainMenu5/slopdash_carousel.xap). The chosen
  game sits where Music does, the one before where Memory does, the next two
  where Games and Settings do, one more faint at each end; each pod shows its
  game's icon (`slopdash:slot:<k>`).

A plays the game chosen, B goes back. Names too long for their panels are cut
with "..." (one-line text, a negative width: nothing past a panel's edge).

Memory's own hard disk shows the console's saved games the same way (each
profile's Content\<XUID>\<TitleID>\00000001): a title for each game, its
saves the icons under it with their names, dates and blocks. View only: A says
so (the dashboard's copy and delete aren't wired).

## SlopDash's items in Settings

`settings3.slopdash.xap` is SlopDash's own script, not the dashboard's: the
importer packs it into default.xpk as `+settings3.xap`, and the engine runs it
in settings3.xap's scope right after that file, where it wraps the file's
functions (StartSettingsMenu, UpdateRootMeta, MenuIcon, the Settings
joystick's OnADown).

The dashboard's own items change the console's settings, the ones Blades'
Console Settings change (platform/xconfig, through the engine's theConfig and
Date.SetSystemClock): Clock (date and time), Time Zone (the 5960 list is the
360's table in the same order), Daylight Saving, Language (1 to 9 are the same
numbers on both), Audio (mono, stereo, Dolby Surround; Dolby Digital) and Auto
Off. What the console can't take says so, as Blades' Family Settings do:
Video ("Cannot Change. Shown Only", as Blades' Display), Parental Control and
Live Today ("Not Available"). Network shows the console's IP address, and
System Info's "K:" its system version.

It adds these items at the end of the list, in either look:

- **Screen Saver**, **Remote Control**, **Clock Format** (Blades' Console
  Settings items the dashboard hasn't): a yes/no question each, the console's
  setting the other way (the clock screens follow the 12/24-hour one).
- **Themes** (meta "Original Xbox"): "Switch to Blades?" (the dashboard's own
  question); yes relaunches SlopDash into Blades. Back + Start does the same.
- **Look** (meta "Original" or "UIX Lite", only when UIX Lite is imported):
  "Use the UIX Lite look?"; yes saves it and makes the theme's world again with
  that look, on the same device (no relaunch).

It needs a few of the xbe's classes the original menus barely use:
`Settings` (an ini file: `file`, `section`, GetValue, SetValue), `Folder` and
`File` (a folder's `files` and `subFolders`), made by `new`. Its paths (`Y:\`,
`C:\`, `\Device\Harddisk0\Partition2\`, `T:\`) are the look's own files
(`dash::DashFile`). Its Launcher lists what's in its folders: nothing on the
360 yet.

The engine runs on a thread of its own with a 2 MB stack: on the title's own,
UIX Lite's deeper scripts ended SlopDash.

## Read from xboxdash.xbe (5960)

- **Transform** (matrix 4DBB0): scaling, then the rotation's quaternion
  (skipped when w is exactly 0), then translation, on D3DX's row-vector
  matrices; `center` and `scaleOrientation` never used. SetScale (4DF30),
  SetTranslation (4E010), SetRotation (4E0F0, slerped) and SetAlpha (4E200)
  move over its `fade`; SetCenter (4E0C0) at once; DisappearAfter (4E250).
- **Waver** (4EAF0): angle = sin(rpm × t × π/60) × field × 0.5; **Spinner**
  (4E980): angle += rpm / 60 × 2π per second.
- **Level**: GoTo (5CF90) clears the pad's focus, makes the level current and
  the one before it previous for 0.5 s (5CE90), binds its path Viewpoint and
  fires OnActivate; when the switch ends (5D120) the previous one gets
  OnDeactivate and the level's `control` Joystick the focus, then
  OnArrival. They cross-fade (5CD80). An Inline under a Level loads only
  once the Level is drawn.
- **Joystick** focus (17E73C, 40790, 40830): one at a time; `isBound = true`
  takes it, `false` gives it back; events only with `enableGamepad`.
- **Viewpoint** bind (4F8B0): one bound at a time, a flight of 1 s (or none
  with `jump`); binding the bound one again does nothing.
- **Projection** (2D0F0): the Viewpoint's fieldOfView, near 0.125, far 1000.
- **Text** "<clock>" (3CE90): the date and the time.

## Status

- Running from the scripts: the main menu, Music (its collection and player),
  Memory, Settings and its sub-menus.
- Not yet: the sounds; the memory units', soundtracks' and time zones' data
  (the dashboard's objects answer "none" for now).
- Testing without a pad: an `autotest` file in the theme folder presses for
  it (u d l r a b, one every 1.5 s); a `trace` file logs each GoTo, viewpoint
  and what each level draws.
- Fonts: the `fonts\` copies are a newer "XTF1" layout; not read yet, so the
  root XTF0 copies are used.
