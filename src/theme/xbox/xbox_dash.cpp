// The Original Xbox theme: the 5960 dashboard run as it ran, its own scene
// scripts (.xap) driving it (see xs.h, xs_dash.h and README.md).
//
// tools/xboxpak.py turns the user's dashboard files into .xpk files on the
// console (the theme's folder): one per .xip archive (its scripts, meshes and
// textures) and dash.xpk (the fonts, the English strings, the materials).
// This loads them as the scripts ask (an Inline's url, a Level's archive),
// runs the world (xs_dash.cpp) and draws it as the dashboard does
// (xboxdash.xbe 5960):
//   - Transforms (4DBB0, on D3DX's row-vector matrices): scaling, then the
//     rotation's quaternion (skipped when w is exactly 0), then translation;
//     center and scaleOrientation unused. Their alpha multiplies the global
//     fade for everything under it (4E2DF).
//   - Wavers and Spinners: a turn about their axis (negated: the dashboard
//     turns them in Direct3D's left-handed space, 4F8B0, where this draws in
//     the scripts' right-handed one; the other way the shell swayed
//     backwards: the user, 2026-10-17).
//   - Levels (5CD80): only the current one and, while a switch lasts, the
//     one before it, cross-fading; each its shell (the backdrop sphere, then
//     the cell wall), then its children in the scene's order (no sorting).
//   - Layers: over the levels, each with its own viewpoint.
//   - Text (CTextNode): the dashboard's own glyphs, flat triangles; "<clock>"
//     the date and the time (3CE90).
//   - The materials (dash.xpk, from the xbe's table): falloff (vertex shader
//     1, 001754F0: colour 1 at the silhouette to colour 2 face-on, by |N.V|),
//     solid, texture x colour, the cell wall's texture x falloff, the
//     backings' own radial texture; the see-through ones write no depth.
#include "theme/xbox/xbox_dash.h"

#include <xtl.h>
#include <d3dx9.h>
#include <xgraphics.h>
#include <math.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "core/png.h"
#include "platform/log.h"
#include "platform/console.h"
#include "platform/launcher.h"
#include "platform/scanner.h"
#include "platform/settings.h"
#include "platform/themes.h"
#include "platform/xconfig.h"
#include "theme/xbox/xs_dash.h"

namespace {

const float kPi = 3.14159265f;
const DWORD kNoFile = (DWORD)-1;       // GetFileAttributes's "none"

enum { kPlain, kTextured, kSphere, kText };            // a material row's context

struct Material
{
    BYTE mode, translucent, cull, kind;
    float c1[4], c2[4];
    DWORD rank, known;
};

struct Glyph
{
    float advance;
    std::vector<float> xy;
    std::vector<WORD> idx;
};

struct Buffer
{
    IDirect3DVertexBuffer9* vb;
    IDirect3DIndexBuffer9* ib;
    DWORD vertices, indices;
    Buffer() : vb(NULL), ib(NULL), vertices(0), indices(0) {}
};

struct Mesh
{
    int buffer;
    DWORD start, count;
};

// An archive's .xpk, loaded.
struct Archive
{
    std::map<std::string, std::string> scripts;
    std::vector<Buffer> buffers;
    std::map<std::string, Mesh> meshes;
    std::map<std::string, IDirect3DTexture9*> textures;
};

// The file, read on the 360 (big-endian, as written): numbers as they are.
class Reader
{
public:
    Reader(const std::vector<BYTE>& d) : d_(&d), at_(0), ok_(true) {}
    bool ok() const { return ok_; }
    const BYTE* take(size_t n)
    {
        if (!ok_ || at_ + n > d_->size())
        {
            ok_ = false;
            return NULL;
        }
        const BYTE* p = &(*d_)[at_];
        at_ += n;
        return p;
    }
    DWORD u32() { const BYTE* p = take(4); return p ? *(const DWORD*)p : 0; }
    float f32() { const BYTE* p = take(4); return p ? *(const float*)p : 0.0f; }
    BYTE u8() { const BYTE* p = take(1); return p ? *p : 0; }
    void pad() { at_ = (at_ + 3) & ~(size_t)3; }
    std::string name()
    {
        const BYTE* p = take(2);
        WORD n = p ? *(const WORD*)p : 0;
        const BYTE* s = take(n);
        pad();
        return s ? std::string((const char*)s, n) : std::string();
    }
    std::wstring text()
    {
        const BYTE* p = take(2);
        WORD n = p ? *(const WORD*)p : 0;
        const BYTE* s = take(n * 2);
        pad();
        return s ? std::wstring((const wchar_t*)s, n) : std::wstring();
    }

private:
    const std::vector<BYTE>* d_;
    size_t at_;
    bool ok_;
};

bool ReadAll(const std::string& path, std::vector<BYTE>& out)
{
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD size = GetFileSize(h, NULL), got = 0;
    out.resize(size);
    BOOL r = size ? ReadFile(h, &out[0], size, &got, NULL) : TRUE;
    CloseHandle(h);
    return r && got == size;
}

const DWORD kStride = 32;      // float position[3], normal[3], uv[2]

void Free(Buffer& b)
{
    if (b.vb) b.vb->Release();
    if (b.ib) b.ib->Release();
    b.vb = NULL;
    b.ib = NULL;
    b.vertices = b.indices = 0;
}

// A texture from A R G B bytes (rows of w * 4), with its whole mip chain
// (box-filtered): far and sloped panels sharp, not shimmering.
IDirect3DTexture9* MakeTexture(IDirect3DDevice9* dev, const BYTE* argb, DWORD w, DWORD h)
{
    IDirect3DTexture9* t = NULL;
    HRESULT hr = !w || !h ? E_INVALIDARG : dev->CreateTexture(w, h, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &t, NULL);
    if (FAILED(hr))
    {
        Log("xbox: texture %ux%u: CreateTexture %08X", (unsigned)w, (unsigned)h, (unsigned)hr);
        return NULL;
    }
    IDirect3DSurface9* s = NULL;
    RECT r = { 0, 0, (LONG)w, (LONG)h };
    if (FAILED(hr = t->GetSurfaceLevel(0, &s)) ||
        FAILED(hr = D3DXLoadSurfaceFromMemory(s, NULL, NULL, argb, D3DFMT_LIN_A8R8G8B8, w * 4, NULL, &r, FALSE, 0, 0,
                                              D3DX_FILTER_NONE, 0)))
    {
        Log("xbox: texture %ux%u: loading it %08X", (unsigned)w, (unsigned)h, (unsigned)hr);
        if (s) s->Release();
        t->Release();
        return NULL;
    }
    s->Release();
    D3DXFilterTexture(t, NULL, 0, D3DX_FILTER_BOX);
    return t;
}

bool MakeBuffer(IDirect3DDevice9* dev, const float* verts, DWORD nv, const WORD* idx, DWORD ni, Buffer& b)
{
    b.vertices = nv;
    b.indices = ni;
    b.vb = NULL;
    b.ib = NULL;
    if (!nv || !ni)
        return true;
    if (FAILED(dev->CreateVertexBuffer(nv * kStride, 0, 0, D3DPOOL_DEFAULT, &b.vb, NULL)) ||
        FAILED(dev->CreateIndexBuffer(ni * 2, 0, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &b.ib, NULL)))
        return false;
    void* p = NULL;
    b.vb->Lock(0, 0, &p, 0);
    memcpy(p, verts, nv * kStride);
    b.vb->Unlock();
    b.ib->Lock(0, 0, &p, 0);
    memcpy(p, idx, ni * 2);
    b.ib->Unlock();
    return true;
}

std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++)
        s += (char)(w[i] < 128 ? towlower(w[i]) : '?');
    return s;
}

// --- the theme's files ------------------------------------------------------------------------
class Files : public dash::Host
{
public:
    Files(IDirect3DDevice9* dev, const std::string& folder)
        : rescanning(false), sortByKind(false), favouritesOnly(false), libraryView(0), shownGame(-1), savesRead_(false), launchGame(-1), selectedIcon(-1), iconChanged(false), lookChanged(false), dev_(dev), folder_(folder) {}
    ~Files()
    {
        for (std::map<int, IDirect3DTexture9*>::iterator i = iconTextures_.begin(); i != iconTextures_.end(); ++i)
            if (i->second)
                i->second->Release();
        for (std::map<int, IDirect3DTexture9*>::iterator i = saveTextures_.begin(); i != saveTextures_.end(); ++i)
            if (i->second)
                i->second->Release();
        for (std::map<std::string, Archive*>::iterator i = archives_.begin(); i != archives_.end(); ++i)
        {
            for (size_t b = 0; b < i->second->buffers.size(); b++)
                Free(i->second->buffers[b]);
            for (std::map<std::string, IDirect3DTexture9*>::iterator t = i->second->textures.begin();
                 t != i->second->textures.end(); ++t)
                t->second->Release();
            delete i->second;
        }
    }

    // dash.xpk: the fonts, the strings, the materials.
    bool LoadDash(std::map<std::wstring, std::wstring>& strings)
    {
        std::vector<BYTE> d;
        if (!ReadAll(folder_ + "\\dash.xpk", d))
        {
            Log("xbox: no dash.xpk in %s (tools/xboxpak.py makes it from the dashboard's files)", folder_.c_str());
            return false;
        }
        Reader r(d);
        const BYTE* magic = r.take(4);
        if (!magic || memcmp(magic, "XPK1", 4) || r.u32() != 2)
            return false;
        DWORD n = r.u32();
        for (DWORD f = 0; f < n && r.ok(); f++)
        {
            DWORD count = r.u32();
            for (DWORD g = 0; g < count && r.ok(); g++)
            {
                wchar_t c = (wchar_t)r.u32();
                Glyph gl;
                gl.advance = r.f32();
                DWORD nv = r.u32(), ni = r.u32();
                const float* xy = (const float*)r.take(nv * 8);
                const WORD* idx = (const WORD*)r.take(ni * 2);
                r.pad();
                if (xy) gl.xy.assign(xy, xy + nv * 2);
                if (idx) gl.idx.assign(idx, idx + ni);
                if (f < 2)
                    fonts[f][c] = gl;
            }
        }
        n = r.u32();
        for (DWORD i = 0; i < n && r.ok(); i++)
        {
            std::string k = r.name();
            std::wstring key(k.begin(), k.end());
            strings[key] = r.text();
        }
        n = r.u32();
        for (DWORD i = 0; i < n && r.ok(); i++)
        {
            std::string name = r.name();
            std::vector<Material>& rows = materials[std::wstring(name.begin(), name.end())];
            rows.resize(4);
            for (int c = 0; c < 4; c++)
            {
                Material& m = rows[c];
                m.mode = r.u8();
                m.translucent = r.u8();
                m.cull = r.u8();
                m.kind = r.u8();
                for (int k = 0; k < 4; k++) m.c1[k] = r.f32();
                for (int k = 0; k < 4; k++) m.c2[k] = r.f32();
                m.rank = r.u32();
                m.known = r.u32();
            }
        }
        Log("xbox: dash.xpk: %u strings, %u materials", (unsigned)strings.size(), (unsigned)materials.size());
        return r.ok();
    }

    Archive* Get(const std::string& name)
    {
        std::map<std::string, Archive*>::iterator i = archives_.find(name);
        if (i != archives_.end())
            return i->second;
        Archive* a = new Archive;
        archives_[name] = a;
        std::vector<BYTE> d;
        if (!ReadAll(folder_ + "\\" + name + ".xpk", d))
        {
            Log("xbox: no %s.xpk", name.c_str());
            return a;
        }
        Reader r(d);
        const BYTE* magic = r.take(4);
        if (!magic || memcmp(magic, "XPK1", 4) || r.u32() != 1)
            return a;
        DWORD n = r.u32();
        for (DWORD i = 0; i < n && r.ok(); i++)
        {
            std::string file = r.name();
            DWORD len = r.u32();
            const BYTE* p = r.take(len);
            r.pad();
            if (p)
                a->scripts[file] = std::string((const char*)p, len);
        }
        n = r.u32();
        for (DWORD i = 0; i < n && r.ok(); i++)
        {
            DWORD nv = r.u32();
            const float* verts = (const float*)r.take(nv * kStride);
            DWORD ni = r.u32();
            const WORD* idx = (const WORD*)r.take(ni * 2);
            r.pad();
            Buffer b;
            if (verts && idx)
                MakeBuffer(dev_, verts, nv, idx, ni, b);
            a->buffers.push_back(b);
        }
        n = r.u32();
        for (DWORD i = 0; i < n && r.ok(); i++)
        {
            std::string mesh = r.name();
            Mesh m;
            m.buffer = (int)r.u32();
            m.start = r.u32();
            m.count = r.u32();
            if (m.buffer < (int)a->buffers.size())
                a->meshes[mesh] = m;
        }
        n = r.u32();
        for (DWORD i = 0; i < n && r.ok(); i++)
        {
            std::string tex = r.name();
            DWORD w = r.u32(), h = r.u32();
            const BYTE* px = r.take(w * h * 4);
            IDirect3DTexture9* t = px ? MakeTexture(dev_, px, w, h) : NULL;
            if (t)
                a->textures[tex] = t;
        }
        Log("xbox: %s.xpk: %u scripts, %u buffers, %u meshes, %u textures%s", name.c_str(),
            (unsigned)a->scripts.size(), (unsigned)a->buffers.size(), (unsigned)a->meshes.size(),
            (unsigned)a->textures.size(), r.ok() ? "" : " (cut short)");
        return a;
    }

    // A mesh or texture by its file's archive, else the dashboard's own
    // (default.xip's: the cell wall, the hilite textures), else any loaded.
    const Mesh* FindMesh(const std::wstring& archive, const std::wstring& url, Archive** in)
    {
        std::string key = Narrow(url);
        size_t slash = key.find_last_of("/\\");
        if (slash != std::string::npos)
            key = key.substr(slash + 1);
        Archive* a = Get(Narrow(archive));
        std::map<std::string, Mesh>::const_iterator m = a->meshes.find(key);
        if (m == a->meshes.end())
        {
            for (std::map<std::string, Archive*>::iterator i = archives_.begin(); i != archives_.end(); ++i)
                if ((m = i->second->meshes.find(key)) != i->second->meshes.end())
                {
                    a = i->second;
                    break;
                }
            if (m == a->meshes.end())
                return NULL;
        }
        *in = a;
        return &m->second;
    }

