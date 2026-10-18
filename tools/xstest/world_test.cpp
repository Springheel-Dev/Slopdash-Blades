// PC test: runs the dashboard's scripts (src/theme/xbox/xs_dash.cpp) from the
// .xpk files tools/xboxpak.py makes, with pad presses, and prints what the
// world does: the levels, the focus, the camera.
//     world_test <xpk folder> [presses: u d l r a b, '.' a 1 s wait]
#include "theme/xbox/xs_dash.h"
#include <stdio.h>
#include <string.h>

std::string ReadFile(const std::string& path);
std::string ReadFile(const std::string& path)
{
    std::string out;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return out;
    char b[65536];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0) out.append(b, n);
    fclose(f);
    return out;
}

unsigned U32(const std::string& d, size_t& at)
{
    const unsigned char* p = (const unsigned char*)d.data() + at;
    at += 4;
    return (p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

std::string Name(const std::string& d, size_t& at)
{
    const unsigned char* p = (const unsigned char*)d.data() + at;
    unsigned n = (p[0] << 8) | p[1];
    std::string s = d.substr(at + 2, n);
    at = (at + 2 + n + 3) & ~3u;
    return s;
}

std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++) s += w[i] < 128 ? (char)w[i] : '?';
    return s;
}

struct PcHost : dash::Host
{
    std::string folder;
    std::map<std::string, std::map<std::string, std::string> > scripts;
    bool Load(const std::string& archive)
    {
        if (scripts.count(archive)) return true;
        std::string d = ReadFile(folder + "/" + archive + ".xpk");
        std::map<std::string, std::string>& m = scripts[archive];
        if (d.size() < 12 || d.compare(0, 4, "XPK1")) { printf("no %s.xpk\n", archive.c_str()); return false; }
        size_t at = 8;
        unsigned n = U32(d, at);
        for (unsigned i = 0; i < n; i++)
        {
            std::string name = Name(d, at);
            unsigned len = U32(d, at);
            m[name] = d.substr(at, len);
            at = (at + len + 3) & ~3u;
        }
        return true;
    }
    bool ReadScript(const std::wstring& archive, const std::wstring& file, std::string& out)
    {
        std::string a = Narrow(archive), f = Narrow(file);
        if (!Load(a)) return false;
        std::map<std::string, std::string>::iterator i = scripts[a].find(f);
        if (i == scripts[a].end()) return false;
        out = i->second;
        return true;
    }
    void LoadArchive(const std::wstring& archive) { printf("  [archive %s]\n", Narrow(archive).c_str()); }
    // The look's own files: <xpk folder>\files\c\... (dash::DashFile); an
    // archive by its .xip path is there when its .xpk is.
    std::string Local(const std::wstring& path)
    {
        std::wstring rel = dash::DashFile(path);
        if (rel.empty()) return std::string();
        std::string r = folder + "/files/";
        for (size_t i = 0; i < rel.size(); i++) r += rel[i] == L'\\' ? '/' : (char)rel[i];
        return r;
    }
    bool FileExists(const std::wstring& path)
    {
        if (path.find(L"xonlinedash.xbe") != std::wstring::npos) return true;
        std::wstring low = path;
        for (size_t i = 0; i < low.size(); i++) low[i] = (wchar_t)towlower(low[i]);
        size_t x = low.find(L"xboxdashdata.185ead00\\");
        if (x != std::wstring::npos && low.size() > 4 && low.compare(low.size() - 4, 4, L".xip") == 0)
        {
            std::string name = Narrow(low.substr(x + 22, low.size() - x - 26));
            FILE* f = fopen((folder + "/" + name + ".xpk").c_str(), "rb");
            if (f) fclose(f);
            return f != NULL;
        }
        std::string l = Local(path);
        FILE* f = l.empty() ? NULL : fopen(l.c_str(), "rb");
        if (f) fclose(f);
        return f != NULL;
    }
    bool ReadFile(const std::wstring& path, std::string& out)
    {
        std::string l = Local(path);
        if (l.empty()) return false;
        out = ReadFile(l);
        return true;
    }
    static std::string ReadFile(const std::string& p) { return ::ReadFile(p); }
    bool WriteFile(const std::wstring& path, const std::string& data)
    {
        std::string l = Local(path);
        FILE* f = l.empty() ? NULL : fopen(l.c_str(), "wb");
        if (!f) { printf("  [can't write %s]\n", Narrow(path).c_str()); return false; }
        fwrite(data.data(), 1, data.size(), f);
        fclose(f);
        return true;
    }
    void Launch(const std::wstring& what) { printf("  [launch %s]\n", Narrow(what).c_str()); }
    // (the looks: the xpk folder's name ending "_uix" is UIX Lite's)
    std::wstring Look() { return folder.size() > 4 && folder.compare(folder.size() - 4, 4, "_uix") == 0 ? L"uix" : L""; }
    bool HasLook(const std::wstring& look) { return look == L"uix"; }
    void SetLook(const std::wstring& look) { printf("  [look %s]\n", Narrow(look).c_str()); }
    void SwitchTheme(const std::wstring& id) { printf("  [theme %s]\n", Narrow(id).c_str()); }
    // (the console's settings, kept here: what the Settings screens change)
    std::map<std::wstring, int> settings;
    int Setting(const std::wstring& name)
    {
        if (settings.empty())
        {
            settings[L"language"] = 1; settings[L"timezone"] = 25; settings[L"dst"] = 1; settings[L"dstallowed"] = 1;
            settings[L"24hour"] = 0; settings[L"audio"] = 1; settings[L"dolby"] = 1; settings[L"autooff"] = 1;
            settings[L"screensaver"] = 1; settings[L"remote"] = 0;
            settings[L"libraryview"] = 0;
        }
        return settings.count(name) ? settings[name] : -1;
    }
    bool ChangeSetting(const std::wstring& name, int value)
    {
        printf("  [setting %s = %d]\n", Narrow(name).c_str(), value);
        settings[name] = value;
        return true;
    }
    bool SetClock(int y, int mo, int d, int h, int mi)
    {
        printf("  [clock %04d-%02d-%02d %02d:%02d]\n", y, mo, d, h, mi);
        return true;
    }
    std::wstring ConsoleText(const std::wstring& what) { return what == L"network" ? L"IP Address: 10.0.0.5" : L""; }
    // (a library: 9 games, 6 Xbox 360 and 3 Xbox; the Grid view's kinds)
    bool Grid() { return Setting(L"libraryview") == 1; }
    int GridTitleCount(int unit) { return unit != dash::kGamesUnit ? 0 : Grid() ? 2 : 9; }
    int GridItemCount(int unit, int title)
    {
        return unit != dash::kGamesUnit || !Grid() ? 0 : title == 0 ? 6 : title == 1 ? 3 : 0;
    }
    std::wstring GridName(int unit, int title, int item)
    {
        (void)unit;
        wchar_t b[32];
        if (Grid() && item < 0)
            return title == 0 ? L"Xbox 360 Games" : L"Xbox Games";
        swprintf(b, 32, L"Game %d", Grid() ? title * 6 + item + 1 : title + 1);
        return b;
    }
    void Play(int unit, int title, int item)
    {
        printf("  [play %s]\n", Narrow(GridName(unit, title, item)).c_str());
    }
    // (the List's: the same 9 games)
    int GameCount() { return 9; }
    std::wstring GameName(int i)
    {
        wchar_t b[32];
        swprintf(b, 32, L"Game %d", i + 1);
        return b;
    }
    std::wstring GameKind(int i) { return i < 6 ? L"Xbox 360" : L"Xbox"; }
    void ShowGame(int i) { shown = i; }
    void PlayGame(int i) { printf("  [play Game %d]\n", i + 1); }
    int shown;
    // (marks: the List's games by their own numbers; Game 1-3 an "A", the rest "B")
    std::map<int, bool> faves, hides;
    int GameId(int i) { return i >= 0 && i < 9 ? i : -1; }
    int GameIndex(int id) { return id; }
    int GridGame(int unit, int title, int item) { (void)unit; return Grid() ? title * 6 + item : title; }
    bool GameFlag(int id, const std::wstring& flag) { return flag == L"favourite" ? faves[id] : hides[id]; }
    int SetGameFlag(int id, const std::wstring& flag, bool on)
    {
        printf("  [%s %d = %d]\n", Narrow(flag).c_str(), id + 1, on);
        (flag == L"favourite" ? faves : hides)[id] = on;
        return id;
    }
    std::wstring GameDetails(int id) { return GameName(id) + L"\nXbox 360, title ID 00000000"; }
    wchar_t GameLetter(int i) { return i < 3 ? L'A' : L'B'; }
    std::wstring GameTitle(int id) { return GameName(id); }
    void OpenInBlades(int id, const std::wstring& screen)
    {
        printf("  [blades %s for Game %d]\n", Narrow(screen).c_str(), id + 1);
    }
    bool Rescan() { printf("  [rescan]\n"); return true; }
};

