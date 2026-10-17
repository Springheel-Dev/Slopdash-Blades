// Converts XMA1 sounds to XMA2 with core/xma.cpp, on the PC, for
// tools/xma2check.py to check against xma2defs.h's rules before a console
// plays one (the first converted sound played turned the console off).
//
//   g++ -O2 -I src -o build/pc/test_xma.exe tests/test_xma.cpp src/core/xma.cpp
//   build/pc/test_xma.exe <out dir> <in.xma>...      (writes <out dir>/<name>)
#include <stdio.h>
#include <string>
#include <vector>

#include "core/xma.h"

static bool ReadAll(const char* path, std::vector<unsigned char>& out)
{
    FILE* f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? (size_t)n : 0);
    bool ok = n <= 0 || fread(&out[0], 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: test_xma <out dir> <in.xma>...\n");
        return 2;
    }
    int failed = 0;
    for (int i = 2; i < argc; i++)
    {
        std::vector<unsigned char> in, out;
        std::string path = argv[i], name = path.substr(path.find_last_of("/\\") + 1);
        if (!ReadAll(argv[i], in) || in.empty() || !xma::ToXma2(&in[0], in.size(), out))
        {
            printf("%s: not converted\n", name.c_str());
            failed++;
            continue;
        }
        std::string dest = std::string(argv[1]) + "/" + name;
        FILE* f = fopen(dest.c_str(), "wb");
        if (!f || fwrite(&out[0], 1, out.size(), f) != out.size())
            failed++;
        if (f)
            fclose(f);
        printf("%s: %u -> %u bytes\n", name.c_str(), (unsigned)in.size(), (unsigned)out.size());
    }
    return failed ? 1 : 0;
}
