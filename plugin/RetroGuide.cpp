// RetroGuide: a DashLaunch plugin that gives the system Guide SlopDash's
// theme skin (for Blades, the 2.0.6717 Blades Guide's), on system 2.0.17559
// only. Copyright Jakben Imbel.
//
// Blades (launch), 0.16: with Guide\blades1888.xzp in place (tools/guide1888.py:
// 2.0.1888's Guide blade, screens, skin and art, in 17559's scene format), the
// console's Guide draws the 1888 Guide everywhere, games included, and none of
// 17559's: see Rebuild1888 and RetroSceneCreate.
//
// How the Guide gets its skin (xam.xex 17559): at start-up a work item on the
// Guide's thread loads \SystemRoot\huduiskin.xex, asks a locator builder
// (0x816c8a48) for "section://<module>,skin#skin.xur", hands that to XUI's
// skin loader, then unloads the module. RetroGuide changes the one call to the
// builder (0x816cea2c) into a call to its own: if SlopDash has put a skin at
// Usb:\Apps\RetroDash\Guide\skin.xzp, the locator becomes
// "file://RetroGuide:/skin.xzp#skin.xur"; if not (no skin chosen, or the
// stick not ready yet) it calls xam's own builder and the Guide is untouched.
//
// Safety: nothing is changed unless every word it relies on is exactly the
// 17559 one; the change is one aligned 32-bit store (a bl), so no thread can
// run half of it. Only the next skin load is affected: xam does it once, at
// start-up, so a new skin shows after a restart.
//
// What happened is kept in memory (g_log), read over XBDM.

#include <xtl.h>
#include <stdio.h>
#include <string.h>

typedef LONG NTSTATUS;
#define NT_OK(s) ((NTSTATUS)(s) >= 0)

typedef struct { USHORT Length, MaximumLength; PCHAR Buffer; } KSTRING;
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } KUNICODE_STRING;
typedef struct { HANDLE RootDirectory; KSTRING* ObjectName; ULONG Attributes; } KOBJECT_ATTRIBUTES;
typedef struct { NTSTATUS Status; ULONG_PTR Information; } KIO_STATUS_BLOCK;
typedef struct {
    LARGE_INTEGER CreationTime, LastAccessTime, LastWriteTime, ChangeTime;
    LARGE_INTEGER AllocationSize, EndOfFile;
    ULONG FileAttributes, Pad;
} KFILE_ATTRS;

// The start of a module's loader entry (as in 360Sync).
typedef struct {
    LIST_ENTRY InLoadOrderLinks, InClosureOrderLinks, InInitializationOrderLinks;
    PVOID NtHeadersBase, ImageBase;
    DWORD SizeOfNtImage;
    KUNICODE_STRING FullDllName;
} KLDR_ENTRY;

extern "C" {
    NTSTATUS ExCreateThread(PHANDLE, DWORD, LPDWORD, PVOID, LPTHREAD_START_ROUTINE, LPVOID, DWORD);
    NTSTATUS XexGetModuleHandle(PCHAR, PHANDLE);
    VOID     RtlInitAnsiString(KSTRING*, const char*);
    LONG     ObCreateSymbolicLink(KSTRING*, KSTRING*);
    NTSTATUS NtCreateFile(PHANDLE, ACCESS_MASK, KOBJECT_ATTRIBUTES*, KIO_STATUS_BLOCK*, LARGE_INTEGER*,
                          DWORD, DWORD, DWORD, DWORD);
    NTSTATUS NtWriteFile(HANDLE, HANDLE, PVOID, PVOID, KIO_STATUS_BLOCK*, PVOID, DWORD, LARGE_INTEGER*);
    NTSTATUS NtQueryFullAttributesFile(KOBJECT_ATTRIBUTES*, KFILE_ATTRS*);
    NTSTATUS NtClose(HANDLE);
    NTSTATUS NtDeleteFile(KOBJECT_ATTRIBUTES*);
}

#define K_FILE_OVERWRITE_IF            5
#define K_FILE_SYNCHRONOUS_IO_NONALERT 0x20
#define K_FILE_NON_DIRECTORY_FILE      0x40

