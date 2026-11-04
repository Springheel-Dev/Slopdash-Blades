// 9199's game library, rebuilt (see nxe_library.h). Addresses are in the
// user's 2.0.9199 dash.xex (load address 92000000), read 2026-11-04 with the
// XDK's own disassembler.
//
// The arcade package's classes are registered at 9226A0D4..9226AB2C. Most
// share a message switch (922694E8) that calls the C++ object's virtuals:
// +10 XM_GET_SOURCE_TEXT, +14 XM_INIT, +1C XM_MSG_RETURN, +20 a press
// (XM_NOTIFY 1), +24 / +28 notifies 4 and 2, +2C XM_TIMER, +30 / +34
// XM_TRANSITION_START / END.

#include "theme/nxe/nxe_library.h"

#include <xtl.h>
#include <xui.h>
#include <xuiapp.h>
#include <string>
#include <vector>

#include "core/library.h"
#include "platform/achievements.h"
#include "platform/launcher.h"
#include "platform/log.h"
#include "platform/resources.h"
#include "platform/scanner.h"

namespace {

NxeRomeInsertPanelFn g_insertPanel = NULL;

std::wstring ArcadeBase()
{
    std::wstring base;
    PackageLocator(L"arcade", base);
    return base;
}

// arcade#Strings.xus, string n (927F1660's table: 9226ABB0).
const wchar_t* ArcadeString(DWORD n)
{
    static HXUISTRINGTABLE table = NULL;
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        HRESULT hr = XuiLoadStringTableFromFile((ArcadeBase() + L"Strings.xus").c_str(), &table);
        Log("nxe library: arcade Strings.xus %08X", (unsigned)hr);
    }
    const wchar_t* s = table ? XuiLookupStringTableByIndex(table, n) : NULL;
    return s ? s : L"";
}

HRESULT CreateArcadeScene(const wchar_t* file, void* init, HXUIOBJ* scene)
{
    std::wstring base = ArcadeBase();
    HRESULT hr = base.empty() ? E_FAIL : XuiSceneCreate(base.c_str(), file, init, scene);
    Log("nxe library: arcade#%S: %08X", file, (unsigned)hr);
    return hr;
}

HRESULT InsertPanel(HXUIOBJ rome, int index, HXUIOBJ panel)
{
    if (g_insertPanel)
        return g_insertPanel(rome, index, panel);
    Log("nxe library: no Rome strip yet: panel %d added as a plain child", index);
    return XuiElementAddChild(rome, panel);
}

// --- The list's entries ------------------------------------------------------------
// RecentGamesPanel's list (+C90, 24-byte entries: +0 the title, +10 and +14
// its gamerscore numbers; +C98 how many). Here: a library game (Games()
// index) with the profile's numbers for it.
struct Entry
{
    size_t game;
    int total, earned;
};
std::vector<Entry> g_entries;
const size_t kShown = 10;

int Signed()
{
    for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
    {
        XUSER_SIGNIN_STATE s = XUserGetSigninState(i);
        if (s != eXUserSigninState_NotSignedIn)
            return (int)i;
    }
    return -1;
}

// 92271DA0: as many of the profile's played titles as its sign-in allows
// (not signed in 1, signed in locally 4, to Xbox LIVE 10; +1D8's list, most
// recent first), each through 92271C50; then the console's other content
// (+4E4 records) through the same, until there are 20; at most 10 are shown.
// What 92271C50 lets in isn't read yet (open): here a title counts once, and
// only if SlopDash's library has it.
void BuildEntries()
{
    g_entries.clear();
    const std::vector<library::Game>& games = Games();
    std::vector<bool> taken(games.size(), false);
    int user = Signed();
    int allowed = 1;
    if (user >= 0)
        allowed = XUserGetSigninState(user) == eXUserSigninState_SignedInLocally ? 4 : 10;
    XUID xuid = 0;
    AchievementData data;
    if (user >= 0 && SUCCEEDED(XUserGetXUID(user, &xuid)) && LoadAchievements(xuid, data, true))
        for (size_t t = 0; t < data.titles.size() && allowed > 0; t++, allowed--)
            for (size_t i = 0; i < games.size(); i++)
                if (!taken[i] && games[i].titleId == data.titles[t].info.titleId)
                {
                    Entry e = { i, data.titles[t].info.gamerscore, data.titles[t].info.earned };
                    g_entries.push_back(e);
                    taken[i] = true;
                    break;
                }
    for (size_t i = 0; i < games.size() && g_entries.size() < 20; i++)
        if (!taken[i])
        {
            Entry e = { i, 0, 0 };
            g_entries.push_back(e);
        }
}

size_t ShownCount()
{
    return g_entries.size() < kShown ? g_entries.size() : kShown;
}

