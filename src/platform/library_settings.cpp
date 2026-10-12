#include "platform/library_settings.h"

#include <xtl.h>
#include <stdio.h>

#include "platform/log.h"
#include "platform/settings.h"

namespace {

const char* const kPathsKey = "library.path";
const char* const kViewKey = "library.view";
bool g_changed = false;

std::vector<LibraryView> MakeViews()
{
    std::vector<LibraryView> v;
    LibraryView list = { "default", L"List",
                         L"A list of your games, each with its icon, and the highlighted game's cover and details "
                         L"beside it.",
                         true };
    LibraryView listCover = { "listcover", L"List V2",
                              L"The same list, with the highlighted game's cover filling the panel beside it.", true };
    LibraryView flow = { "coverflow", L"Cover Flow", L"Game covers side by side, sliding past as you move.", true };
    LibraryView grid = { "grid", L"Grid [2x5]", L"Two rows of five covers, several games at a glance.", true };
    LibraryView grid37 = { "grid37", L"Grid [3x7]", L"Three rows of seven smaller covers: more games at once.", true };
    LibraryView carousel = { "carousel", L"Carousel", L"Covers turning on a wheel.", true };
    LibraryView marquee = { "marquee", L"Marquee", L"One game at a time, big, with its artwork.", true };
    // Blades (launch): Played Games as 2.0.1888 shipped it (its own list,
    // games#408_GamesList.xur); the libraries elsewhere show the List.
    LibraryView shipped = { "shipped", L"As It Shipped",
                            L"Blades (launch): Played Games opens the 2005 dashboard's own Played Games list, as it "
                            L"shipped. Everywhere else the games show as the List.",
                            true };
    v.push_back(list);
    v.push_back(listCover);
    v.push_back(flow);
    v.push_back(grid);
    v.push_back(grid37);
    v.push_back(carousel);
    v.push_back(marquee);
    v.push_back(shipped);
    return v;
}

}  // namespace

std::vector<std::string> DefaultScanPaths()
{
    std::vector<std::string> p;
    p.push_back("hdd:\\Content\\0000000000000000");
    p.push_back("hdd:\\Games");
    p.push_back("usb:\\Content\\0000000000000000");
    p.push_back("usb:\\Games");
    return p;
}

std::vector<std::string> ScanPaths()
{
    bool set = false;
    std::vector<std::string> p = GetSettingList(kPathsKey, &set);
    return set ? p : DefaultScanPaths();
}

bool SetScanPaths(const std::vector<std::string>& paths)
{
    g_changed = true;
    Log("library: %u scan paths", (unsigned)paths.size());
    return SetSettingList(kPathsKey, paths);
}

bool TakeLibraryChanged()
{
    bool c = g_changed;
    g_changed = false;
    return c;
}

const std::vector<LibraryView>& LibraryViews()
{
    static const std::vector<LibraryView> views = MakeViews();
    return views;
}

std::string CurrentLibraryView()
{
    std::string id = GetSetting(kViewKey);
    const std::vector<LibraryView>& v = LibraryViews();
    for (size_t i = 0; i < v.size(); i++)
        if (id == v[i].id && v[i].available)
            return id;
    return "default";      // List
}

bool SetLibraryView(const std::string& id)
{
    const std::vector<LibraryView>& v = LibraryViews();
    for (size_t i = 0; i < v.size(); i++)
        if (id == v[i].id && v[i].available)
            return SetSetting(kViewKey, id);
    return false;
}

namespace {

std::string NameKey(unsigned titleId)
{
    char k[40];
    _snprintf_s(k, sizeof(k), _TRUNCATE, "library.name.%08X", titleId);
    return k;
}

}  // namespace

// Stored as UTF-8 (the settings file is plain text).
std::wstring CustomGameName(unsigned titleId)
{
    std::string v = GetSetting(NameKey(titleId).c_str());
    if (v.empty())
        return L"";
    wchar_t buf[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, v.c_str(), -1, buf, 256);
    return n > 0 ? std::wstring(buf) : L"";
}

bool SetCustomGameName(unsigned titleId, const std::wstring& name)
{
    char buf[512] = { 0 };
    if (!name.empty())
        WideCharToMultiByte(CP_UTF8, 0, name.c_str(), -1, buf, sizeof(buf), NULL, NULL);
    g_changed = true;
    return SetSetting(NameKey(titleId).c_str(), buf);
}

void MarkLibraryChanged()
{
    g_changed = true;
}
