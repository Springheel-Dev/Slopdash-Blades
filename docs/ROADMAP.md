# SlopDash roadmap

Agreed with the user on 2026-10-13. Nothing here is built yet unless marked.

## In progress

- **Homebrew store (Marketplace blade):** HTTPS (done), 7z unpacker (done), then the store screens: category lists, item details, install, the download queue, Add Repo, Aurora-only items with a red warning, SlopDash Themes. See DECISIONS.md.
- **File Manager** (the Marketplace's third link).

## Getting into games faster

- **Jump by letter** in the Game Library (LT / RT to the previous / next letter).
- **Favourites:** Y on a game pins it; a Favourites entry at the top of the Games blade.
- **Resume last game:** one press from the Games blade (SlopDash already keeps the last-played title).
- **Sort and filter** the library: name, last played, recently added, type (360, Original Xbox, Arcade, homebrew).

## Console management

- **Power menu:** restart SlopDash, restart the console, turn it off.
- **Temperatures and fan** in System Info (from the system controller, which SlopDash already talks to for the tray).
- **Low-space warning** when a drive runs low.
- **Network info on the System blade:** IP address; FTP and debug connection reachable.
- **Join a VPN** in Network Settings: Insignia, "Link" (to be clarified), XLink Kai, Tailscale. Each works differently (see the notes below).

## Content

- **Updates for installed homebrew:** compare installed versions with the repos; flag them on the Marketplace.
- **Rescan when storage is plugged in**, with a toast ("3 new games found").
- **Title updates and DLC per game** in the game's menu, with enable / disable.
- **Screenshot browser** (Media > Pictures).
- **Game saves and trainers in the Game Library** work: the game menu's Saves and Trainers entries (Trainers today only says where to put them).
- **Trainers / cheats in game from the Guide** (RetroGuide is already loaded system-wide).
- **RetroAchievements** integration (scope to be agreed).
- **Spotify** from the Guide's music area (approach to be agreed).

## Look

- **Customise the blades:** colours, backgrounds (each blade already has a wallpaper slot, Picture_blade), and more.
- **Dashboard assets at higher resolution** (sharper at 1080p; see the notes below).

## Dropped

- Clock on the blades, tray from anywhere, remember the last blade (2026-10-13).

## Notes on the harder items

- **Higher-resolution assets:** the Xbox 360 outputs at most 1080p, and SlopDash draws at 1280x720 today, so the real gains are drawing at a native 1920x1080 and using higher-resolution artwork. Microsoft's artwork isn't shipped, so upscaled copies would be made on the console (or the user's PC) from the user's own files, as the rest of SlopDash's assets are.
- **Trainers in game:** a plugin that patches the running game's memory, as Aurora's trainer support does. Offline or single-player only: patching a game on a live service risks a ban.
- **VPNs:** XLink Kai tunnels system link through an engine on a PC or Pi, so the console side is pointing its network at that engine. Tailscale has no Xbox 360 client: either a WireGuard implementation on the console (large) or a subnet router on the user's network. Insignia's support for 360 titles needs checking.
- **RetroAchievements:** it has no Xbox 360 support of its own. Options: show the user's RetroAchievements profile and progress (their web API), and/or achievements inside emulators that run on the 360.
- **Spotify:** there is no Spotify client for the 360 and its streams are DRM-protected. Realistic: Spotify Connect remote control from the Guide (play / pause / skip / what's playing on another device), through Spotify's Web API. Playing audio on the console itself would need an unofficial client, against Spotify's terms.
