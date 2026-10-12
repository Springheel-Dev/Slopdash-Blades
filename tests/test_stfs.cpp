// PC test: reading files out of an STFS package (core/stfs).
//   build/pc/test_stfs.exe <package> [<file name> <expected copy>]
// Lists the package's files; with a name, reads it and compares it with a copy
// tools/stfs.py extracted.
#include "core/stfs.h"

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

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: test_stfs <package> [name expected]\n"); return 2; }
    std::vector<unsigned char> pkg = ReadAll(argv[1]);
    std::vector<std::string> names;
    if (pkg.empty() || !stfs::ListFiles(&pkg[0], pkg.size(), names)) { printf("FAIL: can't list\n"); return 1; }
    printf("%u files\n", (unsigned)names.size());
    for (size_t i = 0; i < names.size() && i < 8; i++) printf("  %s\n", names[i].c_str());
    if (argc >= 4)
    {
        std::vector<unsigned char> got, want = ReadAll(argv[3]);
        if (!stfs::ReadFile(&pkg[0], pkg.size(), argv[2], got)) { printf("FAIL: can't read %s\n", argv[2]); return 1; }
        printf("%s: %u bytes, %s\n", argv[2], (unsigned)got.size(), got == want ? "identical" : "DIFFERENT");
        return got == want ? 0 : 1;
    }
    return 0;
}
