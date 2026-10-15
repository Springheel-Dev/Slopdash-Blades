#include "platform/blade_colours.h"

#include <xtl.h>
#include <math.h>
#include <string.h>

#include "platform/log.h"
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

// The colours: a hue (degrees), or none (greys) with a lightness change.
struct Colour
{
    const wchar_t* name;
    float hue;              // < 0: grey
    float light;            // greys: 0 keeps the lightness; < 0 darker, > 0 lighter
};
const Colour kColours[] = {
    { L"Original", -1, 0 },
    { L"Red", 0, 0 },          { L"Orange", 26, 0 },      { L"Gold", 42, 0 },
    { L"Yellow", 56, 0 },      { L"Lime", 85, 0 },        { L"Green", 125, 0 },
    { L"Teal", 168, 0 },       { L"Cyan", 188, 0 },       { L"Blue", 212, 0 },
    { L"Indigo", 240, 0 },     { L"Purple", 272, 0 },     { L"Magenta", 300, 0 },
    { L"Pink", 330, 0 },
    { L"Silver", -1, 0.25f },  { L"Charcoal", -1, -0.55f }, { L"Black", -1, -0.85f },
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
    if (c.hue < 0)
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
    XLaunchNewImage("game:\\RetroDash.xex", 0);
}
