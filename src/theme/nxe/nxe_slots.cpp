// 9199's slot scenes, rebuilt (see nxe_slots.h). Addresses are in the user's
// 2.0.9199 dash.xex (load address 92000000), read 2026-11-04 with the XDK's
// own disassembler (dumpbin /disasm on the decrypted image, its sections'
// raw offsets set to their addresses).
//
// Each slot class is registered at 922DEAD0.. on XuiScene (its name at
// 92029CA0..; the object proc 9213D298 calls the C++ object's vtable slot 1,
// the message handler). They share a base (constructor 922E25C8, vtable
// 9202A264): +4 the scene, +8 a background brush, +C an icon brush.
//   - Slot_SetImages (922E23C0 / 922E2468): both brushes from slots.xzp
//     (9220AA60 on "section://...,slots#<file>").
//   - XM_GET_SOURCE_IMAGE (922E2588): iData 0 gives the background, 20 and 21
//     the icon (the scenes' imgIcon and reflection presenters); hBrush (+14)
//     and bDirty (+C) set, the message handled.
//   - XM_DESTROY (922E2538): both brushes destroyed.
//   - kNxeSlotFocus / KillFocus: the Focus timelines (922E28C8, 922E25F0).
// The strings a slot shows come from dashcomm#dashStrings.xus by index
// (921F60E0 -> 921F6088), read from the user's pack at run time.

#include "theme/nxe/nxe_slots.h"

#include <xtl.h>
#include <xui.h>
#include <xuiapp.h>
#include <string>
#include <vector>

#include "core/library.h"
#include "core/stfs.h"
#include "platform/achievements.h"
#include "platform/fetcher.h"
#include "platform/launcher.h"
#include "platform/log.h"
#include "platform/resources.h"
#include "platform/scanner.h"

// A kernel export the XDK headers don't declare.
extern "C" VOID HalSendSMCMessage(PVOID command, PVOID reply);     // 16-byte buffers

namespace {

// --- Shared pieces ---------------------------------------------------------------

HXUIBRUSH SlotsBrush(const wchar_t* file)
{
    std::wstring base;
    HXUIBRUSH brush = NULL;
    if (!file || !PackageLocator(L"slots", base))
        return NULL;
    HRESULT hr = XuiCreateTextureBrush((base + file).c_str(), &brush);
    if (FAILED(hr))
    {
        Log("nxe slots: %S: %08X", file, (unsigned)hr);
        return NULL;
    }
    return brush;
}

void DestroyBrush(HXUIBRUSH& brush)
{
    if (brush)
        XuiDestroyBrush(brush);
    brush = NULL;
}

// 92487DA8: the named frames found (9218A558, XuiElementFindNamedFrame) and
// played from the first to the second (9218A4F8, XuiElementPlayTimeline: no
// loop, recurse as given).
void PlayNamedFrames(HXUIOBJ obj, const wchar_t* start, const wchar_t* end, BOOL recurse)
{
    int a = 0, b = 0;
    XuiElementFindNamedFrame(obj, start, &a);
    XuiElementFindNamedFrame(obj, end, &b);
    XuiElementPlayTimeline(obj, a, a, b, FALSE, recurse);
}

// 921F60E0: dashcomm#dashStrings.xus, string n ("" if the table isn't there).
const wchar_t* DashString(DWORD n)
{
    static HXUISTRINGTABLE table = NULL;
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        std::wstring base;
        HRESULT hr = E_FAIL;
        if (PackageLocator(L"dashcomm", base))
            hr = XuiLoadStringTableFromFile((base + L"dashStrings.xus").c_str(), &table);
        Log("nxe slots: dashStrings.xus %08X", (unsigned)hr);
    }
    const wchar_t* s = table ? XuiLookupStringTableByIndex(table, n) : NULL;
    return s ? s : L"";
}

// The first signed-in profile. 9199 asks for its active user (the global at
// 92800DF8: +148 set, else +12C; 921F6D58 -> XamUserGetXUID); SlopDash has no
// active user of its own, so the first one signed in stands for it.
DWORD SignedInUser()
{
    for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
        if (XUserGetSigninState(i) != eXUserSigninState_NotSignedIn)
            return i;
    return XUSER_INDEX_NONE;
}

