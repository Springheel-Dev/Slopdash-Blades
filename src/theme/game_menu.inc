// The game menu: A on a game in the Games Library opens it, whatever the view.
// Like Aurora's: launch it, see its achievements, screenshots, saved games,
// downloadable content and trainers, browse its files, rename it or delete it.
// List screens (system_settings.inc) on the Language screen's layout.
//
// Included by system_settings.inc, after the list screens.

std::wstring Widen(const std::string& s)
{
    return std::wstring(s.begin(), s.end());
}

std::string Narrow(const std::wstring& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); i++)
        out += s[i] < 128 ? (char)s[i] : '?';
    return out;
}

std::string TitleHex(unsigned tid)
{
    char b[12];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "%08X", tid);
    return b;
}

std::wstring SizeText(ULONGLONG bytes)
{
    wchar_t b[32];
    if (bytes >= 1024ull * 1024 * 1024)
        _snwprintf_s(b, 32, _TRUNCATE, L"%.2f GB", bytes / (1024.0 * 1024 * 1024));
    else if (bytes >= 1024 * 1024)
        _snwprintf_s(b, 32, _TRUNCATE, L"%.1f MB", bytes / (1024.0 * 1024));
    else
        _snwprintf_s(b, 32, _TRUNCATE, L"%u KB", (unsigned)((bytes + 1023) / 1024));
    return b;
}

// Files (or folders) in dir matching pattern, sorted by name.
struct FoundFile
{
    std::string name, path;
    ULONGLONG size;
    bool dir;
};

std::vector<FoundFile> FindFiles(const std::string& dir, const char* pattern = "*")
{
    std::vector<FoundFile> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\" + pattern).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    do
    {
        if (fd.cFileName[0] == '.')
            continue;
        FoundFile f;
        f.name = fd.cFileName;
        f.path = dir + "\\" + fd.cFileName;
        f.size = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        f.dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        out.push_back(f);
    } while (FindNextFileA(h, &fd) && out.size() < 1000);
    FindClose(h);
    struct ByName
    {
        bool operator()(const FoundFile& a, const FoundFile& b) const { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; }
    };
    std::sort(out.begin(), out.end(), ByName());
    return out;
}

// A package's display name (STFS header, 0x411, UTF-16BE), or "" if it isn't one.
std::wstring PackageName(const std::string& path)
{
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return L"";
    unsigned char head[0x500];
    DWORD got = 0;
    BOOL ok = ReadFile(h, head, sizeof(head), &got, NULL);
    CloseHandle(h);
    if (!ok || got < sizeof(head) || (memcmp(head, "CON ", 4) && memcmp(head, "LIVE", 4) && memcmp(head, "PIRS", 4)))
        return L"";
    std::wstring name;
    for (int i = 0x411; i + 1 < 0x491; i += 2)
    {
        wchar_t c = (wchar_t)((head[i] << 8) | head[i + 1]);
        if (!c)
            break;
        name += c;
    }
    return name;
}

// Whose content folder a path is in: "Content\<XUID>\..." -> the gamertag.
std::wstring OwnerOf(const std::string& xuidHex)
{
    if (xuidHex == "0000000000000000")
        return L"all profiles";
    XUID x = (XUID)_strtoui64(xuidHex.c_str(), NULL, 16);
    const std::vector<ProfileEntry>& ps = Profiles();
    for (size_t i = 0; i < ps.size(); i++)
        if (ps[i].xuid == x)
            return ps[i].gamertag;
    return Widen(xuidHex);
}

// Content of one type for a title, on both drives: <drive>:\Content\<XUID>\<TID>\<type>\*.
// Switched off (downloadable content, title updates), a package waits in
// SlopDash's own folder on the same drive, under the same path:
// <drive>:\RetroDash\Disabled\Content\<XUID>\<TID>\<type>\* (moving it there
// and back is a rename, however big it is).
const char* const kContentDrives[] = { "hdd:", "usb:" };
const char kOffContent[] = "\\RetroDash\\Disabled\\Content";

struct ContentItem
{
    std::wstring name, owner;
    std::string path;
    std::string drive, rel;     // "hdd:"; "<XUID>\<TID>\<type>\<file>"
    ULONGLONG size;
    bool off;
};

void FindContentIn(unsigned tid, const char* type, bool off, std::vector<ContentItem>& out)
{
    for (int d = 0; d < 2; d++)
    {
        std::string root = std::string(kContentDrives[d]) + (off ? kOffContent : "\\Content");
        std::vector<FoundFile> owners = FindFiles(root);
        for (size_t o = 0; o < owners.size(); o++)
        {
            if (!owners[o].dir || owners[o].name.size() != 16)
                continue;
            std::string sub = owners[o].name + "\\" + TitleHex(tid) + "\\" + type;
            std::vector<FoundFile> files = FindFiles(root + "\\" + sub);
            for (size_t f = 0; f < files.size(); f++)
            {
                if (files[f].dir)
                    continue;
                ContentItem c;
                c.path = files[f].path;
                c.drive = kContentDrives[d];
                c.rel = sub + "\\" + files[f].name;
                c.size = files[f].size;
                c.off = off;
                c.name = PackageName(c.path);
                if (c.name.empty())
                    c.name = Widen(files[f].name);
                c.owner = OwnerOf(owners[o].name);
                out.push_back(c);
            }
        }
    }
}