    IDirect3DTexture9* FindTexture(const std::wstring& archive, const std::wstring& url)
    {
        std::string key = Narrow(url);
        size_t slash = key.find_last_of("/\\");
        if (slash != std::string::npos)
            key = key.substr(slash + 1);
        size_t dot = key.rfind('.');
        if (dot != std::string::npos)
            key = key.substr(0, dot);
        Archive* a = Get(Narrow(archive));
        std::map<std::string, IDirect3DTexture9*>::const_iterator t = a->textures.find(key);
        if (t != a->textures.end())
            return t->second;
        for (std::map<std::string, Archive*>::iterator i = archives_.begin(); i != archives_.end(); ++i)
            if ((t = i->second->textures.find(key)) != i->second->textures.end())
                return t->second;
        return NULL;
    }

    // dash::Host
    bool ReadScript(const std::wstring& archive, const std::wstring& file, std::string& out)
    {
        Archive* a = Get(Narrow(archive));
        std::map<std::string, std::string>::const_iterator s = a->scripts.find(Narrow(file));
        if (s == a->scripts.end())
            return false;
        out = s->second;
        return true;
    }
    void LoadArchive(const std::wstring& archive) { Get(Narrow(archive)); }
    int Language()
    {
        switch (XGetLanguage())
        {
        case XC_LANGUAGE_JAPANESE: return 2;
        case XC_LANGUAGE_GERMAN: return 3;
        case XC_LANGUAGE_FRENCH: return 4;
        case XC_LANGUAGE_SPANISH: return 5;
        case XC_LANGUAGE_ITALIAN: return 6;
        case XC_LANGUAGE_KOREAN: return 7;
        case XC_LANGUAGE_TCHINESE: return 8;
        case XC_LANGUAGE_PORTUGUESE: return 9;
        default: return 1;
        }
    }
    int VideoMode()
    {
        XVIDEO_MODE mode;
        XGetVideoMode(&mode);
        return mode.fIsWideScreen ? 2 : 0;
    }
    // The dashboard's own files, as the look's: <theme folder>\files\c\...
    // (dash::DashFile). An archive by its .xip path is there when its .xpk is;
    // xodash's xonlinedash.xbe is "there" (the 5960 dashboard shows its Xbox
    // Live item for it).
    std::string Local(const std::wstring& path)
    {
        std::wstring rel = dash::DashFile(path);
        if (rel.empty())
            return std::string();
        std::string r = folder_ + "\\files\\";
        for (size_t i = 0; i < rel.size(); i++)
            r += rel[i] < 128 ? (char)rel[i] : '_';
        return r;
    }
    // --- SlopDash's library in UIX Lite's Launcher -----------------------------
    // UIX Lite lists a Launcher menu's titles from cache.ini's [Cache] (its own
    // scan of folders on the original's drives: none of them on the 360): the
    // key is the menu's name, the value "folder;drive;path|..." in parts of 25
    // ("Games", "Games-1", ...; harddrive.xap GetTitleList). Here that section
    // is SlopDash's library, each menu by its paths in config.ini's
    // [LauncherMenu]: one naming Games lists the games (Xbox 360, Arcade and
    // original Xbox), Apps the applications, Emulators the emulators. A title's
    // folder is the game's own name, on drive 0 (Y:, Partition2) under the
    // menu's first path; UIX's check for <that folder>\default.xbe and its
    // launch find the game by the name (LaunchItem, theLaunchGameLevel).
    void MakeTokens()
    {
        tokens.clear();
        const std::vector<library::Game>& all = AllGames();
        for (size_t i = 0; i < all.size(); i++)
        {
            std::wstring t;
            for (size_t k = 0; k < all[i].name.size(); k++)
            {
                wchar_t c = all[i].name[k];
                if (c >= 32 && c < 256 && !wcschr(L";|\\/=[]\"", c))
                    t += c;
            }
            while (!t.empty() && (t[t.size() - 1] == L' ' || t[t.size() - 1] == L'.'))
                t.erase(t.size() - 1);
            if (t.empty())
                t = L"Untitled";
            std::wstring base = t;
            for (int n = 2; std::find(tokens.begin(), tokens.end(), t) != tokens.end(); n++)
            {
                wchar_t b[16];
                _snwprintf_s(b, 16, _TRUNCATE, L" (%d)", n);
                t = base + b;
            }
            tokens.push_back(t);
        }
        unsigned kinds[4] = { 0, 0, 0, 0 };
        for (size_t i = 0; i < all.size(); i++)
            kinds[all[i].kind & 3]++;
        Log("xbox: the Launcher: %u titles from the library (%u Xbox 360, %u Arcade, %u original Xbox, %u other)",
            (unsigned)tokens.size(), kinds[library::kXbox360], kinds[library::kArcade], kinds[library::kXboxOriginal],
            kinds[library::kUnknown]);
    }

    static bool Ends(const std::string& s, const char* tail)
    {
        size_t n = strlen(tail);
        return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
    }

    // cache.ini with its [Cache] made from the library.
    std::string Cache(const std::string& real)
    {
        // The menus: config.ini [LauncherMenu] TitleN, PathN.
        std::vector<BYTE> cfg;
        ReadAll(Local(L"Y:\\UIX Configs\\config.ini"), cfg);
        std::string c(cfg.begin(), cfg.end()), section, out;
        std::map<std::string, std::string> titles, paths;
        size_t at = 0;
        while (at < c.size())
        {
            size_t end = c.find('\n', at);
            std::string line = c.substr(at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? c.size() : end + 1;
            while (!line.empty() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == ' '))
                line.erase(line.size() - 1);
            if (!line.empty() && line[0] == '[')
                section = line;
            else if (section == "[LauncherMenu]" && line.find('=') != std::string::npos)
            {
                std::string k = line.substr(0, line.find('=')), v = line.substr(line.find('=') + 1);
                if (k.compare(0, 5, "Title") == 0) titles[k.substr(5)] = v;
                if (k.compare(0, 4, "Path") == 0) paths[k.substr(4)] = v;
            }
        }
        // The real file without its [Cache] (UIX keeps its own there too).
        bool skip = false;
        at = 0;
        while (at < real.size())
        {
            size_t end = real.find('\n', at);
            std::string line = real.substr(at, end == std::string::npos ? std::string::npos : end - at + 1);
            at = end == std::string::npos ? real.size() : end + 1;
            if (!line.empty() && line[0] == '[')
                skip = line.compare(0, 7, "[Cache]") == 0;
            if (!skip)
                out += line;
        }
        if (!out.empty() && out[out.size() - 1] != '\n')
            out += "\r\n";
        out += "[Cache]\r\n";
        const std::vector<library::Game>& all = AllGames();
        for (std::map<std::string, std::string>::iterator m = titles.begin(); m != titles.end(); ++m)
        {
            if (m->second.empty())
                continue;
            std::string p = paths[m->first];
            for (size_t i = 0; i < p.size(); i++)
                p[i] = (char)tolower(p[i]);
            int place = p.find("game") != std::string::npos ? kPlaceGames :
                        p.find("app") != std::string::npos ? kPlaceApps :
                        p.find("emu") != std::string::npos ? kPlaceEmulators : -1;
            std::vector<std::string> entries;
            for (size_t i = 0; place >= 0 && i < all.size() && i < tokens.size(); i++)
                if (all[i].place == place)
                {
                    std::string e;
                    for (size_t k = 0; k < tokens[i].size(); k++)
                        e += (char)tokens[i][k];
                    entries.push_back(e + ";0;0");
                }
            for (size_t part = 0; part * 25 <= entries.size(); part++)
            {
                char key[16] = "";
                if (part)
                    _snprintf_s(key, sizeof(key), _TRUNCATE, "-%u", (unsigned)part);
                out += m->second + key + "=";
                for (size_t i = part * 25; i < entries.size() && i < part * 25 + 25; i++)
                    out += (i > part * 25 ? "|" : "") + entries[i];
                out += "\r\n";
            }
        }
        return out;
    }

    // The library's game a Launcher path names (\Device\Harddisk0\Partition2\
    // <menu path>\<its name>[\default.xbe]), or -1.
    int GameAt(const std::wstring& path)
    {
        std::wstring p = path;
        static const wchar_t kXbe[] = L"\\default.xbe";
        if (p.size() > 12 && _wcsicmp(p.c_str() + p.size() - 12, kXbe) == 0)
            p.erase(p.size() - 12);
        if (_wcsnicmp(p.c_str(), L"\\Device\\Harddisk0\\Partition2\\", 29) != 0)
            return -1;
        size_t slash = p.find_last_of(L'\\');
        std::wstring name = p.substr(slash + 1);
        for (size_t i = 0; i < tokens.size(); i++)
            if (_wcsicmp(tokens[i].c_str(), name.c_str()) == 0)
                return (int)i;
        return -1;
    }

