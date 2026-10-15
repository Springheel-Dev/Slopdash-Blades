// The 1888 Guide's behaviour, inside the console's own Guide (included by
// RetroGuide.cpp). Everything here is what 2.0.1888's hud.xex and xam.xex did,
// read from their code (the 1888 files in SlopDash\Assets); the console's code
// is only where it plugs in: its XUI, reached by export number (1888 xam's
// export table names them: they're the same numbers on 17559), and a message
// filter (XuiSetMessageFilter) that sees every Guide message before the
// element does - so the 1888 screens in blades1888.xzp behave as they did
// without registering any classes.
//
//   Personal Settings > Themes (SkinSelect.xur, list SkinsListId; hud SkinsList,
//     913EC1A8 / 913EC250 / 913EBE00): "Customize", "Xbox 360 (Default)",
//     "Carbon", "Glass". A theme is written to the profile (SkinRoot:\DashStyle,
//     4 bytes: 1 Carbon, 2 Glass; none for the default), the Guide background
//     follows it (Carbon: Carbon.png, Glass: Pearl.png, default: none) and the
//     dashboard is told (XNotifyBroadcast 0x8000000F).
//   Customize (OptionsPersonalization.xur, CustomizeList; hud 913EC6B0):
//     "Dashboard Trim" -> DashStyleSelect.xur, "Guide Background" -> TileSelect.xur.
//   Guide Background (TileSelect.xur, TileListId, PreviewId; hud TileList,
//     913EC750 / 913EC830 / 913ECF18, tiles at 913E1488): "Custom Color",
//     "Default", then Pearl, Smoke, Dew, Tangerine, Bubblegum, Stone, Wood.
//   Custom Color (ColorSelect.xur; hud ColorSelect 913ECC00 / 913EBA70):
//     colour = FF | red << 16 | green << 8 | blue from sliderRed / sliderGreen /
//     sliderBlue, previewed on PreviewId, applied with A (btnA).
//   The background (1888 xam 818D1830 / 818D12D0): stored in the signed-in
//     profile as the dashboard title's tile 0x8003 (XamWriteTile type 6): a PNG,
//     or 4 bytes of colour, or nothing for the default; shown on the
//     "background" figure of the visuals of graphic-base, graphic-blade,
//     graphic-base-error and graphic-blade-error.

#include <xui.h>
#include <stdlib.h>
#include <string>

void RunTask(PVOID fn);     // RetroGuide.cpp: runs fn as a xam task, on the Guide's side

namespace g1888 {

// --- the console's XUI and xam, by export number -----------------------------------
struct Export { DWORD ordinal; PVOID* slot; };
PVOID p_SetMessageFilter, p_SendMessage, p_GetChildById, p_GetId, p_GetParent, p_ControlGetVisual,
      p_FigureSetTexture, p_FigureSetFill, p_NavigateForward, p_SliderGetValue, p_SliderSetValue,
      p_ResourceLoadAll, p_Free, p_ReadTile, p_WriteTile, p_ProfileOpen, p_ProfileClose, p_NotifyBroadcast, p_ShowSignin, p_GetOuter, p_GetPropId, p_SetProp, p_FindFrame, p_PlayTimeline, p_SetImagePath, p_FirstChild, p_CreateProfile, p_ProcessInput,
      p_XenonButton, p_NotifyCreateListener, p_NotifyGetNext, p_SetTimer, p_LaunchTitleEx, p_SetLaunchData,
      p_Unlink, p_AddChild, p_SetBounds, p_GetUserFocus, p_SetUserFocus, p_KillTimer, p_CurrentTitleId,
      p_ShowGuide, p_DashLaunch;
const Export kExports[] = {
    { 934, &p_SetMessageFilter }, { 863, &p_SendMessage },     { 810, &p_GetChildById },
    { 814, &p_GetId },            { 817, &p_GetParent },       { 917, &p_ControlGetVisual },
    { 912, &p_FigureSetTexture }, { 910, &p_FigureSetFill },   { 858, &p_NavigateForward },
    { 898, &p_SliderGetValue },   { 897, &p_SliderSetValue },  { 914, &p_ResourceLoadAll },
    { 874, &p_Free },             { 751, &p_ReadTile },        { 753, &p_WriteTile },
    { 567, &p_ProfileOpen },      { 568, &p_ProfileClose },    { 654, &p_NotifyBroadcast },   { 700, &p_ShowSignin },     { 840, &p_GetPropId },        { 892, &p_SetProp },
    { 809, &p_FindFrame },        { 821, &p_PlayTimeline },    { 915, &p_SetImagePath },
    { 811, &p_FirstChild },       { 719, &p_CreateProfile },     { 841, &p_ProcessInput },     { 831, &p_GetOuter },
    // XamInputSendXenonButtonPress (the XDK's xav.lib names it): the Xbox button,
    // as xam's input code takes it (17559 816F2E60, one argument: the controller).
    { 1286, &p_XenonButton },
    // XamNotifyCreateListener, XNotifyGetNext: the system's notifications, for
    // XN_SYS_UI (the Guide opening and closing).
    { 650, &p_NotifyCreateListener }, { 651, &p_NotifyGetNext },
    { 868, &p_SetTimer },         // XuiSetTimer (obj, id, ms)
    // XamLoaderLaunchTitleEx, XamLoaderSetLaunchData: the Guide's "Xbox
    // Dashboard" (1888 hud 913E3530 imports them as xam 421 and 422).
    { 421, &p_LaunchTitleEx },    { 422, &p_SetLaunchData },
    // Message boxes moved onto 1888's error blade: XuiElementUnlink,
    // XuiElementAddChild, XuiElementSetBounds, XuiElementGetUserFocus,
    // XuiElementSetUserFocus, XuiKillTimer; XamGetCurrentTitleId.
    { 900, &p_Unlink },           { 808, &p_AddChild },        { 822, &p_SetBounds },
    { 818, &p_GetUserFocus },     { 824, &p_SetUserFocus },    { 881, &p_KillTimer },
    { 463, &p_CurrentTitleId },
    // Test automation: XamShowGuideUI (772: the Guide, as its button opens
    // it), and the Guide's Xbox Dashboard launch (2105: 17559 hud 913E6228
    // hands it the 1020-byte launch data, xam 816A1330).
    { 772, &p_ShowGuide },        { 2105, &p_DashLaunch },
};

extern "C" LONG XexGetProcedureAddress(HANDLE module, DWORD ordinal, PVOID* address);

bool Resolve()
{
    HANDLE xam = NULL;
    if (!NT_OK(XexGetModuleHandle("xam.xex", &xam)) || !xam)
        return false;
    for (size_t i = 0; i < ARRAYSIZE(kExports); i++)
    {
        PVOID p = NULL;
        if (!NT_OK(XexGetProcedureAddress(xam, kExports[i].ordinal, &p)) || !p)
        {
            Log("1888 Guide: xam export %u missing", (unsigned)kExports[i].ordinal);
            return false;
        }
        *kExports[i].slot = p;
    }
    return true;
}

typedef PFN_MESSAGE_FILTER (APIENTRY *SetMessageFilterFn)(PFN_MESSAGE_FILTER);
typedef HRESULT (APIENTRY *GetIdFn)(HXUIOBJ, LPCWSTR*);
typedef HRESULT (APIENTRY *GetParentFn)(HXUIOBJ, HXUIOBJ*);
typedef HRESULT (APIENTRY *GetChildFn)(HXUIOBJ, LPCWSTR, HXUIOBJ*);
typedef HRESULT (APIENTRY *GetVisualFn)(HXUIOBJ, HXUIOBJ*);
typedef HRESULT (APIENTRY *SetTextureFn)(HXUIOBJ, LPCWSTR);
typedef HRESULT (APIENTRY *SetFillFn)(HXUIOBJ, XUI_FILL_TYPE, DWORD, XUIGradientStop*, int, float, const D3DXVECTOR2*,
                                      const D3DXVECTOR2*);
typedef HRESULT (APIENTRY *NavigateFn)(HXUIOBJ, BOOL, HXUIOBJ, BYTE);
typedef HRESULT (APIENTRY *SliderGetFn)(HXUIOBJ, int*);
typedef HRESULT (APIENTRY *SliderSetFn)(HXUIOBJ, int);
typedef HRESULT (APIENTRY *LoadAllFn)(LPCWSTR, BYTE**, UINT*);
typedef void (APIENTRY *FreeFn)(void*);
// 1888 xam 818C0598 / 818C0778, as 818D1354 and 818D18EC call them.
typedef DWORD (*ReadTileFn)(DWORD type, DWORD title, ULONGLONG tile, DWORD user, BYTE* buffer, DWORD* size, PVOID ov);
typedef DWORD (*WriteTileFn)(DWORD type, DWORD title, ULONGLONG tile, DWORD user, const BYTE* data, DWORD size, PVOID ov);
// hud 913EBE50 / 913EBEE8: XamProfileOpen(xuid, drive, 0, 0), XamProfileClose(drive).
typedef DWORD (*ProfileOpenFn)(XUID, const char*, DWORD, DWORD);
typedef DWORD (*ProfileCloseFn)(const char*);
typedef void (*NotifyBroadcastFn)(DWORD, DWORD);

const DWORD kDashTitle = 0xFFFE07D1;
const ULONGLONG kGuideTile = 0x8003;
const DWORD kDefaultColour = 0xFF708499;        // hud 913ED280: ColorSelect with nothing stored

std::wstring Id(HXUIOBJ obj)
{
    LPCWSTR id = NULL;
    if (obj && SUCCEEDED(((GetIdFn)p_GetId)(obj, &id)) && id)
        return id;
    return L"";
}

HXUIOBJ Parent(HXUIOBJ obj)
{
    HXUIOBJ up = NULL;
    ((GetParentFn)p_GetParent)(obj, &up);
    return up;
}

HXUIOBJ Child(HXUIOBJ parent, LPCWSTR id)
{
    HXUIOBJ c = NULL;
    if (parent)
        ((GetChildFn)p_GetChildById)(parent, id, &c);
    return c;
}

int User()
{
    for (DWORD i = 0; i < 4; i++)
        if (XUserGetSigninState(i) != eXUserSigninState_NotSignedIn)
            return (int)i;
    return -1;
}

}  // namespace g1888