std::vector<ContentItem> FindContent(unsigned tid, const char* type, bool withOff = false)
{
    std::vector<ContentItem> out;
    FindContentIn(tid, type, false, out);
    if (withOff)
        FindContentIn(tid, type, true, out);
    return out;
}

// A path's folders made, down to its last backslash.
void MakeFoldersFor(const std::string& path)
{
    for (size_t i = path.find('\\'); i != std::string::npos; i = path.find('\\', i + 1))
        CreateDirectoryA(path.substr(0, i).c_str(), NULL);
}

// A package switched on (back into Content) or off (into RetroDash\Disabled).
bool SwitchContent(const ContentItem& c)
{
    std::string on = c.drive + "\\Content\\" + c.rel, off = c.drive + kOffContent + "\\" + c.rel;
    const std::string& from = c.off ? off : on;
    const std::string& to = c.off ? on : off;
    MakeFoldersFor(to);
    bool ok = MoveFileA(from.c_str(), to.c_str()) != FALSE;
    Log("content %s: %s -> %s: %s", c.off ? "on" : "off", from.c_str(), to.c_str(), ok ? "ok" : "FAILED");
    return ok;
}

bool DeleteTree(const std::string& path)
{
    DWORD attr = GetFileAttributesA(path.c_str());
    if (attr == (DWORD)-1)
        return true;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY))
        return DeleteFileA(path.c_str()) != FALSE;
    std::vector<FoundFile> inside = FindFiles(path);
    bool ok = true;
    for (size_t i = 0; i < inside.size(); i++)
        ok = DeleteTree(inside[i].path) && ok;
    return RemoveDirectoryA(path.c_str()) && ok;
}

// SlopDash's own per-game folders, next to RetroDash.xex (it relies on no other
// dashboard): game:\Screenshots\<TID>\ and game:\Trainers\<TID>\.
std::string GameDataDir(const char* kind, unsigned tid)
{
    std::string base = std::string("game:\\") + kind;
    CreateDirectoryA(base.c_str(), NULL);
    std::string dir = base + "\\" + TitleHex(tid);
    CreateDirectoryA(dir.c_str(), NULL);
    return dir;
}

// A two-press confirmation for deleting: the first press arms it, a second on
// the same item within 5 seconds goes ahead.
struct Confirm
{
    int item;
    DWORD at;
    Confirm() : item(-1), at(0) {}
    bool Ask(int i)
    {
        DWORD now = GetTickCount();
        if (item == i && now - at < 5000)
        {
            item = -1;
            return true;
        }
        item = i;
        at = now;
        return false;
    }
};

// --- Achievements ------------------------------------------------------------------
// The signed-in profile's achievements for the title (XUserCreateAchievementEnumerator,
// read on a worker thread with a time limit: a stuck system call mustn't hold the
// dashboard up, as the profile reads did).
struct Achievement
{
    std::wstring label, description, howTo;
    DWORD cred;
    bool earned;
};

struct AchievementRead
{
    DWORD tid;
    int user;
    std::vector<Achievement> list;
    DWORD result;
};

DWORD WINAPI ReadAchievementsThread(LPVOID p)
{
    AchievementRead* r = (AchievementRead*)p;
    HANDLE h = NULL;
    DWORD size = 0;
    r->result = XUserCreateAchievementEnumerator(r->tid, r->user, INVALID_XUID, XACHIEVEMENT_DETAILS_ALL, 0, 100, &size,
                                                 &h);
    if (r->result != ERROR_SUCCESS)
        return 0;
    std::vector<BYTE> buf(size ? size : 1);
    DWORD count = 0;
    r->result = XEnumerate(h, &buf[0], size, &count, NULL);
    const XACHIEVEMENT_DETAILS* a = (const XACHIEVEMENT_DETAILS*)&buf[0];
    for (DWORD i = 0; r->result == ERROR_SUCCESS && i < count; i++)
    {
        Achievement x;
        x.label = a[i].pwszLabel ? a[i].pwszLabel : L"";
        x.description = a[i].pwszDescription ? a[i].pwszDescription : L"";
        x.howTo = a[i].pwszUnachieved ? a[i].pwszUnachieved : L"";
        x.cred = a[i].dwCred;
        x.earned = AchievementEarned(a[i].dwFlags) != FALSE;
        r->list.push_back(x);
    }
    CloseHandle(h);
    return 0;
}

class AchievementsScreen : public ListScreen
{
public:
    AchievementsScreen(unsigned tid) : m_tid(tid), m_read(false) {}
    const wchar_t* Header() { return L"Achievements"; }
    const wchar_t* CurrentHeading() { return L"Unlocked"; }
    std::wstring Current()
    {
        if (m_list.empty())
            return m_note;
        unsigned got = 0, cred = 0, total = 0;
        for (size_t i = 0; i < m_list.size(); i++)
        {
            total += m_list[i].cred;
            if (m_list[i].earned)
            {
                got++;
                cred += m_list[i].cred;
            }
        }
        wchar_t b[64];
        _snwprintf_s(b, 64, _TRUNCATE, L"%u of %u, %u of %u G", got, (unsigned)m_list.size(), cred, total);
        return b;
    }
    void Rebuild()
    {
        if (!m_read)
            Read();
        items.clear();
        for (size_t i = 0; i < m_list.size(); i++)
            items.push_back(m_list[i].label + (m_list[i].earned ? L"" : L"  (locked)"));
        if (items.empty())
            items.push_back(m_note);
    }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_list.size())
            return L"";
        const Achievement& a = m_list[i];
        wchar_t g[16];
        _snwprintf_s(g, 16, _TRUNCATE, L"%u G", a.cred);
        return std::wstring(g) + L"\r\n\r\n" + (a.earned || a.howTo.empty() ? a.description : a.howTo);
    }
    void Press(HXUIOBJ, int) {}

