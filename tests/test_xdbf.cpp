// PC test: reading a profile's GPD files (core/xdbf).
//   build/pc/test_xdbf.exe <FFFE07D1.gpd> [<title gpd>]
// Lists the titles with achievements; with a title's GPD, its achievements.
#include "core/xdbf.h"

#include <stdio.h>
#include <vector>

static std::vector<unsigned char> ReadAll(const char* path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) return d;
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (!d.empty() && fread(&d[0], 1, d.size(), f) != d.size()) d.clear();
    fclose(f);
    return d;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: test_xdbf <FFFE07D1.gpd> [<title gpd>]\n"); return 2; }
    std::vector<unsigned char> dash = ReadAll(argv[1]);
    std::vector<xdbf::Entry> es;
    if (dash.empty() || !xdbf::Entries(&dash[0], dash.size(), es)) { printf("FAIL: not XDBF\n"); return 1; }
    int titles = 0, score = 0;
    for (size_t i = 0; i < es.size(); i++)
    {
        xdbf::Title t;
        if (xdbf::ReadTitle(es[i], t) && t.achievements > 0)
        {
            titles++;
            score += t.earned;
            printf("%08X %3d/%3d %4d/%4d %ls\n", t.titleId, t.unlocked, t.achievements, t.earned, t.gamerscore, t.name.c_str());
        }
    }
    int gs = -1;
    xdbf::SettingInt(es, 0x10040006, gs);
    printf("%d titles with achievements; gamerscore setting %d, sum of titles %d\n", titles, gs, score);
    if (argc > 2)
    {
        std::vector<unsigned char> g = ReadAll(argv[2]);
        std::vector<xdbf::Entry> ge;
        if (g.empty() || !xdbf::Entries(&g[0], g.size(), ge)) { printf("FAIL: title not XDBF\n"); return 1; }
        for (size_t i = 0; i < ge.size(); i++)
        {
            xdbf::Achievement a;
            if (xdbf::ReadAchievement(ge[i], a))
                printf("  %3u %3d %s %s img %X: %ls / %ls\n", a.id, a.gamerscore, a.Earned() ? "earned" : "locked",
                       a.ShownLocked() ? "shown " : "secret", a.imageId, a.name.c_str(), a.lockedDescription.c_str());
        }
        printf("tile: %s\n", xdbf::Find(ge, xdbf::kImage, 0x8000) ? "yes" : "no");
    }
    return 0;
}
