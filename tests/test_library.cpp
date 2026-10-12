// PC test: read game metadata from real files (installed packages, default.xbe,
// default.xex, or a dash.xex for its XDBF) and print what was found.
//   build/pc/test_library.exe <file>...
#include "core/library.h"
#include "core/png.h"

#include <stdio.h>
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

int main(int argc, char** argv)
{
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