// --- RecentGamesList ------------------------------------------------------------------
// Registered at 9226A62C on XuiList (16 bytes, vtable 920203D4, handler
// 92269440):
//   - XM_GET_SOURCE_TEXT (92271560), for a list item: iData 0 the title's
//     name (+2034h of its record); 1 a string of its own (vtable +28, not
//     read yet: open); 2 its gamerscore as arcade Strings 11 ("%d/%d") of +14
//     and +10, when +10 isn't 0 (for an arcade title, 92278EA0 must agree:
//     not read, open), else "".
//   - XM_GET_SOURCE_IMAGE (92270D78): iData 0 the title's own image when it
//     has one (+0E and its vtable +4, +8), else "GameImg.png"; 1
//     sharedres://GScore_white.png when +10 isn't 0.
//   - XM_GET_ITEMCOUNT (all, 92270E58): +8, the count the panel set.
class CRecentGamesList : public CXuiListImpl
{
public:
    XUI_IMPLEMENT_CLASS(CRecentGamesList, L"RecentGamesList", XUI_CLASS_LIST)

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_GET_SOURCE_TEXT(OnGetSourceText)
        XUI_ON_XM_GET_SOURCE_IMAGE(OnGetSourceImage)
        XUI_ON_XM_GET_ITEMCOUNT_ALL(OnGetItemCountAll)
    XUI_END_MSG_MAP()

private:
    wchar_t m_score[260];
    std::wstring m_path;

    HRESULT OnGetSourceText(XUIMessageGetSourceText* data, BOOL& handled)
    {
        if (!data->bItemData || data->iItem < 0 || (size_t)data->iItem >= ShownCount())
            return S_OK;
        const Entry& e = g_entries[data->iItem];
        if (data->iData == 0)
            data->szText = Games()[e.game].name.c_str();
        else if (data->iData == 2)
        {
            m_score[0] = 0;
            if (e.total)
                swprintf_s(m_score, ArcadeString(11), e.earned, e.total);
            data->szText = m_score;
        }
        else
            return S_OK;
        handled = TRUE;
        return S_OK;
    }
    HRESULT OnGetSourceImage(XUIMessageGetSourceImage* data, BOOL& handled)
    {
        if (!data->bItemData || data->iItem < 0 || (size_t)data->iItem >= ShownCount())
            return S_OK;
        const Entry& e = g_entries[data->iItem];
        if (data->iData == 0)
        {
            m_path = Games()[e.game].icon.empty() ? ArcadeBase() + L"GameImg.png" : IconLocator(e.game);
            data->szPath = m_path.c_str();
        }
        else if (data->iData == 1 && e.total)
            data->szPath = L"sharedres://GScore_white.png";
        else
            return S_OK;
        handled = TRUE;
        return S_OK;
    }
    HRESULT OnGetItemCountAll(XUIMessageGetItemCount* data, BOOL& handled)
    {
        data->cItems = (int)ShownCount();
        handled = TRUE;
        return S_OK;
    }
};

// --- RecentGamesPanel -----------------------------------------------------------------
// arcade#RecentGamesFilterPanel.xur. Registered at 9226A594 on XuiScene
// (3252 bytes, constructor 92271170). XM_INIT (922712A8): the base's
// (92272C00), its elements (922710A0: lstRecentGames +CB0, labEmpty +CA4,
// waitCursorControl, legend_y +CAC, legend_a +CA8), then the list filled
// (vtable +38 -> 92271DA0, above). With nothing to show, labEmpty is shown
// and legend_y and legend_a hidden (92270ED8 with 0); the wait cursor is
// hidden when it's done.
// A press (92271310), after its usage event (xam 2860-2865: "Libraries",
// "Library/Games/GameList/"...; not sent here):
//   - on the list: the selected entry's title opened in
//     arcade#TitleDetailsRomeScene (92279DC0, the title as its init);
//   - on legend_y ("Play"): the title started (92278F80); if that fails, its
//     details as above.
// TitleDetailsRomeScene isn't rebuilt yet (open): it opens as its stand-in.
class CRecentGamesPanel : public CXuiSceneImpl
{
public:
    XUI_IMPLEMENT_CLASS(CRecentGamesPanel, L"RecentGamesPanel", XUI_CLASS_SCENE)

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_INIT(OnInit)
        XUI_ON_XM_NOTIFY_PRESS(OnPress)
    XUI_END_MSG_MAP()

private:
    HXUIOBJ m_list, m_empty, m_wait, m_y, m_a;

