// PC test: SlopDash's theme pack reader against a pack tools/themepak.py wrote,
// each 1888 module's packages compared with the same .xex read by core/xex.
//   build/pc/test_pak.exe <blades1888.pak> <1888 folder>
#include "core/pak.h"
#include "core/xex.h"
#include "core/xzp.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static std::vector<unsigned char> ReadAll(const std::string& path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path.c_str(), "rb");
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
    if (argc < 3) { printf("usage: test_pak blades1888.pak <1888 folder>\n"); return 2; }
    std::vector<unsigned char> data = ReadAll(argv[1]);
    std::vector<pak::Entry> list;
    std::string err;
    int bad = 0;
    if (data.empty() || !pak::List(&data[0], data.size(), list, err)) { printf("FAIL: %s\n", err.c_str()); return 1; }
    printf("%d entries\n", (int)list.size());

    // Every entry 16-byte aligned; the named ones Blades needs are there.
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].offset % 16) { printf("FAIL: %s at %u isn't aligned\n", list[i].name.c_str(), list[i].offset); bad++; }
    const char* const kNeeded[] = { "dash/dashmain", "6717/dashmain", "6717/blademp", "6717/dashuisk", "dashmain5.xzp" };
    for (size_t i = 0; i < sizeof(kNeeded) / sizeof(kNeeded[0]); i++)
        if (!pak::Find(list, kNeeded[i])) { printf("FAIL: no %s\n", kNeeded[i]); bad++; }

    // Each module's packages byte for byte as core/xex reads them from the .xex.
    const char* const kModules[] = { "dash", "xam", "hud", "huduiskin", "signin", "createprofile", "gamerprofile",
                                     "friends", "voicemail", "quickchat", "feedback", "vk", "deviceselector",
                                     "minimediaplayer", "marketplace", "updater" };
    int compared = 0;
    for (size_t m = 0; m < sizeof(kModules) / sizeof(kModules[0]); m++)
    {
        std::vector<unsigned char> file = ReadAll(std::string(argv[2]) + "/" + kModules[m] + ".xex");
        if (file.empty()) continue;
        xex::Image img;
        if (!xex::Load(&file[0], file.size(), img, err)) { printf("FAIL: %s.xex: %s\n", kModules[m], err.c_str()); bad++; continue; }
        for (size_t r = 0; r < img.resources.size(); r++)
        {
            const xex::Resource& res = img.resources[r];
            const pak::Entry* e = pak::Find(list, std::string(kModules[m]) + "/" + res.name);
            if (!e || e->size != res.size || memcmp(&data[e->offset], &img.data[res.offset], res.size) != 0)
            {
                printf("FAIL: %s/%s differs from the .xex's\n", kModules[m], res.name.c_str());
                bad++;
            }
            else
                compared++;
        }
    }
    printf("%d packages match their .xex\n", compared);

    // The tab strip is a readable XUI package.
    const pak::Entry* five = pak::Find(list, "dashmain5.xzp");
    std::vector<xzp::Entry> entries;
    if (five && !xzp::List(&data[five->offset], five->size, entries)) { printf("FAIL: dashmain5.xzp isn't a package\n"); bad++; }

    // Damaged packs are refused, not read past.
    std::vector<unsigned char> cut(data.begin(), data.begin() + 40);
    if (pak::List(&cut[0], cut.size(), list, err)) { printf("FAIL: a cut-short pack was read\n"); bad++; }
    std::vector<unsigned char> v2(data.begin(), data.begin() + 64);
    v2[7] = 2;
    if (pak::List(&v2[0], v2.size(), list, err) || err.find("version 2") == std::string::npos)
    {
        printf("FAIL: a version 2 pack wasn't refused by version (%s)\n", err.c_str());
        bad++;
    }
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad ? 1 : 0;
}