XUID UserXuid()
{
    DWORD user = SignedInUser();
    XUID xuid = 0;
    if (user == XUSER_INDEX_NONE || FAILED(XUserGetXUID(user, &xuid)))
        return 0;
    return xuid;
}

// The library game with this title ID (its index in Games()), or -1.
int LibraryGame(unsigned titleId)
{
    const std::vector<library::Game>& games = Games();
    for (size_t i = 0; i < games.size(); i++)
        if (games[i].titleId == titleId)
            return (int)i;
    return -1;
}

// 921FEBF0 (title ID, size, &brush): the title's box art, which 9199 keeps
// from Xbox LIVE. SlopDash's is the fetcher's front cover of the library game.
HXUIBRUSH BoxArtBrush(unsigned titleId)
{
    int game = LibraryGame(titleId);
    if (game < 0)
        return NULL;
    std::wstring cover = CoverLocator((size_t)game);
    HXUIBRUSH brush = NULL;
    if (cover.empty() || FAILED(XuiCreateTextureBrush(cover.c_str(), &brush)))
        return NULL;
    return brush;
}

// --- The base -------------------------------------------------------------------

class CSlotScene : public CXuiSceneImpl
{
public:
    CSlotScene() : m_bg(NULL), m_icon(NULL) {}

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_INIT(OnInit)
        XUI_ON_XM_DESTROY(OnDestroy)
        XUI_ON_XM_GET_SOURCE_TEXT(OnGetSourceText)
        XUI_ON_XM_GET_SOURCE_IMAGE(OnGetSourceImage)
        XUI_ON_XM_TIMER(OnTimer)
        XUI_ON_XM_KEYDOWN(OnKeyDown)
        XUI_ON_MESSAGE(kNxeSlotFocus, OnFocus)
        XUI_ON_MESSAGE(kNxeSlotKillFocus, OnKillFocus)
    XUI_END_MSG_MAP()

protected:
    HXUIBRUSH m_bg, m_icon;

    // Most slots set their scene's text to the epix slot's description first
    // (922CF0E0 is XuiControlSetText: 922E2630 builds XM_SET_SOURCE_TEXT, sent
    // to XuiGetOuter, 92179548).
    static const NxeSlotInit* Init(XUIMessageInit* msg)
    {
        return msg ? (const NxeSlotInit*)msg->pvInitData : NULL;
    }
    void SetDescription(XUIMessageInit* msg)
    {
        const NxeSlotInit* init = Init(msg);
        if (init && init->description)
            XuiControlSetText(m_hObj, init->description);
    }
    void SetImages(const wchar_t* bg, const wchar_t* icon)
    {
        m_bg = SlotsBrush(bg);
        m_icon = SlotsBrush(icon);
    }

    virtual HRESULT OnInit(XUIMessageInit*, BOOL&) { return S_OK; }
    virtual HRESULT OnDestroy()
    {
        DestroyBrush(m_bg);
        DestroyBrush(m_icon);
        return S_OK;
    }
    virtual HRESULT OnGetSourceText(XUIMessageGetSourceText*, BOOL&) { return S_OK; }
    virtual HRESULT OnGetSourceImage(XUIMessageGetSourceImage* data, BOOL& handled)
    {
        return BaseSourceImage(data, handled);
    }
    virtual HRESULT OnTimer(XUIMessageTimer*, BOOL&) { return S_OK; }
    virtual HRESULT OnKeyDown(XUIMessageInput*, BOOL&) { return S_OK; }

    // 922E2588.
    HRESULT BaseSourceImage(XUIMessageGetSourceImage* data, BOOL& handled)
    {
        HXUIBRUSH brush = NULL;
        if (data->iData == 0)
            brush = m_bg;
        else if (data->iData >= 20 && data->iData <= 21)
            brush = m_icon;
        else
            return S_OK;
        data->hBrush = brush;
        data->bDirty = TRUE;
        handled = TRUE;
        return S_OK;
    }