// --- xam.xex 2.0.17559 ------------------------------------------------------
const DWORD kXamBase = 0x815F0000, kXamSize = 0x610000;
const DWORD kCallSite = 0x816CEA2C;         // bl Builder, in the Guide's start-up work item
const DWORD kCallWord = 0x4BFFA01D;         //   = bl 0x816C8A48
const DWORD kBuilder = 0x816C8A48;          // HRESULT (HANDLE, LPCWSTR name, LPCWSTR file, LPWSTR out, DWORD len)
const DWORD kBuilderFirst = 0x7D8802A6;     //   mflr r12
const DWORD kSkinPath = 0x815FA410;         // "\SystemRoot\huduiskin.xex"
const DWORD kSkinStarted = 0x81AA1B58;      // set by the start-up work item near its end
// xam's task API, as the Guide's start-up (0x816CEBD8) uses it to run on the Guide's side.
const DWORD kTaskCreate = 0x816BA668;       // HRESULT (DWORD* task)
const DWORD kTaskSet = 0x816BA6B0;          // (DWORD task, DWORD what, fn, context, const DWORD* params)
const DWORD kTaskStart = 0x816B7B68;        // (DWORD task)
const DWORD kSkinLoad = 0x817C62C0;         // HRESULT (LPCWSTR url, LPCWSTR prefix): XuiLoadVisualFromBinary
const DWORD kFreeVisuals = 0x817C6170;      // void (LPCWSTR prefix): XuiFreeVisuals (xam ordinal 808h); NULL = all
// Scene creation (xam ordinal 357h, what hud.xex creates GuideMain.xur with): a
// wrapper - mr r8,r6 / li r7,0 / li r6,0 / b 817C47D8 - around the full version.
const DWORD kSceneCreate = 0x817C4A58;      // HRESULT (LPCWSTR base, LPCWSTR path, PVOID init, HXUIOBJ*)
const DWORD kSceneCreateEx = 0x817C47D8;    // the same with two more (0, 0) before the out pointer

// The Guide's frame (xam#hudbkgnd.xur, class HUDBkgndScene). The start-up work
// item creates it once (816929B8, right after the skin), before DashLaunch has
// started RetroGuide; Rebuild1888 makes it again.
const DWORD kFrameCreate = 0x816929B8;      // HRESULT (frame object, unused)
const DWORD kFrameInstance = 0x81A9DE68;    // the HUDBkgndScene instance (its init stores it)
const DWORD kXuiDestroy = 0x817B40D0;       // HRESULT XuiDestroyObject(HXUIOBJ)
const DWORD kXuiChildById = 0x817BD708;     // HRESULT XuiElementGetChildById(HXUIOBJ, LPCWSTR, HXUIOBJ*)

// The words around the call, as 17559 has them: the version check.
struct Word { DWORD at, value; };
const Word kExpect[] = {
    { 0x816CEA14, 0x80610050 },             // lwz r3, 80(r1)       the module
    { 0x816CEA1C, 0x38ABA6C0 },             // addi r5, r11, "skin.xur"
    { 0x816CEA20, 0x388AA684 },             // addi r4, r10, "skin"
    { 0x816CEA24, 0x38E00080 },             // li r7, 128
    { 0x816CEA28, 0x38C10060 },             // addi r6, r1, 96
    { kCallSite, kCallWord },
    { 0x816CEA30, 0x38800000 },             // li r4, 0
    { 0x816CEA34, 0x38610060 },             // addi r3, r1, 96      the locator, to the skin loader
    { kBuilder, kBuilderFirst },
    { kTaskCreate, 0x7D8802A6 },            // mflr r12
    { kTaskSet, 0x5463003C },               // rlwinm r3, r3, 0, 0, 30
    { kTaskStart, 0x3D608160 },             // lis r11, 0x8160
    { kSkinLoad, 0x7D8802A6 },              // mflr r12
    { kFreeVisuals, 0x7D8802A6 },           // mflr r12
    { kFreeVisuals + 0xC, 0x3D6081AD },     // lis r11, 0x81AD (its lock)
    { kSceneCreate, 0x7CC83378 },           // mr r8, r6
    { kSceneCreate + 4, 0x38E00000 },       // li r7, 0
    { kSceneCreate + 8, 0x38C00000 },       // li r6, 0
    { kSceneCreate + 12, 0x4BFFFD74 },      // b 817C47D8
    { kFrameCreate, 0x7D8802A6 },           // mflr r12
    { kFrameCreate + 0x24, 0x806B1544 },    // lwz r3, 81A81544 (L"hudbkgnd.xur")
    { 0x81A81544, 0x815F45BC },             //   the table entry: the file name
    { 0x816929F4, 0x48132065 },             // bl 817C4A58: made through the wrapper we watch
    { 0x81692A24, 0x4812ACE5 },             // bl XuiElementGetChildById (AppHostElementId)
    { 0x81692A5C, 0x48121675 },             // bl XuiDestroyObject (its failure path)
    { 0x81694944, 0x815D0000 },             // the class init: lwz r10, 0(r29) (the init data)
    { 0x8169494C, 0x915F000C },             //   stw r10, 12(r31): the frame object at +12
    { 0x81694950, 0x93EBDE68 },             //   stw r31, 81A9DE68: the instance
    { kXuiDestroy, 0x7D8802A6 },            // mflr r12
    { kXuiChildById, 0x7D8802A6 },          // mflr r12
};

