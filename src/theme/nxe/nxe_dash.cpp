// The New Xbox Experience theme: the pack, its classes and the engineering
// test (2026-11-04). What it loads and why is in docs/NXE_PLAN.md; nothing of
// NXE's look or behaviour is here until it has been read from 9199's own code.

#include "theme/nxe/nxe_dash.h"

#include <xtl.h>
#include <xui.h>
#include <stdlib.h>
#include <vector>

#include "platform/log.h"
#include "platform/resources.h"
#include "platform/settings.h"
#include "platform/stand_ins.h"
#include "platform/themes.h"
#include "theme/nxe/nxe_library.h"
#include "theme/nxe/nxe_slots.h"
#include "theme/nxe/nxe_xui.h"

namespace {

// The pack's class table, kept for the run (StandInInfo points into it).
std::vector<std::wstring> g_names;
std::vector<StandInInfo> g_classes;

std::wstring Wide(const std::string& s)
{
    return std::wstring(s.begin(), s.end());
}

// The pack's "classes" entry (tools/nxepak.py): one class a line,
// "<name>\t<base>\t<type>,<type>..." (XUI_EPT numbers; empty when it stores
// none), bases before the classes built on them.
bool ReadClasses()
{
    const unsigned char* data = NULL;
    unsigned size = 0;
    if (!ThemePackFile("classes", &data, &size))
    {
        Log("nxe: no class table in the pack");
        return false;
    }
    std::string text((const char*)data, size);
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < text.size())
    {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(at, end - at);
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        if (!line.empty())
            lines.push_back(line);
        at = end + 1;
    }
    g_names.clear();
    g_classes.clear();
    g_names.reserve(lines.size() * 2);      // StandInInfo keeps pointers into these
    g_classes.reserve(lines.size());
    for (size_t i = 0; i < lines.size(); i++)
    {
        size_t t1 = lines[i].find('\t');
        size_t t2 = t1 == std::string::npos ? std::string::npos : lines[i].find('\t', t1 + 1);
        if (t2 == std::string::npos)
            continue;
        g_names.push_back(Wide(lines[i].substr(0, t1)));
        const wchar_t* name = g_names.back().c_str();
        g_names.push_back(Wide(lines[i].substr(t1 + 1, t2 - t1 - 1)));
        const wchar_t* base = g_names.back().c_str();
        StandInInfo info;
        ZeroMemory(&info, sizeof(info));
        info.name = name;
        info.base = base;
        std::string types = lines[i].substr(t2 + 1);
        size_t p = 0;
        while (p < types.size() && info.count < kStandInMaxProps)
        {
            size_t comma = types.find(',', p);
            if (comma == std::string::npos)
                comma = types.size();
            info.types[info.count++] = atoi(types.substr(p, comma - p).c_str());
            p = comma + 1;
        }
        g_classes.push_back(info);
    }
    Log("nxe: %u classes in the pack's table", (unsigned)g_classes.size());
    return !g_classes.empty();
}

}  // namespace

int RunNxeDash(const std::string& pack, const std::string& folder)
{
    Log("NXE theme: not available yet (pack %s, folder %s): Blades instead",
        pack.empty() ? "none" : pack.c_str(), folder.c_str());
    return -1;
}

bool NxeTestRequested()
{
    return GetSetting("nxe.test") == "1";
}

namespace {
std::wstring g_testPackage, g_testScene;
void ReadTestScene()
{
    if (!g_testPackage.empty())
        return;
    std::string v = GetSetting("nxe.test.scene");
    size_t hash = v.find('#');
    if (hash != std::string::npos && hash > 0 && hash + 1 < v.size())
    {
        g_testPackage = Wide(v.substr(0, hash));
        g_testScene = Wide(v.substr(hash + 1));
    }
    else
    {
        g_testPackage = kNxeTestPackage;
        g_testScene = kNxeTestScene;
    }
}
}  // namespace

const wchar_t* NxeTestPackage()
{
    ReadTestScene();
    return g_testPackage.c_str();
}

const wchar_t* NxeTestScene()
{
    ReadTestScene();
    return g_testScene.c_str();
}

bool LoadNxe()
{
    std::string pack = ThemePack("nxe");
    if (pack.empty())
    {
        Log("nxe: no nxe.pak in %s or %s", kStickThemesDir, kThemesDir);
        return false;
    }
    if (!LoadDashboardNxePack(pack.c_str()))
        return false;
    return ReadClasses();
}

void RegisterNxeClasses()
{
    RegisterNxeXuiClasses();
    RegisterNxeSlotClasses();
    RegisterNxeLibraryClasses();
    int n = g_classes.empty() ? 0 : RegisterStandIns(&g_classes[0], (int)g_classes.size());
    Log("nxe: %d stand-ins registered", n);
    RegisterNxeLibraryClassesLate();
}
