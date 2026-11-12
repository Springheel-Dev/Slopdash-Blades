#include <xtl.h>

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

#include "platform/categories.h"
#include "platform/scanner.h"
#include "platform/settings.h"

namespace categories {

namespace {

struct PresetInfo
{
    const char* id;
    const wchar_t* name;
    bool automatic;
};

const PresetInfo kPresets[] = {
    { "favourites", L"Favourites", false },
    { "x360", L"Xbox 360", true },
    { "xbla", L"Xbox Live Arcade", true },
    { "original", L"Original Xbox", true },
    { "kinect", L"Kinect", false },
    { "emulators", L"Emulators", true },
};
const size_t kPresetCount = sizeof(kPresets) / sizeof(kPresets[0]);
volatile unsigned g_generation = 1;

std::string Key(const std::string& id, const char* what)
{
    return "library.category." + id + (what ? std::string(".") + what : std::string());
}

std::wstring FromUtf8(const std::string& s)
{
    if (s.empty())
        return L"";
    wchar_t buf[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, buf, 256);
    return n > 0 ? std::wstring(buf) : L"";
}

std::string ToUtf8(const std::wstring& s)
{
    char buf[512] = { 0 };
    if (!s.empty())
        WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, buf, sizeof(buf), NULL, NULL);
    return buf;
}

std::vector<std::string> CustomIds()
{
    return GetSettingList("library.categories");
}

const PresetInfo* Preset(const std::string& id)
{
    for (size_t i = 0; i < kPresetCount; i++)
        if (id == kPresets[i].id)
            return &kPresets[i];
    return NULL;
}

Category Make(const std::string& id)
{
    Category c;
    c.id = id;
    const PresetInfo* p = Preset(id);
    c.name = p ? p->name : FromUtf8(GetSetting(Key(id, "name").c_str()));
    c.automatic = p && p->automatic;
    c.custom = !p;
    c.shown = GetSetting(Key(id, "hidden").c_str()).empty();
    return c;
}

}  // namespace

unsigned Generation()
{
    return g_generation;
}

void Touch()
{
    g_generation++;
}

std::vector<Category> All()
{
    std::vector<Category> out;
    for (size_t i = 0; i < kPresetCount; i++)
        out.push_back(Make(kPresets[i].id));
    std::vector<std::string> ids = CustomIds();
    for (size_t i = 0; i < ids.size(); i++)
        out.push_back(Make(ids[i]));
    return out;
}

bool Find(const std::string& id, Category& out)
{
    if (!Preset(id))
    {
        std::vector<std::string> ids = CustomIds();
        if (std::find(ids.begin(), ids.end(), id) == ids.end())
            return false;
    }
    out = Make(id);
    return true;
}

std::string GameKey(const library::Game& g)
{
    if (!g.titleId)
        return "path:" + g.path;
    char b[16];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "%08X", g.titleId);
    return b;
}

std::vector<std::string> Members(const std::string& id)
{
    const PresetInfo* p = Preset(id);
    if (p && p->automatic)
        return std::vector<std::string>();
    return GetSettingList(Key(id, NULL).c_str());
}

bool Matches(const std::string& id, const library::Game& g, const std::vector<std::string>& members)
{
    if (id == "x360")
        return g.kind == library::kXbox360 && g.place == kPlaceGames;
    if (id == "xbla")
        return g.kind == library::kArcade && g.place == kPlaceGames;
    if (id == "original")
        return g.kind == library::kXboxOriginal;
    if (id == "emulators")
        return g.place == kPlaceEmulators;
    // Ticked by its location (each copy on its own), or by its title ID (ticks
    // from before copies were listed: every copy).
    return std::find(members.begin(), members.end(), "path:" + g.path) != members.end() ||
           (g.titleId && std::find(members.begin(), members.end(), GameKey(g)) != members.end());
}

bool Has(const std::string& id, const library::Game& g)
{
    return Matches(id, g, Members(id));
}

bool SetMember(const std::string& id, const library::Game& g, bool in)
{
    const PresetInfo* p = Preset(id);
    if (p && p->automatic)
        return false;
    std::string prefix = Key(id, NULL);
    std::vector<std::string> keys = GetSettingList(prefix.c_str());
    if (in == Matches(id, g, keys))
        return true;
    std::string mine = "path:" + g.path;
    if (in)
        keys.push_back(mine);
    else
    {
        keys.erase(std::remove(keys.begin(), keys.end(), mine), keys.end());
        // An old tick by title ID covered every copy: it goes, and the other
        // copies are ticked by their own locations instead.
        std::vector<std::string>::iterator byId = std::find(keys.begin(), keys.end(), GameKey(g));
        if (g.titleId && byId != keys.end())
        {
            keys.erase(byId);
            const std::vector<library::Game>& all = AllGames();
            for (size_t i = 0; i < all.size(); i++)
                if (all[i].titleId == g.titleId && _stricmp(all[i].path.c_str(), g.path.c_str()))
                    keys.push_back("path:" + all[i].path);
        }
    }
    g_generation++;
    return SetSettingList(prefix.c_str(), keys);
}

const char* const kHidden = "hidden";
const char* const kFavourites = "favourites";

bool IsFavourite(const library::Game& g)
{
    return Has(kFavourites, g);
}

bool SetFavourite(const library::Game& g, bool favourite)
{
    return SetMember(kFavourites, g, favourite);
}

bool IsHidden(const library::Game& g)
{
    return Has(kHidden, g);
}

bool SetHidden(const library::Game& g, bool hidden)
{
    return SetMember(kHidden, g, hidden);
}

bool SetShown(const std::string& id, bool shown)
{
    g_generation++;
    return SetSetting(Key(id, "hidden").c_str(), shown ? "" : "1");
}

std::string Create(const std::wstring& name)
{
    if (name.empty())
        return "";
    std::vector<std::string> ids = CustomIds();
    int next = 1;
    for (size_t i = 0; i < ids.size(); i++)
        if (ids[i].size() > 1 && ids[i][0] == 'c')
            next = (std::max)(next, atoi(ids[i].c_str() + 1) + 1);
    char b[16];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "c%d", next);
    std::string id = b;
    SetSetting(Key(id, "name").c_str(), ToUtf8(name));
    ids.push_back(id);
    SetSettingList("library.categories", ids);
    g_generation++;
    return id;
}

bool Rename(const std::string& id, const std::wstring& name)
{
    if (Preset(id) || name.empty())
        return false;
    g_generation++;
    return SetSetting(Key(id, "name").c_str(), ToUtf8(name));
}

bool Delete(const std::string& id)
{
    if (Preset(id))
        return false;
    std::vector<std::string> ids = CustomIds();
    std::vector<std::string>::iterator it = std::find(ids.begin(), ids.end(), id);
    if (it == ids.end())
        return false;
    ids.erase(it);
    SetSettingList("library.categories", ids);
    SetSettingList(Key(id, NULL).c_str(), std::vector<std::string>());
    SetSetting(Key(id, "count").c_str(), "");
    SetSetting(Key(id, "name").c_str(), "");
    SetSetting(Key(id, "hidden").c_str(), "");
    g_generation++;
    return true;
}

}  // namespace categories