private:
    void Read()
    {
        m_read = true;
        static bool stuck = false;
        int user = SignedInUser();
        if (user < 0)
        {
            m_note = L"Sign in to see achievements";
            return;
        }
        if (stuck)
        {
            m_note = L"Achievements can't be read right now";
            return;
        }
        AchievementRead* r = new AchievementRead;
        r->tid = m_tid;
        r->user = user;
        r->result = 0;
        HANDLE t = CreateThread(NULL, 0, ReadAchievementsThread, r, 0, NULL);
        if (!t)
        {
            delete r;
            m_note = L"Achievements can't be read right now";
            return;
        }
        if (WaitForSingleObject(t, 5000) != WAIT_OBJECT_0)
        {
            stuck = true;               // the thread still owns r: left to it
            CloseHandle(t);
            Log("achievements %08X: still reading after 5 s", m_tid);
            m_note = L"Achievements can't be read right now";
            return;
        }
        CloseHandle(t);
        Log("achievements %08X: %u (%u)", m_tid, (unsigned)r->list.size(), (unsigned)r->result);
        m_list = r->list;
        delete r;
        m_note = m_list.empty() ? L"No achievements for this game" : L"";
    }
    unsigned m_tid;
    bool m_read;
    std::vector<Achievement> m_list;
    std::wstring m_note;
};

// --- Screenshots (SlopDash's: game:\Screenshots\<TID>\*.bmp) ---------------------------
class ScreenshotsScreen : public ListScreen
{
public:
    ScreenshotsScreen(unsigned tid) : m_tid(tid) {}
    const wchar_t* Header() { return L"Screenshots"; }
    const wchar_t* CurrentHeading() { return L"Screenshots"; }
    std::wstring Current()
    {
        wchar_t b[32];
        _snwprintf_s(b, 32, _TRUNCATE, L"%u taken", (unsigned)m_files.size());
        return b;
    }
    void Rebuild()
    {
        m_files = FindFiles(GameDataDir("Screenshots", m_tid), "*.bmp");
        items.clear();
        for (size_t i = 0; i < m_files.size(); i++)
            items.push_back(When(m_files[i].name));
        if (items.empty())
            items.push_back(L"No screenshots of this game");
    }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_files.size())
            return L"SlopDash keeps this game's screenshots in its Screenshots folder. Taking them during a "
                   L"game needs SlopDash's own in-game plugin, which isn't built yet.";
        return std::wstring(L"X: delete this screenshot.");
    }
    void Preview(HXUIOBJ scene, int i)
    {
        DestroyAll(m_preview);
        if (i < 0 || i >= (int)m_files.size())
            return;
        // "file://game:/..." like the covers' locators.
        std::string p = m_files[i].path;
        for (size_t k = 0; k < p.size(); k++)
            if (p[k] == '\\')
                p[k] = '/';
        HXUIOBJ img = MakeElementIn(scene, L"XuiImage", NULL, m_preview);
        if (!img)
            return;
        SetUintProperty(img, L"SizeMode", 0x10);
        XuiImageElementSetImagePath(img, (L"file://" + Widen(p)).c_str());
        Box b = { 595, 300, 388, 280, 1.0f };
        Apply(img, b);
    }
    void Press(HXUIOBJ, int) {}
    const wchar_t* XLabel() { return m_files.empty() ? NULL : L"Delete"; }
    void X(HXUIOBJ scene, int i)
    {
        if (i < 0 || i >= (int)m_files.size())
            return;
        if (!m_confirm.Ask(i))
        {
            SetStatus(scene, L"Press X again to delete this screenshot.");
            return;
        }
        std::string path = m_files[i].path;
        DeleteFileA(path.c_str());
        DeleteFileA((path.substr(0, path.size() - 4) + ".meta").c_str());
        g_generation++;
        SetStatus(scene, L"Screenshot deleted.");
    }

private:
    // "<TID>YYYYMMDDhhmmssfff.bmp" -> "DD/MM/YYYY hh:mm:ss".
    static std::wstring When(const std::string& name)
    {
        if (name.size() < 8 + 14)
            return Widen(name);
        const char* s = name.c_str() + 8;
        wchar_t b[32];
        _snwprintf_s(b, 32, _TRUNCATE, L"%.2S/%.2S/%.4S %.2S:%.2S:%.2S", s + 6, s + 4, s, s + 8, s + 10, s + 12);
        return b;
    }
    unsigned m_tid;
    std::vector<FoundFile> m_files;
    std::vector<HXUIOBJ> m_preview;
    Confirm m_confirm;
};

// --- Saved games, downloadable content, title updates ---------------------------------
// (Content\<XUID>\<TID>\00000001 / 00000002 / 000B0000.) Saves: X deletes, Y
// copies to the other drive (a backup on the USB stick, or back). Content and
// title updates: A switches one on or off (the system only finds the ones in
// Content), X deletes.
enum ContentKind { kSavesKind, kDlcKind, kUpdatesKind };