    // The icons (UIX Lite shows the chosen title's: icons.ini names each
    // folder's title ID, its icon grid finds it, SelectedIcon draws it): the
    // library's games that have an icon (a PNG from their package or XDBF).
    void MakeIcons()
    {
        icons.clear();
        const std::vector<library::Game>& all = AllGames();
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].titleId && !all[i].icon.empty())
                icons.push_back(i);
    }
    int IconCount() { return (int)icons.size(); }
    int TimeZoneBias()
    {
        TIME_ZONE_INFORMATION tz;
        return GetTimeZoneInformation(&tz) == TIME_ZONE_ID_INVALID ? 0 : (int)tz.Bias;
    }
    // SlopDash's Games screen: the library's games (not its apps), by name (or
    // by kind, Settings > Sort Games), without the ones hidden (X on a game);
    // the favourites (Y) first, or (Settings > Show) alone. In the Categories
    // view a title for each kind, "Favourites" first, its games the items.
    // Kept in RetroDash.ini: xbox.favourite.N and xbox.hidden.N (a game's
    // title ID, or "path:<its path>" without one), xbox.sort ("kind"),
    // xbox.show ("favourites"). Made again when one of them changes.
    std::vector<size_t> games;                          // AllGames() indices
    std::vector<std::vector<size_t> > kinds;            // the Categories view's titles
    std::vector<std::wstring> kindNames;
    std::vector<std::string> favourites, hidden;
    bool sortByKind, favouritesOnly;
    static std::string GameKey(const library::Game& g)
    {
        char b[16];
        if (!g.titleId)
            return "path:" + g.path;
        _snprintf_s(b, sizeof(b), _TRUNCATE, "%08X", g.titleId);
        return b;
    }
    static bool In(const std::vector<std::string>& list, const std::string& key)
    {
        return std::find(list.begin(), list.end(), key) != list.end();
    }
    bool IsFavourite(size_t g) const { return In(favourites, GameKey(AllGames()[g])); }
    static int KindRank(library::Kind k)
    {
        return k == library::kXbox360 ? 0 : k == library::kArcade ? 1 : k == library::kXboxOriginal ? 2 : 3;
    }
    struct Order
    {
        const Files* f;
        bool operator()(size_t a, size_t b) const
        {
            const library::Game& x = AllGames()[a];
            const library::Game& y = AllGames()[b];
            bool fa = f->IsFavourite(a), fb = f->IsFavourite(b);
            if (fa != fb)
                return fa;
            if (f->sortByKind && KindRank(x.kind) != KindRank(y.kind))
                return KindRank(x.kind) < KindRank(y.kind);
            return _wcsicmp(x.name.c_str(), y.name.c_str()) < 0;
        }
    };
    void MakeGames()
    {
        std::string view = GetSetting("xbox.libraryview");
        libraryView = view == "grid" ? 1 : view == "carousel" ? 2 : 0;
        favourites = GetSettingList("xbox.favourite");
        hidden = GetSettingList("xbox.hidden");
        sortByKind = GetSetting("xbox.sort") == "kind";
        favouritesOnly = GetSetting("xbox.show") == "favourites";
        const std::vector<library::Game>& all = AllGames();
        games.clear();
        std::vector<size_t> visible;
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].place == kPlaceGames && !In(hidden, GameKey(all[i])))
                visible.push_back(i);
        Order order = { this };
        std::stable_sort(visible.begin(), visible.end(), order);
        bool anyFavourite = false;
        for (size_t i = 0; i < visible.size(); i++)
            anyFavourite = anyFavourite || IsFavourite(visible[i]);
        for (size_t i = 0; i < visible.size(); i++)
            if (!favouritesOnly || !anyFavourite || IsFavourite(visible[i]))
                games.push_back(visible[i]);
        static const library::Kind kOrder[] = { library::kXbox360, library::kArcade, library::kXboxOriginal,
                                                library::kUnknown };
        static const wchar_t* const kNames[] = { L"Xbox 360 Games", L"Xbox Live Arcade", L"Xbox Games", L"Other Games" };
        kinds.clear();
        kindNames.clear();
        std::vector<size_t> faves;
        for (size_t i = 0; i < visible.size(); i++)
            if (IsFavourite(visible[i]))
                faves.push_back(visible[i]);
        if (!faves.empty())
        {
            kinds.push_back(faves);
            kindNames.push_back(L"Favourites");
        }
        for (int k = 0; k < 4; k++)
        {
            std::vector<size_t> these;
            for (size_t i = 0; i < visible.size(); i++)
                if (all[visible[i]].kind == kOrder[k] && !IsFavourite(visible[i]))
                    these.push_back(visible[i]);
            if (!these.empty())
            {
                kinds.push_back(these);
                kindNames.push_back(kNames[k]);
            }
        }
        Log("xbox: the Games screen: %u games (%u favourites, %u hidden), %u kinds", (unsigned)games.size(),
            (unsigned)faves.size(), (unsigned)hidden.size(), (unsigned)kinds.size());
    }
    // A game (an AllGames() index) marked or not (favourite, hidden), the
    // lists saved and made again; its place in the List and Carousel's after
    // (-1: not shown).
    int SetGameFlag(int g, const std::wstring& flag, bool on)
    {
        if (g < 0 || g >= (int)AllGames().size())
            return -1;
        bool fave = flag == L"favourite";
        std::vector<std::string>& list = fave ? favourites : hidden;
        std::string key = GameKey(AllGames()[g]);
        std::vector<std::string>::iterator i = std::find(list.begin(), list.end(), key);
        if (on && i == list.end())
            list.push_back(key);
        else if (!on && i != list.end())
            list.erase(i);
        SetSettingList(fave ? "xbox.favourite" : "xbox.hidden", list);
        MakeGames();
        return GameIndex(g);
    }
    bool GameFlag(int g, const std::wstring& flag)
    {
        if (g < 0 || g >= (int)AllGames().size())
            return false;
        return In(flag == L"favourite" ? favourites : hidden, GameKey(AllGames()[g]));
    }
    int GameIndex(int g)
    {
        std::vector<size_t>::iterator i = std::find(games.begin(), games.end(), (size_t)g);
        return i == games.end() ? -1 : (int)(i - games.begin());
    }
    int GameId(int i) { return i >= 0 && i < (int)games.size() ? (int)games[i] : -1; }
    // Settings > Rescan Library: the scanner's background scan (its thread);
    // the frame loop takes its list when it's done (TakeLibrary).
    bool rescanning;
    bool Rescan()
    {
        if (rescanning || !StartBackgroundScan())
            return false;
        rescanning = true;
        return true;
    }
    // The new list taken (the GPU idle: the icons' textures let go, every
    // index into the old list gone), the views' lists made again.
    void TakeLibrary(IDirect3DDevice9* dev)
    {
        dev->BlockUntilIdle();
        for (std::map<int, IDirect3DTexture9*>::iterator i = iconTextures_.begin(); i != iconTextures_.end(); ++i)
            if (i->second)
                i->second->Release();
        iconTextures_.clear();
        for (std::map<int, IDirect3DTexture9*>::iterator i = saveTextures_.begin(); i != saveTextures_.end(); ++i)
            if (i->second)
                i->second->Release();
        saveTextures_.clear();
        saves_.clear();
        savesRead_ = false;
        slotGames.clear();
        shownGame = -1;
        MakeGames();
        if (look == "uix")
        {
            MakeTokens();
            MakeIcons();
        }
        rescanning = false;
    }
    std::wstring GameTitle(int g) { return g >= 0 && g < (int)AllGames().size() ? AllGames()[g].name : L""; }
    void OpenInBlades(int g, const std::wstring& screen)
    {
        if (g < 0 || g >= (int)AllGames().size())
            return;
        char v[64];
        _snprintf_s(v, sizeof(v), _TRUNCATE, "%08X:%s", AllGames()[g].titleId, Narrow(screen).c_str());
        if (SetSetting("blades.opengame", v))
            newTheme = "blades1888";
        Log("xbox: %s in Blades: %s", Narrow(screen).c_str(), v);
    }
    // A game's details (X): its name, kind, title ID, publisher, where it is.
    std::wstring GameDetails(int g)
    {
        if (g < 0 || g >= (int)AllGames().size())
            return L"";
        const library::Game& x = AllGames()[g];
        wchar_t id[16];
        _snwprintf_s(id, 16, _TRUNCATE, L"%08X", x.titleId);
        std::wstring kind = x.kind == library::kXbox360 ? L"Xbox 360" : x.kind == library::kArcade ? L"Xbox Live Arcade" :
                            x.kind == library::kXboxOriginal ? L"Xbox" : L"Game";
        std::wstring s = x.name + L"\n" + kind + L", title ID " + id;
        if (!x.publisher.empty())
            s += L"\n" + x.publisher;
        size_t cut = x.path.find_last_of('\\');
        std::string where = cut == std::string::npos ? x.path : x.path.substr(0, cut);
        return s + L"\n" + std::wstring(where.begin(), where.end());
    }
    // A key's first character, for the letter jumps (a digit or sign: "#").
    wchar_t GameLetter(int i)
    {
        if (i < 0 || i >= (int)games.size() || AllGames()[games[i]].name.empty())
            return L'#';
        wchar_t c = (wchar_t)towupper(AllGames()[games[i]].name[0]);
        return c >= L'A' && c <= L'Z' ? c : L'#';
    }
    // (read once: GetSetting reads the whole file, and the grid asks for it
    // many times a frame; the file kept open, the console's own couldn't write it)
    int libraryView;                    // 0 List, 1 Categories (the grid), 2 Carousel
    bool GridView() const { return libraryView == 1; }
    int GridTitleCount(int unit)
    {
        if (unit == 8)
            return (int)Saves().size();
        if (unit != dash::kGamesUnit)
            return 0;
        return (int)(GridView() ? kinds.size() : games.size());
    }
    int GridItemCount(int unit, int title)
    {
        if (unit == 8)
            return title >= 0 && title < (int)Saves().size() ? (int)Saves()[title].saves.size() : 0;
        if (unit != dash::kGamesUnit || !GridView() || title < 0 || title >= (int)kinds.size())
            return 0;
        return (int)kinds[title].size();
    }

    // Memory's hard disk (unit 8): its saved games (each profile's
    // Content\<XUID>\<TitleID>\00000001 on the hard disk, STFS packages: their
    // display names and thumbnails),
    // a title for each game, by name (the library's when it has the game).
    // Read the first time Memory shows them; looked at, never changed (no
    // copies or deletes: memory3.slopdash.xap says "View Only").
    struct SaveFile
    {
        std::wstring name;
        ULONGLONG size;
        FILETIME time;
        std::vector<unsigned char> icon;
    };
    struct SaveTitle
    {
        unsigned titleId;
        int game;                       // the library's (an AllGames() index), -1 none
        std::wstring name;
        std::vector<unsigned char> icon;
        std::vector<SaveFile> saves;
    };
    static bool ByTitleName(const SaveTitle& a, const SaveTitle& b)
    {
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    }
    const std::vector<SaveTitle>& Saves()
    {
        if (savesRead_)
            return saves_;
        savesRead_ = true;
        DWORD t0 = GetTickCount();
        std::map<unsigned, size_t> at;
        WIN32_FIND_DATAA owner, title, file;
        HANDLE ho = FindFirstFileA("hdd:\\Content\\*", &owner);
        for (BOOL o = ho != INVALID_HANDLE_VALUE; o; o = FindNextFileA(ho, &owner))
        {
            if (!(owner.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || strlen(owner.cFileName) != 16)
                continue;
            std::string ownerDir = std::string("hdd:\\Content\\") + owner.cFileName;
            HANDLE ht = FindFirstFileA((ownerDir + "\\*").c_str(), &title);
            for (BOOL t = ht != INVALID_HANDLE_VALUE; t; t = FindNextFileA(ht, &title))
            {
                if (!(title.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || strlen(title.cFileName) != 8)
                    continue;
                std::string dir = ownerDir + "\\" + title.cFileName + "\\00000001";
                HANDLE hf = FindFirstFileA((dir + "\\*").c_str(), &file);
                for (BOOL f = hf != INVALID_HANDLE_VALUE; f; f = FindNextFileA(hf, &file))
                {
                    if (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                        continue;
                    std::vector<unsigned char> head;
                    library::ContentHeader c;
                    if (!ReadHeadOf(dir + "\\" + file.cFileName, library::kStfsHeaderBytes, head) || head.empty() ||
                        !library::ReadContentHeader(&head[0], head.size(), c))
                        continue;
                    std::map<unsigned, size_t>::iterator i = at.find(c.titleId);
                    if (i == at.end())
                    {
                        SaveTitle st;
                        st.titleId = c.titleId;
                        st.game = -1;
                        for (size_t g = 0; g < AllGames().size(); g++)
                            if (AllGames()[g].titleId == c.titleId)
                            {
                                st.game = (int)g;
                                break;
                            }
                        st.name = st.game >= 0 ? AllGames()[st.game].name : c.titleName;
                        if (st.name.empty())
                            st.name = Widen(title.cFileName);
                        st.icon = c.titleIcon;
                        i = at.insert(std::make_pair(c.titleId, saves_.size())).first;
                        saves_.push_back(st);
                    }
                    SaveFile sf;
                    sf.name = c.name.empty() ? Widen(file.cFileName) : c.name;
                    sf.size = ((ULONGLONG)file.nFileSizeHigh << 32) | file.nFileSizeLow;
                    sf.time = file.ftLastWriteTime;
                    sf.icon = c.icon;
                    saves_[i->second].saves.push_back(sf);
                }
                if (hf != INVALID_HANDLE_VALUE)
                    FindClose(hf);
            }
            if (ht != INVALID_HANDLE_VALUE)
                FindClose(ht);
        }
        if (ho != INVALID_HANDLE_VALUE)
            FindClose(ho);
        std::stable_sort(saves_.begin(), saves_.end(), ByTitleName);
        size_t n = 0;
        for (size_t i = 0; i < saves_.size(); i++)
            n += saves_[i].saves.size();
        Log("xbox: Memory: %u saved games of %u games (%u ms)", (unsigned)n, (unsigned)saves_.size(),
            (unsigned)(GetTickCount() - t0));
        return saves_;
    }
    static bool ReadHeadOf(const std::string& path, size_t want, std::vector<unsigned char>& out)
    {
        HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                               NULL);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        DWORD size = GetFileSize(h, NULL), got = 0;
        if (want > size)
            want = size;
        out.resize(want);
        BOOL ok = !want || (::ReadFile(h, &out[0], (DWORD)want, &got, NULL) && got == want);
        CloseHandle(h);
        return ok != FALSE;
    }
    static std::wstring Widen(const char* s)
    {
        std::wstring w;
        for (; *s; s++)
            w += (wchar_t)(unsigned char)*s;
        return w;
    }
    // A title's or item's image on the grid: a game's icon, a save's thumbnail.
    IDirect3DTexture9* GridTexture(int unit, int title, int item)
    {
        if (unit != 8)
            return IconTexture(GridGame(unit, title, item));
        if (title < 0 || title >= (int)Saves().size())
            return NULL;
        const SaveTitle& st = saves_[title];
        if (item < 0)
        {
            IDirect3DTexture9* t = st.game >= 0 ? IconTexture(st.game) : NULL;
            return t ? t : PngTexture(title << 12, st.icon);
        }
        return item < (int)st.saves.size() ? PngTexture((title << 12) + item + 1, st.saves[item].icon) : NULL;
    }
    std::wstring GridSize(int unit, int title, int item)
    {
        if (unit != 8 || title < 0 || title >= (int)Saves().size())
            return L"-1";
        ULONGLONG bytes = 0;
        for (size_t i = 0; i < saves_[title].saves.size(); i++)
            if (item < 0 || (int)i == item)
                bytes += saves_[title].saves[i].size;
        wchar_t b[24];
        _snwprintf_s(b, 24, _TRUNCATE, L"%u", (unsigned)((bytes + 16383) / 16384));     // (16 KB blocks)
        return b;
    }
    std::wstring GridTime(int unit, int title, int item)
    {
        if (unit != 8 || title < 0 || title >= (int)Saves().size() || item < 0 ||
            item >= (int)saves_[title].saves.size())
            return L"";
        FILETIME local;
        SYSTEMTIME t;
        FileTimeToLocalFileTime(&saves_[title].saves[item].time, &local);
        FileTimeToSystemTime(&local, &t);
        int h = t.wHour % 12;
        wchar_t b[40];
        _snwprintf_s(b, 40, _TRUNCATE, L"%02d/%02d/%04d %d:%02d %s", t.wMonth, t.wDay, t.wYear, h ? h : 12, t.wMinute,
                     t.wHour < 12 ? L"AM" : L"PM");
        return b;
    }
    // The game a title or item is (an AllGames() index), -1 none.
    int GridGame(int unit, int title, int item)
    {
        if (unit != dash::kGamesUnit || title < 0)
            return -1;
        if (!GridView())
            return item == -1 && title < (int)games.size() ? (int)games[title] : -1;
        if (title >= (int)kinds.size() || item < 0 || item >= (int)kinds[title].size())
            return -1;
        return (int)kinds[title][item];
    }
    std::wstring GridName(int unit, int title, int item)
    {
        if (unit == 8)
        {
            if (title < 0 || title >= (int)Saves().size())
                return L"";
            return item < 0 ? saves_[title].name
                            : item < (int)saves_[title].saves.size() ? saves_[title].saves[item].name : L"";
        }
        if (unit == dash::kGamesUnit && GridView() && item == -1)
            return title >= 0 && title < (int)kindNames.size() ? kindNames[title] : L"";
        int g = GridGame(unit, title, item);
        return g >= 0 ? AllGames()[g].name : L"";
    }
    void Play(int unit, int title, int item)
    {
        int g = GridGame(unit, title, item);
        if (g >= 0)
        {
            Log("xbox: Games: %s", Narrow(AllGames()[g].name).c_str());
            launchGame = g;
        }
    }

    // The library by name, for the List and Carousel (dash::Host::GameCount).
    int shownGame;                      // the "slopdash:shown" image's (an AllGames() index)
    int GameCount() { return (int)games.size(); }
    std::wstring GameName(int i) { return i >= 0 && i < (int)games.size() ? AllGames()[games[i]].name : L""; }
    std::wstring GameKind(int i)
    {
        if (i < 0 || i >= (int)games.size())
            return L"";
        library::Kind k = AllGames()[games[i]].kind;
        return k == library::kXbox360 ? L"Xbox 360" : k == library::kArcade ? L"Xbox Live Arcade" :
               k == library::kXboxOriginal ? L"Xbox" : L"";
    }
    void ShowGame(int i) { shownGame = i >= 0 && i < (int)games.size() ? (int)games[i] : -1; }
    std::map<int, int> slotGames;       // a Carousel slot's game (an AllGames() index)
    void SlotGame(int slot, int i) { slotGames[slot] = i >= 0 && i < (int)games.size() ? (int)games[i] : -1; }
    void PlayGame(int i)
    {
        if (i >= 0 && i < (int)games.size())
        {
            Log("xbox: Games: %s", Narrow(AllGames()[games[i]].name).c_str());
            launchGame = (int)games[i];
        }
    }

    // The console's settings (dash::Host::Setting), read and written as
    // Blades' Console Settings do (platform/xconfig).
    int Setting(const std::wstring& name)
    {
        using namespace xconfig;
        if (name == L"libraryview") return libraryView;
        if (name == L"transitions") return GetSetting("xbox.transitions") == "fast" ? 1 : 0;
        if (name == L"sort") return sortByKind ? 1 : 0;
        if (name == L"show") return favouritesOnly ? 1 : 0;
        if (name == L"hidden") return (int)hidden.size();
        if (name == L"games") return (int)games.size();
        if (name == L"confirmlaunch") return GetSetting("xbox.confirmlaunch") == "1" ? 1 : 0;
        if (name == L"language") return (int)ReadU32(kUser, kLanguage, 1);
        if (name == L"timezone") return CurrentZone();
        if (name == L"dst") return IsDaylightSaving() ? 1 : 0;
        if (name == L"dstallowed") return ReadU32(kUser, kTimeZoneDltBias) != 0 ? 1 : 0;
        if (name == L"24hour") return Is24HourClock() ? 1 : 0;
        if (name == L"audio")
        {
            // XC_AUDIO_FLAGS' analog part: 2 mono, 1 Dolby Surround (Pro Logic), 0 stereo
            DWORD a = ReadU32(kUser, kAudioFlags) & kAudioAnalogMask;
            return a == kAudioAnalogMono ? 0 : a == kAudioDolbyProLogic ? 2 : 1;
        }
        if (name == L"dolby") return DigitalAudioIndex() > 0 ? 1 : 0;
        if (name == L"autooff") return IsAutoOffOn() ? 1 : 0;
        if (name == L"screensaver") return IsScreensaverOn() ? 1 : 0;
        if (name == L"remote") return RemoteIndex();
        return -1;
    }
    bool ChangeSetting(const std::wstring& name, int value)
    {
        using namespace xconfig;
        bool ok = false;
        if (name == L"transitions") ok = SetSetting("xbox.transitions", value ? "fast" : "");
        else if (name == L"sort" || name == L"show")
        {
            ok = name == L"sort" ? SetSetting("xbox.sort", value ? "kind" : "")
                                 : SetSetting("xbox.show", value ? "favourites" : "");
            MakeGames();
        }
        else if (name == L"hidden")
        {
            // (0: every hidden game shown again)
            hidden.clear();
            ok = SetSettingList("xbox.hidden", hidden);
            MakeGames();
        }
        else if (name == L"confirmlaunch") ok = SetSetting("xbox.confirmlaunch", value ? "1" : "");
        else if (name == L"libraryview")
        {
            ok = SetSetting("xbox.libraryview", value == 1 ? "grid" : value == 2 ? "carousel" : "");
            if (ok)
                libraryView = value == 1 || value == 2 ? value : 0;
        }
        else if (name == L"language") ok = value >= 1 && value <= 9 && SetLanguage((DWORD)value);
        else if (name == L"timezone") ok = SetZone(value);
        else if (name == L"dst") ok = RetailFlag(kRetailDstOff, value == 0);
        else if (name == L"24hour") ok = RetailFlag(kRetail24HourClock, value != 0);
        else if (name == L"audio")
        {
            DWORD f = ReadU32(kUser, kAudioFlags);
            f = (f & ~kAudioAnalogMask) | (value == 0 ? kAudioAnalogMono : value == 2 ? kAudioDolbyProLogic : 0);
            ok = Write(kUser, kAudioFlags, &f, sizeof(f));
        }
        // (on: Dolby Digital, or the WMA Pro one it may be already)
        else if (name == L"dolby") ok = value ? DigitalAudioIndex() > 0 || SetDigitalAudio(1) : SetDigitalAudio(0);
        else if (name == L"autooff") ok = SetAutoOff(value != 0);
        else if (name == L"screensaver") ok = SetScreensaver(value != 0);
        else if (name == L"remote") ok = SetRemote(value);
        Log("xbox: setting %ls %d: %s", name.c_str(), value, ok ? "written" : "FAILED");
        return ok;
    }
    static bool RetailFlag(DWORD bit, bool set)
    {
        DWORD f = xconfig::ReadU32(xconfig::kUser, xconfig::kRetailFlags);
        DWORD changed = set ? (f | bit) : (f & ~bit);
        return changed == f || xconfig::Write(xconfig::kUser, xconfig::kRetailFlags, &changed, sizeof(changed));
    }
    bool SetClock(int year, int month, int day, int hour, int minute)
    {
        SYSTEMTIME t;
        ZeroMemory(&t, sizeof(t));
        t.wYear = (WORD)year;
        t.wMonth = (WORD)month;
        t.wDay = (WORD)day;
        t.wHour = (WORD)hour;
        t.wMinute = (WORD)minute;
        bool ok = xconfig::SetLocalTime(t);
        Log("xbox: clock %04d-%02d-%02d %02d:%02d: %s", year, month, day, hour, minute, ok ? "set" : "FAILED");
        return ok;
    }
    std::wstring ConsoleText(const std::wstring& what)
    {
        if (what == L"kernel")
            return console::KernelVersion();
        if (what == L"free")
        {
            // the hard disk's free space ("98.2 GB free")
            ULARGE_INTEGER avail, total, free;
            if (!GetDiskFreeSpaceExA("hdd:\\", &avail, &total, &free))
                return L"";
            wchar_t b[32];
            _snwprintf_s(b, 32, _TRUNCATE, L"%.1f GB free", avail.QuadPart / 1e9);
            return b;
        }
        if (what == L"network")
        {
            std::wstring ip = console::IpAddress();
            return ip.empty() ? L"Not Connected" : L"IP Address: " + ip;
        }
        return L"";
    }
    // The hard disk (unit 8): the 360's own, in the original's 16 KB blocks.
    bool Disk(int unit, double& totalBlocks, double& freeBlocks)
    {
        ULARGE_INTEGER avail, total, free;
        if (unit != 8 || !GetDiskFreeSpaceExA("hdd:\\", &avail, &total, &free))
            return false;
        totalBlocks = (double)(total.QuadPart / (16 * 1024));
        freeBlocks = (double)(avail.QuadPart / (16 * 1024));
        return true;
    }
    std::wstring IconTitle(int i)
    {
        wchar_t b[12] = L"";
        if (i >= 0 && i < (int)icons.size())
            _snwprintf_s(b, 12, _TRUNCATE, L"%08x", AllGames()[icons[i]].titleId);
        return b;
    }
    void SelectIcon(int i)
    {
        int game = i >= 0 && i < (int)icons.size() ? (int)icons[i] : -1;
        if (game != selectedIcon)
            iconChanged = true;
        selectedIcon = game;
    }
    // icons.ini: [default] <folder>=<title ID> (harddrive.xap UpdateTrackList).
    std::string Icons()
    {
        std::string out = "[default]\r\n";
        const std::vector<library::Game>& all = AllGames();
        for (size_t i = 0; i < icons.size(); i++)
        {
            size_t g = icons[i];
            if (g >= tokens.size())
                continue;
            char id[12];
            _snprintf_s(id, sizeof(id), _TRUNCATE, "%08x", all[g].titleId);
            for (size_t k = 0; k < tokens[g].size(); k++)
                out += (char)tokens[g][k];
            out += std::string("=") + id + "\r\n";
        }
        return out;
    }
    // A save's or its title's image (Memory's), by its key, made the first time it's shown.
    IDirect3DTexture9* PngTexture(int key, const std::vector<unsigned char>& data)
    {
        std::map<int, IDirect3DTexture9*>::iterator i = saveTextures_.find(key);
        if (i != saveTextures_.end())
            return i->second;
        IDirect3DTexture9* t = NULL;
        png::Image im;
        std::string error;
        if (!data.empty() && png::Decode(&data[0], data.size(), im, error) && im.width && im.height)
        {
            std::vector<BYTE> argb(im.width * im.height * 4);
            for (size_t p = 0; p < argb.size(); p += 4)
            {
                argb[p + 0] = im.rgba[p + 3];
                argb[p + 1] = im.rgba[p + 0];
                argb[p + 2] = im.rgba[p + 1];
                argb[p + 3] = im.rgba[p + 2];
            }
            t = MakeTexture(dev_, &argb[0], im.width, im.height);
        }
        saveTextures_[key] = t;
        return t;
    }

    // A game's icon as a texture (made the first time it's shown).
    IDirect3DTexture9* IconTexture(int game)
    {
        if (game < 0 || game >= (int)AllGames().size())
            return NULL;
        std::map<int, IDirect3DTexture9*>::iterator i = iconTextures_.find(game);
        if (i != iconTextures_.end())
            return i->second;
        IDirect3DTexture9* t = NULL;
        const std::vector<unsigned char>& data = AllGames()[game].icon;
        png::Image im;
        std::string error;
        if (!data.empty() && png::Decode(&data[0], data.size(), im, error) && im.width && im.height)
        {
            std::vector<BYTE> argb(im.width * im.height * 4);
            for (size_t p = 0; p < argb.size(); p += 4)
            {
                argb[p + 0] = im.rgba[p + 3];       // A R G B (as the archives' are)
                argb[p + 1] = im.rgba[p + 0];
                argb[p + 2] = im.rgba[p + 1];
                argb[p + 3] = im.rgba[p + 2];
            }
            t = MakeTexture(dev_, &argb[0], im.width, im.height);
        }
        if (!t)
            Log("xbox: icon of %s: %u bytes, %ux%u %s", Narrow(AllGames()[game].name).c_str(), (unsigned)data.size(),
                im.width, im.height, error.c_str());
        iconTextures_[game] = t;
        return t;
    }

    std::vector<std::wstring> tokens;   // each AllGames() entry's Launcher name
    int launchGame;                     // the Launcher's choice (-1: none), for the main thread
    std::vector<size_t> icons;          // the games with icons (AllGames() indices)
    int selectedIcon;                   // the icon SelectedIcon shows (-1: none)
    bool iconChanged;                   // (its fade-in starts again)

    bool FileExists(const std::wstring& path)
    {
        if (path.find(L"xonlinedash.xbe") != std::wstring::npos)
            return true;
        if (!tokens.empty() && GameAt(path) >= 0)
            return true;
        std::string low = Narrow(path);
        size_t x = low.find("xboxdashdata.185ead00\\");
        if (x != std::string::npos && low.size() > 4 && low.compare(low.size() - 4, 4, ".xip") == 0)
            return GetFileAttributesA((folder_ + "\\" + low.substr(x + 22, low.size() - x - 26) + ".xpk").c_str()) !=
                   kNoFile;
        std::string l = Local(path);
        return !l.empty() && GetFileAttributesA(l.c_str()) != kNoFile;
    }
    bool ReadFile(const std::wstring& path, std::string& out)
    {
        std::string l = Local(path);
        std::vector<BYTE> d;
        bool cache = !tokens.empty() && Ends(Narrow(path), "uix configs\\cache.ini");
        if (!tokens.empty() && Ends(Narrow(path), "uix configs\\icons.ini"))
        {
            out = Icons();
            return true;
        }
        if (l.empty() || (!ReadAll(l, d) && !cache))
            return false;
        out.assign(d.begin(), d.end());
        if (cache)
            out = Cache(out);
        return true;
    }
    bool WriteFile(const std::wstring& path, const std::string& data)
    {
        std::string l = Local(path);
        if (l.empty())
            return false;
        // (its folders first: files\c\UIX Configs)
        for (size_t i = folder_.size() + 1; i < l.size(); i++)
            if (l[i] == '\\')
                CreateDirectoryA(l.substr(0, i).c_str(), NULL);
        HANDLE h = CreateFileA(l.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        DWORD put = 0;
        BOOL ok = data.empty() || ::WriteFile(h, data.data(), (DWORD)data.size(), &put, NULL);
        CloseHandle(h);
        return ok && put == data.size();
    }
    void List(const std::wstring& path, std::vector<std::wstring>& folders, std::vector<std::wstring>& files)
    {
        std::string l = Local(path);
        if (l.empty())
            return;
        if (l[l.size() - 1] != '\\')
            l += '\\';
        WIN32_FIND_DATAA f;
        HANDLE h = FindFirstFileA((l + "*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE)
            return;
        do
        {
            std::string n = f.cFileName;
            if (n == "." || n == "..")
                continue;
            std::wstring w(n.begin(), n.end());
            (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? folders : files).push_back(w);
        } while (FindNextFileA(h, &f));
        FindClose(h);
    }
    void Launch(const std::wstring& what)
    {
        int g = tokens.empty() ? -1 : GameAt(what);
        if (g >= 0)
        {
            Log("xbox: the Launcher: %s", Narrow(tokens[g]).c_str());
            launchGame = g;
        }
        else
            Log("xbox: launch %s: not on the 360", Narrow(what).c_str());
    }
    // SlopDash's Settings items (settings3.slopdash.xap): the look running,
    // whether one is imported (its folder's dash.xpk), and the changes, made
    // by the frame loop (the theme restarts, or another runs).
    std::wstring Look() { return std::wstring(look.begin(), look.end()); }
    bool HasLook(const std::wstring& name)
    {
        std::string n = Narrow(name);
        return !n.empty() && GetFileAttributesA((root + "\\" + n + "\\dash.xpk").c_str()) != kNoFile;
    }
    void SetLook(const std::wstring& name) { newLook = Narrow(name); lookChanged = true; }
    void SwitchTheme(const std::wstring& id) { newTheme = Narrow(id); }

    std::string root, look;             // the theme's folder, the look running ("" the original)
    std::string newLook, newTheme;
    bool lookChanged;

    std::map<wchar_t, Glyph> fonts[2];
    std::map<std::wstring, std::vector<Material> > materials;

private:
    IDirect3DDevice9* dev_;
    std::string folder_;
    std::map<std::string, Archive*> archives_;
    std::map<int, IDirect3DTexture9*> iconTextures_;
    std::map<int, IDirect3DTexture9*> saveTextures_;
    std::vector<SaveTitle> saves_;
    bool savesRead_;
};

// A unit box (VRML's Box: -0.5 to 0.5 each way), each face the whole of its
// texture (u along x, v down y on the front, +z).
bool MakeBox(IDirect3DDevice9* dev, Buffer& b)
{
    static const float kFaces[6][3][3] = {
        // normal, u axis, v axis
        { { 0, 0, 1 }, { 1, 0, 0 }, { 0, -1, 0 } },  { { 0, 0, -1 }, { -1, 0, 0 }, { 0, -1, 0 } },
        { { 1, 0, 0 }, { 0, 0, -1 }, { 0, -1, 0 } }, { { -1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 } },
        { { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } },   { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, -1 } },
    };
    std::vector<float> v;
    std::vector<WORD> idx;
    for (int f = 0; f < 6; f++)
    {
        const float* n = kFaces[f][0];
        const float* u = kFaces[f][1];
        const float* w = kFaces[f][2];
        WORD base = (WORD)(v.size() / 8);
        for (int k = 0; k < 4; k++)
        {
            float su = k == 1 || k == 2 ? 0.5f : -0.5f, sv = k >= 2 ? 0.5f : -0.5f;
            float vert[8] = { n[0] * 0.5f + u[0] * su + w[0] * sv, n[1] * 0.5f + u[1] * su + w[1] * sv,
                              n[2] * 0.5f + u[2] * su + w[2] * sv, n[0], n[1], n[2], su + 0.5f, sv + 0.5f };
            v.insert(v.end(), vert, vert + 8);
        }
        static const WORD kQuad[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k = 0; k < 6; k++)
            idx.push_back((WORD)(base + kQuad[k]));
    }
    return MakeBuffer(dev, &v[0], (DWORD)v.size() / 8, &idx[0], (DWORD)idx.size(), b);
}

// A unit sphere, as the preview builds VRML's Sphere (its winding is ours).
bool MakeSphere(IDirect3DDevice9* dev, Buffer& b)
{
    const int S = 24, R = 16;
    std::vector<float> v;
    std::vector<WORD> idx;
    for (int r = 0; r <= R; r++)
        for (int s = 0; s <= S; s++)
        {
            float th = (float)r / R * kPi, ph = (float)s / S * 2 * kPi;
            float x = sinf(th) * cosf(ph), y = cosf(th), z = sinf(th) * sinf(ph);
            float vert[8] = { x, y, z, x, y, z, 0, 0 };
            v.insert(v.end(), vert, vert + 8);
        }
    for (int r = 0; r < R; r++)
        for (int s = 0; s < S; s++)
        {
            WORD a = (WORD)(r * (S + 1) + s), c = (WORD)(a + S + 1);
            WORD tri[6] = { a, c, (WORD)(a + 1), c, (WORD)(c + 1), (WORD)(a + 1) };
            idx.insert(idx.end(), tri, tri + 6);
        }
    return MakeBuffer(dev, &v[0], (DWORD)v.size() / 8, &idx[0], (DWORD)idx.size(), b);
}

// --- text ---------------------------------------------------------------------------------
// The words a text node shows: "<clock>" is the date and the time (3CE90, the
// English regions: "%02d%c%02d%c%d " month/day/year, then "%d:%02d %s").
std::wstring Shown(const dash::World& w, const dash::Node& t)
{
    std::wstring text = t.Str(L"text");
    if (t.Bool(L"translate"))
        text = w.Translate(text);
    if (text != L"<clock>")
        return text;
    SYSTEMTIME s;
    GetLocalTime(&s);
    int h = s.wHour % 12;
    wchar_t b[32];
    _snwprintf_s(b, 32, _TRUNCATE, L"%02d/%02d/%d %d:%02d %s", s.wMonth, s.wDay, s.wYear, h ? h : 12, s.wMinute,
                 s.wHour < 12 ? L"AM" : L"PM");
    return b;
}

// A text node's triangles, rebuilt when its words change (x along the line, y up).
Buffer* TextMesh(IDirect3DDevice9* dev, const Files& files, const dash::World& w, dash::Node& t)
{
    std::wstring shown = Shown(w, t);
    Buffer* b = (Buffer*)t.cache;
    if (b && shown == t.cached)
        return b;
    if (!b)
        t.cache = b = new Buffer;
    t.cached = shown;
    Free(*b);
    const std::map<wchar_t, Glyph>& font = files.fonts[Narrow(t.Str(L"font")) == "heading" ? 0 : 1];
    std::string justify = Narrow(t.Str(L"justify"));
    float width = 0;
    for (size_t i = 0; i < shown.size(); i++)
    {
        std::map<wchar_t, Glyph>::const_iterator g = font.find(shown[i]);
        if (g != font.end())
            width += g->second.advance;
    }
    // A line of its own (a negative width: 54440 doesn't wrap it) wider than
    // its width: the xbe draws it all, past its panel; SlopDash cuts it to
    // fit, "..." at the end (nothing over a panel's edge, the user's rule).
    float limit = -t.Num(L"width");
    if (limit > 0 && width > limit)
    {
        std::map<wchar_t, Glyph>::const_iterator dot = font.find(L'.');
        float dots = dot != font.end() ? 3 * dot->second.advance : 0;
        while (!shown.empty() && width + dots > limit)
        {
            std::map<wchar_t, Glyph>::const_iterator g = font.find(shown[shown.size() - 1]);
            if (g != font.end())
                width -= g->second.advance;
            shown.erase(shown.size() - 1);
        }
        while (!shown.empty() && shown[shown.size() - 1] == L' ')
        {
            std::map<wchar_t, Glyph>::const_iterator g = font.find(L' ');
            if (g != font.end())
                width -= g->second.advance;
            shown.erase(shown.size() - 1);
        }
        if (dot != font.end())
        {
            shown += L"...";
            width += dots;
        }
    }
    // Its lines (54440): a negative width one line; otherwise broken at each
    // CR or LF, and with a positive width wrapped at the space before the word
    // that would pass it; each line 1.0 below the one before.
    std::vector<std::wstring> lines;
    if (limit > 0)
        lines.push_back(shown);
    else
    {
        float wrap = t.Num(L"width");
        std::wstring line, word;
        float lineWidth = 0, wordWidth = 0;
        for (size_t i = 0; i <= shown.size(); i++)
        {
            wchar_t c = i < shown.size() ? shown[i] : L'\n';
            if (c == L'\r' && i + 1 < shown.size() && shown[i + 1] == L'\n')
                continue;
            std::map<wchar_t, Glyph>::const_iterator g = font.find(c);
            float adv = g != font.end() ? g->second.advance : 0;
            if (c == L' ' || c == L'\n' || c == L'\r')
            {
                // the word ends: on this line, or the next when it won't fit
                if (wrap > 0 && !line.empty() && lineWidth + wordWidth > wrap)
                {
                    while (!line.empty() && line[line.size() - 1] == L' ')
                        line.erase(line.size() - 1);
                    lines.push_back(line);
                    line.clear();
                    lineWidth = 0;
                }
                line += word;
                lineWidth += wordWidth;
                word.clear();
                wordWidth = 0;
                if (c == L' ')
                {
                    line += c;
                    lineWidth += adv;
                }
                else
                {
                    lines.push_back(line);
                    line.clear();
                    lineWidth = 0;
                }
            }
            else
            {
                word += c;
                wordWidth += adv;
            }
        }
    }
    std::vector<float> v;
    std::vector<WORD> idx;
    for (size_t l = 0; l < lines.size(); l++)
    {
        float lineWidth = 0;
        for (size_t i = 0; i < lines[l].size(); i++)
        {
            std::map<wchar_t, Glyph>::const_iterator g = font.find(lines[l][i]);
            if (g != font.end())
                lineWidth += g->second.advance;
        }
        // (the xbe's words: "end", "middle"; anything else from the start)
        float x = justify == "middle" ? -lineWidth / 2 : justify == "end" ? -lineWidth : 0, y = -(float)l;
        for (size_t i = 0; i < lines[l].size(); i++)
        {
            std::map<wchar_t, Glyph>::const_iterator g = font.find(lines[l][i]);
            if (g == font.end())
                continue;
            WORD base = (WORD)(v.size() / 8);
            for (size_t k = 0; k + 1 < g->second.xy.size(); k += 2)
            {
                float vert[8] = { x + g->second.xy[k], y + g->second.xy[k + 1], 0, 0, 0, 1, 0, 0 };
                v.insert(v.end(), vert, vert + 8);
            }
            for (size_t k = 0; k < g->second.idx.size(); k++)
                idx.push_back((WORD)(base + g->second.idx[k]));
            x += g->second.advance;
        }
    }
    if (!v.empty() && !idx.empty())
        MakeBuffer(dev, &v[0], (DWORD)v.size() / 8, &idx[0], (DWORD)idx.size(), *b);
    return b;
}

// --- the camera -----------------------------------------------------------------------------
// The view (column-major, column vectors, right-handed: the scripts' own
// convention, as the preview draws it): the inverse of its placement.
void ViewMatrix(const float* at, const float* q, float* v)
{
    D3DXMATRIX rot;
    D3DXQUATERNION quat(q[0], q[1], q[2], q[3]);
    D3DXMatrixRotationQuaternion(&rot, &quat);      // (in memory: the column-vector matrix, column-major)
    const float* r = (const float*)&rot;
    // world = T * R; view = R^T * -T
    float out[16] = { r[0], r[4], r[8], 0,  r[1], r[5], r[9], 0,  r[2], r[6], r[10], 0,  0, 0, 0, 1 };
    out[12] = -(out[0] * at[0] + out[4] * at[1] + out[8] * at[2]);
    out[13] = -(out[1] * at[0] + out[5] * at[1] + out[9] * at[2]);
    out[14] = -(out[2] * at[0] + out[6] * at[1] + out[10] * at[2]);
    memcpy(v, out, sizeof(out));
}

// Right-handed perspective, depth 0 to 1 (Direct3D's).
void Perspective(float fovy, float aspect, float zn, float zf, float* p)
{
    float f = 1.0f / tanf(fovy / 2);
    float m[16] = { f / aspect, 0, 0, 0,  0, f, 0, 0,  0, 0, zf / (zn - zf), -1,  0, 0, zn * zf / (zn - zf), 0 };
    memcpy(p, m, sizeof(m));
}

// The dashboard's projection (2D0F0): the bound Viewpoint's fieldOfView as
// the vertical angle (pi/2 without one); near half the NavigationInfo's
// avatarSize (0.125 with VRML's 0.25: default.xap gives none), else 0.1; far
// its visibilityLimit, else 1000. (Its aspect is 1.5, 1.875 widescreen: for
// 720 x 480; this draws at the screen's own.) Near 1 cut the Music menu's
// panel, 1.4 in front of its camera.
void Projection(float fov, float aspect, float* proj)
{
    Perspective(fov, aspect, 0.125f, 1000.0f, proj);
}

// --- shaders ---------------------------------------------------------------------------
// (A D3DXMATRIX, row-major for row vectors, is in memory the column-major
// array of the same matrix for column vectors: it goes to M as it is.)
const char kShaders[] =
    "float4x4 M : register(c0);\n"
    "float4x4 V : register(c4);\n"
    "float4x4 P : register(c8);\n"
    "struct VOut { float4 pos : POSITION; float3 vn : TEXCOORD0; float3 vp : TEXCOORD1; float2 uv : TEXCOORD2; };\n"
    "VOut vs(float3 p : POSITION, float3 n : NORMAL, float2 uv : TEXCOORD0)\n"
    "{\n"
    "    VOut o;\n"
    "    float4 w = mul(M, float4(p, 1));\n"
    "    float4 e = mul(V, w);\n"
    "    o.vp = e.xyz;\n"
    "    o.vn = normalize(mul(V, float4(mul((float3x3)M, n), 0)).xyz);\n"
    "    o.uv = uv;\n"
    "    o.pos = mul(P, e);\n"
    "    return o;\n"
    "}\n"
    "float4 c1 : register(c0);\n"
    "float4 c2 : register(c1);\n"
    "float4 mode : register(c2);\n"         // x: the mode, y: the global fade, z: the brightness
    "sampler tex : register(s0);\n"
    "float4 ps(VOut i) : COLOR\n"
    "{\n"
    "    float d = abs(dot(normalize(i.vn), normalize(-i.vp)));\n"
    "    float4 diffuse = lerp(c1, c2, d);\n"
    "    float4 o;\n"
    "    if (mode.x < 1.5) o = diffuse;\n"
    "    else if (mode.x < 2.5) o = c1;\n"
    "    else if (mode.x < 3.5) o = tex2D(tex, i.uv) * c1;\n"
    "    else if (mode.x < 4.5) o = tex2D(tex, i.uv) * diffuse;\n"
    // 5: a backing's own texture (xboxdash.xbe 56110): alpha clamp((1 - r) * a, 0, b)
    "    else if (mode.x < 5.5) { o = c1; o.a *= clamp((1 - length(i.uv * 2 - 1)) * c2.x, 0, c2.y); }\n"
    // 6: a title's icon in its pod (SlopDash's, the user's ask): the whole
    // icon shrunk to c2.w of the pod, in the middle of the orb's clear glass,
    // masked to a circle (whole to c2.z from the middle, clear by c2.x) so the
    // orb's green rim, drawn over it, is its edge
    "    else { float2 q = (i.uv - 0.5) / c2.w + 0.5; o = tex2D(tex, q) * c1;\n"
    "           o.a *= saturate((c2.x - length(i.uv * 2 - 1)) / (c2.x - c2.z)) * all(saturate(q) == q); }\n"
    "    o.a *= mode.y;\n"
    // theScreen's brightness (the screen saver's 0.1)
    "    o.rgb *= mode.z;\n"
    "    return o;\n"
    "}\n";

bool MakeShaders(IDirect3DDevice9* dev, IDirect3DVertexShader9** vs, IDirect3DPixelShader9** ps)
{
    ID3DXBuffer* code = NULL;
    ID3DXBuffer* errors = NULL;
    const char* entry[2] = { "vs", "ps" };
    const char* profile[2] = { "vs_3_0", "ps_3_0" };
    for (int i = 0; i < 2; i++)
    {
        HRESULT hr = D3DXCompileShader(kShaders, sizeof(kShaders) - 1, NULL, NULL, entry[i], profile[i], 0, &code,
                                       &errors, NULL);
        if (FAILED(hr))
        {
            Log("xbox: shader %s: %08X %s", entry[i], (unsigned)hr,
                errors ? (const char*)errors->GetBufferPointer() : "");
            return false;
        }
        if (i == 0)
            hr = dev->CreateVertexShader((const DWORD*)code->GetBufferPointer(), vs);
        else
            hr = dev->CreatePixelShader((const DWORD*)code->GetBufferPointer(), ps);
        code->Release();
        if (FAILED(hr))
            return false;
    }
    return true;
}

// --- the scene, walked as the dashboard draws it ------------------------------------------------
struct Item
{
    const Buffer* b;
    DWORD start, count;         // count 0: the whole buffer
    D3DXMATRIX m;
    const Material* mat;
    float alpha;
    IDirect3DTexture9* texture;
    double flashed;             // its material's EggGlow flash
    bool text;                  // words (drawn a hair nearer: on the panel they're printed on)
};

// A frame's pass: the levels with the camera, or a Layer with its own viewpoint.
struct Pass
{
    float view[16], proj[16];
    std::vector<Item> items;
    bool clearDepth;            // (a Layer's: drawn over what's there)
};

const Material kMagenta ={ 2, 0, 0, 0, { 1, 0, 1, 1 }, { 0, 0, 0, 0 }, 0, 0 };

class Painter
{
public:
    Painter(IDirect3DDevice9* dev, Files& files, dash::World& world, const Buffer& sphere)
        : now_(0), iconShown_(0), override_(NULL), dev_(dev), files_(files), world_(world), sphere_(sphere)
    {
        box_.vb = NULL;
        box_.ib = NULL;
        box_.vertices = box_.indices = 0;
    }
    ~Painter()
    {
        Free(box_);
        // (the grid's names' buffers)
        for (std::map<std::wstring, xs::Ref>::iterator i = names_.begin(); i != names_.end(); ++i)
        {
            dash::Node* t = (dash::Node*)i->second.get();
            if (t->cache)
            {
                Free(*(Buffer*)t->cache);
                delete (Buffer*)t->cache;
                t->cache = NULL;
            }
        }
    }

    std::vector<Item> items;                // this frame's, in the order they're drawn
    std::vector<dash::Node*> layers;        // drawn after, each with its viewpoint
    std::vector<std::wstring> missing;      // (told once)

    void Walk(dash::Node* n, const D3DXMATRIX& parent, float alpha, double now)
    {
        now_ = now;
        if (!n || !n->Visible())
            return;
        const std::wstring& t = n->type;
        D3DXMATRIX m = parent;
        if (t == L"Transform")
        {
            // 4DBB0: scaling, rotation (not when w is exactly 0), translation.
            dash::Transform* tr = (dash::Transform*)n;
            D3DXMATRIX local, step;
            D3DXMatrixIdentity(&local);
            float v[4];
            tr->Scale(now, v);
            if (v[0] != 1 || v[1] != 1 || v[2] != 1)
            {
                D3DXMatrixScaling(&step, v[0], v[1], v[2]);
                local *= step;
            }
            tr->Rotation(now, v);
            if (v[3] != 0)
            {
                D3DXQUATERNION q(v[0], v[1], v[2], v[3]);
                D3DXMatrixRotationQuaternion(&step, &q);
                local *= step;
            }
            tr->Translation(now, v);
            if (v[0] != 0 || v[1] != 0 || v[2] != 0)
            {
                D3DXMatrixTranslation(&step, v[0], v[1], v[2]);
                local *= step;
            }
            m = local * parent;
            alpha *= tr->Alpha(now);
        }
        else if (t == L"Waver" || t == L"Spinner")
        {
            D3DXMATRIX step;
            D3DXVECTOR3 axis(n->Num(L"axis", 0, 0), n->Num(L"axis", 1, 1), n->Num(L"axis", 0, 2));
            D3DXMatrixRotationAxis(&step, &axis, -((dash::Spinner*)n)->Angle(now));
            m = step * parent;
        }
        else if (t == L"Level")
        {
            dash::Level* l = (dash::Level*)n;
            if (l != world_.current && l != world_.previous)
                return;
            alpha *= world_.LevelFade(l);
            if (alpha <= 0)
                return;
            // Its shell first: the backdrop sphere, then the cell wall (the
            // other way the wall's clear texels' depth kept the sphere's haze
            // out: compared with an xemu recording, 2026-10-17).
            size_t first = items.size();
            Walk(n->Child(L"shell"), m, alpha, now);
            std::stable_sort(items.begin() + first, items.end(), ByRank);
        }
        else if (t == L"Layer")
        {
            if (std::find(layers.begin(), layers.end(), n) == layers.end())
                layers.push_back(n);
            return;
        }
        else if (t == L"Shape")
        {
            Shape(n, m, alpha);
            return;
        }
        else if (t == L"Switch")
        {
            const std::vector<xs::Ref>* c = n->Children(L"choice");
            int which = (int)n->Num(L"whichChoice", -1);
            if (c && which >= 0 && which < (int)c->size())
                Walk((dash::Node*)(*c)[which].get(), m, alpha, now);
            return;
        }
        else if (t == L"SavedGameGrid")
        {
            Grid(n, m, alpha);
            return;
        }
        else if (t != L"Group" && t != L"Scene" && t != L"Inline" && t != L"HUD" && t != L"Billboard" &&
                 t != L"Layout" && t != L"PeriodicAudioGroup")
            return;                         // (no picture: a Viewpoint, a Joystick, a sound...)
        const std::vector<xs::Ref>* kids = n->Children();
        if (!kids)
            return;
        for (size_t i = 0; i < kids->size(); i++)
            Walk((dash::Node*)(*kids)[i].get(), m, alpha, now);
    }

    static bool ByRank(const Item& a, const Item& b)
    {
        return a.mat->rank < b.mat->rank;
    }

private:
    // A SavedGameGrid (xboxdash.xbe 48910, its icons 48690): from the top
    // (its scroll) down, each title its pod (the title's image on its panel,
    // the ring round it when it's chosen and still), its header (the chosen
    // one's lit) with the name over it, then up to three rows of its items,
    // each an icon with its own image (the chosen one ringed), the arrows when
    // there are more rows above or below. Titles other than the chosen one at
    // half their alpha (the one before fading there). The pieces are the
    // scene's (pod, header, firstRow...), each drawn at R * S * T(x, y, z) in
    // the grid's place: R 90 degrees about x, S 0.05942.
    void Grid(dash::Node* n, const D3DXMATRIX& parent, float alpha)
    {
        dash::SavedGrid* g = (dash::SavedGrid*)n;
        dash::Node* header = n->Child(L"header");
        if (!header || !n->Child(L"firstRow") || !n->Child(L"secondRow") || !n->Child(L"otherRow") || g->Unit() == -1)
            return;                     // (488A0)
        D3DXMATRIX base, s;
        D3DXVECTOR3 axis(-1, 0, 0);
        D3DXMatrixRotationAxis(&base, &axis, -1.571f);
        D3DXMatrixScaling(&s, 0.05942f, 0.05942f, 0.05942f);
        base = base * s;
        int unit = g->Unit(), cur = g->I(L"curTitle"), item = g->I(L"curGridItem"), per = g->PerRow();
        bool still = g->Num(L"scroll") == g->target, detach = n->Bool(L"detachIcon");
        float y = g->Num(L"scroll");
        float moving = (float)((now_ - g->started) * 4);
        if (moving > 1)
            moving = 1;
        D3DXMATRIX up = base;
        for (int t = g->First(), count = g->Titles(); t < count; t++)
        {
            if (y <= -1.25f)
                break;
            int items = g->Items(t), rows = g->Rows(t), rs = g->RowScroll(t);
            float f = 0;
            if (t == cur)
                f = g->started == 0 ? 1 : moving;
            else if (t == g->before)
                f = g->started == 0 ? 0 : 1 - moving;
            float a = alpha * (f * 0.5f + 0.5f);
            if (y - 0.25f < 0.5f)
            {
                D3DXMATRIX at = At(base, -0.3292f, y, -0.0271f);
                Piece(n->Child(L"pod"), at, parent, a, NULL);
                Piece(n->Child(L"podSavePanel"), at, parent, a, TitleTexture(unit, t, -1));
                if (t == cur && still && !detach && n->Child(L"podHilite") && item == -1)
                    Piece(n->Child(L"podRing"), at, parent, a, NULL);
                if (t >= 0)
                    Piece(t == cur ? n->Child(L"hiliteHeader") : header, at, parent, a, NULL);
                else
                    Piece(n->Child(t == cur ? L"MUhiliteHeader" : L"MUheader"), at, parent, a, NULL);
                if (n->Bool(L"renderIcons") && t >= 0)
                {
                    // its name (in the default font), green; the chosen one's dark on
                    // its lit header, grey while one of its items is chosen
                    int colour = t != cur ? 0 : item >= 0 ? 1 : 2;
                    D3DXMATRIX ts, tt;
                    D3DXMatrixScaling(&ts, 0.06442f, 0.06442f, 0.06442f);
                    D3DXMatrixTranslation(&tt, -0.38862f, y + 0.05942f, 0.008552f);
                    Name(world_.host->GridName(unit, t, -1), ts * tt * parent, a, colour);
                }
                up = At(base, -0.17f, y - 0.07f, 0);
            }
            y -= 0.0092f;
            if (y - 0.25f < 0.5f)
            {
                Piece(n->Child(t >= 0 ? L"firstRow" : L"firstMURow"), At(base, -0.3292f, y, 0.01144f), parent, a, NULL);
                if (rs > 0)
                    Piece(n->Child(L"moreUp"), up, parent, a, NULL);
                Icons(g, base, parent, y, t, rs * per, a);
            }
            y -= 0.2455f;
            if (items > per)
            {
                if (y - 0.25f < 0.5f)
                {
                    Piece(n->Child(L"secondRow"), At(base, -0.3301f, y, 0.01144f), parent, a, NULL);
                    Icons(g, base, parent, y, t, (rs + 1) * per, a);
                }
                y -= 0.24499f;
                if (items > 2 * per && rows - rs > 2 && y > -1.25f)
                {
                    if (y - 0.25f < 0.5f)
                    {
                        Piece(n->Child(L"otherRow"), At(base, -0.3412f, y, 0.01144f), parent, a, NULL);
                        if (rs + 2 < rows - 1)
                            Piece(n->Child(L"moreDown"), At(base, -0.17f, y - 0.015f, 0), parent, a, NULL);
                        Icons(g, base, parent, y, t, (rs + 2) * per, a);
                    }
                    y -= 0.24499f;
                }
            }
            y -= 0.09f;
        }
    }

    // A row of a title's items (48690): from "first", up to a row's worth,
    // smallIconSpacing apart.
    void Icons(dash::SavedGrid* g, const D3DXMATRIX& base, const D3DXMATRIX& parent, float y, int title, int first,
               float alpha)
    {
        if (!g->Child(L"smallIcon") || title < 0)
            return;
        int end = first + g->PerRow(), items = g->Items(title);
        if (end > items)
            end = items;
        bool ring = !g->Bool(L"detachIcon") && g->Child(L"smallIconHilite") && title == g->I(L"curTitle");
        float x = 0;
        for (int i = first; i < end; i++)
        {
            D3DXMATRIX at = At(base, x, y, 0);
            Piece(g->Child(L"SavedIconPanel"), at, parent, alpha, TitleTexture(g->Unit(), title, i));
            if (ring && i == g->I(L"curGridItem"))
                Piece(g->Child(L"iconRing"), at, parent, alpha, NULL);
            x += g->Num(L"smallIconSpacing");
        }
    }

    static D3DXMATRIX At(const D3DXMATRIX& base, float x, float y, float z)
    {
        D3DXMATRIX t;
        D3DXMatrixTranslation(&t, x, y, z);
        return base * t;
    }

    // A piece drawn there, its image (a title's, an item's) given to its
    // TitleIcon / SavedGameIcon material (the xbe's texture override, 17C8CC).
    void Piece(dash::Node* piece, const D3DXMATRIX& at, const D3DXMATRIX& parent, float alpha, IDirect3DTexture9* image)
    {
        if (!piece)
            return;
        override_ = image;
        Walk(piece, at * parent, alpha, now_);
        override_ = NULL;
    }

    // A title's (item -1) or an item's image: the game's icon, else the xbe's
    // own when a title has none (xboxlogo128.xbx).
    IDirect3DTexture9* TitleTexture(int unit, int title, int item)
    {
        IDirect3DTexture9* t = files_.GridTexture(unit, title, item);
        return t ? t : files_.FindTexture(L"default", L"xboxlogo128.xbx");
    }

    // A title's name (the text node 55F60 makes: the default font, not
    // translated), in one of the three colours (143010's): 0xFF8CC919,
    // 0xFFAAAAAA, 0xFF062100.
    void Name(const std::wstring& name, const D3DXMATRIX& m, float alpha, int colour)
    {
        if (name.empty())
            return;
        std::map<std::wstring, xs::Ref>::iterator i = names_.find(name);
        if (i == names_.end())
        {
            dash::Node* t = new dash::Node;
            t->type = L"Text";
            t->world = &world_;
            t->SetStr(L"text", name);
            t->SetNum(L"width", -11.2f);     // (55F60's)
            i = names_.insert(std::make_pair(name, xs::Ref(t))).first;
        }
        dash::Node* t = (dash::Node*)i->second.get();
        Buffer* b = TextMesh(dev_, files_, world_, *t);
        if (!b->vb)
            return;
        static const DWORD kColours[3] = { 0xFF8CC919, 0xFFAAAAAA, 0xFF062100 };
        Material& mat = nameLook_[colour];
        mat = *Look(L"NavType", kText);
        for (int k = 0; k < 3; k++)
            mat.c1[k] = mat.c2[k] = ((kColours[colour] >> (16 - 8 * k)) & 0xFF) / 255.0f;
        mat.c1[3] = mat.c2[3] = 1;
        Item it;
        it.b = b;
        it.start = it.count = 0;
        it.m = m;
        it.mat = &mat;
        it.alpha = alpha;
        it.texture = NULL;
        it.flashed = -100;
        it.text = true;
        items.push_back(it);
    }

    const Material* Look(const std::wstring& name, int context)
    {
        std::map<std::wstring, std::vector<Material> >::const_iterator i = files_.materials.find(name);
        if (i == files_.materials.end())
        {
            if (std::find(missing.begin(), missing.end(), name) == missing.end())
            {
                missing.push_back(name);
                Log("xbox: material %s: not in the xbe's table (drawn magenta)", Narrow(name).c_str());
            }
            return &kMagenta;
        }
        return &i->second[context];
    }

    void Shape(dash::Node* n, const D3DXMATRIX& m, float alpha)
    {
        if (alpha <= 0)
            return;
        dash::Node* geo = n->Child(L"geometry");
        dash::Node* app = n->Child(L"appearance");
        if (!geo || !geo->Visible())
            return;
        // (an appearance may be the material itself: settings3.xap's TheShell
        // has "appearance MaxMaterial { name "InnerWall_02" }")
        bool bare = app && (app->type == L"MaxMaterial" || app->type == L"Material");
        dash::Node* mat = bare ? app : app ? app->Child(L"material") : NULL;
        dash::Node* tex = app && !bare ? app->Child(L"texture") : NULL;
        Item it;
        it.m = m;
        it.alpha = alpha;
        it.start = 0;
        it.count = 0;
        it.texture = NULL;
        it.flashed = mat && mat->type == L"MaxMaterial" ? ((dash::Material*)mat)->flashed : -100;
        it.text = geo->type == L"Text";
        IDirect3DTexture9* image = NULL;
        int context;
        const std::wstring& gt = geo->type;
        if (gt == L"Mesh")
        {
            Archive* in = NULL;
            const Mesh* mesh = files_.FindMesh(geo->archive, geo->Str(L"url"), &in);
            if (!mesh)
            {
                if (std::find(missing.begin(), missing.end(), geo->Str(L"url")) == missing.end())
                {
                    missing.push_back(geo->Str(L"url"));
                    Log("xbox: mesh %s (%s): not found", Narrow(geo->Str(L"url")).c_str(), Narrow(geo->archive).c_str());
                }
                return;
            }
            it.b = &in->buffers[mesh->buffer];
            it.start = mesh->start;
            it.count = mesh->count;
            const std::wstring& url = tex ? tex->Str(L"url") : std::wstring();
            if (url.compare(0, 14, L"slopdash:slot:") == 0)
            {
                // (a Carousel slot's game, in its pod's X's place)
                std::map<int, int>::const_iterator g = files_.slotGames.find(_wtoi(url.c_str() + 14));
                if (g == files_.slotGames.end() || g->second < 0)
                    return;
                it.texture = image = files_.IconTexture(g->second);
                if (!image)
                    it.texture = image = files_.FindTexture(tex->archive, L"xbox4.tga");
            }
            else if (!url.empty())
                it.texture = files_.FindTexture(tex->archive, url);
            // (a grid's title or item image, on its icon's material)
            if (override_ && mat && (mat->Str(L"name") == L"TitleIcon" || mat->Str(L"name") == L"SavedGameIcon"))
                it.texture = image = override_;
            context = it.texture ? kTextured : kPlain;
        }
        else if (gt == L"Box")
        {
            if (!box_.vb && !MakeBox(dev_, box_))
                return;
            D3DXMATRIX s;
            D3DXMatrixScaling(&s, geo->Num(L"size", 2, 0), geo->Num(L"size", 2, 1), geo->Num(L"size", 2, 2));
            it.m = s * m;
            it.b = &box_;
            // (SlopDash's "slopdash:shown": the game the List or Carousel has chosen)
            if (tex && tex->Str(L"url") == L"slopdash:shown")
            {
                it.texture = image = files_.IconTexture(files_.shownGame);
                if (!image && files_.shownGame >= 0)
                    it.texture = image = files_.FindTexture(L"default", L"xboxlogo128.xbx");
            }
            else if (tex && !tex->Str(L"url").empty())
                it.texture = files_.FindTexture(tex->archive, tex->Str(L"url"));
            context = it.texture ? kTextured : kPlain;
            if (tex && tex->Str(L"url") == L"slopdash:shown" && !image)
                return;
        }
        else if (gt == L"Sphere")
        {
            float r = geo->Num(L"radius", 1);
            D3DXMATRIX s;
            D3DXMatrixScaling(&s, r, r, r);
            it.m = s * m;
            it.b = &sphere_;
            context = kSphere;
        }
        else if (gt == L"Text")
        {
            it.b = TextMesh(dev_, files_, world_, *geo);
            if (!it.b->vb)
                return;
            context = kText;
        }
        else
            return;
        it.mat = Look(mat ? mat->Str(L"name") : L"", context);
        // TitleIcon, SavedGameIcon: the image class (28BD8, as SelectedIcon),
        // the image as it is (its table row's bytes are its sizes and flags,
        // not a colour)
        // (a title's on its round pod masked to the circle in it: its square's
        // corners stood out past the pod's ring)
        if (image)
            it.mat = mat && mat->Str(L"name") == L"TitleIcon" && gt != L"Box" ? &kPodImage : &kImage;
        // SelectedIcon (render 572D0): the title image setSelImage chose, fading
        // in over 0.25 s (its alpha (now - shown) * 4, to 1).
        if (mat && mat->Str(L"name") == L"SelectedIcon" && context == kTextured)
        {
            if (files_.iconChanged)
            {
                files_.iconChanged = false;
                iconShown_ = now_;
            }
            IDirect3DTexture9* icon = files_.IconTexture(files_.selectedIcon);
            if (icon)
            {
                it.texture = icon;
                it.mat = &kIcon;
                double fade = (now_ - iconShown_) * 4;
                it.alpha *= (float)(fade < 1 ? fade : 1);
            }
        }
        items.push_back(it);
    }

    static const Material kIcon, kImage, kPodImage;
    double now_, iconShown_;
    IDirect3DTexture9* override_;               // (Piece's image)
    Buffer box_;                                // VRML's Box (MakeBox), made when one's drawn
    std::map<std::wstring, xs::Ref> names_;     // the grid's titles' names, as text nodes
    Material nameLook_[3];

    IDirect3DDevice9* dev_;
    Files& files_;
    dash::World& world_;
    const Buffer& sphere_;
    Painter& operator=(const Painter&);
};

// A title's icon: its texture, masked to a circle (mode 6), see-through, both sides.
const Material Painter::kIcon = { 6, 1, 0, 0, { 1, 1, 1, 1 }, { 0.62f, 0, 0.42f, 0.68f }, 0, 1 };
// A grid's title or item image (TitleIcon, SavedGameIcon): its texture as it is, see-through.
const Material Painter::kImage = { 3, 1, 0, 0, { 1, 1, 1, 1 }, { 0, 0, 0, 0 }, 0, 1 };
// A title's image on its pod: the whole of it, masked to the circle in its square (mode 6).
const Material Painter::kPodImage = { 6, 1, 0, 0, { 1, 1, 1, 1 }, { 1.0f, 0, 0.94f, 1.0f }, 0, 1 };

// The pad, as the dashboard's Joystick reads it: each press once, by its
// events' names. SlopDash's: a direction held repeats (after 0.5 s, every
// 0.12 s, every 0.06 s once held 2 s: its own timing, the xbe's for the pad
// not read), and the triggers press as the original's did (OnLeftDown,
// OnRightDown: the xbe's names, 25B90 and 25B78).
const DWORD kTriggerLeft = 0x10000, kTriggerRight = 0x20000;  // (above XInput's 16 buttons)
const DWORD kDirections = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT |
                         XINPUT_GAMEPAD_DPAD_RIGHT;

struct Pad
{
    DWORD was;
    bool quit;
    DWORD held;                 // the direction (and trigger) held
    DWORD heldSince, nextRepeat;
};

void ReadPad(Pad& p, dash::World& w)
{
    XINPUT_STATE in;
    DWORD now = 0;
    BYTE lt = 0, rt = 0;
    if (XInputGetState(0, &in) == ERROR_SUCCESS)
    {
        now = in.Gamepad.wButtons;
        if (in.Gamepad.sThumbLY > 16000) now |= XINPUT_GAMEPAD_DPAD_UP;
        if (in.Gamepad.sThumbLY < -16000) now |= XINPUT_GAMEPAD_DPAD_DOWN;
        if (in.Gamepad.sThumbLX < -16000) now |= XINPUT_GAMEPAD_DPAD_LEFT;
        if (in.Gamepad.sThumbLX > 16000) now |= XINPUT_GAMEPAD_DPAD_RIGHT;
        lt = in.Gamepad.bLeftTrigger;
        rt = in.Gamepad.bRightTrigger;
    }
    if (lt > 128) now |= kTriggerLeft;
    if (rt > 128) now |= kTriggerRight;
    DWORD pressed = now & ~p.was, released = p.was & ~now;
    p.was = now;
    // a direction or trigger held: pressed again now and then
    DWORD t = GetTickCount();
    DWORD repeatable = now & (kDirections | kTriggerLeft | kTriggerRight);
    if (repeatable != p.held)
    {
        p.held = repeatable;
        p.heldSince = t;
        p.nextRepeat = t + 500;
    }
    else if (p.held && (int)(t - p.nextRepeat) >= 0)
    {
        pressed |= p.held;
        p.nextRepeat = t + (t - p.heldSince >= 2000 ? 60 : 120);
    }
    p.quit = (now & (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START)) == (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START);
    if (p.quit)
        return;
    // The original pad's: A B X Y, black and white (the shoulders here), the
    // stick and pad (OnMove...), Back as B (the original dashboard's).
    struct { DWORD bit; const wchar_t* down; const wchar_t* up; } const kButtons[] = {
        { XINPUT_GAMEPAD_DPAD_UP, L"OnMoveUp", NULL },
        { XINPUT_GAMEPAD_DPAD_DOWN, L"OnMoveDown", NULL },
        { XINPUT_GAMEPAD_DPAD_LEFT, L"OnMoveLeft", NULL },
        { XINPUT_GAMEPAD_DPAD_RIGHT, L"OnMoveRight", NULL },
        { XINPUT_GAMEPAD_A, L"OnADown", L"OnAUp" },
        { XINPUT_GAMEPAD_B, L"OnBDown", L"OnBUp" },
        { XINPUT_GAMEPAD_BACK, L"OnBDown", L"OnBUp" },
        { XINPUT_GAMEPAD_X, L"OnXDown", L"OnXUp" },
        { XINPUT_GAMEPAD_Y, L"OnYDown", L"OnYUp" },
        { XINPUT_GAMEPAD_LEFT_SHOULDER, L"OnWhiteDown", L"OnWhiteUp" },
        { XINPUT_GAMEPAD_RIGHT_SHOULDER, L"OnBlackDown", L"OnBlackUp" },
        { kTriggerLeft, L"OnLeftDown", NULL },
        { kTriggerRight, L"OnRightDown", NULL },
        { XINPUT_GAMEPAD_LEFT_THUMB, L"OnLeftThumbDown", NULL },
        { XINPUT_GAMEPAD_RIGHT_THUMB, L"OnRightThumbDown", NULL },
    };
    for (size_t i = 0; i < ARRAYSIZE(kButtons); i++)
    {
        if (pressed & kButtons[i].bit)
            w.Press(kButtons[i].down);
        if ((released & kButtons[i].bit) && kButtons[i].up)
            w.Press(kButtons[i].up);
    }
}

// The theme's run; "after" says what then: another theme ("blades1888").
int Run(const std::string& folder, std::string& after);
struct Screen;
int RunLook(IDirect3DDevice9* dev, Screen& screen, const std::string& folder, std::string& after, bool& reload);

struct RunArgs
{
    std::string folder, after;
    int result;
};

DWORD WINAPI RunThread(LPVOID p)
{
    RunArgs* a = (RunArgs*)p;
    a->result = Run(a->folder, a->after);
    return 0;
}

}  // namespace

// The scripts' interpreter recurses (a call, an expression, a statement each
// a frame): on a thread of its own with a stack to match. On the title's own
// stack UIX Lite's scripts (deeper than 5960's) ended SlopDash without a word.
// (Another theme is the main thread's relaunch, after this one has let its
// device go. Under XBDM's magicboot, the tools' way of starting a test, the
// relaunch never comes back; from a normal start it does.)
int RunXboxDash(const std::string& folder)
{
    RunArgs a;
    a.folder = folder;
    a.result = 1;
    HANDLE h = CreateThread(NULL, 2 * 1024 * 1024, RunThread, &a, 0, NULL);
    if (!h)
        a.result = Run(folder, a.after);
    else
    {
        WaitForSingleObject(h, INFINITE);
        CloseHandle(h);
    }
    if (a.after.compare(0, 5, "game:") == 0)
    {
        size_t g = (size_t)atoi(a.after.c_str() + 5);
        if (g < AllGames().size())
            LaunchGame(AllGames()[g]);      // (returns only if it failed)
        Log("xbox: the game didn't start: back to Blades");
        SwitchTheme("blades1888");
    }
    else if (!a.after.empty())
        SwitchTheme(a.after);
    return a.result;
}

namespace {

// The screen, drawn with 4x multisampling (edges smooth): a 720p frame's
// samples don't fit in the 10 MB of EDRAM, so it's drawn in strips
// (predicated tiling, as the XDK's PredicatedTiling sample does), each
// resolved into one of two front buffers (one shown while the other's drawn)
// and swapped to.
struct Screen
{
    IDirect3DSurface9* target;
    IDirect3DSurface9* depth;
    IDirect3DTexture9* front[2];
    D3DRECT tiles[4];
    DWORD count, width, height, frame;
    Screen() : target(NULL), depth(NULL), count(0), width(0), height(0), frame(0) { front[0] = front[1] = NULL; }
    ~Screen()
    {
        if (target) target->Release();
        if (depth) depth->Release();
        for (int i = 0; i < 2; i++)
            if (front[i]) front[i]->Release();
    }
    bool Make(IDirect3DDevice9* dev, DWORD w, DWORD h)
    {
        width = w;
        height = h;
        // Strips of whole 4x EDRAM tiles: 1280 x 720 in three of 256 (the
        // sample's), 640 x 480 in one.
        DWORD strip = h <= 480 ? h : 256;
        strip = XGNextMultiple(strip, GPU_EDRAM_TILE_HEIGHT_4X);
        for (count = 0; count * strip < h && count < 4; count++)
        {
            tiles[count].x1 = 0;
            tiles[count].y1 = (LONG)(count * strip);
            tiles[count].x2 = (LONG)w;
            tiles[count].y2 = (LONG)(count * strip + strip < h ? count * strip + strip : h);
        }
        D3DSURFACE_PARAMETERS sp;
        ZeroMemory(&sp, sizeof(sp));
        DWORD tw = XGNextMultiple(w, GPU_EDRAM_TILE_WIDTH_4X);
        if (FAILED(dev->CreateRenderTarget(tw, strip, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_4_SAMPLES, 0, FALSE, &target, &sp)))
            return false;
        sp.Base = target->Size / GPU_EDRAM_TILE_SIZE;
        sp.HierarchicalZBase = 0;
        if (FAILED(dev->CreateDepthStencilSurface(tw, strip, D3DFMT_D24S8, D3DMULTISAMPLE_4_SAMPLES, 0, FALSE, &depth,
                                                  &sp)))
            return false;
        for (int i = 0; i < 2; i++)
            if (FAILED(dev->CreateTexture(w, h, 1, 0, D3DFMT_LE_X8R8G8B8, D3DPOOL_DEFAULT, &front[i], NULL)))
                return false;
        Log("xbox: 4x MSAA %ux%u in %u strip%s", (unsigned)w, (unsigned)h, (unsigned)count, count == 1 ? "" : "s");
        return true;
    }
    // The frame's start: the strip target set and the bracket opened.
    void Begin(IDirect3DDevice9* dev)
    {
        dev->SetRenderTarget(0, target);
        dev->SetDepthStencilSurface(depth);
        D3DVIEWPORT9 vp = { 0, 0, width, height, 0.0f, 1.0f };
        dev->SetViewport(&vp);
        D3DVECTOR4 black = { 0, 0, 0, 0 };
        dev->BeginTiling(0, count, tiles, &black, 1.0f, 0);
    }
    // Its end: each strip drawn and resolved into the hidden front buffer, shown at the next vblank.
    void End(IDirect3DDevice9* dev)
    {
        D3DVECTOR4 black = { 0, 0, 0, 0 };
        IDirect3DTexture9* to = front[frame++ & 1];
        dev->EndTiling(D3DRESOLVE_RENDERTARGET0 | D3DRESOLVE_ALLFRAGMENTS | D3DRESOLVE_CLEARRENDERTARGET |
                           D3DRESOLVE_CLEARDEPTHSTENCIL,
                       NULL, to, &black, 1.0f, 0, NULL);
        dev->SynchronizeToPresentationInterval();
        dev->Swap(to, NULL);
    }

private:
    Screen(const Screen&);
    Screen& operator=(const Screen&);
};

int Run(const std::string& folder, std::string& after)
{
    XVIDEO_MODE mode;
    XGetVideoMode(&mode);
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp, sizeof(pp));
    pp.BackBufferWidth = mode.fIsWideScreen ? 1280 : 640;
    pp.BackBufferHeight = mode.fIsWideScreen ? 720 : 480;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.FrontBufferFormat = D3DFMT_LE_X8R8G8B8;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    pp.BackBufferCount = 0;
    pp.EnableAutoDepthStencil = FALSE;
    pp.DisableAutoBackBuffer = TRUE;        // (the Screen's own)
    pp.DisableAutoFrontBuffer = TRUE;
    pp.AutoDepthStencilFormat = D3DFMT_D24S8;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    (void)d3d;
    IDirect3DDevice9* dev = NULL;
    HRESULT hr = d3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_BUFFER_2_FRAMES,
                                   &pp, &dev);
    if (FAILED(hr))
    {
        Log("xbox: CreateDevice: %08X", (unsigned)hr);
        return 1;
    }
    int r = 1;
    {
        Screen screen;
        if (!screen.Make(dev, pp.BackBufferWidth, pp.BackBufferHeight))
            Log("xbox: the screen's targets couldn't be made");
        else
            for (;;)
            {
                bool reload = false;
                r = RunLook(dev, screen, folder, after, reload);
                if (!reload)
                    break;
                Log("xbox: the look changed: its world made again");
            }
        // (the GPU idle and the device let go before another title runs:
        // with it held, the relaunch never came)
        dev->BlockUntilIdle();
    }
    dev->Release();
    return r;
}

// The GPU idle (its frames all drawn) when a look's run ends.
struct Idle
{
    IDirect3DDevice9* dev;
    explicit Idle(IDirect3DDevice9* d) : dev(d) {}
    ~Idle() { dev->BlockUntilIdle(); }

private:
    Idle& operator=(const Idle&);
};

// What a look's run made on the GPU, let go when it ends.
struct Made
{
    Buffer sphere;
    IDirect3DVertexShader9* vs;
    IDirect3DPixelShader9* ps;
    IDirect3DVertexDeclaration9* decl;
    dash::World* world;
    Made() : vs(NULL), ps(NULL), decl(NULL), world(NULL) {}
    ~Made()
    {
        Free(sphere);
        if (vs) vs->Release();
        if (ps) ps->Release();
        if (decl) decl->Release();
        // the text nodes' own buffers (TextMesh)
        for (size_t i = 0; world && i < world->all.size(); i++)
            if (world->all[i]->type == L"Text" && world->all[i]->cache)
            {
                Buffer* b = (Buffer*)world->all[i]->cache;
                Free(*b);
                delete b;
                world->all[i]->cache = NULL;
            }
    }
};

// One look's run on the device: its files, its world, its frames. "reload":
// its look changed (Settings > Look), to run again with the new one.
int RunLook(IDirect3DDevice9* dev, Screen& screen, const std::string& folder, std::string& after, bool& reload)
{
    // Its look: the dashboard as it was (the theme's folder), or one made over
    // it (RetroDash.ini xbox.look=uix: UIX Lite, imported into its own
    // subfolder by tools/xboxpak.py --look; its config.ini in files\c\UIX Configs).
    std::string look = GetSetting("xbox.look"), from = folder;
    if (!look.empty() && GetFileAttributesA((folder + "\\" + look + "\\dash.xpk").c_str()) != kNoFile)
        from = folder + "\\" + look;
    else if (!look.empty())
    {
        Log("xbox: look %s: not imported (tools/xboxpak.py --look); the original", look.c_str());
        look.clear();
    }
    Log("xbox: from %s", from.c_str());
    Files files(dev, from);
    files.root = folder;
    files.look = look;
    // UIX Lite's Launcher lists SlopDash's library (scanned once, as Blades
    // does at its start).
    // The library (scanned once, as Blades does at its start): UIX Lite's
    // Launcher lists it, the original's Games screen too.
    static bool scanned = false;
    if (!scanned)
        ScanLibrary();
    scanned = true;
    files.MakeGames();
    if (look == "uix")
    {
        files.MakeTokens();
        files.MakeIcons();
    }
    dash::World world(&files);
    Made made;
    made.world = &world;
    Buffer& sphere = made.sphere;
    IDirect3DVertexShader9*& vs = made.vs;
    IDirect3DPixelShader9*& ps = made.ps;
    D3DVERTEXELEMENT9 elements[] = {
        { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
        { 0, 24, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };
    IDirect3DVertexDeclaration9*& decl = made.decl;
    DWORD started = GetTickCount();
    bool ready = files.LoadDash(world.strings) && MakeSphere(dev, sphere) && MakeShaders(dev, &vs, &ps) &&
                 SUCCEEDED(dev->CreateVertexDeclaration(elements, &decl));
    if (ready)
    {
        world.Update(0);
        ready = world.Start();
    }
    Log("xbox: %s (%u ms)", ready ? "the dashboard's scripts running" : "not ready: back to Blades with Back + Start",
        (unsigned)(GetTickCount() - started));

    float aspect = (float)screen.width / screen.height;
    Painter painter(dev, files, world, sphere);
    std::vector<Pass> passes;               // (kept: their items' room reused)
    Pad pad = { 0, false, 0, 0, 0 };
    started = GetTickCount();
    // A test without a pad: an "autotest" file in the theme's folder presses
    // for it, one step every 1.5 s (u d l r a b; anything else waits), once.
    std::vector<BYTE> steps;
    bool autotest = ReadAll(folder + "\\autotest", steps);
    // A "trace" file there: each GoTo, viewpoint and level's items logged.
    std::vector<BYTE> none;
    world.trace = ReadAll(folder + "\\trace", none);
    std::string plan(steps.begin(), steps.end());
    // (made last, so let go first: the GPU done with this look's buffers and
    // textures before they're released, it running up to two frames behind)
    Idle idle(dev);
    double nextStep = 2.0;
    size_t step = 0;
    if (autotest)
        Log("xbox: autotest: %s", plan.c_str());
    for (;;)
    {
        double now = (GetTickCount() - started) / 1000.0;
        ReadPad(pad, world);
        // Back + Start: to the Blades theme (as Settings > Themes does). The
        // relaunch is the title's main thread's (RunXboxDash), once this run
        // has let its device go.
        if (pad.quit)
        {
            Log("xbox: Back + Start: to Blades");
            after = "blades1888";
            return 0;
        }
        // A game from UIX Lite's Launcher: the main thread launches it.
        // Settings > Rescan Library's scan, done: its list taken, the scripts told
        int added = 0, removed = 0;
        if (files.rescanning && TakeBackgroundScan(added, removed))
        {
            files.TakeLibrary(dev);
            xs::Args args;
            args.push_back(xs::Value::Number(added));
            args.push_back(xs::Value::Number(removed));
            xs::Value out;
            world.CallNamed(world.root->own.get(), L"SlopDashRescanDone", args, out);
        }
        if (files.launchGame >= 0)
        {
            char b[24];
            _snprintf_s(b, sizeof(b), _TRUNCATE, "game:%d", files.launchGame);
            after = b;
            return 0;
        }
        // Settings > Themes and Look (SlopDash's items, settings3.slopdash.xap).
        if (!files.newTheme.empty())
        {
            Log("xbox: Settings: to %s", files.newTheme.c_str());
            after = files.newTheme;
            return 0;
        }
        if (files.lookChanged)
        {
            files.lookChanged = false;
            Log("xbox: Settings: the look %s", files.newLook.empty() ? "original" : files.newLook.c_str());
            if (SetSetting("xbox.look", files.newLook))
            {
                reload = true;
                return 0;
            }
        }
        if (ready && autotest && now >= nextStep && step < plan.size())
        {
            char c = plan[step++];
            const wchar_t* ev = c == 'u' ? L"OnMoveUp" : c == 'd' ? L"OnMoveDown" : c == 'l' ? L"OnMoveLeft" :
                                c == 'r' ? L"OnMoveRight" : c == 'a' ? L"OnADown" : c == 'b' ? L"OnBDown" : NULL;
            if (ev)
                world.Press(ev);
            nextStep = now + 1.5;
        }
        // Every pass walked first (the text meshes and icons made: buffers
        // locked): once the tiling bracket opens nothing may be made, locked
        // or let go, its commands being played once for each strip.
        size_t passCount = 0;
        if (ready)
        {
            world.Update(now);
            D3DXMATRIX identity;
            D3DXMatrixIdentity(&identity);
            painter.items.clear();
            painter.layers.clear();
            painter.Walk(world.root.get(), identity, 1, now);
            // (a look at what's drawn, 2 s after each level change: for finding what doesn't show)
            static dash::Level* told = NULL;
            static double since = 0;
            if (world.current != told)
            {
                told = world.current;
                since = now;
            }
            else if (world.trace && since > 0 && now - since > 2)
            {
                since = 0;
                Log("xbox: %ls: %u items, camera %.1f %.1f %.1f q %.3f %.3f %.3f %.3f",
                    told ? told->def.c_str() : L"-", (unsigned)painter.items.size(), world.camera.at[0],
                    world.camera.at[1], world.camera.at[2], world.camera.q[0], world.camera.q[1], world.camera.q[2],
                    world.camera.q[3]);
                for (size_t i = 0; i < painter.items.size(); i += 8)
                    Log("xbox:   %u at %.1f %.1f %.1f alpha %.2f mode %d", (unsigned)i, painter.items[i].m._41,
                        painter.items[i].m._42, painter.items[i].m._43, painter.items[i].alpha,
                        (int)painter.items[i].mat->mode);
            }
            // The levels with the camera, then each Layer over them with its own viewpoint.
            for (size_t pass = 0; pass <= painter.layers.size(); pass++)
            {
                if (passes.size() <= passCount)
                    passes.resize(passCount + 1);
                Pass& p = passes[passCount];
                p.clearDepth = pass > 0;
                if (pass == 0)
                {
                    ViewMatrix(world.camera.at, world.camera.q, p.view);
                    Projection(world.camera.fov, aspect, p.proj);
                }
                else
                {
                    dash::Layer* layer = (dash::Layer*)painter.layers[pass - 1];
                    float alpha = layer->Alpha(now);
                    painter.items.clear();
                    if (alpha <= 0)
                        continue;
                    const std::vector<xs::Ref>* kids = layer->Children();
                    for (size_t i = 0; kids && i < kids->size(); i++)
                        painter.Walk((dash::Node*)(*kids)[i].get(), identity, alpha, now);
                    dash::Node* vp = layer->Child(L"viewpoint");
                    float at[3] = { 0, 0, 10 }, q[4] = { 0, 0, 0, 1 }, fov = 0.785398f;
                    if (vp)
                    {
                        for (int k = 0; k < 3; k++) at[k] = vp->Num(L"position", k == 2 ? 10.0f : 0.0f, k);
                        D3DXQUATERNION quat;
                        D3DXVECTOR3 axis(vp->Num(L"orientation", 0, 0), vp->Num(L"orientation", 0, 1),
                                         vp->Num(L"orientation", 1, 2));
                        if (D3DXVec3Length(&axis) > 0)
                            D3DXVec3Normalize(&axis, &axis);
                        D3DXQuaternionRotationAxis(&quat, &axis, vp->Num(L"orientation", 0, 3));
                        q[0] = quat.x; q[1] = quat.y; q[2] = quat.z; q[3] = quat.w;
                        fov = vp->Num(L"fieldOfView", fov);
                    }
                    ViewMatrix(at, q, p.view);
                    Projection(fov, aspect, p.proj);
                }
                p.items.swap(painter.items);
                passCount++;
            }
        }
        screen.Begin(dev);
        if (passCount)
        {
            dev->SetVertexDeclaration(decl);
            dev->SetVertexShader(vs);
            dev->SetPixelShader(ps);
            dev->SetRenderState(D3DRS_ZENABLE, TRUE);
            dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            // (the mip chains, and anisotropy for the panels seen edge-on)
            dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
            dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            dev->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
            dev->SetSamplerState(0, D3DSAMP_MAXANISOTROPY, 4);
        }
        float brightness = ready && world.screen ? world.screen->Num(L"brightness", 1) : 1;
        for (size_t pi = 0; pi < passCount; pi++)
        {
            const Pass& p = passes[pi];
            if (p.clearDepth)
                dev->Clear(0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
            dev->SetVertexShaderConstantF(4, p.view, 4);
            dev->SetVertexShaderConstantF(8, p.proj, 4);
            for (size_t i = 0; i < p.items.size(); i++)
            {
                const Item& it = p.items[i];
                const Material& m = *it.mat;
                float c1[4], c2[4], md[4] = { (float)m.mode, it.alpha, brightness, 0 };
                memcpy(c1, m.c1, sizeof(c1));
                memcpy(c2, m.c2, sizeof(c2));
                // EggGlowPulse (render 00056F80): centre alpha (1 - |sin(t * 0.5 * pi)|) * 128 + 64, of 255.
                if (m.kind == 2)
                    c2[3] = (float)(((1 - fabs(sin(now * 0.5 * kPi))) * 128 + 64) / 255.0);
                // EggGlow (render 00057000): clear at rest; when chosen its alpha flashes from 1 to 0 over 1.25 s.
                if (m.kind == 1)
                {
                    double since = now - it.flashed;
                    c2[3] = since >= 0 && since < 1.25 ? (float)(1 - since / 1.25) : 0.0f;
                }
                // The hilites (render 00056C70: GameHilite...): alpha a * ((1 - |sin(t * pi / 2)|) * 0.25 + 0.75).
                if (m.kind == 3)
                    c1[3] *= (float)((1 - fabs(sin(now * 0.5 * kPi))) * 0.25 + 0.75);
                // The dashboard's own culling is D3DCULL_CCW (as the xbe sets it); the
                // spheres' too (their whole glass: the xemu recording, 2026-10-17).
                dev->SetRenderState(D3DRS_CULLMODE, m.cull ? D3DCULL_CCW : D3DCULL_NONE);
                // See-through materials write no depth, the opaque ones and the shell do.
                dev->SetRenderState(D3DRS_ZWRITEENABLE, m.translucent && m.rank == 0 ? FALSE : TRUE);
                // Words lie on (or a hair behind) the panels they're printed on: drawn a
                // little nearer, or a sloped panel hid part of them (Memory's "Xbox
                // Hard Disk" header showed "ISK").
                float bias = it.text ? -0.00002f : 0.0f, slope = it.text ? -1.0f : 0.0f;
                dev->SetRenderState(D3DRS_DEPTHBIAS, *(DWORD*)&bias);
                dev->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, *(DWORD*)&slope);
                dev->SetVertexShaderConstantF(0, (const float*)&it.m, 4);
                dev->SetPixelShaderConstantF(0, c1, 1);
                dev->SetPixelShaderConstantF(1, c2, 1);
                dev->SetPixelShaderConstantF(2, md, 1);
                dev->SetTexture(0, it.texture);
                dev->SetStreamSource(0, it.b->vb, 0, kStride);
                dev->SetIndices(it.b->ib);
                DWORD count = it.count ? it.count : it.b->indices;
                dev->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, it.b->vertices, it.start, count / 3);
            }
        }
        screen.End(dev);
    }
}

}  // namespace
