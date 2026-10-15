// The Blades (launch) theme's colours, the user's own (System > Themes > X,
// the user's request, 2026-10-15): each blade's colour (its background, its
// jewel and its glow), the blades' frames, and the background behind them.
// A colour keeps 1888's shading: each of the skins' own colours takes the
// chosen hue, keeping its lightness (and, for the blades, its saturation).
// The skins are recoloured in memory as SlopDash starts, before XUI reads
// them (theme/blade_colours.inc: where each colour is, tools/bladecolours.py),
// so a change shows after SlopDash restarts.
#pragma once

#include <string>

// The parts that can be coloured, in the order the Themes screen lists them.
int BladeColourParts();
const wchar_t* BladeColourPartName(int part);

// The colours a part can take: 0 is "Original" (1888's own).
int BladeColourCount(int part);
const wchar_t* BladeColourName(int part, int colour);

int BladeColourChoice(int part);
bool SetBladeColourChoice(int part, int colour);

// Recolours the skins (1888's dashuisk, 6717's under M6) for the choices made.
// Call before the skins are loaded.
void ApplyBladeColours();

// Restarts SlopDash so new colours show.
void RestartForBladeColours();