class ContentScreen : public ListScreen
{
public:
    ContentScreen(unsigned tid, ContentKind kind) : m_tid(tid), m_kind(kind) {}
    const wchar_t* Header()
    {
        return m_kind == kSavesKind ? L"Saved Games" : m_kind == kDlcKind ? L"Downloadable Content" : L"Title Updates";
    }
    const wchar_t* CurrentHeading() { return m_kind == kSavesKind ? L"Saves" : m_kind == kDlcKind ? L"Add-ons" : L"Updates"; }
    std::wstring Current()
    {
        ULONGLONG total = 0;
        for (size_t i = 0; i < m_items.size(); i++)
            total += m_items[i].size;
        wchar_t b[64];
        _snwprintf_s(b, 64, _TRUNCATE, L"%u, %s", (unsigned)m_items.size(), SizeText(total).c_str());
        return b;
    }
    void Rebuild()
    {
        static const char* const kTypes[] = { "00000001", "00000002", "000B0000" };
        m_items = FindContent(m_tid, kTypes[m_kind], m_kind != kSavesKind);
        items.clear();
        for (size_t i = 0; i < m_items.size(); i++)
            items.push_back(m_kind == kSavesKind
                                ? m_items[i].name + (m_items[i].drive == "usb:" ? L"  (USB)" : L"  (HDD)")
                                : m_items[i].name + (m_items[i].off ? L"  (Off)" : L"  (On)"));
        if (items.empty())
            items.push_back(m_kind == kSavesKind ? L"No saved games for this game"
                            : m_kind == kDlcKind ? L"No downloadable content for this game"
                                                 : L"No title updates for this game");
    }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_items.size())
            return m_kind == kUpdatesKind ? L"Title updates go in Content\\0000000000000000\\" + Widen(TitleHex(m_tid)) +
                                                L"\\000B0000 on the hard drive or USB stick."
                                          : L"";
        const ContentItem& c = m_items[i];
        std::wstring s = c.name + L"\r\n" + SizeText(c.size) + L", for " + c.owner + L"\r\n";
        if (m_kind != kSavesKind)
            s += c.off ? L"Off: the game doesn't see it. A: switch it on.\r\n" : L"On. A: switch it off.\r\n";
        return s + L"\r\n" + Widen(c.path);
    }
    void Press(HXUIOBJ scene, int i)
    {
        if (m_kind == kSavesKind || i < 0 || i >= (int)m_items.size())
            return;
        bool ok = SwitchContent(m_items[i]);
        g_generation++;
        SetStatus(scene, !ok ? L"It couldn't be moved (in use?)."
                         : m_items[i].off ? m_items[i].name + L" is on." : m_items[i].name + L" is off.");
    }
    const wchar_t* YLabel()
    {
        return m_kind != kSavesKind || m_items.empty() ? NULL : L"Copy to Other Drive";
    }
    void Y(HXUIOBJ scene, int i)
    {
        if (m_kind != kSavesKind || i < 0 || i >= (int)m_items.size())
            return;
        const ContentItem& c = m_items[i];
        std::string other = c.drive == "hdd:" ? "usb:" : "hdd:";
        if (GetFileAttributesA((other + "\\").c_str()) == (DWORD)-1)
        {
            SetStatus(scene, other == "usb:" ? L"No USB Storage" : L"No Hard Drive");
            return;
        }
        std::string to = other + "\\Content\\" + c.rel;
        if (GetFileAttributesA(to.c_str()) != (DWORD)-1 && !m_replace.Ask(i))
        {
            SetStatus(scene, std::wstring(L"The ") + (other == "usb:" ? L"USB stick" : L"hard drive") +
                                 L" has this save already. Press Y again to replace it.");
            return;
        }
        MakeFoldersFor(to);
        bool ok = CopyFileA(c.path.c_str(), to.c_str(), FALSE) != FALSE;
        Log("save copied %s -> %s: %s", c.path.c_str(), to.c_str(), ok ? "ok" : "FAILED");
        g_generation++;
        SetStatus(scene, !ok ? L"It couldn't be copied."
                             : c.name + (other == "usb:" ? L" copied to the USB stick." : L" copied to the hard drive."));
    }
    const wchar_t* XLabel() { return m_items.empty() ? NULL : L"Delete"; }
    void X(HXUIOBJ scene, int i)
    {
        if (i < 0 || i >= (int)m_items.size())
            return;
        if (!m_confirm.Ask(i))
        {
            SetStatus(scene, L"Press X again to delete " + m_items[i].name + L" for good.");
            return;
        }
        bool ok = DeleteTree(m_items[i].path);
        Log("deleted %s: %s", m_items[i].path.c_str(), ok ? "ok" : "FAILED");
        g_generation++;
        SetStatus(scene, ok ? m_items[i].name + L" deleted." : L"It couldn't be deleted (in use?).");
    }

private:
    unsigned m_tid;
    ContentKind m_kind;
    Confirm m_replace;          // (Y over a save the other drive has)
    std::vector<ContentItem> m_items;
    Confirm m_confirm;
};

