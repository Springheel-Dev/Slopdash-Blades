// Themes: whole dashboard styles (Blades, the original Xbox dashboard, NXE...).
// RetroDash runs one at a time; System > Themes switches between them and sets
// the one it starts with. The choice is kept in game:\RetroDash.ini.
#pragma once

#include <string>
#include <vector>

struct ThemeInfo
{
    const char* id;             // as stored in the settings file
    const wchar_t* name;
    const wchar_t* description;
    bool available;             // built into this RetroDash yet
};

const std::vector<ThemeInfo>& Themes();

// The theme RetroDash starts with (the settings file's choice, else Blades).
std::string DefaultTheme();
bool SetDefaultTheme(const std::string& id);

// The one running now.
std::string CurrentTheme();
const ThemeInfo* FindTheme(const std::string& id);

// Switches to another theme: restarts RetroDash into it (RetroDash relaunches
// itself with the theme as its start-up choice for this run). False if the
// theme isn't available.
bool SwitchTheme(const std::string& id);

// Every theme's own dashboard files sit together on the hard drive, one folder
// per theme (e.g. kThemesDir\blades1888\dash.xex). They are the user's own
// files: RetroDash reads them and never ships them.
static const char* const kThemesDir = "hdd:\\RetroDash\\Themes";
std::string ThemeFolder(const std::string& id);

// Called at start-up: the theme to run (a pending switch, else the default).
std::string StartupTheme();

// The system Guide's skin (see plugin/RetroGuide.cpp). Each theme may have one
// at game:\Guide\<theme id>\skin.xzp; the RetroGuide plugin gives the Guide
// whatever is at game:\Guide\skin.xzp when the console starts. That follows
// the default theme (the one RetroDash starts in), unless the theme's Guide is
// set to the system's. A change shows after a restart.
bool ThemeGuideAvailable(const std::string& id);   // the theme has a Guide skin
bool ThemeGuideOn(const std::string& id);          // and it's to be used (default yes)
bool SetThemeGuide(const std::string& id, bool on);
// Puts the default theme's Guide skin in place, or takes it away. True if the
// Guide will be themed after the next restart.
bool SyncGuideSkin();