    HRESULT OnFocus(XUIMessage*)
    {
        PlayNamedFrames(m_hObj, L"Focus", L"EndFocus", FALSE);
        return S_OK;
    }
    HRESULT OnKillFocus(XUIMessage*)
    {
        PlayNamedFrames(m_hObj, L"KillFocus", L"EndKillFocus", FALSE);
        return S_OK;
    }
};

// --- MusicSlotScene, PhotosSlotScene ----------------------------------------------
// Registered at 922DF124 / 922DF1BC; the base with their own vtables
// (92029DBC, 92029DC4), handlers 922DE138 / 922DE1B8: XM_INIT (922E2680 /
// 922E26D0) sets the description, then the images; everything else is the
// base's. Their A press is the epix slot's (EcNavToMusicLibrary,
// EcNavToPictureLibrary), not the scene's.
class CMusicSlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CMusicSlot, L"MusicSlotScene", XUI_CLASS_SCENE)
protected:
    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        SetDescription(msg);
        SetImages(L"Music.jpg", L"icon_musiclib.png");
        return S_OK;
    }
};

class CPhotosSlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CPhotosSlot, L"PhotosSlotScene", XUI_CLASS_SCENE)
protected:
    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        SetDescription(msg);
        SetImages(L"Photos.jpg", L"icon_picturelib.png");
        return S_OK;
    }
};

// --- MediaCenterSlotScene ---------------------------------------------------------
// Registered at 922DEED4 (vtable 9202A25C, handler 922E2248). XM_INIT
// (922E2188) keeps description and description2 (+10, +14: 922F1848 copies a
// string) and sets wmc_logo.png on BlankGreen.jpg. XM_GET_SOURCE_TEXT
// (922E2280): iData 0 the description, 1 description2, when set.
class CMediaCenterSlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CMediaCenterSlot, L"MediaCenterSlotScene", XUI_CLASS_SCENE)
protected:
    std::wstring m_text[2];
    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        const NxeSlotInit* init = Init(msg);
        if (init)
        {
            m_text[0] = init->description ? init->description : L"";
            m_text[1] = init->description2 ? init->description2 : L"";
        }
        SetImages(L"BlankGreen.jpg", L"wmc_logo.png");
        return S_OK;
    }
    HRESULT OnGetSourceText(XUIMessageGetSourceText* data, BOOL& handled)
    {
        if (data->iData < 0 || data->iData > 1 || m_text[data->iData].empty())
            return S_OK;
        data->szText = m_text[data->iData].c_str();
        handled = TRUE;
        return S_OK;
    }
};

// --- SettingsSlotScene -------------------------------------------------------------
// Registered at 922DED0C (vtable 9202A16C, handler 922E1430). XM_INIT
// (922E12A8): the description; the device list (921411C0) kept at +10 and a
// timer, 100 every 5000 ms; icon_settings.png on TrayBackground.jpg.
// Timer 100 (922E1328): of the devices that are there (+100) and not flagged
// (+104 bits 5, 6), the one with the most free space (+1DC plus the 64-bit
// +110), then dashStrings 100 ("%s free") formatted into +14 (64 characters).
// XM_GET_SOURCE_TEXT iData 1 gives it.
// What 9199 formats into %s is that device record's first field: what the
// field holds isn't read yet (open). Here it's the free space as SlopDash's
// storage screen writes sizes, of HDD and USB.
class CSettingsSlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CSettingsSlot, L"SettingsSlotScene", XUI_CLASS_SCENE)
protected:
    wchar_t m_free[64];
    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        m_free[0] = 0;
        SetDescription(msg);
        XuiSetTimer(m_hObj, 100, 5000);
        SetImages(L"TrayBackground.jpg", L"icon_settings.png");
        return S_OK;
    }
    HRESULT OnTimer(XUIMessageTimer* data, BOOL&)
    {
        if (data->nId != 100)
            return S_OK;
        static const char* const kDrives[] = { "hdd:\\", "usb:\\" };
        ULONGLONG best = 0;
        bool any = false;
        for (int i = 0; i < 2; i++)
        {
            ULARGE_INTEGER avail, total, free;
            if (GetDiskFreeSpaceExA(kDrives[i], &avail, &total, &free) && (!any || free.QuadPart > best))
            {
                best = free.QuadPart;
                any = true;
            }
        }
        m_free[0] = 0;
        if (any)
        {
            wchar_t size[32];
            if (best >= 1024ull * 1024 * 1024)
                swprintf_s(size, L"%.1f GB", best / (1024.0 * 1024 * 1024));
            else
                swprintf_s(size, L"%.1f MB", best / (1024.0 * 1024));
            swprintf_s(m_free, DashString(100), size);
        }
        return S_OK;
    }
    HRESULT OnGetSourceText(XUIMessageGetSourceText* data, BOOL& handled)
    {
        if (data->iData != 1)
            return S_OK;
        data->szText = m_free;
        handled = TRUE;
        return S_OK;
    }
};

