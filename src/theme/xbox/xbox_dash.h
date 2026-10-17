// The Original Xbox theme: the 5960 dashboard's main menu, drawn in 3D from
// the user's own dashboard files (imported on the PC by tools/xboxscene.py into
// <theme folder>\scene.xds). It runs instead of the XUI themes: its own device
// and loop. Returns when SlopDash is to switch to another theme.
#pragma once

#include <string>

int RunXboxDash(const std::string& folder);