// --- Trainers (Aurora's kind: platform/trainers.h; in game:\Trainers\<TID>\) ------------
// The game's trainers: A shows one's cheats, Y has it start with the game (one
// at a time; Y again, not). Each is made for one build of the game (its title
// update shows). The cheats screen: A switches a cheat on or off, X all off;
// "button" cheats are used in the game with the trainer's own buttons.
class CheatsScreen : public ListScreen
{
public:
    CheatsScreen(unsigned tid, const trainers::Found& t) : m_tid(tid), m_t(t) {}
    const wchar_t* Header() { return m_t.info.name.c_str(); }
    const wchar_t* CurrentHeading() { return L"Cheats"; }
    std::wstring Current()
    {
        unsigned mask = trainers::Cheats(m_tid, m_t);
        int on = 0;
        for (size_t i = 0; i < m_t.info.cheats.size() && i < 32; i++)
            on += !m_t.info.cheats[i].button && (mask >> i & 1);
        wchar_t b[48];
        _snwprintf_s(b, 48, _TRUNCATE, L"%d of %d On", on, m_t.info.Toggles());
        return b;
    }
    void Rebuild()
    {
        unsigned mask = trainers::Cheats(m_tid, m_t);
        items.clear();
        for (size_t i = 0; i < m_t.info.cheats.size(); i++)
        {
            const trainer::Cheat& c = m_t.info.cheats[i];
            items.push_back(c.text + (c.button ? L"  (In Game)" : (i < 32 && (mask >> i & 1)) ? L"  (On)" : L"  (Off)"));
        }
        if (items.empty())
            items.push_back(L"No cheats listed");
    }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_t.info.cheats.size())
            return L"";
        if (m_t.info.cheats[i].button)
            return L"Used in the game, with the trainer's own buttons.";
        return L"A: switch it on or off. It takes effect the next time the game starts with this trainer.";
    }
    void Press(HXUIOBJ, int i)
    {
        if (i < 0 || i >= (int)m_t.info.cheats.size() || i >= 32 || m_t.info.cheats[i].button)
            return;
        trainers::SetCheats(m_tid, m_t, trainers::Cheats(m_tid, m_t) ^ (1u << i));
        g_generation++;
    }
    const wchar_t* XLabel() { return m_t.info.Toggles() ? L"Clear All" : NULL; }
    void X(HXUIOBJ scene, int)
    {
        trainers::SetCheats(m_tid, m_t, 0);
        g_generation++;
        SetStatus(scene, L"All cheats off.");
    }

private:
    unsigned m_tid;
    trainers::Found m_t;
};

class TrainersScreen : public ListScreen
{
public:
    TrainersScreen(unsigned tid) : m_tid(tid) {}
    const wchar_t* Header() { return L"Trainers"; }
    const wchar_t* CurrentHeading() { return L"Starts With the Game"; }
    std::wstring Current()
    {
        for (size_t i = 0; i < m_found.size(); i++)
            if (m_found[i].file == m_chosen && m_found[i].valid)
                return m_found[i].info.name;
        return L"None";
    }
    void Rebuild()
    {
        m_found = trainers::Find(m_tid);
        m_chosen = trainers::Chosen(m_tid);
        items.clear();
        for (size_t i = 0; i < m_found.size(); i++)
        {
            const trainers::Found& t = m_found[i];
            std::wstring row = t.valid ? t.info.name + L"  " + t.info.version : Widen(t.file);
            if (!t.valid)
                row += L"  (Not a Trainer)";
            else if (t.file == m_chosen)
                row += L"  (On)";
            items.push_back(row);
        }
        if (items.empty())
            items.push_back(L"No trainers for this game");
    }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_found.size())
            return L"Put this game's trainers in SlopDash's Trainers\\" + Widen(TitleHex(m_tid)) +
                   L" folder. Trainers made for Aurora work. Use them offline.";
        const trainers::Found& t = m_found[i];
        if (!t.valid)
            return Widen(t.file) + L"\r\n\r\nNot a trainer SlopDash can load (" + Widen(t.error) + L").";
        wchar_t b[96];
        _snwprintf_s(b, 96, _TRUNCATE, L"For title update %u\r\n%u cheats, %d to switch\r\n", t.info.tuVersion,
                     (unsigned)t.info.cheats.size(), t.info.Toggles());
        std::wstring s = L"By " + t.info.author + L"\r\n" + b;
        if (trainers::AnyLoaded())
            s += L"A trainer is loaded until the console restarts.\r\n";
        std::wstring d = t.info.description;
        if (d.size() > 220)
            d = d.substr(0, 220) + L"...";
        return s + L"\r\n" + d;
    }
    void Press(HXUIOBJ scene, int i)
    {
        if (i < 0 || i >= (int)m_found.size())
            return;
        if (!m_found[i].valid)
        {
            SetStatus(scene, L"Not a trainer SlopDash can load.");
            return;
        }
        OpenListScreen(scene, new CheatsScreen(m_tid, m_found[i]));
    }
    const wchar_t* YLabel() { return m_found.empty() ? NULL : L"Start With Game"; }
    void Y(HXUIOBJ scene, int i)
    {
        if (i < 0 || i >= (int)m_found.size() || !m_found[i].valid)
            return;
        bool off = m_found[i].file == m_chosen;
        trainers::Choose(m_tid, off ? "" : m_found[i].file);
        g_generation++;
        SetStatus(scene, m_found[i].info.name + (off ? L" won't start with the game." : L" starts with the game."));
    }

private:
    unsigned m_tid;
    std::vector<trainers::Found> m_found;
    std::string m_chosen;
};

