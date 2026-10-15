// PC test: SlopDash's XEX reader against a real dash.xex.
//   tests/run.sh <dash.xex> [reference image from tools/xexres.py]
#include "core/xex.h"

#include <stdio.h>
#include <string.h>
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
    if (argc < 2) { printf("usage: test_xex dash.xex [image.bin]\n"); return 2; }
    std::vector<unsigned char> file = ReadAll(argv[1]);
    if (file.empty()) { printf("FAIL: can't read %s\n", argv[1]); return 1; }
    xex::Image img;
    std::string err;
    if (!xex::Load(&file[0], file.size(), img, err)) { printf("FAIL: %s\n", err.c_str()); return 1; }
    printf("image %u bytes at %#x, %u resources\n", (unsigned)img.data.size(), img.loadAddress,
           (unsigned)img.resources.size());
    int bad = 0;
    // (a PE image, or a resource-only module's: 1888's huduiskin.xex is its XUI package)
    bool pe = img.data.size() >= 2 && img.data[0] == 'M' && img.data[1] == 'Z';
    bool resourcesOnly = img.data.size() >= 4 && !memcmp(&img.data[0], "XUIZ", 4);
    if (!pe && !resourcesOnly) { printf("FAIL: image isn't a PE or a resource-only module\n"); bad++; }
    for (size_t i = 0; i < img.resources.size(); i++)
    {
        const xex::Resource& r = img.resources[i];
        const unsigned char* p = &img.data[r.offset];
        bool ok = !memcmp(p, "XUIZ", 4) || !memcmp(p, "XDBF", 4);
        if (!ok) bad++;
        printf("  %-8s %8u %s\n", r.name.c_str(), r.size, ok ? "ok" : "BAD MAGIC");
    }
    if (argc > 2)
    {
        std::vector<unsigned char> ref = ReadAll(argv[2]);
        if (ref != img.data) { printf("FAIL: image differs from the reference\n"); bad++; }
        else printf("image matches the reference byte for byte\n");
    }
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad ? 1 : 0;
}
