// The integration layer: see integration.h.
#include "integration.h"

#include <stdio.h>

volatile LONG g_atgExitRequested = 0;

// Each theme file read into the disk cache ahead of SlopDash's start-up (the
// system caches read data; a re-read then comes from memory). The whole file
// read, in large chunks. Any failure is quietly ignored - SlopDash reads them
// again from scratch if the cache doesn't have them.
static void PreReadFile(const char* path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    static unsigned char buf[256 * 1024];
    DWORD got = 0;
    while (ReadFile(f, buf, sizeof(buf), &got, NULL) && got)
        ;
    CloseHandle(f);
}

DWORD WINAPI PreLoadDashboard(LPVOID)
{
    // Raw device paths: SlopDash's main makes the hdd: symlink later.
    static const char* const kFiles[] = {
        "\\Device\\Harddisk0\\Partition1\\SlopDash\\cache\\blades1888.upgraded.pak",
        "\\Device\\Harddisk0\\Partition1\\SlopDash\\Themes\\blades1888.pak",
        "\\Device\\Harddisk0\\Partition1\\SlopDash\\cache\\library.bin",
    };
    for (size_t i = 0; i < sizeof(kFiles) / sizeof(kFiles[0]); i++)
        PreReadFile(kFiles[i]);
    return 0;
}