// --- File manager (the game's own folder; looking only) --------------------------------
class FilesScreen : public ListScreen
{
public:
    FilesScreen(const std::string& root) : m_root(root), m_dir(root), m_jump(false) {}
    const wchar_t* Header() { return L"File Manager"; }
    const wchar_t* CurrentHeading() { return L"Looking In"; }
    std::wstring Current() { return Widen(m_dir); }
    void Rebuild()
    {
        m_entries.clear();
        items.clear();
        if (_stricmp(m_dir.c_str(), m_root.c_str()))
        {
            FoundFile up;
            up.name = "..";
            up.dir = true;
            up.size = 0;
            m_entries.push_back(up);
            items.push_back(L".. (up a folder)");
        }
        std::vector<FoundFile> all = FindFiles(m_dir);
        for (int pass = 0; pass < 2; pass++)          // folders first
            for (size_t i = 0; i < all.size(); i++)
                if (all[i].dir == (pass == 0))
                {
                    m_entries.push_back(all[i]);
                    items.push_back(all[i].dir ? L"[" + Widen(all[i].name) + L"]"
                                               : Widen(all[i].name) + L"  " + SizeText(all[i].size));
                }
        if (items.empty())
            items.push_back(L"(empty)");
    }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_entries.size())
            return L"";
        if (m_entries[i].name == "..")
            return L"A: go up a folder.";
        return Widen(m_entries[i].path) + (m_entries[i].dir ? L"\r\n\r\nA: open this folder." : L"");
    }
    void Press(HXUIOBJ, int i)
    {
        if (i < 0 || i >= (int)m_entries.size() || !m_entries[i].dir)
            return;
        if (m_entries[i].name == "..")
        {
            size_t slash = m_dir.find_last_of('\\');
            m_dir = slash == std::string::npos ? m_root : m_dir.substr(0, slash);
        }
        else
            m_dir = m_entries[i].path;
        m_jump = true;
        g_generation++;
    }
    int SelectAfter(int i)
    {
        bool jump = m_jump;
        m_jump = false;
        return jump ? 0 : i;
    }

private:
    std::string m_root, m_dir;
    std::vector<FoundFile> m_entries;
    bool m_jump;
};

// The folder a game lives in: a package's title folder (Content\...\<TID>), an
// extracted game's own folder.
std::string GameFolder(const library::Game& g)
{
    std::string p = g.path;
    size_t slash = p.find_last_of('\\');
    std::string dir = slash == std::string::npos ? p : p.substr(0, slash);
    bool executable = p.size() > 4 && (!_stricmp(p.c_str() + p.size() - 4, ".xex") || !_stricmp(p.c_str() + p.size() - 4, ".xbe"));
    if (executable)
        return dir;
    slash = dir.find_last_of('\\');                     // ...\<TID>\<type>: up to <TID>
    return slash == std::string::npos ? dir : dir.substr(0, slash);
}

// --- Game Settings: rename, delete -------------------------------------------------------
class GameSettingsScreen : public ListScreen
{
public:
    GameSettingsScreen(unsigned tid, const std::wstring& name, const std::string& path, const std::string& folder,
                       bool executable)
        : m_tid(tid), m_name(name), m_path(path), m_folder(folder), m_executable(executable), m_typing(false),
          m_deleted(false)
    {
        memset(&m_ov, 0, sizeof(m_ov));
        m_text[0] = 0;
    }
    const wchar_t* Header() { return L"Game Settings"; }
    const wchar_t* CurrentHeading() { return L"Name"; }
    std::wstring Current() { return m_deleted ? L"(deleted)" : m_name; }
    void Rebuild()
    {
        items.clear();
        items.push_back(L"Rename");
        items.push_back(L"Restore Original Name");
        items.push_back(L"Delete Game");
    }
    std::wstring About(int i)
    {
        if (i == 0)
            return L"Give the game the name the library shows. Its files aren't changed.";
        if (i == 1)
            return L"Show the game's own name again.";
        return L"Delete the game from the drive, for good:\r\n" + Widen(m_executable ? m_folder : m_path) +
               L"\r\n\r\nPress A twice to delete.";
    }
    void Press(HXUIOBJ scene, int i)
    {
        if (m_deleted)
            return;
        if (i == 0 && !m_typing)
        {
            memset(&m_ov, 0, sizeof(m_ov));
            int user = SignedInUser();
            DWORD r = XShowKeyboardUI(user < 0 ? 0 : user, VKBD_DEFAULT, m_name.c_str(), L"Rename",
                                      L"The name the library shows for this game.", m_text, 64, &m_ov);
            m_typing = r == ERROR_IO_PENDING || r == ERROR_SUCCESS;
            Log("rename %08X: keyboard %u", m_tid, (unsigned)r);
        }
        else if (i == 1)
        {
            SetCustomGameName(m_tid, L"");
            SetStatus(scene, L"Its own name is back. The library will update.");
        }
        else if (i == 2)
        {
            if (!m_confirm.Ask(i))
            {
                SetStatus(scene, L"Press A again to delete " + m_name + L" for good.");
                return;
            }
            bool ok = Delete();
            Log("delete game %08X: %s", m_tid, ok ? "ok" : "FAILED");
            if (ok)
            {
                m_deleted = true;
                MarkLibraryChanged();
                g_generation++;
            }
            SetStatus(scene, ok ? m_name + L" deleted. The library will update." : L"It couldn't all be deleted.");
        }
    }
    void Tick(HXUIOBJ scene)
    {
        if (!m_typing || !XHasOverlappedIoCompleted(&m_ov))
            return;
        m_typing = false;
        if (XGetOverlappedExtendedError(&m_ov) == ERROR_SUCCESS && m_text[0])
        {
            m_name = m_text;
            SetCustomGameName(m_tid, m_name);
            g_generation++;
            SetStatus(scene, L"Renamed. The library will update.");
        }
    }

private:
    bool Delete()
    {
        if (m_executable)
        {
            // An extracted game's folder, never a drive or a searched folder itself.
            std::vector<std::string> roots = ScanPaths();
            for (size_t i = 0; i < roots.size(); i++)
                if (!_stricmp(roots[i].c_str(), m_folder.c_str()))
                    return false;
            if (std::count(m_folder.begin(), m_folder.end(), '\\') < 2)
                return false;
            return DeleteTree(m_folder);
        }
        // A package: the file, and the .data folder beside it (GOD).
        bool ok = DeleteFileA(m_path.c_str()) != FALSE;
        DeleteTree(m_path + ".data");
        return ok;
    }
    unsigned m_tid;
    std::wstring m_name;
    std::string m_path, m_folder;
    bool m_executable, m_typing, m_deleted;
    XOVERLAPPED m_ov;
    wchar_t m_text[64];
    Confirm m_confirm;
};