// --- VideoSlotScene ---------------------------------------------------------------
// Registered at 922DEE3C (vtable 9202A1FC, handler 922E2088). XM_INIT
// (922E1EE0): the description, +218 the init's first word, the device list
// and timer 100 every 5000 ms, icon_videolib.png on Videos.jpg. Timer 100
// (922E1F60) picks the newest of the console's video downloads (content types
// 90000h and C0000h, by the 64-bit time at +150) to show: that part is
// Marketplace content SlopDash doesn't have, and isn't rebuilt (open).
class CVideoSlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CVideoSlot, L"VideoSlotScene", XUI_CLASS_SCENE)
protected:
    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        SetDescription(msg);
        SetImages(L"Videos.jpg", L"icon_videolib.png");
        return S_OK;
    }
};

// --- GamesSlotScene ---------------------------------------------------------------
// Registered at 922DEBDC (72 bytes, constructor 922E0830, vtable 9202A0C8,
// handler 922E0D60). Fields: +10 iconReflection, +14 imgIcon, +18 the user's
// XUID, +20 their index, +24 the init's first word, +28..+30 three box-art
// brushes, +34..+3C their title IDs, +40 the content list, +44 a notification
// listener.
//   - XM_INIT (922E0C50): the two elements (922E0978); the description; the
//     listener (XamNotifyCreateListenerInternal 1, 1, 5) and the content list;
//     the user checked (922E09E0); timer 100 every 500 ms; icon_gamelib.png
//     on Games.jpg.
//   - The user check (922E09E0, timer 100): when the active user's XUID has
//     changed, or a sign-in notification came (8000000Dh or 0Bh), the two
//     elements are shown again and, if the user is signed in, timer 200 (100
//     ms) starts (922E08A0).
//   - Timer 200 (922E0AA0): the profile's played titles (921FD480), most
//     recent first; for each, until 3 are found: titles whose ID starts 584Ah
//     are skipped; a title counts if the console has it as content of type
//     D0000h, 7000h, 4000h or 5000h (the content list's 512-byte records:
//     +13C title ID, +0 type). Each one found gets a timer 300 + n (100 ms).
//     The old brushes are destroyed; timer 200 stops.
//   - Timer 300 + n (922E08F8): box art n (921FEBF0, size 1) into +28 + 4n; if
//     it loads, its timer stops and the icon and its reflection are hidden.
//   - XM_GET_SOURCE_IMAGE: iData 11..13 (BoxArt1..3) give box art 1..3
//     (handled even when there's none); the rest is the base's.
// Here the played titles are the profile's own list (achievements.h,
// LoadAchievements), and "on the console" is SlopDash's library (any of its
// games with that title ID). The A press is the epix slot's
// (EcNavToGamesLibrary: nxe_library.h).
class CGamesSlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CGamesSlot, L"GamesSlotScene", XUI_CLASS_SCENE)
    CGamesSlot() : m_reflection(NULL), m_iconElement(NULL), m_xuid(0)
    {
        for (int i = 0; i < 3; i++)
        {
            m_art[i] = NULL;
            m_title[i] = 0;
        }
    }
