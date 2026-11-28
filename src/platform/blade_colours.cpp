#include "platform/blade_colours.h"

#include <xtl.h>
#include <xui.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "platform/log.h"
#include "platform/profiles.h"
#include "platform/resources.h"
#include "platform/settings.h"

namespace {

#include "theme/blade_colours.inc"

// The parts, in kColour... order (the .inc's groups), and their settings keys.
struct Part
{
    const char* key;
    const wchar_t* name;
    bool hued;              // a blade's own colour (only its coloured parts change); else frames / background
};
const Part kParts[kColourGroups] = {
    { "marketplace", L"Marketplace", true },
    { "live", L"Xbox Live", true },
    { "games", L"Games", true },
    { "media", L"Media", true },
    { "system", L"System", true },
    { "frames", L"Blades", false },
    { "background", L"Background", false },
};

// The colours: a hue (degrees), or none (greys) with a lightness change, or
// the part's own colour darker (kOwnHue: Dark Mode's).
const float kOwnHue = -2;
struct Colour
{
    const wchar_t* name;
    float hue;              // degrees; < 0: grey; kOwnHue: the part's own hue
    float light;            // greys and own hue: 0 keeps the lightness; < 0 darker, > 0 lighter
};
const Colour kColours[] = {
    { L"Original", -1, 0 },
    { L"Red", 0, 0 },          { L"Orange", 26, 0 },      { L"Gold", 42, 0 },
    { L"Yellow", 56, 0 },      { L"Lime", 85, 0 },        { L"Green", 125, 0 },
    { L"Teal", 168, 0 },       { L"Cyan", 188, 0 },       { L"Blue", 212, 0 },
    { L"Indigo", 240, 0 },     { L"Purple", 272, 0 },     { L"Magenta", 300, 0 },
    { L"Pink", 330, 0 },
    { L"Silver", -1, 0.25f },  { L"Charcoal", -1, -0.55f }, { L"Black", -1, -0.85f },
    { L"Dark", kOwnHue, -0.5f },
};
const int kColourCount = sizeof(kColours) / sizeof(kColours[0]);

std::string Key(int part)
{
    return std::string("blades1888.colour.") + kParts[part].key;
}

// --- HSL ---------------------------------------------------------------------------
void ToHsl(float r, float g, float b, float& h, float& s, float& l)
{
    float mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    float mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    l = (mx + mn) / 2;
    if (mx == mn)
    {
        h = s = 0;
        return;
    }
    float d = mx - mn;
    s = l > 0.5f ? d / (2 - mx - mn) : d / (mx + mn);
    if (mx == r)
        h = (g - b) / d + (g < b ? 6 : 0);
    else if (mx == g)
        h = (b - r) / d + 2;
    else
        h = (r - g) / d + 4;
    h *= 60;
}

float Channel(float p, float q, float t)
{
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0f / 6) return p + (q - p) * 6 * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6;
    return p;
}

void FromHsl(float h, float s, float l, float& r, float& g, float& b)
{
    if (s <= 0)
    {
        r = g = b = l;
        return;
    }
    float q = l < 0.5f ? l * (1 + s) : l + s - l * s, p = 2 * l - q, hh = h / 360;
    r = Channel(p, q, hh + 1.0f / 3);
    g = Channel(p, q, hh);
    b = Channel(p, q, hh - 1.0f / 3);
}

unsigned Byte(float v)
{
    return v <= 0 ? 0 : v >= 1 ? 255 : (unsigned)(v * 255 + 0.5f);
}