// --- The menu ----------------------------------------------------------------------
class GameMenuScreen : public ListScreen
{
public:
    // The menu's entries (an app or emulator has no achievements, saves...).
    enum Action { kLaunch, kAchievements, kScreenshots, kSaves, kContent, kTrainers, kFiles, kSettings, kUpdates };

    GameMenuScreen(int game) : m_game(game)
    {
        const library::Game& g = Games()[game];
        m_tid = g.titleId;
        m_name = g.name;
        m_kind = KindText(g.kind);
        m_path = g.path;
        m_folder = GameFolder(g);
        m_place = g.place;
        m_executable = m_path.size() > 4 && (!_stricmp(m_path.c_str() + m_path.size() - 4, ".xex") ||
                                             !_stricmp(m_path.c_str() + m_path.size() - 4, ".xbe"));
        if (m_place == kPlaceGames)
        {
            static const Action kGame[] = { kLaunch, kAchievements, kScreenshots, kSaves, kContent, kUpdates, kTrainers,
                                            kFiles, kSettings };
            m_actions.assign(kGame, kGame + 9);
        }
        else
        {
            // (renaming goes by title ID, which homebrew shares: only with one of its own)
            m_actions.push_back(kLaunch);
            m_actions.push_back(kFiles);
            if (m_tid)
                m_actions.push_back(kSettings);
        }
    }
    const wchar_t* Header() { return m_name.c_str(); }
    const wchar_t* CurrentHeading()
    {
        return m_place == kPlaceApps ? L"Application" : m_place == kPlaceEmulators ? L"Emulator" : L"Game";
    }
    std::wstring Current() { return m_place == kPlaceGames ? m_kind : Widen(m_folder); }
    void Rebuild()
    {
        items.clear();
        static const wchar_t* const kItems[] = { L"Launch Game", L"Achievements", L"Screenshots", L"Saved Games",
                                                 L"Downloadable Content", L"Trainers", L"File Manager",
                                                 L"Game Settings", L"Title Updates" };
        for (size_t i = 0; i < m_actions.size(); i++)
            items.push_back(m_place != kPlaceGames && m_actions[i] == kLaunch     ? L"Launch"
                            : m_place != kPlaceGames && m_actions[i] == kSettings ? L"Settings"
                                                                                   : kItems[m_actions[i]]);
    }
    std::wstring About(int i)
    {
        static const wchar_t* const kAbout[] = {
            L"Start the game.", L"The signed-in profile's achievements for this game.",
            L"Screenshots taken in this game.", L"This game's saved games, for each profile.",
            L"Add-ons for this game: switch them on or off.", L"Trainers for this game: the one that starts with it, and its cheats.",
            L"Browse the game's files.", L"Rename the game, or delete it.",
            L"This game's title updates: switch them on or off." };
        if (i < 0 || i >= (int)m_actions.size())
            return L"";
        if (m_place != kPlaceGames)
        {
            const wchar_t* what = m_place == kPlaceApps ? L"application" : L"emulator";
            if (m_actions[i] == kLaunch)
                return std::wstring(L"Start the ") + what + L".";
            if (m_actions[i] == kFiles)
                return std::wstring(L"Browse the ") + what + L"'s files.";
            return std::wstring(L"Rename the ") + what + L", or delete it.";
        }
        return kAbout[m_actions[i]];
    }
    void Preview(HXUIOBJ scene, int)
    {
        if (!m_preview.empty())
            return;
        HXUIOBJ img = MakeElementIn(scene, L"XuiImage", NULL, m_preview);
        if (!img || m_game >= (int)Games().size())
            return;
        SetUintProperty(img, L"SizeMode", 0x10);
        XuiImageElementSetImagePath(img, CoverOrIcon(m_game).c_str());
        Box b = { 595, 300, 388, 280, 1.0f };
        Apply(img, b);
    }
    void Press(HXUIOBJ scene, int i)
    {
        if (i < 0 || i >= (int)m_actions.size())
            return;
        // The library may have been rescanned since: find the entry again, by
        // its path (homebrew shares title IDs), else its title ID.
        const std::vector<library::Game>& games = Games();
        int at = -1;
        for (size_t k = 0; k < games.size() && at < 0; k++)
            if (!_stricmp(games[k].path.c_str(), m_path.c_str()))
                at = (int)k;
        for (size_t k = 0; k < games.size() && at < 0 && m_tid; k++)
            if (games[k].titleId == m_tid)
                at = (int)k;
        if (m_actions[i] == kLaunch)
        {
            if (at < 0)
                SetStatus(scene, L"This isn't in the library any more.");
            else
                LaunchGame(games[at]);
            return;
        }
        ListScreen* next = NULL;
        switch (m_actions[i])
        {
        case kAchievements: next = new AchievementsScreen(m_tid); break;
        case kScreenshots: next = new ScreenshotsScreen(m_tid); break;
        case kSaves: next = new ContentScreen(m_tid, kSavesKind); break;
        case kContent: next = new ContentScreen(m_tid, kDlcKind); break;
        case kUpdates: next = new ContentScreen(m_tid, kUpdatesKind); break;
        case kTrainers: next = new TrainersScreen(m_tid); break;
        case kFiles: next = new FilesScreen(m_folder); break;
        case kSettings: next = new GameSettingsScreen(m_tid, m_name, m_path, m_folder, m_executable); break;
        default: break;
        }
        if (next)
            OpenListScreen(scene, next);
    }

private:
    int m_game;
    unsigned m_tid;
    int m_place;
    std::wstring m_name, m_kind;
    std::string m_path, m_folder;
    bool m_executable;
    std::vector<Action> m_actions;
    std::vector<HXUIOBJ> m_preview;
};