protected:
    HXUIOBJ m_reflection, m_iconElement;
    XUID m_xuid;
    HXUIBRUSH m_art[3];
    unsigned m_title[3];

    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        XuiElementGetChildById(m_hObj, L"iconReflection", &m_reflection);
        XuiElementGetChildById(m_hObj, L"imgIcon", &m_iconElement);
        SetDescription(msg);
        m_xuid = (XUID)-1;
        CheckUser();
        XuiSetTimer(m_hObj, 100, 500);
        SetImages(L"Games.jpg", L"icon_gamelib.png");
        return S_OK;
    }
    void ShowIcon(BOOL show)
    {
        if (m_reflection)
            XuiElementSetShow(m_reflection, show);
        if (m_iconElement)
            XuiElementSetShow(m_iconElement, show);
    }
    // 922E09E0. (SlopDash's sign-in changes show as a new XUID; the
    // notifications aren't listened to.)
    void CheckUser()
    {
        XUID xuid = UserXuid();
        if (xuid == m_xuid)
            return;
        m_xuid = xuid;
        ShowIcon(TRUE);
        if (xuid)
            XuiSetTimer(m_hObj, 200, 100);
    }
    void FindRecent()
    {
        int found = 0;
        AchievementData data;
        if (m_xuid && LoadAchievements(m_xuid, data, true))
            for (size_t i = 0; i < data.titles.size() && found < 3; i++)
            {
                unsigned id = data.titles[i].info.titleId;
                if ((id >> 16) == 0x584A || LibraryGame(id) < 0)
                    continue;
                m_title[found++] = id;
            }
        for (int i = 0; i < found; i++)
            XuiSetTimer(m_hObj, 300 + i, 100);
        for (int i = 0; i < 3; i++)
            DestroyBrush(m_art[i]);
        XuiKillTimer(m_hObj, 200);
    }
    void LoadArt(int n)
    {
        m_art[n] = BoxArtBrush(m_title[n]);
        if (!m_art[n])
            return;
        XuiKillTimer(m_hObj, 300 + n);
        ShowIcon(FALSE);
    }
    HRESULT OnTimer(XUIMessageTimer* data, BOOL&)
    {
        if (data->nId == 100)
            CheckUser();
        else if (data->nId == 200)
            FindRecent();
        else if (data->nId >= 300 && data->nId <= 302)
            LoadArt(data->nId - 300);
        return S_OK;
    }
    HRESULT OnGetSourceImage(XUIMessageGetSourceImage* data, BOOL& handled)
    {
        if (data->iData >= 11 && data->iData <= 13)
        {
            data->hBrush = m_art[data->iData - 11];
            data->bDirty = TRUE;
            handled = TRUE;
            return S_OK;
        }
        return BaseSourceImage(data, handled);
    }
    HRESULT OnDestroy()
    {
        for (int i = 0; i < 3; i++)
            DestroyBrush(m_art[i]);
        return CSlotScene::OnDestroy();
    }
};