void Show(dash::World& w, double now)
{
    printf("t=%.2f current=%s previous=%s focus=%s cam=(%.1f %.1f %.1f) fov %.3f\n", now,
           w.current ? Narrow(w.current->def).c_str() : "-", w.previous ? Narrow(w.previous->def).c_str() : "-",
           w.focus ? Narrow(w.focus->def.empty() ? w.focus->type : w.focus->def).c_str() : "-",
           w.camera.at[0], w.camera.at[1], w.camera.at[2], w.camera.fov);
}

// What the renderer would draw (its walk, without the matrices): shapes per
// level, those hidden by visibility or alpha.
void Count(dash::World& w, dash::Node* n, double now, float alpha, int depth, std::map<std::string, int>& out,
           const std::string& level)
{
    if (!n) return;
    if (!n->Visible()) { out[level + " (hidden)"]++; return; }
    std::string lv = level;
    if (n->type == L"Transform") alpha *= ((dash::Transform*)n)->Alpha(now);
    if (n->type == L"Level")
    {
        if ((dash::Level*)n != w.current && (dash::Level*)n != w.previous) return;
        lv = Narrow(n->def);
        alpha *= w.LevelFade((dash::Level*)n);
        Count(w, n->Child(L"shell"), now, alpha, depth + 1, out, lv + " shell");
    }
    if (n->type == L"Layer") return;
    if (n->type == L"Shape") { out[lv + (alpha > 0 ? "" : " (alpha 0)")]++; return; }
    const std::vector<xs::Ref>* k = n->Children();
    for (size_t i = 0; k && i < k->size(); i++)
        Count(w, (dash::Node*)(*k)[i].get(), now, alpha, depth + 1, out, lv);
}

