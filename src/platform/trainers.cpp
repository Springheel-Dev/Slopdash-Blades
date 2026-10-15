#include "platform/trainers.h"

#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>

#include "platform/log.h"
#include "platform/settings.h"

extern "C" {
LONG XexGetModuleHandle(PCHAR name, PHANDLE module);
LONG XexGetProcedureAddress(HANDLE module, DWORD ordinal, PVOID* address);
LONG XexLoadImageFromMemory(PVOID image, DWORD size, PCSTR name, DWORD flags, DWORD minVersion, PHANDLE module);
VOID XexUnloadImage(HANDLE module);
LONG ExCreateThread(PHANDLE thread, DWORD stack, LPDWORD id, PVOID startup, LPTHREAD_START_ROUTINE start, LPVOID param,
                    DWORD flags);
}

namespace trainers {

namespace {

// The name Aurora gives a trainer as it loads it, and looks it up by after.
char kModuleName[] = "dll.aurora.trainer";
const DWORD kTag = 0x41554F41;              // 'AUOA'
const DWORD kDllFlags = 8;                  // (Aurora's: a DLL)

std::string Hex(unsigned v)
{
    char b[12];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "%08X", v);
    return b;
}

std::string CheatsKey(unsigned titleId, const std::string& file)
{
    return "trainer." + Hex(titleId) + "." + file + ".cheats";
}

bool ReadWhole(const std::string& path, std::vector<unsigned char>& out)
{
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD size = GetFileSize(h, NULL), got = 0;
    bool ok = size && size < 64u * 1024 * 1024;
    if (ok)
    {
        out.resize(size);
        ok = ::ReadFile(h, &out[0], size, &got, NULL) && got == size;
    }
    CloseHandle(h);
    return ok;
}

// The load and the unload, each on a system thread of its own, as Aurora's
// (its 82361AA8: ExCreateThread with flag 2). From SlopDash's own thread the
// load was refused (C0000022, access denied: the test of 2026-10-15).
struct LoadJob
{
    PVOID data;
    DWORD size;
    LONG status;
    HANDLE module;
};

DWORD WINAPI LoadThread(LPVOID p)
{
    LoadJob* job = (LoadJob*)p;
    job->status = XexLoadImageFromMemory(job->data, job->size, kModuleName, kDllFlags, 0, NULL);
    return 0;
}

DWORD WINAPI UnloadThread(LPVOID p)
{
    LoadJob* job = (LoadJob*)p;
    *(WORD*)((BYTE*)job->module + 0x40) = 1;    // (Aurora's: the load count, so it really goes)
    XexUnloadImage(job->module);
    return 0;
}

bool OnSystemThread(LPTHREAD_START_ROUTINE fn, LoadJob* job)
{
    HANDLE t = NULL;
    LONG r = ExCreateThread(&t, 0, NULL, NULL, fn, job, 2);
    if (r < 0 || !t)
    {
        Log("trainers: no system thread: %08X", (unsigned)r);
        return false;
    }
    // Made suspended: as Aurora (82361AD8-82361AF4), on hardware thread 3, its
    // priority 15, then started. (Not started, it never ran: 2026-10-15.)
    XSetThreadProcessor(t, 3);
    SetThreadPriority(t, THREAD_PRIORITY_TIME_CRITICAL);
    ResumeThread(t);
    WaitForSingleObject(t, 20000);
    CloseHandle(t);
    return true;
}

}  // namespace

std::string Folder(unsigned titleId)
{
    return "game:\\Trainers\\" + Hex(titleId);
}

std::vector<Found> Find(unsigned titleId)
{
    std::vector<Found> out;
    std::string dir = Folder(titleId);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    do
    {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        Found f;
        f.file = fd.cFileName;
        f.path = dir + "\\" + f.file;
        f.valid = false;
        std::vector<unsigned char> data;
        if (!ReadWhole(f.path, data))
            f.error = "can't be read";
        else
            f.valid = trainer::Read(&data[0], data.size(), f.info, f.error);
        if (!f.valid)
            Log("trainers: %s: %s", f.path.c_str(), f.error.c_str());
        out.push_back(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return out;
}

std::string Chosen(unsigned titleId)
{
    return GetSetting(("trainer." + Hex(titleId)).c_str());
}

void Choose(unsigned titleId, const std::string& file)
{
    SetSetting(("trainer." + Hex(titleId)).c_str(), file);
}

unsigned Cheats(unsigned titleId, const Found& t)
{
    std::string v = GetSetting(CheatsKey(titleId, t.file).c_str());
    return v.empty() ? t.info.DefaultMask() : (unsigned)strtoul(v.c_str(), NULL, 16);
}

void SetCheats(unsigned titleId, const Found& t, unsigned mask)
{
    SetSetting(CheatsKey(titleId, t.file).c_str(), Hex(mask));
}

bool AnyLoaded()
{
    HANDLE m = NULL;
    return XexGetModuleHandle(kModuleName, &m) >= 0 && m;
}

bool LoadFor(unsigned titleId, std::wstring& why)
{
    std::string file = Chosen(titleId);
    if (file.empty())
        return true;
    std::string path = Folder(titleId) + "\\" + file;
    if (AnyLoaded())
    {
        // (as Aurora: one until the console restarts)
        Log("trainers: one is loaded already; %s not loaded", path.c_str());
        why = L"Trainer Not Loaded. Restart to Change It";
        return false;
    }
    std::vector<unsigned char> data;
    trainer::Info info;
    std::string error;
    if (!ReadWhole(path, data) || !trainer::Read(&data[0], data.size(), info, error))
    {
        Log("trainers: %s isn't a trainer: %s", path.c_str(), error.c_str());
        why = L"Trainer Not Loaded";
        return false;
    }
    Found f;
    f.file = file;
    f.info = info;
    unsigned mask = Cheats(titleId, f);

    // Loaded from memory of the kind Aurora gives it (large pages).
    LoadJob job;
    job.size = (DWORD)data.size();
    job.status = -1;
    job.data = VirtualAlloc(NULL, job.size, MEM_COMMIT | MEM_LARGE_PAGES, PAGE_READWRITE);
    if (!job.data)
    {
        why = L"Trainer Not Loaded";
        return false;
    }
    memcpy(job.data, &data[0], job.size);
    job.module = NULL;
    OnSystemThread(LoadThread, &job);
    VirtualFree(job.data, 0, MEM_RELEASE);
    Log("trainers: load %s: %08X", path.c_str(), (unsigned)job.status);
    if (job.status < 0)
    {
        why = L"Trainer Not Loaded";
        return false;
    }
    HANDLE module = NULL;
    PVOID init = NULL, abort = NULL;
    XexGetModuleHandle(kModuleName, &module);
    if (module)
    {
        XexGetProcedureAddress(module, 2, &init);
        XexGetProcedureAddress(module, 3, &abort);
    }
    typedef BOOL (*InitFn)(DWORD tag, DWORD cheats, DWORD reserved);
    typedef void (*AbortFn)(DWORD tag);
    BOOL running = init ? ((InitFn)init)(kTag, mask, 0) : FALSE;
    Log("trainers: %S %S started with cheats %08X: %d", info.name.c_str(), info.version.c_str(), mask, (int)running);
    if (!running)
    {
        if (abort)
            ((AbortFn)abort)(kTag);
        if (module)
        {
            job.module = module;
            OnSystemThread(UnloadThread, &job);
        }
        why = L"Trainer Not Loaded";
        return false;
    }
    return true;
}

}  // namespace trainers
