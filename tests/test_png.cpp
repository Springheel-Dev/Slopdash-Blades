// PC test: decode every PNG in a dash.xex's packages (and optional extra .xzp
// files), and compare against reference RGBA dumps when a folder is given.
//   build/pc/test_png.exe <dash.xex> [shrdres.xzp] [--ref <dir of NAME.rgba files>]
#include "core/png.h"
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

static int g_total = 0, g_bad = 0, g_compared = 0;
static std::string g_ref;

static void Check(const std::string& pkg, const unsigned char* data, size_t size)
{
    std::vector<xzp::Entry> list;
    if (!xzp::List(data, size, list))
        return;
    for (size_t i = 0; i < list.size(); i++)
    {
        const unsigned char* p = data + list[i].offset;
        if (!png::IsPng(p, list[i].size))
            continue;
        g_total++;
        png::Image img;
        std::string err;
        std::string name(list[i].name.begin(), list[i].name.end());
        if (!png::Decode(p, list[i].size, img, err))
        {
            printf("FAIL %s#%s: %s\n", pkg.c_str(), name.c_str(), err.c_str());
            g_bad++;
            continue;
        }
        if (!g_ref.empty())
        {
            std::string flat = pkg + "_" + name;
            for (size_t k = 0; k < flat.size(); k++)
                if (flat[k] == '\\' || flat[k] == '/') flat[k] = '_';
            std::vector<unsigned char> ref = ReadAll(g_ref + "/" + flat + ".rgba");
            if (ref.empty())
                continue;
            g_compared++;
            if (ref != img.rgba)
            {
                printf("FAIL %s#%s: pixels differ from the reference\n", pkg.c_str(), name.c_str());
                g_bad++;
            }
        }
    }
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: test_png dash.xex [x.xzp...] [--ref dir]\n"); return 2; }
    std::vector<std::string> extra;
    for (int a = 2; a < argc; a++)
    {
        if (!strcmp(argv[a], "--ref") && a + 1 < argc) g_ref = argv[++a];
        else extra.push_back(argv[a]);
    }
    std::vector<unsigned char> file = ReadAll(argv[1]);
    xex::Image img;
    std::string err;
    if (file.empty() || !xex::Load(&file[0], file.size(), img, err)) { printf("FAIL: %s\n", err.c_str()); return 1; }
    for (size_t i = 0; i < img.resources.size(); i++)
        Check(img.resources[i].name, &img.data[img.resources[i].offset], img.resources[i].size);
    for (size_t i = 0; i < extra.size(); i++)
    {
        std::vector<unsigned char> d = ReadAll(extra[i]);
        if (!d.empty())
            Check("sharedres", &d[0], d.size());
    }
    printf("%d PNGs decoded, %d compared with the reference, %d failed\n", g_total, g_compared, g_bad);
    printf(g_bad ? "FAILED\n" : "PASSED\n");
    return g_bad ? 1 : 0;
}
