// The Blades (launch) theme's colours, the user's own (System > Themes > X):
// each blade's colour (its background, its
// jewel and its glow), the blades' frames, and the background behind them.
// A colour keeps 1888's shading: each of the skins' own colours takes the
// chosen hue, keeping its lightness (and, for the blades, its saturation).
// The skins are recoloured in memory as SlopDash starts, before XUI reads
// them (theme/blade_colours.inc: where each colour is, tools/bladecolours.py),
// so a change shows after SlopDash restarts.
#pragma once

#include <string>
#include <vector>

// The parts that can be coloured, in the order the Themes screen lists them.
int BladeColourParts();
const wchar_t* BladeColourPartName(int part);

// The colours a part can take: 0 is "Original" (1888's own).
int BladeColourCount(int part);
const wchar_t* BladeColourName(int part, int colour);

// A colour by its name ("Dark", "Black"...), 0 (Original) if none has it.
int BladeColourIndex(const wchar_t* name);

int BladeColourChoice(int part);
bool SetBladeColourChoice(int part, int colour);

// Recolours the skins (1888's dashuisk, 6717's under M6) for the choices made.
// Call before the skins are loaded.
void ApplyBladeColours();

// Restarts SlopDash so new colours show.
void RestartForBladeColours();

// The gamer card's look (Customize > Gamer Card): 0 Xbox Live Gold (the
// default), 1 Xbox Live Silver, 2 Offline (1888's offline card).
int GamerCardStyles();
const wchar_t* GamerCardStyleName(int style);
int GamerCardStyle();
bool SetGamerCardStyle(int style);

// Dashboard Trim (the Guide's Personal Settings > Customize, 1888's
// DashStyleSelect): 0 Default, 1 Carbon, 2 Glass. 1888's dash.xex loaded
// dashskn<trim>#BladeSkin.xur over its skin for the signed-in profile's
// DashStyle (920A43C4). SlopDash can't open a signed-in profile, so SlopGuide
// leaves the choice in hdd:\SlopDash\Trims\<XUID>.txt.
int ProfileTrim();
// Loads the trim's blade visuals over the skin (after the skin is loaded).
void LoadTrim();
// A trim chosen or a profile signed in: true when the trim to show differs
// from the one loaded (it shows after SlopDash restarts).
bool TrimChanged();

// Each blade's background picture (Customize > Backgrounds): a PNG, JPG, BMP
// or DDS in game:\Backgrounds (Hdd:\SlopDash\Backgrounds), drawn in the
// blade's own picture slot (1888's Wallpaper, Picture_blade0..4: 1888's
// themes had one per blade). Blades 0 Marketplace .. 4 System; "" none.
int BladeBackgroundBlades();
const wchar_t* BladeBackgroundBladeName(int blade);
std::vector<std::wstring> BladeBackgroundFiles();
std::wstring BladeBackground(int blade);
bool SetBladeBackground(int blade, const std::wstring& file);
// The picture's path for XUI ("file://game:/Backgrounds/<file>"), "" none.
std::wstring BladeBackgroundPath(int blade);

// Each blade's rows (Customize > Blade Rows): which show, and the list rows'
// order. Rows are the blade's parts, in the blade's own order: list rows
// (BladeRowGroup 1) can move among themselves; the others keep their places
// (2: a column that closes up when one is hidden, the Marketplace's tiles;
// 0: fixed, the gamer card, Open Tray, the banners). Blades 0 Marketplace ..
// 4 System. Kept in SlopDash.ini, blades1888.rows.<blade>.
int BladeRowCount(int blade);
const wchar_t* BladeRowName(int blade, int row);
const wchar_t* BladeRowId(int blade, int row);       // the element's id
const wchar_t* BladeRowAltId(int blade, int row);    // another id it can have, or NULL
int BladeRowGroup(int blade, int row);
bool BladeRowLocked(int blade, int row);             // can't be hidden (System's Themes)
bool BladeRowHidden(int blade, int row);
void SetBladeRowHidden(int blade, int row, bool hidden);
// The list rows' order: a smaller rank comes first.
int BladeRowRank(int blade, int row);
// Every row, as the settings list shows them: the blade's order with the
// list rows in theirs.
std::vector<int> BladeRowsListed(int blade);
// List row `row` takes list row `onto`'s place (the rows between move along).
bool MoveBladeRow(int blade, int row, int onto);
// All shown, the blade's own order.
void ResetBladeRows(int blade);
