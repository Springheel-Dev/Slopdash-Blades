// The New Xbox Experience theme (the 2008 dashboard): docs/NXE_PLAN.md.
//
// Not built yet. Like Blades it will run the user's own NXE dashboard files,
// from <Themes>\nxe.pak (or a folder <Themes>\nxe), read by the SlopDash
// Importer; SlopDash ships none of them. Until it runs, the theme stays
// unavailable in platform/themes.cpp, so StartupTheme never picks it.
#pragma once

#include <string>

// Runs the NXE theme from its pack (ThemePack("nxe"), "" if none) or its
// folder (ThemeFolder("nxe")). Returns -1 when it can't run, and SlopDash
// starts Blades instead; otherwise the value main() returns.
int RunNxeDash(const std::string& pack, const std::string& folder);