HRESULT OpenGameMenu(HXUIOBJ from, int game)
{
    if (game < 0 || game >= (int)Games().size())
        return E_INVALIDARG;
    return OpenListScreen(from, new GameMenuScreen(game));
}

// --- The game played last (Xbox LIVE blade's billboard: dashcomm#TitleMetadata.xur) ---
// SlopDash remembers the last game it started (launcher.cpp: recent.title).
struct RecentGame
{
    HXUIOBJ meta;
    AchievementRead* read;
    HANDLE thread;
    DWORD started;
};
std::map<HXUIOBJ, RecentGame> g_recent;

bool StartRecentGame(HXUIOBJ container)
{
    std::string v = GetSetting("recent.title");
    unsigned tid = v.empty() ? 0 : (unsigned)strtoul(v.c_str(), NULL, 16);
    const std::vector<library::Game>& games = Games();
    int at = -1;
    for (size_t i = 0; i < games.size() && tid; i++)
        if (games[i].titleId == tid)
            at = (int)i;
    if (at < 0)
        return false;
    HXUIOBJ meta = NULL;
    if (FAILED(AddScene(container, L"dashcomm", L"TitleMetadata.xur", 0, 0, &meta)) || !meta)
        return false;
    SetLabel(meta, L"labGameTitle", games[at].name);
    HXUIOBJ tile = Descendant(meta, L"imgGameTile");
    if (tile)
        XuiImageElementSetImagePath(tile, IconLocator((size_t)at).c_str());
    SetLabel(meta, L"labGamerPointsNum", L"");
    // The card shows the gamerscore line; the achievements count isn't kept.
    HXUIOBJ hide[] = { Descendant(meta, L"labAchievementsText"), Descendant(meta, L"labAchievementsNum") };
    for (int i = 0; i < 2; i++)
        if (hide[i])
            XuiElementSetShow(hide[i], FALSE);
    RecentGame r = { meta, NULL, NULL, GetTickCount() };
    int user = SignedInUser();
    if (user >= 0)
    {
        r.read = new AchievementRead;
        r.read->tid = tid;
        r.read->user = user;
        r.read->result = 0;
        r.thread = CreateThread(NULL, 0, ReadAchievementsThread, r.read, 0, NULL);
        if (!r.thread)
        {
            delete r.read;
            r.read = NULL;
        }
    }
    g_recent[container] = r;
    Log("recent game: %08X %S", tid, games[at].name.c_str());
    return true;
}

// The gamerscore earned in it, once the achievements are read (or 10 s pass).
bool PollRecentGame(HXUIOBJ container)
{
    std::map<HXUIOBJ, RecentGame>::iterator it = g_recent.find(container);
    if (it == g_recent.end())
        return true;
    RecentGame& r = it->second;
    if (!r.thread)
    {
        g_recent.erase(it);
        return true;
    }
    if (WaitForSingleObject(r.thread, 0) != WAIT_OBJECT_0)
    {
        if (GetTickCount() - r.started < 10000)
            return false;
        CloseHandle(r.thread);          // still reading: left to the thread
        g_recent.erase(it);
        return true;
    }
    CloseHandle(r.thread);
    unsigned cred = 0;
    for (size_t i = 0; i < r.read->list.size(); i++)
        if (r.read->list[i].earned)
            cred += r.read->list[i].cred;
    wchar_t b[16];
    _snwprintf_s(b, 16, _TRUNCATE, L"%u", cred);
    SetLabel(r.meta, L"labGamerPointsNum", b);
    delete r.read;
    g_recent.erase(it);
    return true;
}