// One of the skins' colours in the chosen colour. A blade's: only its coloured
// parts (its shines and shadows, near grey, stay); the hue changes, its own
// saturation and lightness kept. The frames and the background are grey: the
// hue with a tint's saturation, the lightness kept (the background's black
// lifted a little, so the colour shows). Greys: the colour's lightness change.
unsigned Recolour(unsigned argb, const Part& part, const Colour& c, bool background)
{
    float r = ((argb >> 16) & 255) / 255.0f, g = ((argb >> 8) & 255) / 255.0f, b = (argb & 255) / 255.0f;
    float h, s, l;
    ToHsl(r, g, b, h, s, l);
    if (part.hued && s < 0.15f)
        return argb;
    if (c.hue == kOwnHue)
        l = l * (1 + c.light);      // its own hue and saturation, darker
    else if (c.hue < 0)
    {
        s = 0;
        l = c.light < 0 ? l * (1 + c.light) : l + (1 - l) * c.light;
    }
    else if (part.hued)
        h = c.hue;
    else
    {
        h = c.hue;
        s = background ? 0.7f : 0.45f;
        if (background && l < 0.12f)
            l = 0.12f;
    }
    FromHsl(h, s, l, r, g, b);
    return (argb & 0xFF000000) | (Byte(r) << 16) | (Byte(g) << 8) | Byte(b);
}

}  // namespace

int BladeColourParts()
{
    return kColourGroups;
}

const wchar_t* BladeColourPartName(int part)
{
    return part >= 0 && part < kColourGroups ? kParts[part].name : L"";
}

int BladeColourCount(int)
{
    return kColourCount;
}

const wchar_t* BladeColourName(int, int colour)
{
    return colour >= 0 && colour < kColourCount ? kColours[colour].name : L"";
}

int BladeColourIndex(const wchar_t* name)
{
    for (int i = 0; i < kColourCount; i++)
        if (!wcscmp(kColours[i].name, name))
            return i;
    return 0;
}

int BladeColourChoice(int part)
{
    if (part < 0 || part >= kColourGroups)
        return 0;
    std::string v = GetSetting(Key(part).c_str());
    for (int i = 1; i < kColourCount; i++)
    {
        char name[32];
        WideCharToMultiByte(CP_ACP, 0, kColours[i].name, -1, name, sizeof(name), NULL, NULL);
        if (v == name)
            return i;
    }
    return 0;
}

bool SetBladeColourChoice(int part, int colour)
{
    if (part < 0 || part >= kColourGroups || colour < 0 || colour >= kColourCount)
        return false;
    char name[32] = "";
    if (colour > 0)
        WideCharToMultiByte(CP_ACP, 0, kColours[colour].name, -1, name, sizeof(name), NULL, NULL);
    return SetSetting(Key(part).c_str(), name);
}

void ApplyBladeColours()
{
    int choice[kColourGroups];
    bool any = false;
    for (int p = 0; p < kColourGroups; p++)
    {
        choice[p] = BladeColourChoice(p);
        any = any || choice[p] != 0;
    }
    if (!any)
        return;
    unsigned size[2] = { 0, 0 };
    unsigned char* skin[2] = { PackageFileForEdit(L"dashuisk", L"skin.xur", &size[0]),
                               PackageFileForEdit(L"dashuisk6717", L"skin.xur", &size[1]) };
    unsigned changed = 0, skipped = 0;
    for (size_t i = 0; i < sizeof(kBladeColourSpots) / sizeof(kBladeColourSpots[0]); i++)
    {
        const BladeColourSpot& spot = kBladeColourSpots[i];
        int c = choice[spot.group];
        unsigned char* d = skin[spot.skin];
        if (!c)
            continue;
        if (!d || spot.offset + 4 > size[spot.skin])
        {
            skipped++;
            continue;
        }
        unsigned char* at = d + spot.offset;
        unsigned now = ((unsigned)at[0] << 24) | ((unsigned)at[1] << 16) | ((unsigned)at[2] << 8) | at[3];
        if (now != spot.argb)
        {
            skipped++;              // not the skin this table was made from
            continue;
        }
        unsigned v = Recolour(now, kParts[spot.group], kColours[c], spot.group == kColourBackground);
        at[0] = (unsigned char)(v >> 24);
        at[1] = (unsigned char)(v >> 16);
        at[2] = (unsigned char)(v >> 8);
        at[3] = (unsigned char)v;
        changed++;
    }
    Log("blade colours: %u changed, %u left (not the expected skin)", changed, skipped);
}

