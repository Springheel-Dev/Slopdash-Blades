# SlopDash

**The 2005 Blades dashboard, back on your Xbox 360.** SlopDash is a homebrew dashboard that runs on the Xbox 360's final system software, **2.0.17559**, and skins it as the original Blades dashboard. It's built from **the original dashboard's own assets**: its scenes, skins, sounds and font, which you supply from your own copies of the 2005 and 2006 dashboard files.

An AI-crafted Xbox 360 homebrew theme switcher that aims to bring back dashboard classics. (SlopDash is its working name.)

![The Games blade](docs/images/showcase/01-blades-games.png)

## A Blades skin for 17559

- **The real 2005 dashboard.** Its scenes come from 2.0.1888's own files. They're upgraded on the fly to run on 17559's newer UI runtime, so the blades, transitions, sounds and font are the originals, not look-alikes.
- **Five blades.** Xbox Live, Games, Media and System from 2005, plus the Marketplace blade from the 2006 dashboard (2.0.6717), added to 1888's own tab strip.
- **The 1888 Guide.** The SlopGuide plugin swaps 17559's Guide for 2005's: the Guide blade, Sign In, Create Gamer Profile, the gamer card and the on-screen keyboard. Its Customize screen brings back the Carbon and Glass backgrounds and custom colours.
- **The rest of 17559's look is gone.** Screens 17559 would show (the gamer card, Create Profile, the device selector) open as 1888's versions.

| | |
|---|---|
| ![Xbox Live blade](docs/images/showcase/02-blades-xboxlive.png) | ![Media blade](docs/images/showcase/03-blades-media.png) |
| ![System blade](docs/images/showcase/04-blades-system.png) | ![Marketplace blade](docs/images/showcase/05-blades-marketplace.png) |

## Your games, in Blades style

- **One library** for Xbox 360, Xbox Live Arcade, Original Xbox and homebrew games, from the hard drive and USB, with covers and official names. It rescans by itself when you plug in a USB drive.
- **Seven library views** (below), chosen for each library with Y.
- **A menu for each game:** saved games (copy them between drives, or delete them), downloadable content and title updates (switch each on or off), and trainers. Aurora's trainer packs work as they are.
- **Emulators** get a section of their own on the Games blade.

| | |
|---|---|
| ![A game's menu](docs/images/showcase/08-game-menu.png) | ![The 1888 Guide](docs/images/showcase/09-guide.png) |

### Seven ways to browse

| | |
|---|---|
| ![Launch view](docs/images/showcase/06-library-launch.png)<br>**Launch:** the 2005 "Select a Game" screen, with covers, the highlighted game's screenshot, story and ESRB rating | ![Marquee view](docs/images/showcase/07-library-other-view.png)<br>**Marquee:** one game at a time, big, with its artwork |
| ![List view](docs/images/showcase/16-view-list.png)<br>**List:** your games, with the highlighted game's description or cover beside them | ![Cover Flow view](docs/images/showcase/17-view-coverflow.png)<br>**Cover Flow:** covers side by side, sliding past as you move |
| ![Grid view](docs/images/showcase/18-view-grid.png)<br>**Grid:** covers in rows, as many as you like, up to 5 rows of 10 | ![Tiles view](docs/images/showcase/19-view-tiles.png)<br>**Tiles:** rows of covers that roll up and down with you |
| ![Index view](docs/images/showcase/20-view-index.png)<br>**Index:** just the names, small, in columns: the whole library at a glance | |

## And more

- **The Original Xbox dashboard, too:** System > Themes switches SlopDash to the 2001 dashboard, run from its own scene scripts, meshes and textures (from your copy of the Original Xbox dashboard's files). Back + Start returns to Blades.
- **Homebrew store** on the Marketplace blade: shelves of homebrew games, apps, emulators and dashboards from the repos you add, with Active Downloads and update checks for what you've installed. *(Installing on the console is still being tested.)*
- **Media:** 1888's Pictures screens with your in-game screenshots and a slideshow, the music player, and an Applications list with icons.
- **System:** Console Settings, Network Settings, Memory (your storage devices and their content, by category), and System Info with live temperatures, network details and a power menu. A toast warns you when the hard drive is nearly full.
- **In the Guide:** a Trainers panel to switch cheats on in game, and Plugins to load other DashLaunch plugins. *(Both are still being checked on the console.)*
- **RetroAchievements:** sign in once from the Xbox Live blade.

| | |
|---|---|
| ![System > Themes](docs/images/showcase/11-themes.png) | ![The homebrew store](docs/images/showcase/13-store.png) |
| ![System Info](docs/images/showcase/14-system-info.png) | ![Music](docs/images/showcase/15-media.png) |

## Install

You need an Xbox 360 on 2.0.17559 softmodded with BadUpdate or ABadAvatar (with XeUnshackle) or Peer Pressure, its USB stick, a Windows PC, and **your own copies of the 2005 and 2006 dashboard files**. SlopDash doesn't include them.

The **SlopDash Importer** builds SlopDash from your files and puts it in `\Apps\SlopDash` on your stick. Then you add two lines to `launch.ini`. The step-by-step guide, with the exact files and where everything goes, is in **[BRING_YOUR_OWN.md](BRING_YOUR_OWN.md)**.

## Building it

Git Bash on Windows, with the Xbox 360 XDK:

- `./build.sh` builds `build/SlopDash.xex`;
- `./plugin/build.sh` builds SlopGuide;
- `./importer/build.sh` builds the importer (see [importer/README.md](importer/README.md)).

The design notes are in [docs/DECISIONS.md](docs/DECISIONS.md).

## Legal

SlopDash is homebrew. It isn't affiliated with or endorsed by Microsoft, and it includes none of Microsoft's files: the dashboard's assets come from your own copies, on your own PC. Xbox, Xbox 360 and Xbox Live are trademarks of Microsoft. Don't share your dashboard files or anything built from them.

Copyright Jakben Imbel.