// --- TraySlotScene ----------------------------------------------------------------
// Registered at 922DEDA4 (1088 bytes, constructor 922E1908, vtable 9202A1C0,
// handler 922E1D90). Fields: +10 animations, +14 iconReflection, +18
// imgIcon, +1C the disc's title ID, +20 the init's word, +24 the disc's own
// slot art, +28 DiscIcon.png, +2C the disc's box art, +30 its text (260).
// The disc comes from xam (export 419: its kind and title ID) and the dash's
// disc reader (921FF2C0: 184 bytes; +18 the title's name, +98 / +9C the
// address and size of NXEART:\nxeslot.jpg, read from \Device\CdRom0\NXEArt,
// 920160C8..920160F8).
// Kinds, as 9199's strings for them show: 0 and FFFEh none, 1 an Xbox 360
// game, 2 an Xbox game, 3 unplayable, 4-6 video, 7 an audio CD, 8 mixed.
//   - XM_INIT (922E1CC8): the elements (922E1C48); the init's word kept and
//     Focus played when it's set; +28 = DiscIcon.png; icon_disc.png on
//     TrayBackground.jpg.
//   - XM_GET_SOURCE_TEXT iData 0 (922E1968 -> 922E1720), by kind: none, by
//     the tray (XGetTrayState): closing 123, open 122, opening 130, reading
//     132, else 129; a game: "Play %s" (131) with its name, or 137 without
//     one; 3 and other kinds 133; 4-6 128; 7 120 (121 while it plays); 8 124.
//     (It also sets the legend, 922C3BC8: A 97 "Select" unless mixed, X 125
//     "Eject" with a disc, Y 126 "Game Details" for a 360 game. That's the
//     strip's legend and isn't done here: open.)
//   - XM_GET_SOURCE_IMAGE (922E19C0): a new title ID drops the disc's
//     brushes. For a 360 game: iData 1 the disc's slot art if it has one
//     (else DiscIcon.png); iData 0 its box art (921FEBF0 size 2), when there
//     is one. The icon, its reflection and the animations are hidden while
//     one of those is given. Otherwise the base's.
//   - XM_KEYDOWN (922E1B68): A, START (5814h) and FAh (922E15A8): no disc
//     opens the tray, or closes it while open or opening
//     (HalOpenCloseODDTray); kinds 1, 2 and 5 start the disc (921F68C0); 3
//     shows a message (84, 134, 135); 7 plays the CD. Y for a 360 game opens
//     arcade#TitleDetailsRomeScene for it; X is 922E16D0 (not read yet).
// Here the drive is looked at as the 1888 theme does (dvd:\default.xex,
// default.xbe, VIDEO_TS), on a thread of its own; its art is the disc's own
// NXEArt package (core/stfs); a game disc starts through LaunchGame.
// Not rebuilt: audio CDs, DVD video playback, Y and X (open).
enum { kDiscNone = 0, kDisc360 = 1, kDiscXbox = 2, kDiscUnplayable = 3, kDiscVideo = 4, kDiscMixed = 8 };

struct DiscState
{
    int kind;
    bool reading;
    unsigned titleId;
    std::wstring name;
    std::vector<unsigned char> slotArt;     // nxeslot.jpg
    BYTE tray;                              // the SMC's: 60h open, 62h closed, 63h closing, 64h opening
};

CRITICAL_SECTION g_discLock;
DiscState g_disc;
volatile LONG g_discSerial = 0;
volatile LONG g_discThread = 0;

BYTE SmcTrayState()
{
    BYTE ask[16] = { 0x0A }, state[16] = { 0 };
    HalSendSMCMessage(ask, state);
    return state[0] == 0x0A ? state[1] : 0;
}

bool ReadWhole(const char* path, std::vector<unsigned char>& out, DWORD limit)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD size = GetFileSize(h, NULL), got = 0;
    bool ok = size > 0 && size <= limit;
    if (ok)
    {
        out.resize(size);
        ok = ReadFile(h, &out[0], size, &got, NULL) && got == size;
    }
    CloseHandle(h);
    return ok;
}

void LookAtDisc(DiscState& d)
{
    d.kind = kDiscNone;
    d.reading = false;
    d.titleId = 0;
    d.name.clear();
    d.slotArt.clear();
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("dvd:\\*", &fd);
    if (h == INVALID_HANDLE_VALUE)
    {
        d.reading = GetLastError() == ERROR_NOT_READY;
        return;
    }
    FindClose(h);
    std::vector<unsigned char> data;
    if (GetFileAttributesA("dvd:\\default.xex") != (DWORD)-1)
    {
        d.kind = kDisc360;
        library::Game g;
        if (ReadWhole("dvd:\\default.xex", data, 32 * 1024 * 1024) && library::ReadXex(&data[0], data.size(), g))
        {
            d.titleId = g.titleId;
            d.name = g.name;
        }
        std::vector<unsigned char> art;
        if (ReadWhole("dvd:\\NXEArt", art, 16 * 1024 * 1024))
            stfs::ReadFile(&art[0], art.size(), "nxeslot.jpg", d.slotArt);
        Log("nxe tray: 360 game %08X \"%S\", slot art %u bytes", d.titleId, d.name.c_str(), (unsigned)d.slotArt.size());
    }
    else if (GetFileAttributesA("dvd:\\default.xbe") != (DWORD)-1)
        d.kind = kDiscXbox;
    else if (GetFileAttributesA("dvd:\\VIDEO_TS") != (DWORD)-1)
        d.kind = kDiscVideo;
    else
        d.kind = kDiscMixed;
}