typedef HRESULT (*BuilderFn)(HANDLE, LPCWSTR, LPCWSTR, LPWSTR, DWORD);
typedef HRESULT (*TaskCreateFn)(DWORD*);
typedef void (*TaskSetFn)(DWORD, DWORD, PVOID, PVOID, const DWORD*);
typedef void (*TaskStartFn)(DWORD);
typedef HRESULT (*SkinLoadFn)(LPCWSTR, LPCWSTR);
typedef void (*FreeVisualsFn)(LPCWSTR);
typedef HRESULT (*SceneCreateExFn)(LPCWSTR, LPCWSTR, PVOID, DWORD, DWORD, PVOID*);
typedef HRESULT (*FrameCreateFn)(DWORD, DWORD);
typedef HRESULT (*XuiDestroyFn)(PVOID);
typedef HRESULT (*XuiChildByIdFn)(PVOID, LPCWSTR, PVOID*);
const WCHAR kSkinUrl[] = L"file://RetroGuide:/skin.xzp#skin.xur";
// The system's own skin (17559's), in the same package: loaded after ours, it
// brings back the visuals only it has, while the names both have stay ours.

// The skin SlopDash chose: its folder becomes the RetroGuide: drive.
const char kGuideDevice[] = "\\Device\\Mass0\\Apps\\RetroDash\\Guide";
const char kGuideDrive[] = "\\System??\\RetroGuide:";
const char kSkinFile[] = "\\Device\\Mass0\\Apps\\RetroDash\\Guide\\skin.xzp";
// Made by SlopDash (or over XBDM while testing): the skin is loaded again.
const char kTrigger[] = "\\Device\\Mass0\\Apps\\RetroDash\\Guide\\reload";
// Blades (launch): one package, the frame, the screens, the skin and the art.
const char k1888File[] = "\\Device\\Mass0\\Apps\\RetroDash\\Guide\\blades1888.xzp";
// A new package, put in place at start-up (TakeNextPackage).
const char k1888Next[] = "\\Device\\Mass0\\Apps\\RetroDash\\Guide\\blades1888.next.xzp";
const WCHAR k1888Base[] = L"file://RetroGuide:/blades1888.xzp#";
const WCHAR k1888Skin[] = L"file://RetroGuide:/blades1888.xzp#skin.xur";
volatile LONG g_1888 = 0;           // the package is there: the 1888 Guide is on

// --- the log: kept in memory, written out by a thread once the stick is there
char g_log[32768];
volatile LONG g_logLen = 0;

void Log(const char* fmt, ...)
{
    char line[256];
    va_list a;
    va_start(a, fmt);
    int n = _vsnprintf_s(line, sizeof(line) - 2, _TRUNCATE, fmt, a);
    va_end(a);
    if (n < 0)
        n = (int)strlen(line);
    line[n++] = '\r';
    line[n++] = '\n';
    LONG at = InterlockedExchangeAdd(&g_logLen, n);
    if (at + n <= (LONG)sizeof(g_log))
        memcpy(g_log + at, line, n);
}

