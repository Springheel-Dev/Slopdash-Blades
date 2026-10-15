#include "platform/launcher.h"

#include <xtl.h>
#include <string.h>

#include "platform/console.h"
#include "platform/log.h"
#include "platform/settings.h"
#include "platform/trainers.h"

namespace {

bool EndsWith(const std::string& s, const char* tail)
{
    size_t n = strlen(tail);
    return s.size() >= n && !_stricmp(s.c_str() + s.size() - n, tail);
}

}  // namespace

void LaunchGame(const library::Game& g)
{
    Log("launch: %08X %S from %s", g.titleId, g.name.c_str(), g.path.c_str());
    if (g.path.empty())
        return;
    // The Xbox LIVE blade shows the game played last.
    char tid[12];
    _snprintf_s(tid, sizeof(tid), _TRUNCATE, "%08X", g.titleId);
    SetSetting("recent.title", tid);
    // The trainer chosen for it (game menu > Trainers), loaded first: it waits
    // in the background for the game. If it can't be, the game starts anyway
    // (as Aurora does).
    std::wstring why;
    if (g.titleId && !trainers::LoadFor(g.titleId, why))
        console::Notify(why, true);
    if (EndsWith(g.path, ".xex") || EndsWith(g.path, ".xbe"))
    {
        // An extracted game: the loader starts the executable itself (an
        // original Xbox .xbe runs under the console's emulator).
        LogFlush();
        XLaunchNewImage(g.path.c_str(), 0);
        Log("launch: XLaunchNewImage returned");
        return;
    }
    // A package (GOD install, Arcade, original Xbox as GOD): the content
    // system mounts it and starts the executable inside.
    const char* image = g.kind == library::kXboxOriginal ? "default.xbe" : "default.xex";
    LogFlush();
    DWORD r = XContentLaunchImageFromFile(g.path.c_str(), image);
    Log("launch: XContentLaunchImageFromFile(%s) failed: %08X", image, (unsigned)r);
}