void RestartForBladeColours()
{
    Log("blade colours: restarting to show them");
    LogFlush();
    SoundsSettled();
    XLaunchNewImage("game:\\SlopDash.xex", 0);
}

// --- The gamer card's look (Customize > Gamer Card) ----------
// 1888's gamer card has an Xbox Live Gold banner, a Silver one (GamerCard.xur's
// membershipTierScene: graphic_gold, graphic_silver) and an offline card
// (offlineBaseScene: Gamerscore, Games, Achievements). Kept in the settings and
// in cache\gamercard.txt (its name), where SlopGuide's Guide card reads it.
namespace {
const wchar_t* const kCardStyles[] = { L"Xbox Live Gold", L"Xbox Live Silver", L"Offline" };
const char* const kCardKeys[] = { "", "Silver", "Offline" };
const int kCardStyleCount = sizeof(kCardStyles) / sizeof(kCardStyles[0]);
}

int GamerCardStyles()
{
    return kCardStyleCount;
}

const wchar_t* GamerCardStyleName(int style)
{
    return style >= 0 && style < kCardStyleCount ? kCardStyles[style] : L"";
}

int GamerCardStyle()
{
    std::string v = GetSetting("blades1888.gamercard");
    for (int i = 1; i < kCardStyleCount; i++)
        if (v == kCardKeys[i])
            return i;
    return 0;
}

bool SetGamerCardStyle(int style)
{
    if (style < 0 || style >= kCardStyleCount)
        return false;
    CreateDirectoryA("game:\\cache", NULL);
    HANDLE h = CreateFileA("game:\\cache\\gamercard.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD put = 0;
        WriteFile(h, kCardKeys[style], (DWORD)strlen(kCardKeys[style]), &put, NULL);
        CloseHandle(h);
    }
    return SetSetting("blades1888.gamercard", kCardKeys[style]);
}

// --- Dashboard Trim ------------------------------------------------------------
namespace {
int g_trimLoaded = 0;
}

int ProfileTrim()
{
    for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
    {
        XUID xuid = 0;
        if (XUserGetSigninState(i) == eXUserSigninState_NotSignedIn || XUserGetXUID(i, &xuid) != ERROR_SUCCESS ||
            xuid == HiddenProfile())
            continue;
        char path[64], text[4] = "";
        _snprintf_s(path, sizeof(path), _TRUNCATE, "hdd:\\SlopDash\\Trims\\%016I64X.txt", xuid);
        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return 0;
        DWORD got = 0;
        ReadFile(h, text, sizeof(text) - 1, &got, NULL);
        CloseHandle(h);
        int trim = atoi(text);
        return trim == 1 || trim == 2 ? trim : 0;
    }
    return 0;
}

void LoadTrim()
{
    // (Kept even if it fails to load: TrimChanged mustn't restart SlopDash
    // over and over for a trim that can't show.)
    int trim = g_trimLoaded = ProfileTrim();
    std::wstring base;
    if (!trim || !PackageLocator(trim == 1 ? L"dashskn1" : L"dashskn2", base))
        return;
    // As 1888 (920D0750): its visuals over the skin's, under no prefix. (Not
    // LoadSkin: that moves the skin's base path to this package.)
    std::wstring file = base + L"BladeSkin.xur";
    HRESULT hr = XuiLoadVisualFromBinary(file.c_str(), NULL);
    Log("trim %d %S: %08X", trim, file.c_str(), (unsigned)hr);
}

bool TrimChanged()
{
    return ProfileTrim() != g_trimLoaded;
}

// --- Backgrounds -----------------------------------------------------------------
namespace {
const wchar_t* const kBackgroundBlades[] = { L"Marketplace", L"Xbox Live", L"Games", L"Media", L"System" };
const int kBackgroundBladeCount = 5;

std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++)
        s += w[i] < 128 ? (char)w[i] : '_';
    return s;
}