DWORD WINAPI DiscThread(LPVOID)
{
    BYTE was = 0xFF;
    bool settled = false;
    for (;;)
    {
        BYTE tray = SmcTrayState();
        if (tray != was || !settled)
        {
            DiscState d;
            if (tray == 0x62)
                LookAtDisc(d);
            else
            {
                d.kind = kDiscNone;
                d.reading = false;
                d.titleId = 0;
            }
            settled = tray != 0x62 || !d.reading;
            d.tray = tray;
            EnterCriticalSection(&g_discLock);
            g_disc = d;
            LeaveCriticalSection(&g_discLock);
            InterlockedIncrement(&g_discSerial);
            was = tray;
        }
        Sleep(1000);
    }
}

void StartDiscThread()
{
    if (InterlockedExchange(&g_discThread, 1))
        return;
    InitializeCriticalSection(&g_discLock);
    g_disc.kind = kDiscNone;
    g_disc.reading = false;
    g_disc.titleId = 0;
    g_disc.tray = 0;
    HANDLE t = CreateThread(NULL, 0, DiscThread, NULL, 0, NULL);
    if (t)
        CloseHandle(t);
}

class CTraySlot : public CSlotScene
{
public:
    XUI_IMPLEMENT_CLASS(CTraySlot, L"TraySlotScene", XUI_CLASS_SCENE)
    CTraySlot() : m_owner(0), m_title((unsigned)-1), m_slotArt(NULL), m_discIcon(NULL), m_boxArt(NULL)
    {
        m_animations = m_reflection = m_iconElement = NULL;
        m_text[0] = 0;
    }
protected:
    HXUIOBJ m_animations, m_reflection, m_iconElement;
    DWORD m_owner;
    unsigned m_title;
    HXUIBRUSH m_slotArt, m_discIcon, m_boxArt;
    std::vector<unsigned char> m_slotJpeg;      // XuiCreateTextureBrushFromMemory's bytes, kept with the brush
    wchar_t m_text[260];

