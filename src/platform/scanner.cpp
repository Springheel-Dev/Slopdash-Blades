#include "platform/scanner.h"
#include "platform/library_settings.h"

#include <xtl.h>
#include <algorithm>
#include <set>

#include "platform/log.h"

namespace {

std::vector<library::Game> g_all;      // everything the scan found
std::vector<library::Game> g_games;    // what the library shows now (its scope)
std::vector<size_t> g_allIndex;        // each of those, in g_all
LibraryScope g_scope = kScopeAll;
std::set<unsigned> g_seen;          // title IDs already listed (multi-disc GOD, copies)

bool ReadHead(const std::string& path, size_t want, std::vector<unsigned char>& out)
{
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                           NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD size = GetFileSize(h, NULL), got = 0;
    if (want == 0 || want > size)
        want = size;
    out.resize(want);
    BOOL ok = want == 0 || (ReadFile(h, &out[0], (DWORD)want, &got, NULL) && got == want);
    CloseHandle(h);
    return ok != FALSE;
}

void Add(library::Game& g, const std::string& path)
{
    if (!g.titleId || g_seen.count(g.titleId))
        return;
    g_seen.insert(g.titleId);
    g.path = path;
    std::wstring custom = CustomGameName(g.titleId);    // Game Settings > Rename
    if (!custom.empty())
        g.name = custom;
    if (g.name.empty())
    {
        wchar_t buf[16];
        _snwprintf_s(buf, 16, _TRUNCATE, L"%08X", g.titleId);
        g.name = buf;
    }
    g_all.push_back(g);
}

bool IsStfsFolder(const char* name)
{
    return !_stricmp(name, "00007000") || !_stricmp(name, "000D0000") || !_stricmp(name, "00005000") ||
           !_stricmp(name, "00080000");
}

// Depth-limited walk; a folder holding a default.xex / default.xbe is a game
// and isn't searched further.
void Walk(const std::string& dir, int depth, bool stfsFolder)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> subdirs;
    bool isGame = false;
    do
    {
        std::string name = fd.cFileName;
        if (name == "." || name == ".." || name[0] == '.')
            continue;
        std::string full = dir + "\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            subdirs.push_back(name);
            continue;
        }
        std::vector<unsigned char> data;
        library::Game g;
        if (stfsFolder)
        {
            if (ReadHead(full, library::kStfsHeaderBytes, data) && !data.empty() &&
                library::ReadStfs(&data[0], data.size(), g))
                Add(g, full);
        }
        else if (!_stricmp(name.c_str(), "default.xex"))
        {
            isGame = true;
            if (ReadHead(full, 0, data) && !data.empty() && library::ReadXex(&data[0], data.size(), g))
                Add(g, full);
        }
        else if (!_stricmp(name.c_str(), "default.xbe"))
        {
            isGame = true;
            if (ReadHead(full, 0x10000, data) && !data.empty() && library::ReadXbe(&data[0], data.size(), g))
                Add(g, full);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (isGame || depth <= 0)
        return;
    for (size_t i = 0; i < subdirs.size(); i++)
        Walk(dir + "\\" + subdirs[i], depth - 1, IsStfsFolder(subdirs[i].c_str()));
}

bool ByName(const library::Game& a, const library::Game& b)
{
    return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
}

bool InScope(const library::Game& g)
{
    return g_scope == kScopeAll || (g_scope == kScopeArcade) == (g.kind == library::kArcade);
}

void ApplyScope()
{
    g_games.clear();
    g_allIndex.clear();
    for (size_t i = 0; i < g_all.size(); i++)
        if (InScope(g_all[i]))
        {
            g_games.push_back(g_all[i]);
            g_allIndex.push_back(i);
        }
}

}  // namespace

void ScanLibrary()
{
    DWORD t0 = GetTickCount();
    g_all.clear();
    g_seen.clear();
    // Games Library > Y > Scan Paths (default: the content and Games folders, HDD and USB).
    std::vector<std::string> roots = ScanPaths();
    for (size_t i = 0; i < roots.size(); i++)
    {
        // A path chosen right down to a content-type folder (e.g. ...\00007000) holds packages itself.
        size_t slash = roots[i].find_last_of('\\');
        std::string last = slash == std::string::npos ? roots[i] : roots[i].substr(slash + 1);
        Walk(roots[i], 4, IsStfsFolder(last.c_str()));
    }
    std::sort(g_all.begin(), g_all.end(), ByName);
    Log("library: %u games in %u ms", (unsigned)g_all.size(), (unsigned)(GetTickCount() - t0));
    for (size_t i = 0; i < g_all.size(); i++)
        Log("  %08X %-16s %S (%u-byte icon) %s", g_all[i].titleId, library::KindName(g_all[i].kind),
            g_all[i].name.c_str(), (unsigned)g_all[i].icon.size(), g_all[i].path.c_str());
    ApplyScope();
}

void SetLibraryScope(LibraryScope scope)
{
    if (scope == g_scope)
        return;
    g_scope = scope;
    ApplyScope();
    Log("library: scope %d, %u of %u games", (int)scope, (unsigned)g_games.size(), (unsigned)g_all.size());
}

const std::vector<library::Game>& AllGames()
{
    return g_all;
}

size_t AllIndex(size_t game)
{
    return game < g_allIndex.size() ? g_allIndex[game] : (size_t)-1;
}

LibraryScope CurrentLibraryScope()
{
    return g_scope;
}

const std::vector<library::Game>& Games()
{
    return g_games;
}

std::wstring IconLocator(size_t game)
{
    // The title ID too: XUI keeps textures by name, and a rescan moves games
    // to other positions (the number alone would show an old icon).
    wchar_t buf[48];
    _snwprintf_s(buf, 48, _TRUNCATE, L"retrodash://icon/%u/%08X", (unsigned)game,
                 game < g_games.size() ? g_games[game].titleId : 0);
    return buf;
}

bool IconPng(const wchar_t* locator, const unsigned char** data, unsigned* size)
{
    static const wchar_t kPrefix[] = L"retrodash://icon/";
    const size_t n = sizeof(kPrefix) / sizeof(kPrefix[0]) - 1;
    if (wcsncmp(locator, kPrefix, n) != 0)
        return false;
    size_t i = (size_t)_wtoi(locator + n);
    if (i >= g_games.size() || g_games[i].icon.empty())
        return false;
    *data = &g_games[i].icon[0];
    *size = (unsigned)g_games[i].icon.size();
    return true;
}