bool PictureName(const char* name)
{
    const char* dot = strrchr(name, '.');
    return dot && (!_stricmp(dot, ".png") || !_stricmp(dot, ".jpg") || !_stricmp(dot, ".jpeg") ||
                   !_stricmp(dot, ".bmp") || !_stricmp(dot, ".dds"));
}
}

int BladeBackgroundBlades()
{
    return kBackgroundBladeCount;
}

const wchar_t* BladeBackgroundBladeName(int blade)
{
    return blade >= 0 && blade < kBackgroundBladeCount ? kBackgroundBlades[blade] : L"";
}

std::vector<std::wstring> BladeBackgroundFiles()
{
    std::vector<std::wstring> files;
    CreateDirectoryA("game:\\Backgrounds", NULL);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("game:\\Backgrounds\\*", &fd);
    if (h == INVALID_HANDLE_VALUE)
        return files;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && PictureName(fd.cFileName))
        {
            std::wstring w;
            for (const char* c = fd.cFileName; *c; c++)
                w += (wchar_t)(unsigned char)*c;
            files.push_back(w);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (size_t i = 1; i < files.size(); i++)        // by name
        for (size_t j = i; j > 0 && _wcsicmp(files[j].c_str(), files[j - 1].c_str()) < 0; j--)
            files[j].swap(files[j - 1]);
    return files;
}

std::wstring BladeBackground(int blade)
{
    if (blade < 0 || blade >= kBackgroundBladeCount)
        return L"";
    char key[40];
    _snprintf_s(key, sizeof(key), _TRUNCATE, "blades1888.background.%d", blade);
    std::string v = GetSetting(key);
    return std::wstring(v.begin(), v.end());
}

bool SetBladeBackground(int blade, const std::wstring& file)
{
    if (blade < 0 || blade >= kBackgroundBladeCount)
        return false;
    char key[40];
    _snprintf_s(key, sizeof(key), _TRUNCATE, "blades1888.background.%d", blade);
    return SetSetting(key, Narrow(file));
}

std::wstring BladeBackgroundPath(int blade)
{
    std::wstring f = BladeBackground(blade);
    if (f.empty())
        return L"";
    DWORD at = GetFileAttributesA(("game:\\Backgrounds\\" + Narrow(f)).c_str());
    if (at == (DWORD)-1)
        return L"";                                  // gone from the folder: none
    return L"file://game:/Backgrounds/" + f;
}