// The XDK's XUI helpers (XuiListGetCurSel, XuiElementSetShow...) send messages:
// here, through the console's XUI.
HRESULT APIENTRY XuiSendMessage(HXUIOBJ hObj, XUIMessage* pMessage)
{
    typedef HRESULT (APIENTRY *SendFn)(HXUIOBJ, XUIMessage*);
    return ((SendFn)g1888::p_SendMessage)(hObj, pMessage);
}

// XuiControlSetText sends to the control's outer (XuiGetOuter, export 831).
HXUIOBJ APIENTRY XuiGetOuter(HXUIOBJ hObj)
{
    typedef HXUIOBJ (APIENTRY *GetOuterFn)(HXUIOBJ);
    return ((GetOuterFn)g1888::p_GetOuter)(hObj);
}

namespace g1888 {

// --- the background --------------------------------------------------------------
const WCHAR kGlass[] = L"file://RetroGuide:/blades1888.xzp#glass.png";
BYTE* g_tilePng = NULL;     // the stored PNG, kept while it's shown (a memory:// locator)
DWORD g_tilePngSize = 0;

// The frame's root scene (HUDRootScene), as xam made it again (Rebuild1888).
HXUIOBJ FrameRoot()
{
    DWORD frame = *(volatile DWORD*)kFrameInstance;
    frame = Pointer(frame) ? *(volatile DWORD*)(frame + 12) : 0;
    return Pointer(frame) ? Child(*(HXUIOBJ*)(frame + 8), L"HUDRootScene") : NULL;
}

// Where the Guide sits across the screen. 1888's own place (xam 818D0248: 40
// pixels left of the edge at 720 lines, -26.67 in the 852-wide canvas,
// tools/guide1888.py FIT_AT) moved further left by the user's choice: by
// RetroGuide:\guide_x.txt (canvas units, read each time the Guide opens, so it
// can be tuned without a rebuild), else 75 (about a fifth of the panel).
const float kFitX = -40.0f * 480.0f / 720.0f;
struct RawVector { DWORD type; float x, y, z; DWORD pad[2]; };      // an XUIElementPropVal holding a vector
typedef HRESULT (APIENTRY *GetPropIdFn)(HXUIOBJ, LPCWSTR, DWORD*);
typedef HRESULT (APIENTRY *SetPropFn)(HXUIOBJ, DWORD, DWORD, const void*);

float GuideShift()
{
    float shift = 75.0f;
    HANDLE h = CreateFileA("RetroGuide:\\guide_x.txt", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        char text[16] = { 0 };
        DWORD got = 0;
        if (ReadFile(h, text, sizeof(text) - 1, &got, NULL) && got)
            shift = (float)atof(text);
        CloseHandle(h);
    }
    return shift;
}

HXUIOBJ g_frameRoot = NULL;         // for the frame's message log (Filter)
volatile LONG g_frameMsgs = 0;

void PlaceFrame()
{
    HXUIOBJ root = FrameRoot();
    g_frameRoot = root;
    DWORD id = 0;
    if (!root || FAILED(((GetPropIdFn)p_GetPropId)(root, L"Position", &id)))
        return;
    float shift = GuideShift();
    RawVector v = { XUI_EPT_VECTOR, kFitX - shift, 0.0f, 0.0f, { 0, 0 } };
    HRESULT hr = ((SetPropFn)p_SetProp)(root, id, 0, &v);
    Log("1888 Guide: placed at x %.1f (moved left %.1f): %08X", v.x, shift, (unsigned)hr);
}

// The panels' "background" figures in the Guide's frame (1888 xam 818D0AE0, 818D10C8).
int Figures(HXUIOBJ* out)
{
    int n = 0;
    HXUIOBJ root = FrameRoot();
    if (!root)
        return 0;
    HXUIOBJ error = Child(root, L"ErrorHUD");
    HXUIOBJ controls[4] = { Child(root, L"graphic-base"), Child(root, L"graphic-blade"),
                            Child(error, L"graphic-base-error"), Child(error, L"graphic-blade-error") };
    for (int i = 0; i < 4; i++)
    {
        HXUIOBJ visual = NULL;
        if (controls[i] && SUCCEEDED(((GetVisualFn)p_ControlGetVisual)(controls[i], &visual)) && visual)
        {
            HXUIOBJ fig = Child(visual, L"background");
            if (fig)
                out[n++] = fig;
        }
    }
    return n;
}

void FillColour(HXUIOBJ fig, DWORD colour)
{
    D3DXVECTOR2 scale(1, 1), trans(0, 0);
    ((SetFillFn)p_FigureSetFill)(fig, XUI_FILL_SOLID, colour, NULL, 0, 0.0f, &scale, &trans);
}

// A texture, and the figure's fill made a texture fill (hud 913ECFC0 then
// 913ECA40(figure, 4): Fill.FillType = 4), so it shows over a solid fill.
void FillTexture(HXUIOBJ fig, LPCWSTR locator)
{
    D3DXVECTOR2 scale(1, 1), trans(0, 0);
    ((SetFillFn)p_FigureSetFill)(fig, XUI_FILL_TEXTURE, 0xFFFFFFFF, NULL, 0, 0.0f, &scale, &trans);
    ((SetTextureFn)p_FigureSetTexture)(fig, locator);
}

// The Guide's current background (1888 xam keeps it in the frame object, +6C):
// shown again whenever the Guide opens, signed in or not.
enum { kBgDefault, kBgColour, kBgFile, kBgTile };
int g_bgKind = kBgDefault;
DWORD g_bgColour = 0;
WCHAR g_bgFile[32] = { 0 };
bool g_panelsChanged = false;           // the panels have been given a background
bool g_panelsColoured = false;          // ... and it's a solid colour now

void ShowBackground()
{
    HXUIOBJ figs[4];
    int n = Figures(figs);
    WCHAR locator[96];
    if (g_bgKind == kBgTile)
        _snwprintf_s(locator, ARRAYSIZE(locator), _TRUNCATE, L"memory://%x,%x", (unsigned)(DWORD)g_tilePng,
                     (unsigned)g_tilePngSize);
    else if (g_bgKind == kBgFile)
        _snwprintf_s(locator, ARRAYSIZE(locator), _TRUNCATE, L"file://RetroGuide:/blades1888.xzp#%s", g_bgFile);
    // Nothing chosen yet: the skin's own panels, untouched.
    if (!g_panelsChanged && g_bgKind == kBgDefault)
        return;
    // The panels' own fill is a texture fill tinted with the skin's colour
    // (huduiskin HUD_background / HUD_blade "background": 0xff9bb482 for the
    // base, 0xff708499 for the blade); Figures gives base, blade, base, blade.
    static const DWORD kTint[4] = { 0xff9bb482, 0xff708499, 0xff9bb482, 0xff708499 };
    for (int i = 0; i < n; i++)
    {
        LPCWSTR texture = g_bgKind == kBgDefault ? kGlass : locator;
        if (g_bgKind == kBgColour)
            FillColour(figs[i], g_bgColour);
        else if (g_panelsColoured)
        {
            // Back from a colour: the texture fill again, with its own tint.
            D3DXVECTOR2 scale(1, 1), trans(0, 0);
            ((SetFillFn)p_FigureSetFill)(figs[i], XUI_FILL_TEXTURE, kTint[i], NULL, 0, 0.0f, &scale, &trans);
            ((SetTextureFn)p_FigureSetTexture)(figs[i], texture);
        }
        else
            ((SetTextureFn)p_FigureSetTexture)(figs[i], texture);     // as 0.21: the picture only
    }
    g_panelsColoured = g_bgKind == kBgColour;
    g_panelsChanged = true;
    Log("1888 Guide background shown on %d panels: kind %d", n, g_bgKind);
}

// As 818D12D0 (the Guide opening): the signed-in profile's tile when it has
// one (a PNG or 4 bytes of colour), else the current one again.
void ApplyBackground()
{
    int user = User();
    DWORD size = 0;
    if (user >= 0 && ((ReadTileFn)p_ReadTile)(6, kDashTitle, kGuideTile, (DWORD)user, NULL, &size, NULL) == 0 && size)
    {
        if (size == 4)
        {
            DWORD colour = 0;
            if (((ReadTileFn)p_ReadTile)(6, kDashTitle, kGuideTile, (DWORD)user, (BYTE*)&colour, &size, NULL) == 0)
            {
                g_bgKind = kBgColour;
                g_bgColour = colour;
            }
        }
        else
        {
            BYTE* png = (BYTE*)malloc(size);
            if (png && ((ReadTileFn)p_ReadTile)(6, kDashTitle, kGuideTile, (DWORD)user, png, &size, NULL) == 0)
            {
                if (g_tilePng)
                    free(g_tilePng);
                g_tilePng = png;
                g_tilePngSize = size;
                g_bgKind = kBgTile;
            }
            else if (png)
                free(png);
        }
    }
    ShowBackground();
}

// As 818D1830: becomes the current background straight away, and is stored in
// the signed-in profile when there is one (a PNG from the package, a colour, or
// nothing for the default).
void StoreBackground(LPCWSTR png, const DWORD* colour)
{
    if (png)
    {
        g_bgKind = kBgFile;
        wcsncpy_s(g_bgFile, ARRAYSIZE(g_bgFile), png, _TRUNCATE);
    }
    else if (colour)
    {
        g_bgKind = kBgColour;
        g_bgColour = *colour;
    }
    else
        g_bgKind = kBgDefault;
    ShowBackground();
    int user = User();
    if (user < 0)
        return;
    DWORD r;
    if (png)
    {
        WCHAR locator[96];
        _snwprintf_s(locator, ARRAYSIZE(locator), _TRUNCATE, L"file://RetroGuide:/blades1888.xzp#%s", png);
        BYTE* data = NULL;
        UINT size = 0;
        if (FAILED(((LoadAllFn)p_ResourceLoadAll)(locator, &data, &size)) || !data)
            return;
        r = ((WriteTileFn)p_WriteTile)(6, kDashTitle, kGuideTile, (DWORD)user, data, size, NULL);
        ((FreeFn)p_Free)(data);
    }
    else if (colour)
        r = ((WriteTileFn)p_WriteTile)(6, kDashTitle, kGuideTile, (DWORD)user, (const BYTE*)colour, 4, NULL);
    else
        r = ((WriteTileFn)p_WriteTile)(6, kDashTitle, kGuideTile, (DWORD)user, NULL, 0, NULL);
    Log("1888 Guide background stored for user %d: %u", user, (unsigned)r);
}

// --- screens ---------------------------------------------------------------------
void Open(HXUIOBJ from, LPCWSTR file)
{
    HXUIOBJ scene = Parent(from);       // the list's screen
    PVOID created = NULL;
    if (FAILED(((SceneCreateExFn)kSceneCreateEx)(k1888Base, file, NULL, 0, 0, &created)) || !created)
        return;
    HRESULT hr = ((NavigateFn)p_NavigateForward)(scene, FALSE, (HXUIOBJ)created, XUSER_INDEX_FOCUS);
    Log("1888 Guide: %S: %08X", file, (unsigned)hr);
}

// Themes (hud 913EBE00): the profile's DashStyle, the matching background, the dashboard told.
void SetTheme(DWORD style)
{
    int user = User();
    XUID xuid = 0;
    if (user >= 0 && XUserGetXUID((DWORD)user, &xuid) == ERROR_SUCCESS &&
        ((ProfileOpenFn)p_ProfileOpen)(xuid, "SkinRoot", 0, 0) == 0)
    {
        if (style)
        {
            HANDLE h = CreateFileA("SkinRoot:\\DashStyle", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (h != INVALID_HANDLE_VALUE)
            {
                DWORD put = 0;
                WriteFile(h, &style, 4, &put, NULL);
                CloseHandle(h);
            }
        }
        else
            DeleteFileA("SkinRoot:\\DashStyle");
        ((ProfileCloseFn)p_ProfileClose)("SkinRoot");
        ((NotifyBroadcastFn)p_NotifyBroadcast)(0x8000000F, 1u << user);
    }
    // The background changes either way (913EBF0C).
    StoreBackground(style == 1 ? L"Carbon.png" : style == 2 ? L"Pearl.png" : NULL, NULL);
    Log("1888 Guide: theme %u", (unsigned)style);
}

// The Guide Background tiles (hud 913E1488): image and name (hud strings 35, 1, 17, 16, 0, 37, 46).
struct Tile { LPCWSTR png, name; };
const Tile kTiles[] = { { L"Pearl.png", L"Pearl" }, { L"Carbon.png", L"Smoke" }, { L"H2O.png", L"Dew" },
                        { L"Fiber.png", L"Tangerine" }, { L"Bubbles.png", L"Bubblegum" },
                        { L"Sahara.png", L"Stone" }, { L"Wood.png", L"Wood" } };
const int kTileCount = ARRAYSIZE(kTiles);
LPCWSTR const kThemes[] = { L"Customize", L"Xbox 360 (Default)", L"Carbon", L"Glass" };

DWORD StoredColour()
{
    int user = User();
    DWORD size = 4, colour = 0;
    if (user >= 0 && ((ReadTileFn)p_ReadTile)(6, kDashTitle, kGuideTile, (DWORD)user, NULL, &size, NULL) == 0 &&
        size == 4 && ((ReadTileFn)p_ReadTile)(6, kDashTitle, kGuideTile, (DWORD)user, (BYTE*)&colour, &size, NULL) == 0)
        return colour;
    return kDefaultColour;
}

void Preview(HXUIOBJ list, int i)
{
    HXUIOBJ preview = Child(Parent(list), L"PreviewId");
    if (!preview)
        return;
    if (i == 0)
        FillColour(preview, StoredColour());
    else if (i == 1)
        FillTexture(preview, kGlass);
    else if (i - 2 < kTileCount)
    {
        WCHAR locator[96];
        _snwprintf_s(locator, ARRAYSIZE(locator), _TRUNCATE, L"file://RetroGuide:/blades1888.xzp#%s", kTiles[i - 2].png);
        FillTexture(preview, locator);
    }
}

DWORD ColourFromSliders(HXUIOBJ scene)
{
    int r = 0, g = 0, b = 0;
    ((SliderGetFn)p_SliderGetValue)(Child(scene, L"sliderRed"), &r);
    ((SliderGetFn)p_SliderGetValue)(Child(scene, L"sliderGreen"), &g);
    ((SliderGetFn)p_SliderGetValue)(Child(scene, L"sliderBlue"), &b);
    return 0xFF000000 | ((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF);
}

bool Answer(XUIMessage* msg, const std::wstring& id)
{
    int count = id == L"TileListId" ? 2 + kTileCount : id == L"SkinsListId" ? ARRAYSIZE(kThemes) : -1;
    if (count < 0)
        return false;
    if (msg->dwMessage == XM_GET_ITEMCOUNT)
    {
        XUIMessageGetItemCount* d = (XUIMessageGetItemCount*)msg->pvData;
        if (d->nType == XUI_ITEMCOUNT_ALL)
        {
            d->cItems = count;
            msg->bHandled = TRUE;
        }
        return true;
    }
    XUIMessageGetSourceText* d = (XUIMessageGetSourceText*)msg->pvData;
    if (d->bItemData && d->iData == 0 && d->iItem >= 0 && d->iItem < count)
    {
        if (id == L"SkinsListId")
            d->szText = kThemes[d->iItem];
        else
            d->szText = d->iItem == 0 ? L"Custom Color" : d->iItem == 1 ? L"Default" : kTiles[d->iItem - 2].name;
        msg->bHandled = TRUE;
    }
    return true;
}

// --- Sign In --------------------------------------------------------------------
// The main menu's Sign In card (btnSignIn) or X (btnX: "Sign in" / "Switch
// Profile") opens the console's own sign-in, as 1888's MainMenuSignedOut/In
// opened its (xam's XamShowSigninUI, export 700: panes, flags); its scenes are
// 1888's (RetroSceneCreate: SI_*.xur).
typedef DWORD (*ShowSigninFn)(DWORD panes, DWORD flags);

void OpenSignIn()
{
    DWORD r = ((ShowSigninFn)p_ShowSignin)(1, 0);
    Log("1888 Guide: sign in: %u", (unsigned)r);
    FlushLog();
}

// Create New Profile (the signed-out menu's btnNewProfile, Sign In's Y): the
// console's own (xam's XamShowCreateProfileUI, export 719: user, flags; 1888
// xam 818E6A08 took the user), its scenes 1888's (RetroSceneCreate: CP_*.xur).
typedef DWORD (*ShowCreateProfileFn)(DWORD user, DWORD flags);

void OpenCreateProfile()
{
    DWORD r = ((ShowCreateProfileFn)p_CreateProfile)(0, 0);
    Log("1888 Guide: create profile: %u", (unsigned)r);
    FlushLog();
}

// The console's Sign In lists every profile; SlopDash's hides the BadAvatar
// exploit's (it starts the hack, it isn't for signing in). Here the list's
// rows are seen through a window without it: the count one less, and rows
// from it on asked of the next one. The list moves its own selection (through
// XM_SET_CURSEL / XM_GET_CURSEL too), so the selection is left alone, except
// the one read that follows A (the console's code asking which profile): told
// in its own numbering. (Translating every move kept the selection from
// passing the hidden row: the list couldn't scroll, 0.29.)
int g_hiddenRow = -1;
bool g_listInner = false;           // a message sent to the list from here
bool g_pickArmed = false;           // A pressed on the list: the next selection read is the pick

int RealRow(int row)
{
    return g_hiddenRow >= 0 && row >= g_hiddenRow ? row + 1 : row;
}

void FindHiddenRow(HXUIOBJ list, int count)
{
    g_hiddenRow = -1;
    g_listInner = true;
    for (int i = 0; i < count; i++)
    {
        XUIMessage m;
        XUIMessageGetSourceText d;
        XuiMessageGetSourceText(&m, &d, i, 0, TRUE);
        XuiSendMessage(list, &m);
        if (d.szText && !_wcsicmp(d.szText, L"ABadAvatar"))
        {
            g_hiddenRow = i;
            break;
        }
    }
    g_listInner = false;
}

// True if handled here.
bool HideBadAvatar(HXUIOBJ list, XUIMessage* msg)
{
    if (g_listInner)
        return false;
    DWORD m = msg->dwMessage;
    if (m == XM_GET_ITEMCOUNT)
    {
        XUIMessageGetItemCount* d = (XUIMessageGetItemCount*)msg->pvData;
        if (d->nType != XUI_ITEMCOUNT_ALL)
            return false;
        g_listInner = true;
        XuiSendMessage(list, msg);
        g_listInner = false;
        int real = d->cItems;
        FindHiddenRow(list, real);
        if (g_hiddenRow >= 0)
            d->cItems = real - 1;
        msg->bHandled = TRUE;
        return true;
    }
    if (g_hiddenRow < 0)
        return false;
    if (m == XM_GET_SOURCE_TEXT)
    {
        XUIMessageGetSourceText* d = (XUIMessageGetSourceText*)msg->pvData;
        if (d->bItemData)
            d->iItem = RealRow(d->iItem);
    }
    else if (m == XM_GET_SOURCE_IMAGE)
    {
        XUIMessageGetSourceImage* d = (XUIMessageGetSourceImage*)msg->pvData;
        if (d->bItemData)
            d->iItem = RealRow(d->iItem);
    }
    else if (m == XM_GET_CURSEL && g_pickArmed)
    {
        g_pickArmed = false;
        g_listInner = true;
        XuiSendMessage(list, msg);
        g_listInner = false;
        XUIMessageGetCurSel* d = (XUIMessageGetCurSel*)msg->pvData;
        if (d->iItem >= 0)
            d->iItem = RealRow(d->iItem);
        msg->bHandled = TRUE;
        return true;
    }
    return false;
}

// --- The signed-in main menu (MainMenuSignedIn.xur) ------------------------------------
// 1888's MainMenuSignedIn code (hud 913E82F8) isn't on the console: it showed
// the gamer card filled and in its "Mini" size (ctlGamerCard: P0 Mini, 420 x
// 94), and one of each pair laid out in the same place: on Xbox Live the
// community bar (scnCommunity) and Private Chat (btnQuickChat), offline "Not
// connected to Xbox Live" (txtSignInLive) and Connect to Xbox Live
// (btnSignInLive). The console's own card code clears the 1888 card's texts
// without filling them, so the card is filled here as SlopDash fills its own
// (src/theme/blades1888.cpp BuildCard): the Live base, the gold banner, Rep
// five stars, Zone "Homebrew"; the gamertag from the system, the gamerscore
// and picture from SlopDash's profile cache (RetroDashCache: =
// game:\cache: profiles\<XUID>.card "gamerscore games achievements", .png).
typedef HRESULT (APIENTRY *PlayTimelineFn)(HXUIOBJ, int, int, int, BOOL, BOOL);
typedef HRESULT (APIENTRY *FindFrameFn)(HXUIOBJ, LPCWSTR, int*);
typedef HRESULT (APIENTRY *SetImagePathFn)(HXUIOBJ, LPCWSTR);

void ShowChild(HXUIOBJ parent, LPCWSTR id, bool show)
{
    HXUIOBJ c = Child(parent, id);
    if (c)
        XuiElementSetShow(c, show ? TRUE : FALSE);
}

void SetChildText(HXUIOBJ parent, LPCWSTR id, LPCWSTR text)
{
    HXUIOBJ c = Child(parent, id);
    if (c)
        XuiControlSetText(c, text);
}

struct RawString { DWORD type; const WCHAR* sz; DWORD pad[3]; };     // an XUIElementPropVal holding a string

void SetNav(HXUIOBJ obj, LPCWSTR prop, LPCWSTR target)
{
    DWORD id = 0;
    if (!obj || FAILED(((GetPropIdFn)p_GetPropId)(obj, prop, &id)))
        return;
    RawString v = { XUI_EPT_STRING, target, { 0, 0, 0 } };
    ((SetPropFn)p_SetProp)(obj, id, 0, &v);
}

void PlayNamed(HXUIOBJ obj, LPCWSTR from, LPCWSTR to)
{
    int a = -1, b = -1;
    if (!obj || FAILED(((FindFrameFn)p_FindFrame)(obj, from, &a)) || FAILED(((FindFrameFn)p_FindFrame)(obj, to, &b)))
        return;
    ((PlayTimelineFn)p_PlayTimeline)(obj, a, a, b, FALSE, FALSE);
}

int GuideUser()
{
    for (DWORD i = 0; i < 4; i++)
        if (XUserGetSigninState(i) != eXUserSigninState_NotSignedIn)
            return (int)i;
    return -1;
}

void FillCard(HXUIOBJ card)
{
    int user = GuideUser();
    if (!card || user < 0)
        return;
    PlayNamed(card, L"Mini", L"EndMini");
    HXUIOBJ base = Child(card, L"onlineBaseScene");
    ShowChild(card, L"offlineBaseScene", false);
    ShowChild(card, L"extendedScene", false);
    if (!base)
        return;
    XuiElementSetShow(base, TRUE);
    PlayNamed(base, L"Mini", L"Mini");
    HXUIOBJ tier = Child(base, L"membershipTierScene");
    ShowChild(tier, L"graphic_gold", true);
    ShowChild(tier, L"graphic_silver", false);
    ShowChild(tier, L"graphic_mem", false);
    HXUIOBJ rep = Child(base, L"reputationScene");
    WCHAR star[16];
    for (int i = 1; i <= 5; i++)
    {
        _snwprintf_s(star, ARRAYSIZE(star), _TRUNCATE, L"Starfull%d", i);
        ShowChild(rep, star, true);
    }
    SetChildText(base, L"zoneText", L"Homebrew");
    char name[XUSER_NAME_SIZE + 1] = { 0 };
    WCHAR tag[XUSER_NAME_SIZE + 1] = { 0 };
    if (XUserGetName((DWORD)user, name, sizeof(name)) == ERROR_SUCCESS)
        for (int i = 0; name[i] && i < XUSER_NAME_SIZE; i++)
            tag[i] = (WCHAR)(unsigned char)name[i];
    SetChildText(base, L"gamerTagText", tag);
    XUID xuid = 0;
    // The texts are put back on every focus change (the console's own card
    // code clears them), but the profile files are read and the picture set
    // once per card and profile: done each time, every move in the menu read
    // the USB stick and reloaded the picture, and the Guide crawled (the
    // user's report, 2026-10-13).
    static HXUIOBJ s_card = NULL;
    static XUID s_xuid = 0;
    static WCHAR score[16] = { 0 };
    XUserGetXUID((DWORD)user, &xuid);
    if (card == s_card && xuid == s_xuid)
    {
        SetChildText(base, L"credText", score);
        return;
    }
    s_card = card;
    s_xuid = xuid;
    score[0] = 0;
    if (xuid)
    {
        char path[96];
        _snprintf_s(path, sizeof(path), _TRUNCATE, "RetroDashCache:\\profiles\\%016I64X.card", (unsigned __int64)xuid);
        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE)
        {
            char text[64] = { 0 };
            DWORD got = 0;
            ReadFile(h, text, sizeof(text) - 1, &got, NULL);
            CloseHandle(h);
            int n = atoi(text);
            if (n >= 0)
                _snwprintf_s(score, ARRAYSIZE(score), _TRUNCATE, L"%d", n);
        }
        _snprintf_s(path, sizeof(path), _TRUNCATE, "RetroDashCache:\\profiles\\%016I64X.png", (unsigned __int64)xuid);
        HXUIOBJ tile = Child(base, L"gamerTileImage");
        if (tile && GetFileAttributesA(path) != (DWORD)-1)
        {
            WCHAR pic[96];
            _snwprintf_s(pic, ARRAYSIZE(pic), _TRUNCATE, L"file://RetroDashCache:/profiles/%016I64X.png",
                         (unsigned __int64)xuid);
            ((SetImagePathFn)p_SetImagePath)(tile, pic);
        }
    }
    SetChildText(base, L"credText", score);
    Log("1888 Guide: gamer card %S, gamerscore %S", tag, score);
}

// The main menu's paired parts, by whether the user is on Xbox Live.
void MainMenuParts(HXUIOBJ menu)
{
    int user = GuideUser();
    bool live = user >= 0 && XUserGetSigninState((DWORD)user) == eXUserSigninState_SignedInToLive;
    ShowChild(menu, L"scnCommunity", live);
    ShowChild(menu, L"btnQuickChat", live);
    ShowChild(menu, L"txtSignInLive", !live);
    ShowChild(menu, L"btnSignInLive", !live);
    LPCWSTR middle = live ? L"btnQuickChat" : L"btnSignInLive";
    SetNav(Child(menu, L"ctlGamerCard"), L"NavDown", live ? L"scnCommunity" : middle);
    SetNav(Child(menu, middle), L"NavUp", live ? L"scnCommunity" : L"ctlGamerCard");
    SetNav(Child(menu, middle), L"NavDown", L"btnOptions");
    SetNav(Child(menu, L"btnOptions"), L"NavUp", middle);
}

// The signed-out main menu's Sign In card: "Looking for profiles" in the file;
// 1888's MainMenuSignedOut code (913E9xxx, its XamProfileCreateEnumerator)
// wrote how many it found, as hud's strings 38 "%d Profiles Found" / 39 "%d
// Profile Found". The number is SlopDash's (game:\Guide\profiles.txt): the
// console's own list call hung from a title (SlopDash 0.0.70).
// (read from the file when the Guide opens, fresh: reread, every focus change
// read the USB stick, and the Guide lagged; the user's report, 2026-10-13)
void ProfileCount(HXUIOBJ menu, bool fresh)
{
    HXUIOBJ label = Child(menu, L"labelProfiles");
    if (!label)
        return;
    static int n = -1;
    if (fresh || n < 0)
    {
        HANDLE h = CreateFileA("RetroGuide:\\profiles.txt", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return;
        char text[16] = { 0 };
        DWORD got = 0;
        ReadFile(h, text, sizeof(text) - 1, &got, NULL);
        CloseHandle(h);
        n = atoi(text);
    }
    WCHAR line[48];
    _snwprintf_s(line, ARRAYSIZE(line), _TRUNCATE, n == 1 ? L"%d Profile Found" : L"%d Profiles Found", n);
    XuiControlSetText(label, line);
}

// The card scene inside the main menu's ctlGamerCard (made by the console's code).
HXUIOBJ MenuCard(HXUIOBJ menu)
{
    HXUIOBJ control = Child(menu, L"ctlGamerCard");
    if (!control)
        return NULL;
    HXUIOBJ card = Child(control, L"gamerCardScene");
    if (card)
        return card;
    // The control's first child scene, whatever the console named it.
    typedef HRESULT (APIENTRY *FirstChildFn)(HXUIOBJ, HXUIOBJ*);
    HXUIOBJ first = NULL;
    if (p_FirstChild)
        ((FirstChildFn)p_FirstChild)(control, &first);
    return first && Child(first, L"onlineBaseScene") ? first : NULL;
}

PFN_MESSAGE_FILTER g_previous = NULL;

// Test automation (tools/xbauto.py guide:KEY): the key code written to
// g_guideKey over XBDM is pressed here, on the Guide's side, and only while the
// Guide is open (XN_SYS_UI, AutoThread's listener): xam runs no task then, and
// a task-delivered key (0.33) arrived after the Guide had closed and left the
// controller dead. The Guide's own draws and timers came too seldom to carry
// it (0.35-0.38): the frame gets a timer of RetroGuide's own (every 50 ms), a
// safe point to press it, and only within 6 s of its being written.
volatile DWORD g_guideKey = 0;
volatile DWORD g_guideKeyTime = 0;
volatile LONG g_sysUiOpen = 0;
const DWORD kKeyTimer = 0x52474B59;     // "RGKY"
HXUIOBJ g_keyTimerOn = NULL;            // the Guide element the timer is set on (each time it opens)
typedef HRESULT (APIENTRY *ProcessInputFn)(XINPUT_KEYSTROKE*);

void DeliverGuideKey()
{
    DWORD vk = g_guideKey, now = GetTickCount();
    if (!vk || vk >= 0xF000 || !g_guideKeyTime)
        return;
    if (now - g_guideKeyTime > 6000 || !g_sysUiOpen)
        return;
    g_guideKey = 0;
    XINPUT_KEYSTROKE k;
    ZeroMemory(&k, sizeof(k));
    k.VirtualKey = (WORD)vk;
    k.UserIndex = 0;
    k.Flags = XINPUT_KEYSTROKE_KEYDOWN;
    HRESULT a = ((ProcessInputFn)p_ProcessInput)(&k);
    k.Flags = XINPUT_KEYSTROKE_KEYUP;
    HRESULT b = ((ProcessInputFn)p_ProcessInput)(&k);
    Log("auto key %04X: %08X %08X", (unsigned)vk, (unsigned)a, (unsigned)b);
}

// Whether obj is in the Guide's frame.
bool InFrame(HXUIOBJ obj)
{
    for (int i = 0; obj && g_frameRoot && i < 24; i++, obj = Parent(obj))
        if (obj == g_frameRoot)
            return true;
    return false;
}

// Whether obj is in the Guide's main screen (1888's MainMenuSignedIn/Out:
// sceneMainMenu).
bool InMainMenu(HXUIOBJ obj)
{
    for (int i = 0; obj && i < 12; i++, obj = Parent(obj))
        if (Id(obj) == L"sceneMainMenu")
            return true;
    return false;
}

// --- message boxes on 1888's error blade -----------------------------------------
// 2.0.1888 showed a message box (the Guide's "Xbox Dashboard" question among
// them) on a blade of its own: the frame's ErrorHUD, a mirrored Guide blade
// that slides in from the right while the Guide's blade closes (named frames
// HalfToError 299-358, ClosedToError 239-268 and back: ErrorToHalf,
// ErrorToClosed), the box in its ErrorHostElement (516 x 770). The box itself
// is 1888's skin visual XuiMessageBox2/3/4 (515 x 770: Title, MessageText in
// edit_Error, Button0-2, legends).
// 17559's xam makes the box (817CE9F0) as an XuiMessageBox whose Visual is
// "XuiMessageBox%d" (or "Xui%sMessageBox%d", %s "" or "Nui": 81694190,
// 81694244), and adds it to the top of the asker's tree, where 17559's own
// visual sits. Here those names become "B8_MessageBox%d" (the same length),
// 1888's visuals under that name in the package's skin (tools/guide1888.py),
// and the box is moved into ErrorHostElement once xam has finished making it.
const DWORD kBoxFormat = 0x815F4A3C;     // L"XuiMessageBox%d"
const DWORD kBoxFormatNui = 0x815F4A0C;  // L"Xui%sMessageBox%d"
const DWORD kHostTimer = 0x52474D42;     // "RGMB"
HXUIOBJ g_box = NULL;                    // the box being hosted (or waiting to be)
HXUIOBJ g_boxHosted = NULL;              // ... once it's on the blade
bool g_boxFromOpen = false;              // the Guide was open when it came

void PatchWide(DWORD at, LPCWSTR text)
{
    for (size_t i = 0; text[i]; i++)
        ((volatile WCHAR*)at)[i] = text[i];
    __dcbst(0, (void*)at);
    __dcbst(0, (void*)(at + 32));
    __sync();
}

// Only when the package has the visuals (else the box would find none).
void UseBladeBoxes()
{
    if (wcsncmp((LPCWSTR)kBoxFormat, L"XuiMessageBox%d", 15) || wcsncmp((LPCWSTR)kBoxFormatNui, L"Xui%sMessageBox%d", 17))
    {
        Log("1888 Guide: message box names not as expected: left");
        return;
    }
    PatchWide(kBoxFormat, L"B8_MessageBox%d");
    PatchWide(kBoxFormatNui, L"B8_%sMessageBox%d");
    Log("1888 Guide: message boxes are 1888's");
}

typedef HRESULT (APIENTRY *UnlinkFn)(HXUIOBJ);
typedef HRESULT (APIENTRY *AddChildFn)(HXUIOBJ, HXUIOBJ);
typedef HRESULT (APIENTRY *SetBoundsFn)(HXUIOBJ, float, float);
typedef HXUIOBJ (APIENTRY *GetUserFocusFn)(BYTE);
typedef HRESULT (APIENTRY *SetUserFocusFn)(HXUIOBJ, BYTE);
typedef HRESULT (APIENTRY *KillTimerFn)(HXUIOBJ, DWORD);

bool Inside(HXUIOBJ obj, HXUIOBJ top)
{
    for (int i = 0; obj && i < 24; i++, obj = Parent(obj))
        if (obj == top)
            return true;
    return false;
}

void SetPosition(HXUIOBJ obj, float x, float y)
{
    DWORD id = 0;
    if (!obj || FAILED(((GetPropIdFn)p_GetPropId)(obj, L"Position", &id)))
        return;
    RawVector v = { XUI_EPT_VECTOR, x, y, 0.0f, { 0, 0 } };
    ((SetPropFn)p_SetProp)(obj, id, 0, &v);
}

void HostBox(HXUIOBJ box)
{
    HXUIOBJ root = FrameRoot();
    HXUIOBJ host = Child(Child(root, L"ErrorHUD"), L"ErrorHostElement");
    // Only the box itself moves, and never into something inside it.
    if (!host || Id(box).compare(0, 13, L"B8_MessageBox") || Inside(host, box) || Inside(root, box))
    {
        Log("1888 Guide: box %S not moved (host %s)", Id(box).c_str(), host ? "inside it" : "missing");
        return;
    }
    if (Parent(box) == host)
        Log("1888 Guide: the box is already in ErrorHostElement");
    // Whoever had focus in the box keeps it after the move.
    HXUIOBJ focus[4] = { NULL, NULL, NULL, NULL };
    for (BYTE u = 0; u < 4; u++)
    {
        HXUIOBJ f = ((GetUserFocusFn)p_GetUserFocus)(u);
        if (Inside(f, box))
            focus[u] = f;
    }
    HXUIOBJ was = Parent(box);
    HRESULT a = S_OK, b = S_OK;
    if (was != host)
    {
        a = ((UnlinkFn)p_Unlink)(box);
        b = ((AddChildFn)p_AddChild)(host, box);
        if (FAILED(b) && was)
        {
            HRESULT back = ((AddChildFn)p_AddChild)(was, box);      // (where it was)
            Log("1888 Guide: box not moved (%08X): put back %08X", (unsigned)b, (unsigned)back);
            return;
        }
    }
    SetPosition(box, 0.0f, 0.0f);
    ((SetBoundsFn)p_SetBounds)(box, 515.0f, 770.0f);
    for (BYTE u = 0; u < 4; u++)
        if (focus[u])
            ((SetUserFocusFn)p_SetUserFocus)(focus[u], u);
    // (The legends' texts, btnA and btnB, are the box scene class's own:
    // 17559's MessageBox, XM_INIT 816936B0.)
    g_boxHosted = box;
    g_boxFromOpen = g_sysUiOpen != 0;
    if (g_boxFromOpen)
        PlayNamed(root, L"HalfToError", L"EndHalfToError");
    else
        PlayNamed(root, L"ClosedToError", L"EndClosedToError");
    Log("1888 Guide: box on the error blade (%08X %08X, Guide %s)", (unsigned)a, (unsigned)b,
        g_boxFromOpen ? "open" : "closed");
}

// The box going: the blade goes back as 1888's did.
void BoxGone()
{
    HXUIOBJ root = FrameRoot();
    if (g_boxFromOpen && g_sysUiOpen)
        PlayNamed(root, L"ErrorToHalf", L"EndErrorToHalf");
    else
        PlayNamed(root, L"ErrorToClosed", L"EndErrorToClosed");
    Log("1888 Guide: box closed");
    g_boxHosted = NULL;
    g_box = NULL;
}

// "Xbox Dashboard" from the Guide. 17559's own button class
// (GuideDashCommandNavButton, which the 1888 main screens' btnY is) does it
// all (hud 17559: press 913E63A8 asks with XamShowMessageBox; the answer,
// XM_MSG_RETURN 913E6228, button 0: launch data of 1020 bytes (word 1 the
// button's DashCommand, word 2 the user, 913E9378) to xam export 2105
// (816A1330), which keeps it and calls XamLoaderLaunchTitleEx(NULL, ...)
// unless the dashboard itself is running; then the Guide closes). RetroGuide
// only watches it: what the answer was, and whether the title changed after.
// If after 12 s the same title still runs, the same launch is made again here.
volatile DWORD g_dashUser = 0;         // the controller of the last key
volatile LONG g_dashWatch = 0;

DWORD WINAPI WatchDashboard(LPVOID)
{
    typedef DWORD (*TitleIdFn)();
    typedef DWORD (*SetLaunchDataFn)(PVOID, DWORD);
    typedef DWORD (*LaunchTitleExFn)(LPCSTR, LPCSTR, LPCSTR, DWORD);
    DWORD title = ((TitleIdFn)p_CurrentTitleId)();
    Log("1888 Guide: Yes to the dashboard in title %08X", (unsigned)title);
    FlushLog();
    static const DWORD kAt[] = { 1000, 3000, 6000, 12000, 20000, 30000, 45000, 60000 };
    DWORD waited = 0;
    for (int i = 0; i < ARRAYSIZE(kAt); i++)
    {
        Sleep(kAt[i] - waited);
        waited = kAt[i];
        DWORD now = ((TitleIdFn)p_CurrentTitleId)();
        Log("1888 Guide: %u s later: title %08X", (unsigned)(waited / 1000), (unsigned)now);
        FlushLog();
        if (now != title)
        {
            g_dashWatch = 0;
            return 0;
        }
    }
    // (No second launch: 0.51's hung behind the first, in SetLaunchData.)
    Log("1888 Guide: still in title %08X after 60 s", (unsigned)title);
    FlushLog();
    g_dashWatch = 0;
    return 0;
}

// The console's XUI calls the filter before every message reaches its element,
// and stops there when the filter marks it handled (17559 xam 817B3854). A
// notification reaches the source's parent first, then bubbles up.
HRESULT APIENTRY Filter(HXUIOBJ obj, XUIMessage* msg)
{
    DWORD m = msg->dwMessage;
    // The timer goes on the first element the system UI sends anything to once
    // the Guide is open (no message came to the frame object itself, 0.39); it
    // goes with that element, and is set again the next time the Guide opens.
    if (!g_sysUiOpen)
        g_keyTimerOn = NULL;
    else if (!g_keyTimerOn && obj && p_SetTimer)
    {
        // The top of that element's tree (on GuideSound, a sound, it never
        // fired: 0.40).
        HXUIOBJ top = obj;
        for (int i = 0; i < 32; i++)
        {
            HXUIOBJ up = Parent(top);
            if (!up)
                break;
            top = up;
        }
        typedef HRESULT (*SetTimerFn)(HXUIOBJ, DWORD, DWORD);
        HRESULT hr = ((SetTimerFn)p_SetTimer)(top, kKeyTimer, 50);
        g_keyTimerOn = top;
        Log("automation timer on %S (top of %S): %08X", Id(top).c_str(), Id(obj).c_str(), (unsigned)hr);
    }
    // A message box made (XM_INIT_RESOURCES, xam broadcasting it to the new
    // box: 817CEBA4): its scene, XuiScene1, under 1888's visual (B8_...).
    // 17559's own frame code already puts it on 1888's error blade
    // (ErrorHostElement, in a scene of its own) and plays the blade's
    // transitions (the test of 2026-10-14: a box RetroGuide hadn't touched sat
    // there, the Guide's blade closed). 0.49-0.51 moved the box there itself:
    // out of xam's scene, so xam's clean-up missed it and it stayed on screen
    // under the next one. Nothing is moved now; the box's X and Y legends,
    // which 1888's own box code hid (empty here), are hidden.
    if ((m == XM_INIT_RESOURCES || m == XM_INIT) && obj)
    {
        LPCWSTR raw = NULL;
        if (SUCCEEDED(((GetIdFn)p_GetId)(obj, &raw)) && raw && !wcscmp(raw, L"XuiScene1"))
        {
            std::wstring visual = Id(Parent(obj));
            if (visual.compare(0, 13, L"B8_MessageBox") == 0)
            {
                static const wchar_t* const kUnused[] = { L"btnX", L"btnY" };
                for (int i = 0; i < 2; i++)
                    if (HXUIOBJ b = Child(obj, kUnused[i]))
                        XuiElementSetShow(b, FALSE);
                if (m == XM_INIT_RESOURCES)
                    Log("1888 Guide: message box %S in %S (in %S)", visual.c_str(), Id(Parent(Parent(obj))).c_str(),
                        Id(Parent(Parent(Parent(obj)))).c_str());
            }
            else if (visual.find(L"MessageBox") != std::wstring::npos)
                Log("1888 Guide: a message box not in 1888's style: %S", visual.c_str());
        }
    }
    // Keys and presses in the Guide, with where they land (the exit box's
    // Yes did nothing: the user's report, 2026-10-13; no A reached the box).
    if (m == XM_KEYDOWN)
    {
        DWORD k = ((XUIMessageInput*)msg->pvData)->dwKeyCode;
        g_dashUser = ((XUIMessageInput*)msg->pvData)->UserIndex;
        if (k == VK_PAD_A || k == VK_PAD_B || k == VK_PAD_Y || g_box)
            Log("key %04X at %S (in %S)", (unsigned)k, Id(obj).c_str(), Id(Parent(obj)).c_str());
    }
    else if (m == XM_NOTIFY && ((XUINotify*)msg->pvData)->dwNotify == XN_PRESS &&
             Parent(((XUINotify*)msg->pvData)->hObjSource) == obj)
    {
        std::wstring src = Id(((XUINotify*)msg->pvData)->hObjSource), here = Id(obj);
        Log("press %S (in %S)", src.c_str(), here.c_str());
    }
    else if (m == XM_MSG_RETURN && obj)
    {
        // The box's answer, to whoever asked: on btnY (the dashboard button),
        // 0 is Yes, and 17559's class goes on to the launch (watched).
        int button = ((XUIMessageMessageBoxReturn*)msg->pvData)->nButton;
        std::wstring here = Id(obj);
        Log("box answer %d at %S", button, here.c_str());
        HANDLE t = NULL;
        if (here == L"btnY" && button == 0 && InterlockedCompareExchange(&g_dashWatch, 1, 0) == 0)
        {
            if (NT_OK(ExCreateThread(&t, 0, NULL, NULL, WatchDashboard, NULL, 2)) && t)
                CloseHandle(t);
            else
                g_dashWatch = 0;
        }
        FlushLog();
    }
    if (m == XM_TIMER && ((XUIMessageTimer*)msg->pvData)->nId == kKeyTimer)
    {
        DeliverGuideKey();
        msg->bHandled = TRUE;               // RetroGuide's own: the Guide never sees it
        return S_OK;
    }
    // B on the main screen closes the Guide. 17559's own main screen
    // (GuideMain.xur: btnB a XuiBackButton in a GuideMainScene) closed it in
    // that class's code, which 1888's screens don't have; its B, only drawn
    // (tools/guide1888.py own_legend), went nowhere (0.33). The Xbox button,
    // as xam takes it, closes the Guide as the button does.
    if (m == XM_KEYDOWN && ((XUIMessageInput*)msg->pvData)->dwKeyCode == VK_PAD_B && p_XenonButton &&
        InMainMenu(obj))
    {
        typedef DWORD (*XenonButtonFn)(DWORD);
        DWORD r = ((XenonButtonFn)p_XenonButton)(((XUIMessageInput*)msg->pvData)->UserIndex);
        Log("1888 Guide: B on the main screen: closing (%u)", (unsigned)r);
        msg->bHandled = TRUE;
        return S_OK;
    }
    // What the console tells the Guide's frame (its states: the Guide that
    // stayed "open", 0.29), kept to the log until it's full.
    // (Not message 0, sent every frame: it filled the log, 0.30.)
    if (obj && obj == g_frameRoot && m != 0 && m != XM_TIMER && m != 2039 && m != 15 && m != 20 && m != 2073 &&
        m != 3002 && InterlockedIncrement(&g_frameMsgs) <= 40)
    {
        Log("frame msg %u (%u ms)", (unsigned)m, (unsigned)GetTickCount());
        if (m == XM_TIMELINE_END || m == XM_NOTIFY)
            FlushLog();
    }
    // A on the sign-in list (the key at the list or one of its rows, or the
    // list's press): the selection read that follows is the console's pick.
    if (m == XM_KEYDOWN && ((XUIMessageInput*)msg->pvData)->dwKeyCode == VK_PAD_A)
    {
        std::wstring id = Id(obj);
        if (id == L"listUser" || Id(Parent(obj)) == L"listUser")
            g_pickArmed = true;
    }
    else if (m == XM_NOTIFY && ((XUINotify*)msg->pvData)->dwNotify == XN_PRESS &&
             Id(((XUINotify*)msg->pvData)->hObjSource) == L"listUser")
        g_pickArmed = true;
    else if (m == XM_NOTIFY && ((XUINotify*)msg->pvData)->dwNotify == XN_SELCHANGED)
        g_pickArmed = false;
    if (m == XM_GET_ITEMCOUNT || m == XM_GET_SOURCE_TEXT || m == XM_GET_SOURCE_IMAGE || m == XM_GET_CURSEL)
    {
        // (every list asks these while it draws: the name compared in place,
        // no string made, unless it's one of RetroGuide's lists)
        LPCWSTR raw = NULL;
        if (obj && SUCCEEDED(((GetIdFn)p_GetId)(obj, &raw)) && raw)
        {
            if (!wcscmp(raw, L"listUser"))
            {
                if (HideBadAvatar(obj, msg))
                    return S_OK;
            }
            else if ((m == XM_GET_ITEMCOUNT || m == XM_GET_SOURCE_TEXT) &&
                     (!wcscmp(raw, L"TileListId") || !wcscmp(raw, L"SkinsListId")))
                Answer(msg, raw);
        }
    }
    else if (m == XM_NOTIFY)
    {
        XUINotify* n = (XUINotify*)msg->pvData;
        HXUIOBJ src = n->hObjSource;
        // Presses come to the source's parent first; selection and value
        // changes bubble from the container's outer (xuimessage.h), so they're
        // taken wherever they're seen (what they do can be done twice).
        bool first = src && Parent(src) == obj;
        if (n->dwNotify == XN_SET_FOCUS && Id(obj) == L"sceneMainMenu")
            ProfileCount(obj, false);
        if (n->dwNotify == XN_SET_FOCUS && Id(obj) == L"sceneMainMenu" && Child(obj, L"ctlGamerCard"))
        {
            MainMenuParts(obj);
            FillCard(MenuCard(obj));
        }
        bool change = src && (n->dwNotify == XN_SELCHANGED || n->dwNotify == XN_VALUE_CHANGED);
        if (first || change)
        {
            std::wstring id = Id(src);
            if (first && n->dwNotify == XN_PRESS && (id == L"btnSignIn" || id == L"btnX") &&
                Id(obj) == L"sceneMainMenu")
            {
                OpenSignIn();
                msg->bHandled = TRUE;
            }
            else if (first && n->dwNotify == XN_PRESS &&
                     ((id == L"btnNewProfile" && Id(obj) == L"sceneMainMenu") ||
                      (id == L"btnY" && Id(obj) == L"Scene_Signin")))
            {
                OpenCreateProfile();
                msg->bHandled = TRUE;
            }
            else if (n->dwNotify == XN_PRESS && id == L"CustomizeList")
            {
                // hud 913EC6B0: item 0 Dashboard Trim, 1 Guide Background.
                Open(src, XuiListGetCurSel(src, NULL) == 0 ? L"DashStyleSelect.xur" : L"TileSelect.xur");
                msg->bHandled = TRUE;
            }
            else if (n->dwNotify == XN_PRESS && id == L"SkinsListId")
            {
                int i = XuiListGetCurSel(src, NULL);
                if (i == 0)
                    Open(src, L"OptionsPersonalization.xur");
                else if (i >= 1 && i <= 3)
                    SetTheme((DWORD)(i - 1));
                msg->bHandled = TRUE;
            }
            else if (id == L"TileListId" && n->dwNotify == XN_SELCHANGED)
                Preview(src, XuiListGetCurSel(src, NULL));
            else if (id == L"TileListId" && n->dwNotify == XN_PRESS)
            {
                int i = XuiListGetCurSel(src, NULL);
                if (i == 0)
                    Open(src, L"ColorSelect.xur");
                else if (i == 1)
                    StoreBackground(NULL, NULL);
                else if (i - 2 < kTileCount)
                    StoreBackground(kTiles[i - 2].png, NULL);
                msg->bHandled = TRUE;
            }
            else if (n->dwNotify == XN_VALUE_CHANGED && Id(Parent(src)) == L"scnColorSelect")
                FillColour(Child(Parent(src), L"PreviewId"), ColourFromSliders(Parent(src)));
            else if (first && Id(obj) == L"scnColorSelect" && n->dwNotify == XN_PRESS && id == L"btnA")
            {
                DWORD colour = ColourFromSliders(obj);
                StoreBackground(NULL, &colour);
                msg->bHandled = TRUE;
            }
        }
    }
    else if (m == XM_INIT)
    {
        std::wstring id = Id(obj);
        if (id == L"scnSkinSelect")
        {
            // 1888 showed the list and its line once it had the themes (they're
            // hidden in the file, with "Please wait" for downloaded ones).
            HXUIOBJ list = Child(obj, L"SkinsListId"), line = Child(obj, L"txtSelectSkin");
            if (list)
                XuiElementSetShow(list, TRUE);
            if (line)
                XuiElementSetShow(line, TRUE);
        }
        else if (id == L"scnColorSelect")
        {
            // As 913ED258: the sliders from the stored colour, and the preview.
            DWORD colour = StoredColour();
            ((SliderSetFn)p_SliderSetValue)(Child(obj, L"sliderRed"), (colour >> 16) & 0xFF);
            ((SliderSetFn)p_SliderSetValue)(Child(obj, L"sliderGreen"), (colour >> 8) & 0xFF);
            ((SliderSetFn)p_SliderSetValue)(Child(obj, L"sliderBlue"), colour & 0xFF);
            FillColour(Child(obj, L"PreviewId"), colour);
        }
        else if (id == L"sceneMainMenu" || id == L"Scene_Signin")
        {
            PlaceFrame();
            if (id == L"sceneMainMenu")
            {
                ApplyBackground();      // the Guide opening: whoever is signed in now
                ProfileCount(obj, true);
                if (Child(obj, L"ctlGamerCard"))
                {
                    MainMenuParts(obj);
                    FillCard(MenuCard(obj));
                }
            }
        }
    }
    return g_previous ? g_previous(obj, msg) : S_OK;
}

// Test automation (tools/xbauto.py): a value written here over XBDM (setmem;
// the address from build/RetroGuide.map) is acted on, then cleared: a key code
// (VK_PAD_...) pressed and released in the Guide (xam's XuiProcessInput,
// export 841, on the Guide's side), 0xF001 the console's Sign In, 0xF002 its
// Create Profile.

DWORD WINAPI AutoThread(LPVOID)
{
    Log("automation at %08X", (unsigned)(DWORD)&g_guideKey);
    typedef HANDLE (*CreateListenerFn)(ULONGLONG);
    typedef BOOL (*GetNextFn)(HANDLE, DWORD, PDWORD, PULONG_PTR);
    HANDLE listener = ((CreateListenerFn)p_NotifyCreateListener)(XNOTIFY_SYSTEM);
    Log("system notifications: %s", listener ? "listening" : "FAILED");
    for (;;)
    {
        Sleep(30);
        DWORD id = 0;
        ULONG_PTR param = 0;
        while (listener && ((GetNextFn)p_NotifyGetNext)(listener, 0, &id, &param))
            if (id == XN_SYS_UI)
            {
                g_sysUiOpen = param ? 1 : 0;
                if (!param)
                    g_vkFull = 0;           // (the frame starts at Half again)
                Log("the Guide (system UI): %s", param ? "open" : "closed");
            }
        DWORD v = g_guideKey;
        if (!v)
            continue;
        if (v == 0xF001)
        {
            g_guideKey = 0;
            OpenSignIn();
        }
        else if (v == 0xF002)
        {
            g_guideKey = 0;
            OpenCreateProfile();
        }
        else if (v == 0xF003)
        {
            // The Guide opened, as its button does (in a game too, where
            // SlopDash's own automation isn't running).
            g_guideKey = 0;
            typedef DWORD (*ShowGuideFn)(DWORD);
            DWORD r = ((ShowGuideFn)p_ShowGuide)(0);
            Log("auto: the Guide: %u", (unsigned)r);
        }
        else if (v == 0xF004)
        {
            // What the Guide's Xbox Dashboard > Yes does (hud 913E9378 then
            // xam 2105), without the Guide: the exit alone, timed and watched.
            g_guideKey = 0;
            typedef void (*DashLaunchFn)(PVOID);
            static DWORD data[255];
            ZeroMemory(data, sizeof(data));
            DWORD t0 = GetTickCount();
            Log("auto: dashboard launch (2105) at %u ms", (unsigned)t0);
            FlushLog();
            ((DashLaunchFn)p_DashLaunch)(data);
            Log("auto: 2105 returned after %u ms", (unsigned)(GetTickCount() - t0));
            HANDLE t = NULL;
            if (InterlockedCompareExchange(&g_dashWatch, 1, 0) == 0 &&
                NT_OK(ExCreateThread(&t, 0, NULL, NULL, WatchDashboard, NULL, 2)) && t)
                CloseHandle(t);
            FlushLog();
        }
        else
        {
            // A key: the filter presses it while the Guide shows (DeliverGuideKey);
            // not taken within 3 s (the Guide closed), dropped.
            g_guideKeyTime = GetTickCount();
            for (int i = 0; i < 210 && g_guideKey == v; i++)
                Sleep(30);
            if (g_guideKey == v)
            {
                Log("auto key %04X: not delivered (the Guide isn't open)", (unsigned)v);
                g_guideKey = 0;
            }
            g_guideKeyTime = 0;
        }
    }
}

void Install()
{
    if (!Resolve())
        return;
    HANDLE autoThread = NULL;
    if (NT_OK(ExCreateThread(&autoThread, 0, NULL, NULL, AutoThread, NULL, 2)) && autoThread)
        CloseHandle(autoThread);
    g_previous = ((SetMessageFilterFn)p_SetMessageFilter)(Filter);
    Log("1888 Guide behaviour on (filter chained to %p)", g_previous);
    PlaceFrame();
    ApplyBackground();
    UseBladeBoxes();
}

}  // namespace g1888
