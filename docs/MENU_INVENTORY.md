# Menu inventory (crawl of 2026-10-14)

Every blade, screen and sub-screen of SlopDash's Blades Homebrew theme, opened
on the console (signed out and signed in), three to four levels deep. **Works**
means it opens, reads right and does what it says. Items fixed during the crawl
are marked *(fixed)*.

## Everywhere

| Item | State |
|---|---|
| A/B/X/Y legends | *(fixed)* Empty legends (blank Y/X icons on most screens) are hidden; Sign Out shows only to someone signed in. |
| Info panes | *(fixed)* Built once per move (they were built twice, about 30 ms each). |
| Screen dimming during automated tests | *(fixed)* Automation resets the console's inactivity timer. |

## Xbox Live

| Item | State |
|---|---|
| Sign In card (signed out) | Works: opens the console's sign-in, 1888 style. Its list takes about 2 s to fill. |
| Your gamer card (signed in) | *(fixed)* A shows your gamer card (it did nothing). |
| Join Xbox Live / Connect to Xbox Live | *(new)* RetroAchievements: sign in (keyboard: username, then password), points, emulators, sign out. |
| Recover Gamertag | *(fixed)* Says "Cannot Connect. SlopDash Runs Offline" (it did nothing). |
| Xbox Live banner | *(fixed)* Goes to the Marketplace blade. |
| Open Tray | Works. *(fixed)* Opening the tray restarted SlopDash (xam exits a title on eject unless its xex has the no-force-reboot privilege; SlopDash's now does). |

## Marketplace (homebrew store)

| Item | State |
|---|---|
| Six tiles | *(new)* Each opens its shelf: the repos' items with author, size, install folder, repo, description. ConsoleMods: Homebrew Games 31, Apps 20, Emulators 42, Dashboards 12, Other 44. |
| Install | *(new)* A twice; downloads and unpacks in the background. **Not yet tried on the console** (it writes to the hard drive). |
| Aurora-only items | *(new)* Red "Cannot Download. Aurora Only". |
| SlopDash Themes | Empty: no SlopDash themes repo exists yet. |
| Add Repo | *(new)* Keyboard entry; X removes added repos. |
| Active Downloads | *(new)* Progress, cancel. |
| File Manager | *(new)* Drives, then folders (looking only). |

## Games

| Item | State |
|---|---|
| Create Gamer Profile (signed out) | Works (the console's own, 1888 style). |
| Game Library | Works. *(fixed)* The cover now loads once you stop on a game (each move cost 50–60 ms). |
| Some games have no icon | **Open:** e.g. Assassin's Creed Brotherhood, II, III show no icon in the list. |
| Game menu: Launch, Achievements, Screenshots, Saved Games, DLC, Title Updates, Trainers, File Manager, Game Settings | All open. *(fixed)* Saved Games opened in 380 ms (it scanned twice). *(new)* Saved Games: Y copies to the other drive. DLC and Title Updates: A switches on/off. *(new)* Trainers: the game's trainers (name, author, title update, cheats), A its cheats (on/off, Clear All), Y start it with the game. |
| Emulators | *(new)* The Emulators folders (HDD, USB): where the store's Emulators install. None on the console yet. |
| Xbox Live Arcade: My Arcade Games, Download Games, Last Played Game | Work; Last Played says "none" without an Arcade game played. |
| Achievements (signed in) | Works: all games grid, per-game grids. |
| Played Games | Works. To be removed (the user's request, on the roadmap). |
| Library Settings (Y): Scan Paths, Library View | Work. |

## Media

| Item | State |
|---|---|
| Music | *(fixed)* The pane shows each source's name, icon and 1888's own words (it showed `<Source Name>`, `<Text>` and a spinner). **Open:** the sources (Hard Drive, Computer, Disc, Portable Device) do nothing on A. |
| Music Player | *(fixed)* 1888's empty state instead of placeholder text. **Open:** no playback (the console's music player API is there to use). |
| Pictures | *(fixed)* Same pane fix. **Open:** sources do nothing on A. |
| Video | *(fixed)* "No videos found." instead of `<Message>` and a spinner. **Open:** no video listing. |
| Applications | *(new)* The Apps folders (HDD, USB): Aurora, Simple 360 NAND Flasher, XM360, XPG Chameleon. Launch, File Manager. |
| Media Center | **Open:** does nothing; first focus costs a 360 ms hitch (its pane's art loads). |

## System

| Item | State |
|---|---|
| Console Settings: Display, Audio (Analog, Digital), Language, Clock (4 screens), Locale, Auto-Off, Screen Saver, Remote Control, System Info | All open and read the console's settings, and change them, except Display (shown only). *(fixed)* Language and Locale now change the console's (as 1888's dash writes them); Display shows 1888's TV picture with the mode. *(new)* System Info: 1888's serial number and console ID lines, then IP address, debug connection, temperatures (live), drives, video, language, dashboard build and system version; Y Power. |
| Family Settings | *(fixed)* Every entry says "Not Available" (it opened empty rating screens); changing parental controls could lock games away. Done goes back. |
| Memory | Works (drives with bars). *(fixed)* A on a drive opens the File Manager there; Y Device Options (not built) is no longer shown. |
| Network Settings | *(fixed)* Test Xbox Live Connection runs SlopDash's own test on 1888's screen (adapter, IP, DNS, internet; MTU/ICMP/NAT "Not Run"); Edit Settings shows the connection's details; Test Media Connection and Restore to Factory Defaults say they aren't available. *(new)* Windows Connect Now is now Join a Service ("Coming Soon"). |
| Computers | *(fixed)* Both entries say "Cannot Connect. Not Supported". |
| Themes | Works. *(fixed)* Y Customize (no options for Blades Homebrew yet) no longer shown. |

## Guide (RetroGuide)

| Item | State |
|---|---|
| Guide, signed in and out | Opens, 1888 style. |
| Xbox Dashboard > Yes | **Open:** plugin 0.49 is on the stick (loads at the next restart). It shows the box on 1888's own error blade and logs the exit; to be tested. |
| Achievements in the Guide | **Open:** still 17559's screen; needs the console's `gamerprofile.xex` and its scene names. |
