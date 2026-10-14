#include "platform/fetcher.h"

#include <xtl.h>
#include <stdio.h>

#include "core/png.h"
#include "platform/log.h"
#include "platform/net.h"
#include "platform/scanner.h"

namespace {

struct Entry
{
    bool hasDetails, hasCover, hasIcon;
    catalog::Details details;
    std::vector<unsigned char> icon;
    Entry() : hasDetails(false), hasCover(false), hasIcon(false) {}

    // Looked up, and nothing left to fetch: no cover exists, or it's cached.
    // (Entries from before covers carry no cover URL: one more lookup.)
    bool Complete() const
    {
        return hasDetails && (!details.found || hasCover || details.coverUrl == "none");
    }
};

CRITICAL_SECTION g_lock;
bool g_lockReady = false;
std::vector<Entry> g_entries;       // parallel to AllGames() (a scope change leaves it be)
HANDLE g_worker = NULL;
volatile LONG g_stop = 0;           // StopFetcher: the worker ends after its current title

std::string Dir(unsigned titleId)
{
    char b[48];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "game:\\cache\\%08X", titleId);
    return b;
}

bool ReadFileAll(const std::string& path, std::vector<unsigned char>& out)
{
    out.clear();
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD size = GetFileSize(h, NULL), got = 0;
    out.resize(size);
    BOOL ok = size == 0 || (ReadFile(h, &out[0], size, &got, NULL) && got == size);
    CloseHandle(h);
    return ok != FALSE;
}

bool WriteFileAll(const std::string& path, const void* data, size_t size)
{
    HANDLE h = CreateFileA(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data, (DWORD)size, &written, NULL) && written == size;
    CloseHandle(h);
    return ok != FALSE;
}

bool Exists(const std::string& path)
{
    return GetFileAttributesA(path.c_str()) != (DWORD)-1;
}

// The image Xbox's icon service sends for a title it doesn't know: a white X
// on grey (1736 bytes, CRC32 734CB788; seen for homebrew, 2026-10-14). Not an
// icon: the list shows nothing rather than it.
bool IsPlaceholderIcon(const std::vector<unsigned char>& png)
{
    if (png.size() != 1736)
        return false;
    unsigned crc = 0xFFFFFFFF;
    for (size_t i = 0; i < png.size(); i++)
    {
        crc ^= png[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
    }
    return ~crc == 0x734CB788;
}

// Loads one game's cache entry into e. True if the title has been looked up before.
bool LoadCached(unsigned titleId, Entry& e)
{
    std::string dir = Dir(titleId);
    std::vector<unsigned char> text;
    if (!ReadFileAll(dir + "\\info.txt", text))
        return false;
    e.hasDetails = catalog::Deserialize(std::string(text.begin(), text.end()), e.details);
    e.hasCover = Exists(dir + "\\cover.jpg");
    std::vector<unsigned char> icon;
    if (ReadFileAll(dir + "\\icon.png", icon) && png::IsPng(icon.empty() ? NULL : &icon[0], icon.size()) &&
        !IsPlaceholderIcon(icon))
    {
        e.icon = icon;
        e.hasIcon = true;
    }
    return true;
}

void FetchOne(size_t index, const library::Game& g, const Entry& cached)
{
    std::string dir = Dir(g.titleId);
    CreateDirectoryA("game:\\cache", NULL);
    CreateDirectoryA(dir.c_str(), NULL);
    Entry e;
    if (cached.hasIcon)
    {
        e.icon = cached.icon;               // already fetched once
        e.hasIcon = true;
    }
    std::string err;
    std::vector<unsigned char> body;

    // The icon, when the game's own package has none we can use (missing, or
    // damaged: several XBLA packages here went through a text-mode copy).
    png::Image local;
    std::string perr;
    if (!e.hasIcon && (g.icon.empty() || !png::Decode(&g.icon[0], g.icon.size(), local, perr)))
    {
        if (HttpGet(catalog::IconUrl(g.titleId), body, err, 256 * 1024) && png::IsPng(&body[0], body.size()) &&
            !IsPlaceholderIcon(body))
        {
            WriteFileAll(dir + "\\icon.png", &body[0], body.size());
            e.icon = body;
            e.hasIcon = true;
        }
        else
            Log("fetch %08X icon: %s", g.titleId, err.c_str());
    }

    // Description, developer, publisher... and a screenshot.
    if (HttpGet(catalog::CatalogUrl(g.titleId), body, err, 1024 * 1024))
        catalog::ParseCatalog(std::string(body.begin(), body.end()), e.details);
    else
        Log("fetch %08X catalog: %s", g.titleId, err.c_str());
    // The front cover (the user's choice over a screenshot).
    if (!e.details.coverUrl.empty())
    {
        if (HttpGet(e.details.coverUrl, body, err, 1024 * 1024) && body.size() > 4)
        {
            WriteFileAll(dir + "\\cover.jpg", &body[0], body.size());
            e.hasCover = true;
        }
        else
            Log("fetch %08X cover: %s", g.titleId, err.c_str());
    }
    else if (e.details.found)
        e.details.coverUrl = "none";        // the catalog has no cover: don't ask again
    // Written last, and always (found=0 too): this title has been looked up.
    std::string info = catalog::Serialize(e.details);
    WriteFileAll(dir + "\\info.txt", info.data(), info.size());
    e.hasDetails = true;
    Log("fetched %08X %S: %s%s%s", g.titleId, g.name.c_str(), e.details.found ? "details" : "not in the catalog",
        e.hasCover ? ", cover" : "", e.hasIcon ? ", icon" : "");

    EnterCriticalSection(&g_lock);
    g_entries[index] = e;
    LeaveCriticalSection(&g_lock);
}

DWORD WINAPI Worker(LPVOID)
{
    const std::vector<library::Game>& games = AllGames();
    unsigned fetched = 0;
    for (size_t i = 0; i < games.size() && !g_stop; i++)
    {
        EnterCriticalSection(&g_lock);
        Entry cached = g_entries[i];
        LeaveCriticalSection(&g_lock);
        if (cached.Complete() || games[i].place != kPlaceGames)     // (apps and emulators aren't in the catalog)
            continue;
        if (fetched == 0 && !NetStartup())
        {
            Log("fetcher: no network; using the cache only");
            return 0;
        }
        FetchOne(i, games[i], cached);
        fetched++;
    }
    Log("fetcher: done (%u new titles looked up)", fetched);
    return 0;
}

}  // namespace