    HRESULT OnInit(XUIMessageInit*, BOOL&)
    {
        m_list = m_empty = m_wait = m_y = m_a = NULL;
        XuiElementGetChildById(m_hObj, L"lstRecentGames", &m_list);
        XuiElementGetChildById(m_hObj, L"labEmpty", &m_empty);
        XuiElementGetChildById(m_hObj, L"waitCursorControl", &m_wait);
        XuiElementGetChildById(m_hObj, L"legend_y", &m_y);
        XuiElementGetChildById(m_hObj, L"legend_a", &m_a);
        BuildEntries();
        size_t n = ShownCount();
        if (m_list)
        {
            XuiListDeleteItems(m_list, 0, XuiListGetItemCount(m_list));
            XuiListInsertItems(m_list, 0, (int)n);
        }
        if (m_empty)
            XuiElementSetShow(m_empty, n == 0);
        if (n == 0)
        {
            if (m_y)
                XuiElementSetShow(m_y, FALSE);
            if (m_a)
                XuiElementSetShow(m_a, FALSE);
        }
        if (m_wait)
            XuiElementSetShow(m_wait, FALSE);
        Log("nxe library: Recent Games: %u of %u entries shown", (unsigned)n, (unsigned)g_entries.size());
        return S_OK;
    }
    int Selected()
    {
        int sel = m_list ? XuiListGetCurSel(m_list, NULL) : -1;
        return sel >= 0 && (size_t)sel < ShownCount() ? sel : -1;
    }
    void OpenDetails(int sel)
    {
        HXUIOBJ scene = NULL;
        if (SUCCEEDED(CreateArcadeScene(L"TitleDetailsRomeScene.xur", NULL, &scene)) && scene)
            XuiSceneNavigateForward(m_hObj, FALSE, scene, XUSER_INDEX_ANY);
        Log("nxe library: details of entry %d (TitleDetailsRomeScene not rebuilt yet)", sel);
    }
    HRESULT OnPress(HXUIOBJ source, BOOL& handled)
    {
        int sel = Selected();
        if (source == m_list && sel >= 0)
        {
            OpenDetails(sel);
            handled = TRUE;
        }
        else if (source == m_y && sel >= 0)
        {
            LaunchGame(Games()[g_entries[sel].game]);   // returns only if it failed
            OpenDetails(sel);
            handled = TRUE;
        }
        return S_OK;
    }
};

// --- ArcadeFilterScene ----------------------------------------------------------------
// arcade#ArcadeFilterScene.xur. Registered at 9226A6C4 on RomeRootScene (3224
// bytes, constructor 92269498, vtable 92020400). XM_INIT (922723A8):
//   - the message goes to the base first (92488608: XuiGetBaseObject, then
//     XM_INIT with the same data);
//   - the Rome part (XuiDynamicCast to RomeRootScene, its C++ object at
//     +C94);
//   - arcade#RecentGamesFilterPanel.xur created and inserted as panel 0,
//     arcade#CollectionFilterPanel.xur as panel 1 (92491330); their objects
//     kept at +C90 and +C8C;
//   - 92272228: signed in to Xbox LIVE with the "MarketplaceLibraryEnabled"
//     setting, a third panel (92145480) at 2; otherwise panel 2 removed
//     (92491390). SlopDash has no Xbox LIVE, so there's no third panel.
class CArcadeFilterScene : public CXuiSceneImpl
{
public:
    XUI_IMPLEMENT_CLASS(CArcadeFilterScene, L"ArcadeFilterScene", L"RomeRootScene")

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_INIT(OnInit)
    XUI_END_MSG_MAP()

private:
    HRESULT OnInit(XUIMessageInit* init, BOOL& handled)
    {
        HXUIOBJ base = NULL;
        XuiGetBaseObject(m_hObj, &base);
        if (base)
        {
            XUIMessage msg;
            XUIMessageInit data;
            XuiMessageInit(&msg, &data, init ? init->pvInitData : NULL);
            XuiSendMessage(base, &msg);
        }
        handled = TRUE;
        static const wchar_t* const kPanels[] = { L"RecentGamesFilterPanel.xur", L"CollectionFilterPanel.xur" };
        for (int i = 0; i < 2; i++)
        {
            HXUIOBJ panel = NULL;
            if (SUCCEEDED(CreateArcadeScene(kPanels[i], NULL, &panel)) && panel)
                Log("nxe library: panel %d: %08X", i, (unsigned)InsertPanel(m_hObj, i, panel));
        }
        return S_OK;
    }
};

bool g_late = false;

}  // namespace

HRESULT NxeNavToGamesLibrary(HXUIOBJ from)
{
    HXUIOBJ scene = NULL;
    HRESULT hr = CreateArcadeScene(L"ArcadeFilterScene.xur", NULL, &scene);
    if (FAILED(hr) || !scene)
        return FAILED(hr) ? hr : E_FAIL;
    hr = XuiSceneNavigateForward(from, FALSE, scene, XUSER_INDEX_ANY);
    if (FAILED(hr))
        XuiDestroyObject(scene);
    Log("nxe library: navigated: %08X", (unsigned)hr);
    return hr;
}

void SetNxeRomeInsertPanel(NxeRomeInsertPanelFn fn)
{
    g_insertPanel = fn;
}

void RegisterNxeLibraryClasses()
{
    Log("nxe library: RecentGamesList %08X, RecentGamesPanel %08X", (unsigned)CRecentGamesList::Register(),
        (unsigned)CRecentGamesPanel::Register());
}

void RegisterNxeLibraryClassesLate()
{
    // The pack's stand-in for it goes first: its base is registered by now.
    HRESULT un = XuiUnregisterClass(L"ArcadeFilterScene");
    HRESULT hr = CArcadeFilterScene::Register();
    g_late = SUCCEEDED(hr);
    Log("nxe library: ArcadeFilterScene %08X (stand-in removed: %08X)", (unsigned)hr, (unsigned)un);
}

void UnregisterNxeLibraryClasses()
{
    CRecentGamesList::Unregister();
    CRecentGamesPanel::Unregister();
    if (g_late)
        CArcadeFilterScene::Unregister();
    g_late = false;
}
