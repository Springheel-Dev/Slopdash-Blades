// PC test: read game metadata from real files (installed packages, default.xbe,
// default.xex, or a dash.xex for its XDBF) and print what was found.
//   build/pc/test_library.exe <file>...
#include "core/library.h"
#include "core/png.h"

#include <stdio.h>
#include <string.h>
#include <string>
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

static std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++)
        s += w[i] < 128 ? (char)w[i] : '?';
    return s;
}

// Which release a game is, and title update file names (for matching trainers).
static int ExecutionChecks()
{
    int bad = 0;
    std::vector<unsigned char> h(0x1000, 0);
    memcpy(&h[0], "LIVE", 4);
    const unsigned char e[] = { 0x69, 0x9E, 0x02, 0x27, 0, 0, 0, 0, 0, 0, 0, 0, 0x4D, 0x53, 0x07, 0xE6, 2, 0, 1, 1 };
    memcpy(&h[0x354], e, sizeof(e));
    library::Execution x;
    bool ok = library::ReadExecution(&h[0], h.size(), x) && x.mediaId == 0x699E0227 && x.titleId == 0x4D5307E6 &&
              x.discNum == 1 && x.discCount == 1 && x.version == 0 && x.baseVersion == 0;
    printf("%s STFS execution ID\n", ok ? "  ok  " : "  FAIL");
    bad += !ok;
    ok = library::TitleUpdateNumber("tu00000003_00000000") == 3 && library::TitleUpdateNumber("TU0000000A_00000000") == 10 &&
         library::TitleUpdateNumber("tu00000003_0000000") == -1 && library::TitleUpdateNumber("TU_10K7") == -1 &&
         library::TitleUpdateNumber("tu0000000g_00000000") == -1;
    printf("%s title update numbers from file names\n", ok ? "  ok  " : "  FAIL");
    bad += !ok;
    // A cache title update's header (Halo 3's #3: LIVE, 000B0000, its media).
    std::vector<unsigned char> tu(0x1000, 0);
    memcpy(&tu[0], "LIVE", 4);
    const unsigned char ct[] = { 0, 0x0B, 0, 0 };
    memcpy(&tu[0x344], ct, 4);
    memcpy(&tu[0x354], e, 4);
    memcpy(&tu[0x360], e + 12, 4);
    const char* nm = "Halo 3 FINAL (English) Title Update #3";
    for (size_t i = 0; nm[i]; i++)
        tu[0x411 + i * 2 + 1] = (unsigned char)nm[i];
    library::TitleUpdate t;
    ok = library::ReadTitleUpdate(&tu[0], tu.size(), t) && t.titleId == 0x4D5307E6 && t.mediaId == 0x699E0227 &&
         t.number == 3;
    tu[0x345] = 0x07;                                      // (a game package, not a title update)
    ok = ok && !library::ReadTitleUpdate(&tu[0], tu.size(), t);
    printf("%s cache title update header\n", ok ? "  ok  " : "  FAIL");
    bad += !ok;
    return bad;
}

int main(int argc, char** argv)
{
    if (ExecutionChecks())
        return 1;
    int games = 0, bad = 0;
    for (int a = 1; a < argc; a++)
    {
        std::vector<unsigned char> d = ReadAll(argv[a]);
        if (d.empty()) continue;
        library::Game g;
        bool ok = library::ReadStfs(&d[0], d.size(), g) || library::ReadXbe(&d[0], d.size(), g) ||
                  library::ReadXex(&d[0], d.size(), g);
        if (!ok) continue;
        games++;
        std::string iconInfo = "no icon";
        if (!g.icon.empty())
        {
            png::Image img;
            std::string err;
            if (png::Decode(&g.icon[0], g.icon.size(), img, err))
            {
                char b[32];
                sprintf(b, "icon %ux%u", img.width, img.height);
                iconInfo = b;
            }
            else { iconInfo = "BAD ICON: " + err; bad++; }
        }
        if (g.name.empty()) bad++;
        printf("%08X %-16s %-44s %-28s %s\n", g.titleId, library::KindName(g.kind), Narrow(g.name).substr(0, 44).c_str(),
               Narrow(g.publisher).substr(0, 28).c_str(), iconInfo.c_str());
    }
    printf("%d games, %d problems\n", games, bad);
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad ? 1 : 0;
}
