# The 1888 Guide: steps to full functionality

The Guide's look comes from 1888's own scenes and skin (the teardown for xam's frame, notifications and gamer card; hud.xex and huduiskin.xex for the Guide's screens). What 1888 *did* (filling lists, applying a choice) was 1888 code, which isn't on the console. Each step below says what the 1888 files show, then what has to be built.

## 1. Guide themes: what 1888 actually offered
- **The files show** (1888 hud.xex, its strings and code):
  - Personal Settings > **Customize** (`OptionsPersonalization.xur`, list `CustomizeList`: "Dashboard Trim", "Guide Background").
  - **Guide Background:** the background index picks the texture of the Guide's panels (hud `913EBF14`): 0 keeps the skin's own `glass.png` ("Xbox 360 (Default)", string 6), 1 is `Carbon.png` (string 7 "Carbon"), 2 is `Pearl.png` (string 35 "Pearl"). The images `Bubbles.png`, `Sahara.png`, `H2O.png`, `Fiber.png` and `Wood.png` are in the package, but this code never uses them.
  - **Trims:** strings "Default Trim", "Carbon Trim", "Glass Trim", "Custom Color" and colour names (Bubblegum, Smoke, Tangerine, Dew, Stone, Wood): `DashStyleSelect.xur` (class `StyleList`) and `ColorSelect.xur` (class `ColorSelect`).
  - hud's class table (`913F2030`-`913F20C8`) gives every class with its scene: `SkinsList`, `StyleList`, `TileList`, `ColorSelect`, `OptionsPersonalization`, `MainMenuSignedIn/OutScene`, `MiniMediaPlayerScene`, `Options*Scene`, `InfoMessageScene`, `InfoUpsellLiveScene`, `StatusScene`, `CommunityBarScene`, `GameBannerButton`.
- **To build:** RetroGuide registers these classes with the console's Guide (XUI exports by number, from 1888 xam's export table: `XuiRegisterClass` 842, `XuiFigureSetTexture` 912...). Each behaves as its 1888 code does: lists filled with 1888's strings, Guide Background applying Carbon or Pearl to the panels' `background` figures, the choice remembered.

- **Built (RetroGuide 0.21, `plugin/Guide1888.inc`):** a message filter on the console's XUI (`XuiSetMessageFilter`, export 934; 17559 xam calls it before every message, 817B3854) gives the 1888 screens their 1888 behaviour without registering classes: SkinsList (Customize / Xbox 360 (Default) / Carbon / Glass: the profile's `SkinRoot:\DashStyle`, the matching background, `XNotifyBroadcast 0x8000000F`), CustomizeList, TileList (Custom Color, Default, the seven tiles, preview), ColorSelect (sliders, preview, A). The background is stored as 1888 xam did (tile 0x8003 of title FFFE07D1: a PNG, 4 bytes of colour or nothing; read size-first as 818D1354 does) and shown on the four panels' `background` figures, applied when the frame is built and whenever the main menu opens. Screens link by their own `PressPath` (Main menu > Options > SkinSelect). Not yet: StyleList (Dashboard Trim's entries).

## 2. Personal Settings
- **The files show:** `OptionsPersonalization.xur` ("Customize", "Customize your theme.", list `CustomizeList`), leading to Themes (`SkinSelect`), trim colour (`ColorSelect.xur`), gamer picture (`TileSelect.xur`) and dashboard style (`DashStyleSelect.xur`). `Options.xur` opens these and `OptionsVoice`, `OptionsNotifications`, `OptionsController`, `OptionsOnline`.
- **To build:** each list filled with its 1888 entries, and each choice applied (trim colour on the skin; notification, voice and controller settings on the console's real settings, where they exist).

## 3. The main menu's live parts
- **The files show:** `MainMenuSignedOut.xur` `labelProfiles` "Looking for profiles" (1888 replaced it with what it found); `scnMusic` (the mini player, `MiniMediaPlayer.xur`, "[song title]"); `imgBatteryIcon` (frames Little / Low / Medium / High); `btnGameBanner`; `scnCommunity` (`CommunityBar.xur`: friends, messages, recent players; Xbox Live).
- **To build:** the profile count, the player shown only with music playing (and its controls), the battery level, the banner; the Community bar shown as 1888 did offline.

## 4. Legends and their actions
- **The files show:** each screen's LegendA..Y (e.g. Select / Back / Sign in / Xbox Dashboard).
- **To build:** X (Sign In / Switch Profile) opening the 1888 sign-in screens (signin.xex: `signin1` with `UserList`), Y to the dashboard (done), B back (done).

## 5. Signing in from the Guide (everywhere)
- **The files show:** signin.xex's scenes and strings (rows: gamertag / "Xbox Live" / "HDD" or "MU").
- **To build:** the console's sign-in screen replaced by 1888's, as the frame, notifications and gamer card already are.

## 6. Already done
- The frame, its Half layout and transitions, the clock and gamertag, the legends' places (teardown); notifications (teardown `notify.xur`); the gamer card (teardown `GamerCard.xur`); the Guide's screens' art; Y Xbox Dashboard, B back.

## The Guide follows the active RetroDash theme
RetroDash records its default theme for RetroGuide (`game:\Guide\theme.txt`: the theme's id, or `system` when its Guide is turned off; built in 0.0.94 / 0.21); at start-up the plugin loads that theme's Guide (Blades (launch): `blades1888.xzp`; 6717: its skin; other themes: the console's own).

## How the behaviour gets onto the console
The Guide runs inside the console's own system code (xam), in games too. 1888's behaviour (filling a list, applying a theme) has to run there as well: RetroGuide registering 1888's classes (`SkinsList`, `MainMenuSignedOutScene`...) with the console's Guide and implementing them. That uses the console's code only as plumbing (where to plug in); every look, list and value comes from the 1888 files above.
