<h1 align="center">SlopDash</h1>

<p align="center">
  <b>The 2005 Blades dashboard, reborn on your Xbox 360.</b><br>
  A homebrew dashboard for system software 2.0.17559, built from the original Blades dashboard's own assets.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Xbox%20360-2.0.17559-107C10?style=for-the-badge&logo=xbox&logoColor=white" alt="Xbox 360 2.0.17559">
  <img src="https://img.shields.io/badge/softmod-BadUpdate%20%C2%B7%20ABadAvatar%20%C2%B7%20Peer%20Pressure-4B8BBE?style=for-the-badge" alt="Softmods: BadUpdate, ABadAvatar, Peer Pressure">
  <img src="https://img.shields.io/badge/license-GPL--3.0-lightgrey?style=for-the-badge" alt="GPL-3.0">
</p>

<p align="center">
  <img src="docs/images/showcase/01-blades-games.png" alt="SlopDash's Games blade" width="860">
</p>

<p align="center">
  <a href="#what-is-slopdash">What is SlopDash</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="#get-started">Get started</a> ·
  <a href="#screenshots">Screenshots</a>
</p>

---

## What is SlopDash

SlopDash brings back the Xbox 360's launch dashboard (2.0.1888, 2005) as it looked, sounded and moved, on the final Xbox 360 system software. It isn't a remake: the blades, transitions, sounds and font are the 2005 dashboard's own, taken from your copy of its files and upgraded on the fly to run on 17559's newer UI runtime. Nothing is redrawn or imitated.

On top of the original, it's a full homebrew dashboard:

