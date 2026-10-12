// PC test for core/sevenzip (MinGW): unpacks an archive into a folder.
//   test_7z <archive.7z> <dest dir>
#include <stdio.h>

#include "core/sevenzip.h"

static bool Report(void*, unsigned long long done, unsigned long long total)
{
    static unsigned long long last = 0;
    if (done - last > (8u << 20) || done == total)
    {
        printf("  %llu / %llu\n", done, total);
        last = done;
    }
    return true;
}

int main(int argc, char** argv)
{
    if (argc < 3)
        return 2;
    std::string error;
    bool ok = sevenzip::Extract(argv[1], argv[2], Report, NULL, error);
    printf("%s%s%s\n", ok ? "OK" : "FAILED", error.empty() ? "" : ": ", error.c_str());
    return ok ? 0 : 1;
}
