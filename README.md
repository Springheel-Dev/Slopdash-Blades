<h1 align="center">SlopDash</h1>

<p align="center">
  <b>The 2005 Blades dashboard, reborn on your Xbox 360.</b><br>
  An AI-assisted recreation of the original Blades dashboard, for system software 2.0.17559.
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
  <a href="#whats-slopdash">What's SlopDash?</a> ·
  <a href="#work-in-progress">Work in progress</a> ·
  <a href="#what-do-you-need">What do you need?</a> ·
  <a href="#screenshots">Screenshots</a>
</p>

---

## What's SlopDash?

SlopDash is an AI-assisted recreation of the Xbox 360's original Blades dashboard (2.0.1888, 2005), running on the final system software, 2.0.17559. It uses the 2005 dashboard's own blades, transitions, sounds and font, built from your copy of its files, so it looks, sounds and moves as it did. On top of that, it's a full homebrew dashboard:

- **The real Blades:** Xbox Live, Games, Media and System, plus the Marketplace blade from the 2006 dashboard.
- **The 2005 Guide:** the Guide button opens 1888's Guide over the dashboard or any game. That covers Sign In, your gamer card, Edit Gamer Profile and your achievements: every game you've played, each game's achievements with their unlock dates, and each achievement's details.
- **Plugin support:** switch your DashLaunch plugins on and off from the Guide (Personal Settings > Plugins), with no editing of `launch.ini`.
- **Homebrew Marketplace blade:** browse and install homebrew games, apps, emulators and dashboards from the repos you add, with download progress and update checks.
- **File Manager:** browse your drives and folders, with game folders named by their game.
- **Game Library:** Xbox 360, Arcade, Original Xbox and homebrew games in one place, with covers, screenshots, ESRB ratings and seven ways to browse. Each game has its own menu: saved games, downloadable content, title updates and trainers.
- **Trainer support:** switch a game's trainers on and off from its menu. Aurora's trainer packs work as they are.
- **Title updates:** switch each game's title updates and downloadable content on or off.
- **Emulator support:** install emulators from the Marketplace blade and start them from Games > Emulators.
- **Interchangeable with Aurora:** use either one, or switch between them in `launch.ini`. SlopDash reads Aurora's trainer packs and the same homebrew repos, and keeps its own folders and settings, so neither disturbs the other.

It doesn't replace your dashboard for good. Take its line out of `launch.ini`, or start without the stick, and your console is as it was.

## Work in progress

- **RetroAchievements:** signing in works; the achievements themselves are still to come.
- **Screen recorder:** not possible. On the console it managed about a frame a second, because the Xbox 360's hardware can't capture and compress the screen fast enough, so it's shelved.
- **Trainers in games:** the Guide's Trainer screen is built and being tested with real trainers, along with searching a game's memory to make your own cheats.
- **Faster ways into your games:** jump by letter, favourites, resume your last game, and sorting and filtering the library.
- **USB keyboard and mouse:** typing wherever the on-screen keyboard opens, and pointing and clicking on the dashboard and in the Guide.
- **Customising the blades:** your own colours and backgrounds.

## What do you need?

- **A softmodded Xbox 360** on 2.0.17559, running BadUpdate, ABadAvatar (with XeUnshackle) or Peer Pressure, and the USB stick it starts from. With Peer Pressure, SlopDash runs as your dashboard, but the 2005 Guide doesn't, because Peer Pressure doesn't load DashLaunch plugins.
- **The [SlopDash Importer](importer/README.md)**, and your own dashboard files. SlopDash is **bring your own assets**: it ships nothing of Microsoft's. You give the importer your own copies of the 2005 dashboard's files and one file from the 2.0.6717 system update, and it builds everything SlopDash needs on your PC and puts it on your USB stick. Nothing is downloaded or uploaded. [The importer's README](importer/README.md) lists the exact files and where they come from.

To build SlopDash from source, see [docs/DECISIONS.md](docs/DECISIONS.md) and the build scripts (`build.sh`, `plugin/build.sh`, `importer/build.sh`).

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

### The 2005 Guide

<p align="center">
  <img src="docs/images/showcase/09-guide.png" alt="The 1888 Guide over the dashboard" width="720"><br>
  <b>The Guide</b>, over the dashboard or any game
</p>

<table>
  <tr>
    <td width="50%" valign="top"><img src="docs/images/showcase/21-guide-all-games.png" alt="The Guide's games list"><br><b>Your games</b>, with each one's achievements and gamerscore</td>
    <td width="50%" valign="top"><img src="docs/images/showcase/22-guide-achievements.png" alt="A game's achievements in the Guide"><br><b>A game's achievements</b>, with the highlighted one's details and unlock date</td>
  </tr>
</table>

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
    <td width="50%" valign="top"><img src="docs/images/showcase/13-store.png" alt="The homebrew Marketplace"><br><b>Homebrew Marketplace</b>: shelves of homebrew games, apps, emulators and dashboards from the repos you add</td>
    <td width="50%" valign="top"><img src="docs/images/showcase/14-system-info.png" alt="System Info"><br><b>System Info</b>: live CPU, GPU and memory temperatures, drives, network details and a power menu</td>
  </tr>
  <tr>
    <td valign="top"><img src="docs/images/showcase/15-media.png" alt="Music"><br><b>Media</b>: 1888's music player and Pictures, with your screenshots and a slideshow</td>
    <td valign="top"></td>
  </tr>
</table>