// --- Blade rows ------------------------------------------------------------------
namespace {
struct RowDef
{
    const wchar_t* id;
    const wchar_t* alt;
    const wchar_t* name;
    int group;              // 0 fixed, 1 list (moves), 2 column (closes up)
    bool locked;
};
const RowDef kMarketplaceRows[] = {
    { L"btnTile0", NULL, L"Homebrew Games", 2, false },
    { L"btnTile1", NULL, L"Homebrew Apps", 2, false },
    { L"btnTile2", NULL, L"Emulators", 2, false },
    { L"btnTile4", NULL, L"SlopDash Themes", 2, false },
    { L"btnTile5", NULL, L"Other", 2, false },
    { L"rdFeatured", NULL, L"Featured Banner", 0, false },
    { L"btnAddRepo", NULL, L"Manage Repos", 1, false },
    { L"btnActiveDownloads", NULL, L"Active Downloads", 1, false },
    { L"btnFileManager", NULL, L"File Manager", 1, false },
};
const RowDef kLiveRows[] = {
    { L"ctlGamerCard", L"fakeGamerCard", L"Gamer Card", 0, false },
    { L"btnJoinXbox", L"btnConnect", L"RetroAchievements", 1, false },
    { L"btn_AdBanner", NULL, L"Xbox Live Banner", 0, false },
    { L"btn_tray", NULL, L"Open Tray", 0, false },
};
const RowDef kGamesRows[] = {
    { L"ctlGamerCard", L"fakeGamerCard", L"Gamer Card", 0, false },
    { L"navCreateProfile", NULL, L"Create Gamer Profile", 1, false },
    { L"navGames", NULL, L"Play Last Game", 1, false },
    { L"navDemos", NULL, L"Game Library", 1, false },
    { L"navArcade", NULL, L"Xbox Live Arcade", 1, false },
    { L"navTrailers", NULL, L"Emulators", 1, false },
    { L"navAchievements", NULL, L"Achievements", 1, false },
    { L"btn_tray", NULL, L"Open Tray", 0, false },
};
const RowDef kMediaRows[] = {
    { L"ctlGamerCard", L"fakeGamerCard", L"Gamer Card", 0, false },
    { L"navApps", NULL, L"Applications", 1, false },
    { L"navMusic", NULL, L"Music", 1, false },
    { L"navPictures", NULL, L"Media", 1, false },
    { L"navMCX", NULL, L"Media Center", 1, false },
    { L"btn_tray", NULL, L"Open Tray", 0, false },
};
const RowDef kSystemRows[] = {
    { L"navSettings", NULL, L"Console Settings", 1, false },
    { L"navPControls", NULL, L"Family Settings", 1, false },
    { L"navMemory", NULL, L"Memory", 1, false },
    { L"navNetwork", NULL, L"Network Settings", 1, false },
    { L"navWindowMediaConnect", NULL, L"Computers", 1, false },
    { L"navSystemSetUp", NULL, L"Themes", 1, true },
};
struct BladeRows
{
    const RowDef* rows;
    int count;
};
const BladeRows kBladeRows[] = {
    { kMarketplaceRows, ARRAYSIZE(kMarketplaceRows) }, { kLiveRows, ARRAYSIZE(kLiveRows) },
    { kGamesRows, ARRAYSIZE(kGamesRows) }, { kMediaRows, ARRAYSIZE(kMediaRows) },
    { kSystemRows, ARRAYSIZE(kSystemRows) },
};

// The saved state: the list rows' order (ids) and the hidden rows (ids).
struct RowState
{
    bool loaded;
    std::vector<std::wstring> order;
    std::vector<std::wstring> hidden;
};
RowState g_rowState[5];

const RowDef* Def(int blade, int row)
{
    if (blade < 0 || blade >= 5 || row < 0 || row >= kBladeRows[blade].count)
        return NULL;
    return &kBladeRows[blade].rows[row];
}

void RowKey(int blade, char* key, size_t size)
{
    _snprintf_s(key, size, _TRUNCATE, "blades1888.rows.%d", blade);
}

// "id,id,-id,..." (a leading '-': hidden).
RowState& Rows(int blade)
{
    RowState& s = g_rowState[blade];
    if (s.loaded)
        return s;
    s.loaded = true;
    char key[32];
    RowKey(blade, key, sizeof(key));
    std::string v = GetSetting(key);
    size_t at = 0;
    while (at <= v.size() && !v.empty())
    {
        size_t comma = v.find(',', at);
        std::string part = v.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        bool hide = !part.empty() && part[0] == '-';
        std::wstring id(part.begin() + (hide ? 1 : 0), part.end());
        if (!id.empty())
        {
            for (int r = 0; r < kBladeRows[blade].count; r++)
                if (id == kBladeRows[blade].rows[r].id && kBladeRows[blade].rows[r].group == 1)
                    s.order.push_back(id);
            if (hide)
                s.hidden.push_back(id);
        }
        if (comma == std::string::npos)
            break;
        at = comma + 1;
    }
    return s;
}

void SaveRows(int blade)
{
    RowState& s = Rows(blade);
    std::string v;
    std::vector<int> listed = BladeRowsListed(blade);
    for (size_t i = 0; i < listed.size(); i++)
    {
        const RowDef* d = Def(blade, listed[i]);
        bool hide = BladeRowHidden(blade, listed[i]);
        if (d->group != 1 && !hide)
            continue;
        if (!v.empty())
            v += ',';
        if (hide)
            v += '-';
        for (const wchar_t* c = d->id; *c; c++)
            v += (char)*c;
    }
    char key[32];
    RowKey(blade, key, sizeof(key));
    SetSetting(key, v);
    (void)s;
}

bool Has(const std::vector<std::wstring>& list, const wchar_t* id)
{
    for (size_t i = 0; i < list.size(); i++)
        if (list[i] == id)
            return true;
    return false;
}
}  // namespace