// The log so far, written to RetroGuide:\RetroGuide.log (whole, each time): at
// the steps a crash could follow (sign-in), so what led up to it survives.
void FlushLog()
{
    HANDLE h = CreateFileA("RetroGuide:\\RetroGuide.log", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0,
                           NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    LONG n = g_logLen;
    DWORD put = 0;
    WriteFile(h, g_log, (DWORD)(n < (LONG)sizeof(g_log) ? n : (LONG)sizeof(g_log)), &put, NULL);
    CloseHandle(h);
}

// The file's size and last write time (0 if it isn't there).
ULONGLONG FileStamp(const char* path)
{
    KSTRING name;
    RtlInitAnsiString(&name, path);
    KOBJECT_ATTRIBUTES attr = { NULL, &name, 0x40 };
    KFILE_ATTRS info;
    if (!NT_OK(NtQueryFullAttributesFile(&attr, &info)))
        return 0;
    return (ULONGLONG)info.LastWriteTime.QuadPart ^ ((ULONGLONG)info.EndOfFile.QuadPart << 40);
}

bool FileExists(const char* path, bool emptyToo = false)
{
    KSTRING name;
    RtlInitAnsiString(&name, path);
    KOBJECT_ATTRIBUTES attr = { NULL, &name, 0x40 /* case-insensitive */ };
    KFILE_ATTRS info;
    return NT_OK(NtQueryFullAttributesFile(&attr, &info)) && (emptyToo || info.EndOfFile.QuadPart > 0);
}


// The theme SlopDash starts in (written by it: game:\Guide\theme.txt, see
// src/platform/themes.cpp): the Guide follows it. Blades (launch) has its own
// package; with no theme.txt yet (an older SlopDash), the package decides.
bool Want1888()
{
    HANDLE h = CreateFileA("RetroGuide:\\theme.txt", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return FileExists(k1888File) || FileExists(k1888Next);
    char id[32] = { 0 };
    DWORD got = 0;
    ReadFile(h, id, sizeof(id) - 1, &got, NULL);
    CloseHandle(h);
    return !strcmp(id, "blades1888");
}


// --- the builder xam now calls ------------------------------------------------
volatile LONG g_calls = 0;

HRESULT RetroBuilder(HANDLE module, LPCWSTR name, LPCWSTR file, LPWSTR out, DWORD len)
{
    InterlockedIncrement(&g_calls);
    if (out && len && !g_1888 && !Want1888() && FileExists(kSkinFile))
    {
        _snwprintf_s(out, len, _TRUNCATE, L"file://RetroGuide:/skin.xzp#%s", file ? file : L"skin.xur");
        Log("Guide skin: %S", out);
        return S_OK;
    }
    Log("Guide skin: none chosen (or the stick isn't ready), the system's");
    return ((BuilderFn)kBuilder)(module, name, file, out, len);
}

// --- install ------------------------------------------------------------------
// --- loading the skin after start-up -----------------------------------------
// When DashLaunch starts RetroGuide after xam has loaded the Guide's skin (it does
// that once, at start-up), the skin is loaded again here, on the Guide's side: a
// xam task set up as the start-up's own (what 5 = function + parameters, params
// {10h, 0}), which loads ours over the system's.
// Bumped over XBDM (setmem) to load the skin again: file checks from this
// plugin's threads proved unreliable after start-up (0.4, 0.5).
volatile LONG g_reloadRequest = 0;
// Set over XBDM while testing: the Blades Guide's screens (see RetroSceneCreate).
volatile LONG g_bladesScreens = 0;

DWORD ReloadTask(PVOID)
{
    Log("task running (%u ms after start-up, thread %08X)", (unsigned)GetTickCount(), (unsigned)GetCurrentThreadId());
    // The Blades skin's visuals have names of their own (RD_..., tools/guidens.py):
    // they're added next to the system's, which stay as they are for every other
    // screen. (0.10/0.11 loaded same-named visuals over the system's, which then
    // wouldn't load again: system screens came up in 6717's look.) Loaded once per
    // start-up: a second load finds the names taken.
    HRESULT hr = ((SkinLoadFn)kSkinLoad)(kSkinUrl, NULL);
    Log("Blades skin added: %08X (%u ms)", (unsigned)hr, (unsigned)GetTickCount());
    return 0;
}

// --- Blades (launch): the frame made again -------------------------------------
// On the Guide's side (a xam task, as the start-up's own work items run):
// 1888's skin is added (its visuals named B8_..., beside 17559's), the frame
// xam made at start-up is destroyed, and xam's own frame function makes it
// again - through RetroSceneCreate, so from blades1888.xzp. xam then finds
// AppHostElementId and the rest in it itself, and the class's init records the
// new instance. Once per start-up, with the Guide closed (it is, this early).
volatile LONG g_rebuilt = 0;

// A plausible pointer: word-aligned, in xam's heap or images.
bool Pointer(DWORD p)
{
    return !(p & 3) && p >= 0x40000000 && p < 0xC0000000;
}

#include "Guide1888.inc"

DWORD Rebuild1888(PVOID)
{
    // Both live on xam's heap (0.16's first test: the instance at 781DE500).
    DWORD inst = *(volatile DWORD*)kFrameInstance;
    DWORD frame = Pointer(inst) ? *(volatile DWORD*)(inst + 12) : 0;
    Log("1888 rebuild: instance %08X, frame object %08X", (unsigned)inst, (unsigned)frame);
    // +8 is the frame's parent element: an XUI handle (small, opaque), not a pointer.
    if (!Pointer(frame) || !*(volatile DWORD*)(frame + 8))
        return 0;
    HRESULT hr = ((SkinLoadFn)kSkinLoad)(k1888Skin, NULL);
    Log("1888 skin added: %08X", (unsigned)hr);
    if (FAILED(hr))
        return 0;
    InterlockedExchange(&g_1888, 1);        // from now on xam gets 1888's scenes
    // The old frame: under the frame object's parent element (+8).
    PVOID parent = *(PVOID volatile*)(frame + 8), old = NULL;
    hr = ((XuiChildByIdFn)kXuiChildById)(parent, L"HUDRootScene", &old);
    Log("1888 old frame %p under %p: %08X", old, parent, (unsigned)hr);
    if (FAILED(hr) || !old)
        return 0;
    hr = ((XuiDestroyFn)kXuiDestroy)(old);
    Log("1888 old frame destroyed: %08X", (unsigned)hr);
    hr = ((FrameCreateFn)kFrameCreate)(frame, 0);
    Log("1888 frame made again: %08X (instance now %08X)", (unsigned)hr,
        (unsigned)*(volatile DWORD*)kFrameInstance);
    InterlockedExchange(&g_rebuilt, SUCCEEDED(hr) ? 1 : -1);
    if (SUCCEEDED(hr))
        g1888::Install();               // 1888's Guide behaviour (Guide1888.inc)
    return 0;
}

void RunTask(PVOID fn)
{
    DWORD task = 0;
    HRESULT hr = ((TaskCreateFn)kTaskCreate)(&task);
    Log("task: %08X (%08X) at %u ms", (unsigned)hr, (unsigned)task, (unsigned)GetTickCount());
    if (FAILED(hr) || !task)
        return;
    static const DWORD params[4] = { 0x10, 0, 0, 0 };
    ((TaskSetFn)kTaskSet)(task, 5, fn, NULL, params);
    ((TaskStartFn)kTaskStart)(task);
}

void RunReloadTask()
{
    DWORD task = 0;
    HRESULT hr = ((TaskCreateFn)kTaskCreate)(&task);
    Log("task: %08X (%08X) at %u ms", (unsigned)hr, (unsigned)task, (unsigned)GetTickCount());
    if (FAILED(hr) || !task)
        return;
    static const DWORD params[4] = { 0x10, 0, 0, 0 };
    ((TaskSetFn)kTaskSet)(task, 5, (PVOID)ReloadTask, NULL, params);
    ((TaskStartFn)kTaskStart)(task);
}

// A new package can't replace the one in use (xam keeps it open): it's sent as
// blades1888.next.xzp and put in place here, at start-up, before it's opened.

void TakeNextPackage()
{
    if (!FileExists(k1888Next))
        return;
    BOOL gone = DeleteFileA("RetroGuide:\\blades1888.xzp");
    BOOL moved = MoveFileA("RetroGuide:\\blades1888.next.xzp", "RetroGuide:\\blades1888.xzp");
    Log("new package: old %s, new %s (%u)", gone ? "removed" : "not removed", moved ? "in place" : "NOT MOVED",
        (unsigned)GetLastError());
}

DWORD WINAPI Starter1888(LPVOID)
{
    // The stick can take a moment to appear after start-up.
    for (int i = 0; i < 30 && !FileExists(k1888File) && !FileExists(k1888Next); i++)
        Sleep(1000);
    TakeNextPackage();
    if (!FileExists(k1888File) || !Want1888())
    {
        Log("the 1888 Guide isn't the chosen theme's (or no blades1888.xzp): the Guide stays as it is");
        return 0;
    }
    Log("Blades (launch) Guide: starting (log at %08X)", (unsigned)(DWORD)g_log);
    RunTask((PVOID)Rebuild1888);
    return 0;
}

DWORD WINAPI Reloader(LPVOID)
{
    // While the format work is being tested, nothing loads by itself: a skin
    // that crashes xam at start-up would do it at every start-up (0.6). The
    // skin is loaded when the request counter changes (over XBDM; SlopDash
    // later). File checks from here proved unreliable after start-up (0.4, 0.5).
    LONG handled = g_reloadRequest;
    Log("reload request counter at %08X, Blades screens switch at %08X", (unsigned)(DWORD)&g_reloadRequest,
        (unsigned)(DWORD)&g_bladesScreens);
    for (;;)
    {
        Sleep(1000);
        if (g_reloadRequest == handled)
            continue;
        handled = g_reloadRequest;
        Log("reload requested (%d)", (int)handled);
        RunReloadTask();
    }
}

// --- the Guide's screens -------------------------------------------------------
// hud.xex opens the Guide by creating "GuideMain.xur" from "section://@0,hud#"
// (its tabs follow, created by that scene's code). With g_bladesScreens set (over
// XBDM while testing; off at every start-up), the Blades Guide's main screen is
// created instead, from guide.xzp (tools/guidepkg.py): signed in or out. If it
// can't be, the system's is created as usual.
volatile LONG g_scenes = 0;
const WCHAR kGuideBase[] = L"file://RetroGuide:/guide.xzp#";

// Whether this base | path pair hasn't been logged yet (a small table of
// hashes: the plugin keeps no heap of its own).
bool FirstTimeSeen(LPCWSTR base, LPCWSTR path)
{
    static DWORD seen[512];
    static LONG count = 0;
    DWORD h = 2166136261u;
    for (LPCWSTR s = base ? base : L""; *s; s++)
        h = (h ^ (DWORD)*s) * 16777619u;
    h = (h ^ '|') * 16777619u;
    for (LPCWSTR s = path ? path : L""; *s; s++)
        h = (h ^ (DWORD)*s) * 16777619u;
    LONG n = count < 512 ? count : 512;
    for (LONG i = 0; i < n; i++)
        if (seen[i] == h)
            return false;
    if (count < 512)
        seen[count++] = h;
    return true;
}

bool AnyoneSignedIn()
{
    for (DWORD i = 0; i < 4; i++)
        if (XUserGetSigninState(i) != eXUserSigninState_NotSignedIn)
            return true;
    return false;
}

// A scene of one of the console's system apps: its locator names the module
// ("...<module>#<file>"), in the base or the path.
bool FromModule(LPCWSTR base, LPCWSTR path, LPCWSTR module)
{
    size_t n = wcslen(module);
    LPCWSTR in[2] = { base, path };
    for (int i = 0; i < 2; i++)
        if (in[i] && !wcsstr(in[i], L"RetroGuide:"))
            for (LPCWSTR c = in[i]; *c; c++)
                if (!_wcsnicmp(c, module, n) && c[n] == L'#')
                    return true;
    return false;
}

bool SigninModule(LPCWSTR base, LPCWSTR path)
{
    return FromModule(base, path, L"signin") || FromModule(base, path, L"createprofile");
}

HRESULT RetroSceneCreate(LPCWSTR base, LPCWSTR path, PVOID init, PVOID* scene)
{
    SceneCreateExFn create = (SceneCreateExFn)kSceneCreateEx;
    if (g_1888 && path)
    {
        // xam's Guide frame: 1888's blade. Its main screen: 1888's.
        LPCWSTR mine = NULL;
        LPCWSTR file = wcsrchr(path, L'#');
        bool own = !base && file && !wcsstr(path, L"RetroGuide:");     // xam's own section://
        if (own && !_wcsicmp(file, L"#hudbkgnd.xur"))
            mine = L"hudbkgnd.xur";
        else if (own && !_wcsicmp(file, L"#notify.xur"))
            mine = L"notify.xur";           // every notification, games included
        else if (own && !_wcsicmp(file, L"#GamerCard.xur"))
            mine = L"GamerCard.xur";        // 17559's code fills 1888's card
        else if (base && !wcscmp(base, L"section://@0,hud#") && !wcscmp(path, L"GuideMain.xur"))
            mine = AnyoneSignedIn() ? L"MainMenuSignedIn.xur" : L"MainMenuSignedOut.xur";
        else if (SigninModule(base, path))
        {
            // The console's sign-in (signin.xex, same scene names as 1888's).
            LPCWSTR name = file ? file + 1 : path;
            if (!_wcsicmp(name, L"signin1.xur"))
                mine = L"SI_signin1.xur";
            else if (!_wcsicmp(name, L"UserList.xur") || !_wcsicmp(name, L"UserListSinglePane.xur"))
                mine = L"SI_UserList.xur";
            else if (!_wcsicmp(name, L"status.xur"))
                mine = L"SI_status.xur";
            // The console's Create Profile (createprofile.xex, same scenes as 1888's).
            else if (!_wcsicmp(name, L"CreateGamerProfile.xur"))
                mine = L"CP_CreateGamerProfile.xur";
            else if (!_wcsicmp(name, L"AddXboxLive.xur"))
                mine = L"CP_AddXboxLive.xur";
            else if (!_wcsicmp(name, L"Congratulations.xur"))
                mine = L"CP_Congratulations.xur";
        }
        // The console's device selector (deviceselector.xex: section://@2,media#),
        // 1888's (its own media#: the same classes) - 17559's drew small in the
        // frame's corner, its title over the clock.
        // (Its module is in the base, the file name alone in the path: 0.42
        // looked for "#" in the path and never matched.)
        else if (FromModule(base, path, L"media"))
        {
            LPCWSTR name = file ? file + 1 : path;
            if (!_wcsicmp(name, L"DeviceSelector.xur"))
                mine = L"DS_DeviceSelector.xur";
            else if (!_wcsicmp(name, L"DeviceFull.xur"))
                mine = L"DS_DeviceFull.xur";
        }
        if (mine)
        {
            HRESULT hr = create(k1888Base, mine, init, 0, 0, scene);
            if (InterlockedIncrement(&g_scenes) <= 400 || SigninModule(base, path))
                Log("1888 Guide: %S -> %08X", mine, (unsigned)hr);
            if (SigninModule(base, path))
                FlushLog();
            if (SUCCEEDED(hr))
                return hr;
        }
    }
    if (g_bladesScreens && base && path && !wcscmp(base, L"section://@0,hud#") && !wcscmp(path, L"GuideMain.xur"))
    {
        LPCWSTR mine = AnyoneSignedIn() ? L"MainMenuSignedIn.xur" : L"MainMenuSignedOut.xur";
        HRESULT hr = create(kGuideBase, mine, init, 0, 0, scene);
        Log("Blades Guide: %S -> %08X", mine, (unsigned)hr);
        if (SUCCEEDED(hr))
            return hr;
    }
    HRESULT hr = create(base, path, init, 0, 0, scene);
    // Every scene the console makes, each name once (a count cap filled up
    // over a long session and the exit message box went unseen, 0.43).
    if (FirstTimeSeen(base, path) || SigninModule(base, path))
        Log("scene %S | %S -> %08X", base ? base : L"-", path ? path : L"-", (unsigned)hr);
    if (SigninModule(base, path))
        FlushLog();
    return hr;
}

bool Branch(DWORD at, PVOID to, bool link)
{
    LONG offset = (LONG)((DWORD)to - at);
    if (offset < -0x2000000 || offset >= 0x2000000)
        return false;
    *(volatile DWORD*)at = (link ? 0x48000001 : 0x48000000) | ((DWORD)offset & 0x03FFFFFC);
    __dcbst(0, (void*)at);
    __sync();
    __emit(0x4C00012C);                     // isync
    return true;
}

bool Is17559Xam()
{
    HANDLE h = NULL;
    if (!NT_OK(XexGetModuleHandle("xam.xex", &h)) || !h)
        return false;
    const KLDR_ENTRY* e = (const KLDR_ENTRY*)h;
    if ((DWORD)e->ImageBase != kXamBase || e->SizeOfNtImage != kXamSize)
    {
        Log("xam at %08X size %08X: not 17559's", (unsigned)(DWORD)e->ImageBase, (unsigned)e->SizeOfNtImage);
        return false;
    }
    for (size_t i = 0; i < ARRAYSIZE(kExpect); i++)
        if (*(const DWORD*)kExpect[i].at != kExpect[i].value)
        {
            Log("xam %08X is %08X, not %08X: not 17559's", (unsigned)kExpect[i].at,
                (unsigned)*(const DWORD*)kExpect[i].at, (unsigned)kExpect[i].value);
            return false;
        }
    if (memcmp((const void*)kSkinPath, "\\SystemRoot\\huduiskin.xex", 26) != 0)
    {
        Log("xam's skin path isn't 17559's");
        return false;
    }
    return true;
}

void Install()
{
    if (!Is17559Xam())
    {
        Log("not system 17559: the Guide is left as it is");
        return;
    }
    KSTRING link, device;
    RtlInitAnsiString(&link, kGuideDrive);
    RtlInitAnsiString(&device, kGuideDevice);
    LONG s = ObCreateSymbolicLink(&link, &device);
    Log("RetroGuide: -> %s: %08X", kGuideDevice, (unsigned)s);
    if (!NT_OK(s))
        return;
    // SlopDash's cache (the profiles' gamerscore and pictures, for the Guide's gamer card).
    KSTRING cacheLink, cacheDevice;
    RtlInitAnsiString(&cacheLink, "\\System??\\RetroDashCache:");
    RtlInitAnsiString(&cacheDevice, "\\Device\\Mass0\\Apps\\RetroDash\\cache");
    Log("RetroDashCache: %08X", (unsigned)ObCreateSymbolicLink(&cacheLink, &cacheDevice));

    LONG offset = (LONG)((DWORD)RetroBuilder - kCallSite);
    if (offset < -0x2000000 || offset >= 0x2000000)
    {
        Log("RetroBuilder at %08X is out of branch range of %08X: not installed", (unsigned)(DWORD)RetroBuilder,
            (unsigned)kCallSite);
        return;
    }
    bool late = *(volatile DWORD*)kSkinStarted != 0;
    if (late)
        Log("the Guide's skin was already loaded before RetroGuide: it loads again on request");
    DWORD word = 0x48000001 | ((DWORD)offset & 0x03FFFFFC);     // bl RetroBuilder
    *(volatile DWORD*)kCallSite = word;
    __dcbst(0, (void*)kCallSite);
    __sync();
    __emit(0x4C00012C);                     // isync
    Log("installed: %08X = %08X (bl %08X)", (unsigned)kCallSite, (unsigned)word, (unsigned)(DWORD)RetroBuilder);
    // One word: the wrapper's first instruction becomes a branch to ours, which
    // calls the full version itself (so nothing of the original is lost).
    bool watched = Branch(kSceneCreate, (PVOID)RetroSceneCreate, false);
    Log("scene creation watched: %s", watched ? "yes" : "NO (out of range)");
    if (watched)
    {
        HANDLE t = NULL;
        if (NT_OK(ExCreateThread(&t, 0, NULL, NULL, Starter1888, NULL, 2)) && t)
            CloseHandle(t);
    }
    if (late)
    {
        HANDLE h = NULL;
        if (NT_OK(ExCreateThread(&h, 0, NULL, NULL, Reloader, NULL, 2)) && h)
            CloseHandle(h);
    }
}


extern "C" BOOL WINAPI DllMain(HANDLE, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    Log("RetroGuide 0.47 (for system 2.0.17559)");
    // Synchronously: the change has to be in before the Guide's start-up runs.
    Install();
    // No log file: a thread writing it to the stick got stuck in the file
    // system (0.4-0.8) holding its lock, and froze the Guide once it read the
    // signed-in profile. The log stays in memory (g_log), read over XBDM.
    return TRUE;
}