    static DiscState Disc()
    {
        EnterCriticalSection(&g_discLock);
        DiscState d = g_disc;
        LeaveCriticalSection(&g_discLock);
        return d;
    }
    HRESULT OnInit(XUIMessageInit* msg, BOOL&)
    {
        StartDiscThread();
        XuiElementGetChildById(m_hObj, L"animations", &m_animations);
        XuiElementGetChildById(m_hObj, L"iconReflection", &m_reflection);
        XuiElementGetChildById(m_hObj, L"imgIcon", &m_iconElement);
        const NxeSlotInit* init = Init(msg);
        if (init && init->owner)
        {
            m_owner = *init->owner;
            PlayNamedFrames(m_hObj, L"Focus", L"EndFocus", FALSE);
        }
        m_discIcon = SlotsBrush(L"DiscIcon.png");
        SetImages(L"TrayBackground.jpg", L"icon_disc.png");
        return S_OK;
    }
    HRESULT OnDestroy()
    {
        DestroyBrush(m_boxArt);
        DestroyBrush(m_slotArt);
        DestroyBrush(m_discIcon);
        return CSlotScene::OnDestroy();
    }
    // 922E1720.
    const wchar_t* Text()
    {
        DiscState d = Disc();
        switch (d.kind)
        {
        case kDiscNone:
            if (d.tray == 0x63)
                return DashString(123);
            if (d.tray == 0x60)
                return DashString(122);
            if (d.tray == 0x64)
                return DashString(130);
            if (d.reading)
                return DashString(132);
            return DashString(129);
        case kDisc360:
        case kDiscXbox:
            if (d.name.empty())
                return DashString(137);
            swprintf_s(m_text, DashString(131), d.name.c_str());
            return m_text;
        case kDiscVideo:
            return DashString(128);
        case kDiscMixed:
            return DashString(124);
        }
        return DashString(133);
    }
    HRESULT OnGetSourceText(XUIMessageGetSourceText* data, BOOL& handled)
    {
        if (data->iData != 0)
            return S_OK;
        data->szText = Text();
        handled = TRUE;
        return S_OK;
    }
    void Show(BOOL show)
    {
        HXUIOBJ e[3] = { m_animations, m_reflection, m_iconElement };
        for (int i = 0; i < 3; i++)
            if (e[i])
                XuiElementSetShow(e[i], show);
    }
    HRESULT OnGetSourceImage(XUIMessageGetSourceImage* data, BOOL& handled)
    {
        DiscState d = Disc();
        if (d.titleId != m_title)
        {
            DestroyBrush(m_boxArt);
            DestroyBrush(m_slotArt);
            m_title = d.titleId;
        }
        if (d.kind == kDisc360 && data->iData == 1)
        {
            if (!m_slotArt && !d.slotArt.empty())
            {
                m_slotJpeg = d.slotArt;
                XuiCreateTextureBrushFromMemory(&m_slotJpeg[0], m_slotJpeg.size(), &m_slotArt);
            }
            data->hBrush = m_slotArt && !m_boxArt ? m_slotArt : m_discIcon;
            data->bDirty = TRUE;
            handled = TRUE;
            return S_OK;
        }
        if (d.kind == kDisc360 && data->iData == 0)
        {
            if (!m_boxArt)
                m_boxArt = BoxArtBrush(d.titleId);
            if (m_boxArt)
            {
                data->hBrush = m_boxArt;
                data->bDirty = TRUE;
                handled = TRUE;
            }
            Show(!handled);
            if (handled)
                return S_OK;
        }
        return BaseSourceImage(data, handled);
    }
    // 922E15A8.
    void Press()
    {
        DiscState d = Disc();
        if (d.kind == kDiscNone)
        {
            bool open = d.tray == 0x60 || d.tray == 0x64;
            Log("nxe tray: %s the tray", open ? "closing" : "opening");
            BYTE move[16] = { 0x8B, (BYTE)(open ? 0x62 : 0x60) };
            HalSendSMCMessage(move, NULL);      // 0x8B sends no reply (the 1888 theme's 0.0.111)
        }
        else if (d.kind == kDisc360 || d.kind == kDiscXbox)
        {
            library::Game g;
            g.kind = d.kind == kDisc360 ? library::kXbox360 : library::kXboxOriginal;
            g.titleId = d.titleId;
            g.name = d.name;
            g.path = d.kind == kDisc360 ? "dvd:\\default.xex" : "dvd:\\default.xbe";
            LaunchGame(g);
        }
        else
            Log("nxe tray: A on disc kind %d: not rebuilt", d.kind);
    }
    HRESULT OnKeyDown(XUIMessageInput* input, BOOL& handled)
    {
        DWORD key = input->dwKeyCode;
        if (key == 250 || key == VK_PAD_A || key == VK_PAD_START)
        {
            Press();
            handled = TRUE;
        }
        return S_OK;
    }
};

}  // namespace

void RegisterNxeSlotClasses()
{
    Log("nxe slots: GamesSlotScene %08X, TraySlotScene %08X, MusicSlotScene %08X, PhotosSlotScene %08X",
        (unsigned)CGamesSlot::Register(), (unsigned)CTraySlot::Register(), (unsigned)CMusicSlot::Register(),
        (unsigned)CPhotosSlot::Register());
    Log("nxe slots: VideoSlotScene %08X, SettingsSlotScene %08X, MediaCenterSlotScene %08X",
        (unsigned)CVideoSlot::Register(), (unsigned)CSettingsSlot::Register(), (unsigned)CMediaCenterSlot::Register());
}

void UnregisterNxeSlotClasses()
{
    CGamesSlot::Unregister();
    CTraySlot::Unregister();
    CMusicSlot::Unregister();
    CPhotosSlot::Unregister();
    CVideoSlot::Unregister();
    CSettingsSlot::Unregister();
    CMediaCenterSlot::Unregister();
}