int BladeRowCount(int blade)
{
    return blade >= 0 && blade < 5 ? kBladeRows[blade].count : 0;
}

const wchar_t* BladeRowName(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    return d ? d->name : L"";
}

const wchar_t* BladeRowId(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    return d ? d->id : L"";
}

const wchar_t* BladeRowAltId(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    return d ? d->alt : NULL;
}

int BladeRowGroup(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    return d ? d->group : 0;
}

bool BladeRowLocked(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    return d && d->locked;
}

bool BladeRowHidden(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    return d && !d->locked && Has(Rows(blade).hidden, d->id);
}

void SetBladeRowHidden(int blade, int row, bool hidden)
{
    const RowDef* d = Def(blade, row);
    if (!d || d->locked)
        return;
    RowState& s = Rows(blade);
    std::vector<std::wstring> keep;
    for (size_t i = 0; i < s.hidden.size(); i++)
        if (s.hidden[i] != d->id)
            keep.push_back(s.hidden[i]);
    if (hidden)
        keep.push_back(d->id);
    s.hidden.swap(keep);
    SaveRows(blade);
}

int BladeRowRank(int blade, int row)
{
    const RowDef* d = Def(blade, row);
    if (!d)
        return 0x7FFF;
    RowState& s = Rows(blade);
    for (size_t i = 0; i < s.order.size(); i++)
        if (s.order[i] == d->id)
            return (int)i;
    return 1000 + row;
}

std::vector<int> BladeRowsListed(int blade)
{
    std::vector<int> list, out;
    int n = BladeRowCount(blade);
    for (int r = 0; r < n; r++)
        if (BladeRowGroup(blade, r) == 1)
            list.push_back(r);
    for (size_t i = 1; i < list.size(); i++)        // by rank
        for (size_t j = i; j > 0 && BladeRowRank(blade, list[j]) < BladeRowRank(blade, list[j - 1]); j--)
            std::swap(list[j], list[j - 1]);
    size_t next = 0;
    for (int r = 0; r < n; r++)
        out.push_back(BladeRowGroup(blade, r) == 1 ? list[next++] : r);
    return out;
}

bool MoveBladeRow(int blade, int row, int onto)
{
    if (BladeRowGroup(blade, row) != 1 || BladeRowGroup(blade, onto) != 1 || row == onto)
        return false;
    std::vector<int> listed = BladeRowsListed(blade), list;
    for (size_t i = 0; i < listed.size(); i++)
        if (BladeRowGroup(blade, listed[i]) == 1)
            list.push_back(listed[i]);
    size_t to = 0;
    for (size_t i = 0; i < list.size(); i++)
        if (list[i] == onto)
            to = i;
    std::vector<int> rest;
    for (size_t i = 0; i < list.size(); i++)
        if (list[i] != row)
            rest.push_back(list[i]);
    rest.insert(rest.begin() + (to < rest.size() ? to : rest.size()), row);
    RowState& s = Rows(blade);
    s.order.clear();
    for (size_t i = 0; i < rest.size(); i++)
        s.order.push_back(BladeRowId(blade, rest[i]));
    SaveRows(blade);
    return true;
}

void ResetBladeRows(int blade)
{
    if (blade < 0 || blade >= 5)
        return;
    RowState& s = Rows(blade);
    s.order.clear();
    s.hidden.clear();
    SaveRows(blade);
}