void StartFetcher()
{
    if (!g_lockReady)
    {
        InitializeCriticalSection(&g_lock);
        g_lockReady = true;
    }
    g_stop = 0;
    const std::vector<library::Game>& games = AllGames();
    g_entries.assign(games.size(), Entry());
    unsigned cached = 0;
    for (size_t i = 0; i < games.size(); i++)
        if (LoadCached(games[i].titleId, g_entries[i]) && g_entries[i].Complete())
            cached++;
    Log("fetcher: %u of %u titles cached", cached, (unsigned)games.size());
    if (cached < games.size())
    {
        g_worker = CreateThread(NULL, 64 * 1024, Worker, NULL, CREATE_SUSPENDED, NULL);
        if (g_worker)
        {
            XSetThreadProcessor(g_worker, 4);   // away from the UI's hardware thread
            ResumeThread(g_worker);
        }
    }
}

// The library asks by its own index (Games(), the current scope).
bool GameDetails(size_t game, catalog::Details& out)
{
    game = AllIndex(game);
    EnterCriticalSection(&g_lock);
    bool ok = game < g_entries.size() && g_entries[game].hasDetails && g_entries[game].details.found;
    if (ok)
        out = g_entries[game].details;
    LeaveCriticalSection(&g_lock);
    return ok;
}

std::wstring CoverLocator(size_t game)
{
    size_t shown = game;
    game = AllIndex(game);
    EnterCriticalSection(&g_lock);
    bool has = game < g_entries.size() && g_entries[game].hasCover;
    LeaveCriticalSection(&g_lock);
    if (!has)
        return L"";
    wchar_t b[64];
    _snwprintf_s(b, 64, _TRUNCATE, L"file://game:/cache/%08X/cover.jpg", Games()[shown].titleId);
    return b;
}

bool FetchedIcon(size_t game, std::vector<unsigned char>& png)
{
    game = AllIndex(game);
    EnterCriticalSection(&g_lock);
    bool ok = game < g_entries.size() && g_entries[game].hasIcon;
    if (ok)
        png = g_entries[game].icon;
    LeaveCriticalSection(&g_lock);
    return ok;
}

bool StopFetcher()
{
    if (!g_worker)
        return true;
    InterlockedExchange(&g_stop, 1);
    // At most one request in flight (each times out after 15 s).
    if (WaitForSingleObject(g_worker, 40000) != WAIT_OBJECT_0)
    {
        Log("fetcher: still busy after 40 s");
        return false;
    }
    Log("fetcher: stopped");
    CloseHandle(g_worker);
    g_worker = NULL;
    return true;
}