<table>
  <tr>
    <td width="33%" valign="top">
      <h3>🎞️ The real Blades</h3>
      Five blades: Xbox Live, Games, Media and System, plus the Marketplace blade from the 2006 dashboard. Their sounds, transitions and colours as they were.
    </td>
    <td width="33%" valign="top">
      <h3>🧭 The 1888 Guide, everywhere</h3>
      The SlopGuide plugin swaps 17559's Guide for 2005's, in the dashboard and in games: Sign In, Create Gamer Profile, the gamer card and the keyboard.
    </td>
    <td width="33%" valign="top">
      <h3>🎮 Your whole library</h3>
      Xbox 360, Arcade, Original Xbox and homebrew games and emulators in one place, with covers, screenshots, ESRB ratings and seven ways to browse.
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <h3>🛒 A homebrew Marketplace</h3>
      Browse and install homebrew games, apps and emulators from the repos you add, with download progress and update checks.
    </td>
    <td width="33%" valign="top">
      <h3>💾 Your games, managed</h3>
      Each game has its own menu: saves, downloadable content, title updates and trainers (Aurora's trainer packs work as they are).
    </td>
    <td width="33%" valign="top">
      <h3>🔒 Your files stay yours</h3>
      SlopDash ships none of Microsoft's files. The importer builds it from your own copies, on your PC, with nothing uploaded.
    </td>
  </tr>
</table>

Also in the box: an **Original Xbox dashboard** theme (2001), **System Info** with live temperatures, 1888's **music player** and **Pictures**, a **File Manager** and **RetroAchievements** sign-in.

### Feature status

| | Feature | |
|:-:|---|---|
| ✅ | The five blades, their sounds and transitions | |
| ✅ | The 1888 Guide in the dashboard and in games | Needs DashLaunch plugins (not on Peer Pressure) |
| ✅ | Game Library: every game type, covers, seven views, rescan on USB | |
| ✅ | Saved games: copy between drives, delete | |
| ✅ | System Info, temperatures, power menu, low-space warning | |
| ✅ | Original Xbox theme | Needs the Original Xbox dashboard's files |
| ✅ | Homebrew store: browse, install, update checks | Downloads resume if the connection drops |
| 🧪 | Title updates and DLC on or off | Tested with test files |
| 🧪 | Trainers from the game menu, and in game from the Guide | Tested with a test trainer |
| 🧪 | File Manager: copy, move, rename, delete | Browsing works |
| 🧪 | RetroAchievements sign-in | Built |

✅ works on the console · 🧪 built, still being tested

## FAQ

<details>
<summary><b>Does SlopDash include Microsoft's files?</b></summary>
<br>
No. SlopDash's look comes from your own copies of the dashboard files, which the importer turns into SlopDash's theme on your PC. Nothing is downloaded or uploaded. It recognises the files by their contents, so it only takes the exact versions it needs.
</details>

<details>
<summary><b>Does it replace my dashboard for good?</b></summary>
<br>
No. DashLaunch starts SlopDash from your USB stick in place of the dashboard. Take the <code>Default</code> line out of <code>launch.ini</code>, or start without the stick, and your console is as it was.
</details>

<details>
<summary><b>Which consoles does it run on?</b></summary>
<br>
Any Xbox 360 on 2.0.17559 that runs BadUpdate, ABadAvatar (with XeUnshackle) or Peer Pressure. With Peer Pressure, SlopDash runs as your dashboard, but the 1888 Guide doesn't, because Peer Pressure doesn't load DashLaunch plugins.
</details>

<details>
<summary><b>Do I need Aurora?</b></summary>
<br>
No. SlopDash is a dashboard of its own, with its own folders and settings. It reads Aurora's trainer packs and the same homebrew repos, but doesn't need Aurora installed.
</details>

<details>
<summary><b>Where do emulators and their games go?</b></summary>
<br>
Install emulators from the Marketplace blade's Emulators shelf; they land in <code>hdd:\Emulators</code> and show under Games &gt; Emulators. Put your own ROMs in each emulator's ROMs folder (for Visual Boy Advance 360, <code>hdd:\Emulators\VBA360\ROMS</code>) and pick them in the emulator.
</details>

<details>
<summary><b>Why is it called SlopDash?</b></summary>
<br>
It's an AI-crafted homebrew project, and SlopDash is its working name.
</details>

## Get started

You'll need an Xbox 360 on **2.0.17559** softmodded with **BadUpdate** or **ABadAvatar** (with XeUnshackle) or **Peer Pressure**, the USB stick it starts from, a Windows PC, and **your own copies of the 2005 and 2006 dashboard files**.

1. **Run SlopDash Importer.exe** and add the folders or zips your dashboard files are in. A checklist ticks off each file it recognises.
2. **Pick your USB stick.** The importer builds SlopDash and puts it in `\Apps\SlopDash` (about 11 MB, or 95 MB with the Original Xbox theme).
3. **Add two lines to `launch.ini`**, which the importer tells you, and start your console.

📖 **[The full step-by-step guide](BRING_YOUR_OWN.md)** lists the exact files, shows every importer screen, and explains where everything goes on the stick.

### Building from source

Git Bash on Windows, with the Xbox 360 XDK:

```bash
./build.sh            # SlopDash: build/SlopDash.xex
./plugin/build.sh     # SlopGuide
./importer/build.sh   # the importer (see importer/README.md)
```

The design notes are in [docs/DECISIONS.md](docs/DECISIONS.md) and the plans in [docs/ROADMAP.md](docs/ROADMAP.md).

## Screenshots

All taken on a real console.

### The blades

<table>
  <tr>
    <td width="50%"><img src="docs/images/showcase/02-blades-xboxlive.png" alt="The Xbox Live blade"><br><b>Xbox Live</b></td>
    <td width="50%"><img src="docs/images/showcase/03-blades-media.png" alt="The Media blade"><br><b>Media</b></td>
  </tr>
  <tr>
    <td><img src="docs/images/showcase/04-blades-system.png" alt="The System blade"><br><b>System</b></td>
    <td><img src="docs/images/showcase/05-blades-marketplace.png" alt="The Marketplace blade"><br><b>Marketplace</b>, from the 2006 dashboard</td>
  </tr>
</table>

<p align="center">
  <img src="docs/images/showcase/09-guide.png" alt="The 1888 Guide over the dashboard" width="720"><br>
  <b>The 1888 Guide</b>, over the dashboard or any game
</p>

### Game Library views

Each library remembers its own view: press **Y** to choose one.

<table>
  <tr>
    <td width="50%" valign="top"><img src="docs/images/showcase/06-library-launch.png" alt="Launch view"><br><b>Launch</b>: the 2005 "Select a Game" screen, with the game's screenshot, story and ESRB rating</td>
    <td width="50%" valign="top"><img src="docs/images/showcase/17-view-coverflow.png" alt="Cover Flow view"><br><b>Cover Flow</b>: covers side by side, sliding past as you move</td>
  </tr>
  <tr>
    <td valign="top"><img src="docs/images/showcase/18-view-grid.png" alt="Grid view"><br><b>Grid</b>: up to 5 rows of 10 covers</td>
    <td valign="top"><img src="docs/images/showcase/19-view-tiles.png" alt="Tiles view"><br><b>Tiles</b>: rows of covers that roll with you</td>
  </tr>
  <tr>
    <td valign="top"><img src="docs/images/showcase/16-view-list.png" alt="List view"><br><b>List</b>: your games, with the highlighted one's cover or description</td>
    <td valign="top"><img src="docs/images/showcase/07-library-other-view.png" alt="Marquee view"><br><b>Marquee</b>: one game at a time, big, with its artwork</td>
  </tr>
  <tr>
    <td valign="top"><img src="docs/images/showcase/20-view-index.png" alt="Index view"><br><b>Index</b>: the whole library at a glance, in columns</td>
    <td valign="top"><img src="docs/images/showcase/08-game-menu.png" alt="A game's menu"><br><b>A game's menu</b>: launch, saves, DLC, title updates, trainers</td>
  </tr>
</table>

### Everything else

<table>
  <tr>
    <td width="50%" valign="top"><img src="docs/images/showcase/13-store.png" alt="The homebrew store"><br><b>Homebrew store</b>: shelves of homebrew games, apps, emulators and dashboards from the repos you add</td>
    <td width="50%" valign="top"><img src="docs/images/showcase/11-themes.png" alt="System > Themes"><br><b>Themes</b>: switch to the Original Xbox dashboard (2001); Back + Start returns to Blades</td>
  </tr>
  <tr>
    <td valign="top"><img src="docs/images/showcase/14-system-info.png" alt="System Info"><br><b>System Info</b>: live CPU, GPU and memory temperatures, drives, network details and a power menu</td>
    <td valign="top"><img src="docs/images/showcase/15-media.png" alt="Music"><br><b>Media</b>: 1888's music player and Pictures, with your screenshots and a slideshow</td>
  </tr>
</table>

---

<sub>SlopDash is homebrew. It isn't affiliated with or endorsed by Microsoft, and it includes none of Microsoft's files. Xbox, Xbox 360 and Xbox Live are trademarks of Microsoft. Please don't share your dashboard files or anything built from them.</sub>

<p align="center"><sub>Copyright Jakben Imbel · GPL-3.0</sub></p>