// Where the renderer would put each shape (its walk, with D3DX's row-vector
// matrices: scale, rotation, translation; a Waver's turn): with "where".
struct M4 { float m[16]; };
M4 Ident() { M4 r; for (int i = 0; i < 16; i++) r.m[i] = (i % 5 == 0) ? 1.0f : 0.0f; return r; }
M4 Mul(const M4& a, const M4& b)
{
    M4 r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
        {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[i * 4 + k] * b.m[k * 4 + j];
            r.m[i * 4 + j] = s;
        }
    return r;
}
M4 FromQuat(const float* q)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    M4 r = Ident();
    r.m[0] = 1 - 2 * (y * y + z * z); r.m[1] = 2 * (x * y + z * w); r.m[2] = 2 * (x * z - y * w);
    r.m[4] = 2 * (x * y - z * w); r.m[5] = 1 - 2 * (x * x + z * z); r.m[6] = 2 * (y * z + x * w);
    r.m[8] = 2 * (x * z + y * w); r.m[9] = 2 * (y * z - x * w); r.m[10] = 1 - 2 * (x * x + y * y);
    return r;
}
void Where(dash::World& w, dash::Node* n, double now, const M4& parent, int depth)
{
    if (!n || !n->Visible()) return;
    M4 m = parent;
    if (n->type == L"Transform")
    {
        dash::Transform* t = (dash::Transform*)n;
        float v[4];
        M4 local = Ident();
        t->Scale(now, v);
        M4 s = Ident(); s.m[0] = v[0]; s.m[5] = v[1]; s.m[10] = v[2];
        local = Mul(local, s);
        t->Rotation(now, v);
        if (v[3] != 0) local = Mul(local, FromQuat(v));
        t->Translation(now, v);
        {
            const std::vector<xs::Ref>* k = n->Children();
            dash::Node* first = k && !k->empty() ? (dash::Node*)(*k)[0].get() : NULL;
            dash::Node* g = first && first->type == L"Shape" ? first->Child(L"geometry") : NULL;
            if (g && g->type == L"Text")
                printf("    row \"%s\" local %.3f %.3f %.3f\n", Narrow(g->Str(L"text")).c_str(), v[0], v[1], v[2]);
        }
        M4 tr = Ident(); tr.m[12] = v[0]; tr.m[13] = v[1]; tr.m[14] = v[2];
        local = Mul(local, tr);
        m = Mul(local, parent);
    }
    if (n->type == L"Level")
    {
        if ((dash::Level*)n != w.current) return;
    }
    if (n->type == L"Layer") return;
    if (n->type == L"Shape")
    {
        dash::Node* g = n->Child(L"geometry");
        std::string what = g ? Narrow(g->Str(L"url").empty() ? g->type : g->Str(L"url")) : "?";
        if (g && g->type == L"Text")
            what = "Text \"" + Narrow(g->Str(L"text")) + "\"";
        printf("    %-34s at %7.2f %7.2f %7.2f  scale %.3f\n", what.c_str(), m.m[12], m.m[13], m.m[14], m.m[0]);
        return;
    }
    const std::vector<xs::Ref>* k = n->Children();
    for (size_t i = 0; k && i < k->size(); i++)
        Where(w, (dash::Node*)(*k)[i].get(), now, m, depth + 1);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("world_test <xpk folder> [presses]\n"); return 1; }
    PcHost host;
    host.folder = argv[1];
    dash::World w(&host);
    w.trace = true;
    // (the strings: the PC test leaves keys as they are)
    double now = 0;
    w.Update(now);
    if (!w.Start()) return 1;
    const char* presses = argc > 2 ? argv[2] : "";
    for (int f = 0; f < 120; f++) { now += 1 / 60.0; w.Update(now); }
    Show(w, now);
    for (const char* p = presses; *p; p++)
    {
        const wchar_t* ev = *p == 'u' ? L"OnMoveUp" : *p == 'd' ? L"OnMoveDown" : *p == 'l' ? L"OnMoveLeft" :
                            *p == 'r' ? L"OnMoveRight" : *p == 'a' ? L"OnADown" : *p == 'b' ? L"OnBDown" :
                            *p == 'L' ? L"OnLeftDown" : *p == 'R' ? L"OnRightDown" : *p == 'y' ? L"OnYDown" :
                            *p == 'x' ? L"OnXDown" : NULL;
        if (ev)
        {
            printf("-- %c\n", *p);
            w.Press(ev);
        }
        for (int f = 0; f < 90; f++) { now += 1 / 60.0; w.Update(now); }
        Show(w, now);
        // (the Games screen's grid, once it has a unit)
        for (size_t i = 0; i < w.all.size(); i++)
            if (w.all[i]->type == L"SavedGameGrid" && w.all[i]->Num(L"curDevUnit") >= 0)
            {
                dash::SavedGrid* g = (dash::SavedGrid*)w.all[i];
                printf("    grid unit %d title %d item %d col %d rows from %d scroll %.4f target %.4f\n", g->Unit(),
                       g->I(L"curTitle"), g->I(L"curGridItem"), g->I(L"nPrefColumn"), g->I(L"iconRowScroll"),
                       g->Num(L"scroll"), g->target);
            }
    }
    std::map<std::string, int> counts;
    Count(w, w.root.get(), now, 1, 0, counts, "top");
    for (std::map<std::string, int>::iterator i = counts.begin(); i != counts.end(); ++i)
        printf("  %s: %d\n", i->first.c_str(), i->second);
    if (argc > 3 && !strcmp(argv[3], "where"))
        Where(w, w.root.get(), now, Ident(), 0);
    printf("%u nodes\n", (unsigned)w.all.size());
    return 0;
}
