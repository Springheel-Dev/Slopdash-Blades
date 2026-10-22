// SlopDash Importer's scene upgrader: every XUI scene in the given 2.0.1888
// modules renumbered for the XDK's XUI runtime (core/xur Upgrade1888, as
// SlopDash does it on the console), each written to <out dir>/<package>#<file>.
// The Guide (tools/guide1888.py) and the tab strip (tools/dashmain5.py) are
// built from these. Our own code only: built with g++ (build.sh), no XDK.
//
//   upgrade_scenes.exe <out dir> <module.xex>...
//
// The same work as tests/test_xur.cpp, for the importer to ship.
#include "core/xex.h"
#include "core/xur.h"
#include "core/xzp.h"

#include <stdio.h>
#include <string>
#include <vector>

struct StandInInfo
{
    const wchar_t* name;
    const wchar_t* base;
    int count;
    int types[10];
};
#include "theme/blades1888_classes.inc"

static std::vector<unsigned char> ReadAll(const char* path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f)
        return d;
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (!d.empty() && fread(&d[0], 1, d.size(), f) != d.size())
        d.clear();
    fclose(f);
    return d;
}

static std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++)
        s += w[i] < 0x80 ? (char)w[i] : '_';
    return s;
}

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        printf("usage: upgrade_scenes <out dir> <module.xex>...\n");
        return 2;
    }
    std::vector<xur::CustomClass> custom;
    for (size_t i = 0; i < sizeof(kBlades1888Classes) / sizeof(kBlades1888Classes[0]); i++)
    {
        xur::CustomClass c;
        c.name = Narrow(kBlades1888Classes[i].name);
        c.base = Narrow(kBlades1888Classes[i].base);
        c.types.assign(kBlades1888Classes[i].types, kBlades1888Classes[i].types + kBlades1888Classes[i].count);
        custom.push_back(c);
    }
    int scenes = 0, failed = 0;
    for (int a = 2; a < argc; a++)
    {
        std::vector<unsigned char> file = ReadAll(argv[a]);
        xex::Image img;
        std::string err;
        if (file.empty() || !xex::Load(&file[0], file.size(), img, err))
        {
            printf("FAIL: %s: %s\n", argv[a], err.c_str());
            return 1;
        }
        for (size_t r = 0; r < img.resources.size(); r++)
        {
            const xex::Resource& res = img.resources[r];
            std::vector<xzp::Entry> list;
            if (!xzp::List(&img.data[res.offset], res.size, list))
                continue;
            for (size_t e = 0; e < list.size(); e++)
            {
                unsigned char* d = &img.data[res.offset + list[e].offset];
                if (!xur::IsScene(d, list[e].size))
                    continue;
                scenes++;
                std::string name = res.name + "#" + Narrow(list[e].name);
                xur::UpgradeStats st;
                if (!xur::Upgrade1888(d, list[e].size, custom, &st, err))
                {
                    printf("FAIL: %s: %s\n", name.c_str(), err.c_str());
                    failed++;
                    continue;
                }
                std::string out = std::string(argv[1]) + "/" + name;
                FILE* f = fopen(out.c_str(), "wb");
                if (!f || fwrite(d, 1, list[e].size, f) != list[e].size)
                {
                    printf("FAIL: can't write %s\n", out.c_str());
                    failed++;
                }
                if (f)
                    fclose(f);
            }
        }
    }
    printf("%d scenes upgraded, %d failed\n", scenes - failed, failed);
    return failed ? 1 : 0;
}
