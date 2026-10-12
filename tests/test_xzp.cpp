// PC test: RetroDash's XUI package reader against the packages in a real dash.xex.
//   build/pc/test_xzp.exe <dash.xex> [shrdres.xzp]
#include "core/xex.h"
#include "core/xzp.h"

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
    if (argc < 2) { printf("usage: test_xzp dash.xex [shrdres.xzp]\n"); return 2; }
    std::vector<unsigned char> file = ReadAll(argv[1]);
    xex::Image img;
    std::string err;
    if (file.empty() || !xex::Load(&file[0], file.size(), img, err)) { printf("FAIL: %s\n", err.c_str()); return 1; }
    int packages = 0, entries = 0, bad = 0;
    bool foundArcade = false;
    for (size_t i = 0; i < img.resources.size(); i++)
    {
        const xex::Resource& r = img.resources[i];
        std::vector<xzp::Entry> list;
        if (r.name == "FFFE07D1")
            continue;                               // the title's XDBF block, not a package
        if (!xzp::List(&img.data[r.offset], r.size, list)) { printf("FAIL: %s isn't a readable package\n", r.name.c_str()); bad++; continue; }
        packages++;
        entries += (int)list.size();
        for (size_t e = 0; e < list.size(); e++)
            if (r.name == "arcade" && list[e].name == L"2500_LiveArcadeHome.xur")
            {
                const unsigned char* p = &img.data[r.offset] + list[e].offset;
                foundArcade = p[0] == 'X' && p[1] == 'U' && p[2] == 'I' && p[3] == 'B';
            }
    }
    printf("%d packages, %d entries\n", packages, entries);
    if (!foundArcade) { printf("FAIL: arcade#2500_LiveArcadeHome.xur not found as XUIB\n"); bad++; }
    if (argc > 2)
    {
        std::vector<unsigned char> shrd = ReadAll(argv[2]);
        std::vector<xzp::Entry> list;
        if (shrd.empty() || !xzp::List(&shrd[0], shrd.size(), list)) { printf("FAIL: shrdres\n"); bad++; }
        else printf("shrdres: %d entries\n", (int)list.size());
    }
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad ? 1 : 0;
}
