// Games Library views (Games Library > Y > Library View), each library its
// own (library_settings.h). "list" (List & Description) is the Blades screen as
// it is: the list, and the info panel beside it (the description, or the cover
// art: the user's choice). The others are built on that same screen, in its
// look: its green panel, the skin's label styles, the info pane's frame
// (Metapane) around the highlighted game, and the game covers SlopDash
// caches. The list stays in place, invisible, holding the focus and the
// selection; these views follow it, and turn left/right (and up/down in the
// grids) into moves along it.
//
// Included by blades.cpp, inside its anonymous namespace, after ShowSelectedGame.

struct Box
{
    float x, y, w, h, a;            // place, size, opacity
};

struct ViewItem
{
    HXUIOBJ obj;
    Box now, target;
    int game;                       // the game whose cover it shows (-1: none yet)
    bool placed;                    // put at `now` at least once (0.0.62: grid covers that
                                    // never moved were never placed, so they didn't show)
};

struct LibraryViewState
{
    std::string id;                 // the view on show ("" before the first)
    std::string stamp;              // ... and its options (LibraryViewStamp): redrawn when it changes
    HXUIOBJ scene;
    std::vector<ViewItem> covers;   // one per cover slot
    std::vector<HXUIOBJ> names;     // Index: one label per name slot
    ViewItem frame;                 // Metapane behind the highlighted cover
    std::vector<HXUIOBJ> made;      // everything the view created (removed on a switch)
    HXUIOBJ title, sub, body, count;   // count: the views' own centred "N of M"
    HXUIOBJ mask;                   // the blade's face: everything above is drawn in it, clipped
    int sel, top;                   // highlighted game; the first row (Index: column) shown
    bool animating;
    DWORD stepAt;                   // the last animation step's time
};
LibraryViewState g_lv;

const DWORD kViewAnimTimer = 0x56414E49;    // "VANI"
const float kCenterX = 560.0f;              // the screen's middle (1120 wide)

// The blade's shape is a mask (the user's rule for every theme, 2026-10-15:
// Cover Flow's outer covers spilled over the blade's sides). The views draw
// inside the blade's face, clipped to it: measured on the console from 1888's
// Games blade with the library open (x 228..1729, y 128..895 of the 1920 x 1080
// picture). Its sides are nearly straight where the covers are (within 8 px).
const float kFaceX = 134.0f, kFaceY = 92.0f, kFaceW = 874.0f, kFaceH = 545.0f;
const int kFlowSide = 4;                    // covers each side in Cover Flow
float g_maskY = kFaceY;                     // the mask's top now (the grids' is lower)

// The grids: rows of covers sized to fill the views' area (x 145..975,
// y 152..578: the blade's face less the name at its foot), a cover's shape
// (0.73 wide per tall) kept. (From y 152: the highlight frame on the top
// row came up into the header band at 132.)
struct GridShape
{
    int cols, rows;
    float w, h, gx, gy, y0;
};
const float kGridTop = 152.0f, kGridHeight = 426.0f, kGridWidth = 830.0f;
const float kGridTitleY = 590.0f, kGridTitlePoints = 10.0f;     // the name at the blade's foot

GridShape MakeGrid(int rows, int cols)
{
    GridShape g;
    g.rows = rows;
    g.cols = cols;
    g.gy = rows >= 4 ? 10.0f : rows == 3 ? 12.0f : 22.0f;
    g.gx = cols >= 9 ? 12.0f : 18.0f;
    float h = (kGridHeight - (rows - 1) * g.gy) / rows;
    float byWidth = (kGridWidth - (cols - 1) * g.gx) / cols / 0.73f;
    g.h = h < byWidth ? h : byWidth;
    g.w = g.h * 0.73f;
    g.y0 = kGridTop + (kGridHeight - (rows * g.h + (rows - 1) * g.gy)) / 2;
    return g;
}

bool IsGrid(const std::string& v)
{
    return v == "grid" || v == "tiles";
}

// Tiles: rows rolling with the selection, 3 x 7 until the user picks
// another size (the user's set, 2026-10-15).
GridShape Shape(const std::string& v)
{
    int rows = 2, cols = 5;
    if (v == "tiles")
        LibraryTilesSize(rows, cols);
    else
        LibraryGridSize(rows, cols);
    return MakeGrid(rows, cols);
}

bool IsListView(const std::string& v)
{
    return v.empty() || v == "list";
}

int WrapIndex(int i, int n)
{
    return n > 0 ? ((i % n) + n) % n : 0;
}

std::wstring CoverOrIcon(int game)
{
    std::wstring c = CoverLocator((size_t)game);
    return c.empty() ? IconLocator((size_t)game) : c;
}

void Apply(HXUIOBJ obj, const Box& b)
{
    D3DXVECTOR3 pos(b.x, b.y, 0);
    XuiElementSetPosition(obj, &pos);
    XuiElementSetBounds(obj, b.w, b.h);
    XuiElementSetOpacity(obj, b.a);
    XuiElementSetShow(obj, b.a > 0.01f);
}

// A view's own element at b (in the screen's design), inside the mask.
void Put(HXUIOBJ obj, const Box& b)
{
    Box in = b;
    if (g_lv.mask)
    {
        in.x -= kFaceX;
        in.y -= g_maskY;
    }
    Apply(obj, in);
}

// What the views draw goes in the mask (the screen itself without one).
HXUIOBJ ViewParent()
{
    return g_lv.mask ? g_lv.mask : g_lv.scene;
}

// Shows a game's cover in a slot, only if it isn't already there: loading a
// cover (a JPEG) on every move made the views lag.
void SetCover(ViewItem& c, int game)
{
    if (c.game == game || !c.obj)
        return;
    c.game = game;
    XuiImageElementSetImagePath(c.obj, CoverOrIcon(game).c_str());
}

// --- Where each view puts things (in the screen's 1120 x 770 design) ----------------
// Cover Flow: the highlighted cover big in the middle, neighbours smaller and
// stacked away to each side, bottoms lined up. All solid: see-through covers
// over each other looked messy.
Box FlowBox(int o)
{
    static const float kScale[] = { 1.0f, 0.70f, 0.58f, 0.48f, 0.40f };
    int d = o < 0 ? -o : o;
    if (d > kFlowSide)
        d = kFlowSide + 1;
    float s = kScale[d > kFlowSide ? kFlowSide : d];
    Box b;
    b.w = 210 * s;
    b.h = 288 * s;
    float cx = d == 0 ? kCenterX : kCenterX + (o < 0 ? -1 : 1) * (200.0f + (d - 1) * 96.0f);
    b.x = cx - b.w / 2;
    b.y = 170 + (288 - b.h);
    b.a = d > kFlowSide ? 0.0f : 1.0f;
    return b;
}

// Grid and Tiles: cover k of the shown rows (row may be -1 or rows: Tiles' rows
// rolling in and out); the highlighted cover a little bigger and fully opaque.
Box GridBox(const GridShape& g, int col, int row, bool highlighted)
{
    const float x0 = kCenterX - (g.cols * g.w + (g.cols - 1) * g.gx) / 2;
    Box b;
    float s = highlighted ? 1.08f : 1.0f;
    b.w = g.w * s;
    b.h = g.h * s;
    b.x = x0 + col * (g.w + g.gx) - (b.w - g.w) / 2;
    b.y = g.y0 + row * (g.h + g.gy) - (b.h - g.h) / 2;
    b.a = row < 0 || row >= g.rows ? 0.0f : highlighted ? 1.0f : 0.75f;
    return b;
}

const Box kMarqueeCover = { 146, 160, 262, 358, 1.0f };    // (its frame inside the blade's face)

// Index: the names in columns, as small as the skin's text goes; small icons
// beside them if the user wants them.
const int kIndexRows = 21, kIndexCols = 3;
const float kIndexTop = 148.0f, kIndexRowH = 19.0f, kIndexColW = 284.0f, kIndexPoints = 8.0f, kIndexIcon = 16.0f;

Box IndexBox(int col, int row, bool icons)
{
    const float x0 = kCenterX - kIndexCols * kIndexColW / 2;
    Box b = { x0 + col * kIndexColW + (icons ? kIndexIcon + 6 : 0), kIndexTop + row * kIndexRowH,
              kIndexColW - 10 - (icons ? kIndexIcon + 6 : 0), kIndexRowH, 1.0f };
    return b;
}

Box Around(const Box& b, float margin)
{
    Box f = { b.x - margin, b.y - margin, b.w + 2 * margin, b.h + 2 * margin, b.a > 0 ? 1.0f : 0.0f };
    return f;
}

bool Visible(int o, int n)
{
    // Fewer games than slots: each game shown once.
    int d = o < 0 ? -o : o;
    return 2 * d < n || (n % 2 == 0 && o == n / 2);
}

// The text lines' places under the covers.
float TitleY(const std::string& v)
{
    if (IsGrid(v))
    {
        GridShape g = Shape(v);
        return g.y0 + g.rows * g.h + (g.rows - 1) * g.gy + 14;
    }
    return 470.0f;
}

// --- Building and updating --------------------------------------------------------
HXUIOBJ MakeElementIn(HXUIOBJ scene, const wchar_t* cls, const wchar_t* visual, std::vector<HXUIOBJ>& made)
{
    HXUIOBJ obj = NULL;
    if (FAILED(XuiCreateObject(cls, &obj)) || !obj)
        return NULL;
    if (visual)
        SetStringProperty(obj, L"Visual", visual);
    XuiElementAddChild(scene, obj);
    made.push_back(obj);
    return obj;
}

HXUIOBJ MakeElement(HXUIOBJ, const wchar_t* cls, const wchar_t* visual)
{
    return MakeElementIn(ViewParent(), cls, visual, g_lv.made);
}

HXUIOBJ MakeLabelIn(HXUIOBJ scene, const wchar_t* visual, float x, float y, float w, float h, float points,
                    std::vector<HXUIOBJ>& made)
{
    HXUIOBJ l = MakeElementIn(scene, L"XuiLabel", visual, made);
    if (!l)
        return NULL;
    D3DXVECTOR3 pos(x, y, 0);
    XuiElementSetPosition(l, &pos);
    XuiElementSetBounds(l, w, h);
    if (points > 0)
        SetFloatProperty(l, L"PointSize", points);
    return l;
}

HXUIOBJ MakeLabel(HXUIOBJ, const wchar_t* visual, float x, float y, float w, float h, float points)
{
    if (g_lv.mask)
    {
        x -= kFaceX;
        y -= g_maskY;
    }
    return MakeLabelIn(ViewParent(), visual, x, y, w, h, points, g_lv.made);
}

void DestroyAll(std::vector<HXUIOBJ>& made)
{
    for (size_t i = 0; i < made.size(); i++)
    {
        XuiElementUnlink(made[i]);
        XuiDestroyObject(made[i]);
    }
    made.clear();
}

void ClearLaunch();

void ClearView()
{
    ClearLaunch();
    DestroyAll(g_lv.made);
    if (g_lv.mask)
    {
        XuiElementUnlink(g_lv.mask);
        XuiDestroyObject(g_lv.mask);
    }
    g_lv.mask = NULL;
    g_lv.covers.clear();
    g_lv.names.clear();
    g_lv.frame.obj = g_lv.title = g_lv.sub = g_lv.body = g_lv.count = NULL;
    g_lv.animating = false;
}

// The blade's face, its children clipped to it. The grids' mask is the covers'
// band (y 140..590, room for the highlight): Tiles' rows rolling in and out
// went over the header and the name at the foot (the user, 2026-10-15).
void MakeMask(HXUIOBJ scene, float y, float h)
{
    HXUIOBJ m = NULL;
    if (FAILED(XuiCreateObject(L"XuiGroup", &m)) || !m)
        return;
    SetStringProperty(m, L"Id", L"rdViewMask");
    D3DXVECTOR3 pos(kFaceX, y, 0);
    XuiElementSetPosition(m, &pos);
    XuiElementSetBounds(m, kFaceW, h);
    g_maskY = y;
    SetBoolProperty(m, L"ClipChildren", true);
    XuiElementAddChild(scene, m);
    g_lv.mask = m;
}

void StartAnimation()
{
    if (!g_lv.animating && g_lv.scene)
    {
        g_lv.animating = true;
        g_lv.stepAt = GetTickCount();
        XuiSetTimer(g_lv.scene, kViewAnimTimer, 10);
    }
}

// One animation step: everything eases towards its target, by the time since
// the last step (a fixed share a step before 0.0.121: a late frame slowed the
// slide, then it jumped, and Cover Flow juddered). False when done.
bool StepAnimation()
{
    DWORD now = GetTickCount();
    float dt = (float)(now - g_lv.stepAt);
    g_lv.stepAt = now;
    if (dt > 100.0f)
        dt = 100.0f;
    // The share of the way left covered in dt: 26% each 60th of a second.
    float k = 1.0f - powf(0.74f, dt / 16.67f);
    bool moving = false;
    std::vector<ViewItem*> items;
    for (size_t i = 0; i < g_lv.covers.size(); i++)
        items.push_back(&g_lv.covers[i]);
    if (g_lv.frame.obj)
        items.push_back(&g_lv.frame);
    for (size_t i = 0; i < items.size(); i++)
    {
        Box& n = items[i]->now;
        const Box& t = items[i]->target;
        float* a[] = { &n.x, &n.y, &n.w, &n.h, &n.a };
        const float b[] = { t.x, t.y, t.w, t.h, t.a };
        bool changed = false;
        for (int c = 0; c < 5; c++)
        {
            float d = b[c] - *a[c];
            float limit = c == 4 ? 0.01f : 0.4f;
            if (d > limit || d < -limit)
            {
                *a[c] += d * k;
                changed = true;
            }
            else if (*a[c] != b[c])
            {
                *a[c] = b[c];
                changed = true;
            }
        }
        if (changed || !items[i]->placed)
        {
            Put(items[i]->obj, n);      // only what moved (and everything once)
            items[i]->placed = true;
            if (changed)
                moving = true;
        }
    }
    return moving;
}

// The text under (or beside) the covers.
void ShowViewText(int game)
{
    const std::vector<library::Game>& games = Games();
    if (game < 0 || game >= (int)games.size())
    {
        if (g_lv.title)
            XuiControlSetText(g_lv.title, games.empty() ? L"No games found" : L"");
        return;
    }
    const library::Game& g = games[game];
    if (g_lv.count)
    {
        wchar_t b[32];
        _snwprintf_s(b, 32, _TRUNCATE, L"%d of %d", game + 1, (int)games.size());
        XuiControlSetText(g_lv.count, b);
    }
    if (!g_lv.title && !g_lv.sub && !g_lv.body)
        return;
    catalog::Details d;
    bool details = GameDetails((size_t)game, d);
    std::wstring line = details ? (d.developer.empty() ? d.publisher : d.developer) : KindText(g.kind);
    if (details && !d.genre.empty())
        line += (line.empty() ? L"" : L"  |  ") + d.genre;
    if (details && !d.released.empty())
        line += (line.empty() ? L"" : L"  |  ") + d.released;
    if (g_lv.title)
        XuiControlSetText(g_lv.title, g.name.c_str());
    if (g_lv.sub)
        XuiControlSetText(g_lv.sub, line.c_str());
    if (g_lv.body)
    {
        std::wstring about = details ? d.description : (IsBoilerplate(g.description) ? L"" : g.description);
        XuiControlSetText(g_lv.body, about.c_str());
    }
}

void RaiseText()
{
    HXUIOBJ text[] = { g_lv.title, g_lv.sub, g_lv.count };
    for (int t = 0; t < 3; t++)
        if (text[t])
        {
            XuiElementUnlink(text[t]);
            XuiElementAddChild(ViewParent(), text[t]);
        }
}

// Index: the names on show from column `top` on, the highlight's frame.
void ShowIndex(int sel, int n)
{
    int perPage = kIndexRows * kIndexCols;
    int col = sel / kIndexRows;
    if (col < g_lv.top)
        g_lv.top = col;
    if (col >= g_lv.top + kIndexCols)
        g_lv.top = col - kIndexCols + 1;
    bool icons = IndexIcons();
    const std::vector<library::Game>& games = Games();
    for (int k = 0; k < perPage && k < (int)g_lv.names.size(); k++)
    {
        int game = g_lv.top * kIndexRows + k;
        bool shown = game < n;
        XuiControlSetText(g_lv.names[k], shown ? games[game].name.c_str() : L"");
        if (icons && k < (int)g_lv.covers.size())
        {
            ViewItem& c = g_lv.covers[k];
            if (shown)
                SetCover(c, game);
            Box at = IndexBox(k / kIndexRows, k % kIndexRows, true);
            Box ic = { at.x - kIndexIcon - 6, at.y + (kIndexRowH - kIndexIcon) / 2, kIndexIcon, kIndexIcon,
                       shown ? 1.0f : 0.0f };
            c.target = c.now = ic;
            c.placed = false;
        }
    }
    int k = sel - g_lv.top * kIndexRows;
    Box at = IndexBox(k / kIndexRows, k % kIndexRows, icons);
    if (icons)
    {
        at.x -= kIndexIcon + 6;
        at.w += kIndexIcon + 6;
    }
    g_lv.frame.target = Around(at, 3);
    if (!g_lv.frame.now.w)
        g_lv.frame.now = g_lv.frame.target;
}

// --- Launch (the user, 2026-11-02): the 2005 "Select a Game" screen -----------------
// The library as the Xbox 360 retail kiosk showed games in 2005: a list down the
// left (the game's tile, name, maker, and what the game is on the right), and the
// highlighted game's screenshot, story, age rating and Available Content on the
// right. That screen isn't in any dashboard file, so it's made of 1888's own
// parts (checked 2026-11-02): the list on skin Metapane (the darker panel, its
// edge the divider), each row the All Games list's row visual (skin
// btn_twoline-icon_RightText, 855 x 70, drawn at the list's width; its Focus
// state, shine and all, played on the visual itself on the highlighted row; its
// XuiImage1, sharedres GScore.png, hidden: it stood over the row's text), the
// scroll arrows its list's (scr_ScrollEndUp/Down), the logo dashcomm's
// xboxLogo.png, the rating dashcomm's ESRB_*.png from the game's own xex header
// (scanner GameEsrb), Available Content's picture gamesbla's ico_32x_demos (a
// disc). The screenshot is the catalog's (fetcher.cpp shot.jpg), else the cover.
// Sizes as the reference picture's (1200 x 675: list 197..645, screenshot
// 668..1000 x 132..318 in a white edge, story under it in dark bold, ESRB at
// 668,491, Available Content's box 802..1000 x 494..551), at 1.036 design units
// a pixel from the list's top left (152, 150). The details (the user, 2026-11-02:
// "the minute details"): the highlighted row is a tab, out of the list's panel
// to the left, the panel's edges going round it (the panel in two, above and
// below it); each row's "XBOX 360" is the wordmark, white, on a plaque (a light
// edge above, a shadow below); the header's logo is the orb and the wordmark side
// by side. 1888 has no such logo or tag: both are dashcomm xboxLogo.png's halves
// (main.cpp slopdash://crop/: the orb 90,5 125 x 123, the wordmark 6,131 291 x 60).
// Row text dark, as the reference's.
const int kLaunchRows = 6;
const float kLaunchX = 152.0f, kLaunchTop = 150.0f, kLaunchRowH = 69.0f, kLaunchW = 466.0f;
const float kLaunchRowVisualW = 855.0f, kLaunchRowVisualH = 70.0f;     // (the row visual's own size)
const float kLaunchRightX = 640.0f, kLaunchRightW = 344.0f;
const float kLaunchShotH = 193.0f;
const unsigned kLaunchStoryColour = 0xE60F0F0F;    // (1888's own dark text: skin Label_Body's)
const float kLaunchTabOut = 8.0f;                  // (how far the highlighted row stands out to the left)
const float kLaunchTagW = 83.0f, kLaunchTagH = 29.0f;
const wchar_t* const kLaunchOrb = L"slopdash://crop/90,5,125,123,0/";
const wchar_t* const kLaunchWordmark = L"slopdash://crop/6,131,291,60,0/";
const wchar_t* const kLaunchWordmarkWhite = L"slopdash://crop/6,131,291,60,1/";

struct LaunchRow
{
    HXUIOBJ bg, visual, cover, name, maker, kind, mark;
    std::vector<HXUIOBJ> tag;       // the plaque under the kind: fill, light top, shadow
    int game;                       // shown in it now (-1: none)
    int focus;                      // its visual's state: 1 Focus, 0 Normal, -1 not set yet
    int tab;                        // where it is: 1 out as the tab, 0 in the list, -1 not placed yet
};
struct LaunchState
{
    std::vector<LaunchRow> rows;
    HXUIOBJ shot, desc, rating, contentLabel, disc, logo, orb, up, down;
    HXUIOBJ paneAbove, paneBelow;   // the list's panel, above and below the tab
    std::vector<HXUIOBJ> contentBox;   // Available Content's box: fill and edges
    int top;
    int shotGame;
    int ratingShown;                // the ESRB value shown (-2: none yet)
    std::wstring header;            // the screen's own header, given back when the view changes
};
LaunchState g_launch;

std::wstring DashFile(const wchar_t* package, const wchar_t* file)
{
    std::wstring base;
    return PackageLocator(package, base) ? base + file : L"";
}

HXUIOBJ LaunchImage(HXUIOBJ scene, const Box& b, const std::wstring& path)
{
    HXUIOBJ img = MakeElement(scene, L"XuiImage", NULL);
    if (!img)
        return NULL;
    SetUintProperty(img, L"SizeMode", 0x10);       // fit, keeping its shape
    if (!path.empty())
        XuiImageElementSetImagePath(img, path.c_str());
    Put(img, b);
    return img;
}

bool SetColourProperty(HXUIOBJ obj, const wchar_t* name, unsigned argb)
{
    DWORD id = 0;
    if (!obj || FAILED(XuiObjectGetPropertyId(obj, name, &id)))
        return false;
    XUIElementPropVal v;
    XUIElementPropVal_SetColorFromUint(&v, argb);
    return SUCCEEDED(XuiObjectSetProperty(obj, id, 0, &v));
}

// Text presenters under obj, at any depth: dark (and bold).
int DarkTextIn(HXUIOBJ obj, unsigned argb, bool bold, unsigned style)
{
    int n = 0;
    HXUIOBJ c = NULL;
    for (XuiElementGetFirstChild(obj, &c); c; XuiElementGetNext(c, &c))
    {
        if (SetColourProperty(c, L"TextColor", argb))
        {
            DWORD id = 0;
            XUIElementPropVal v;
            if ((bold || style) && SUCCEEDED(XuiObjectGetPropertyId(c, L"TextStyle", &id)) &&
                SUCCEEDED(XuiObjectGetProperty(c, id, 0, &v)))
                SetUintProperty(c, L"TextStyle", v.uVal | style | (bold ? XUI_FONT_STYLE_BOLD : 0));
            SetColourProperty(c, L"DropShadowColor", 0x2EFFFFFF);  // (a pale lift, as 1888's dark text has)
            n++;
        }
        n += DarkTextIn(c, argb, bold, style);
    }
    return n;
}

// A label's text dark (and bold): on its visual's text presenters, where the
// skin's colour is (set on the label itself it stayed white, 2026-11-02; a
// row's in Label_Body_1line stayed white even so: they're Label_BodySmall, one
// line, `style` adding XUI_FONT_STYLE_ flags).
int LaunchDarkText(HXUIOBJ label, unsigned argb, bool bold, unsigned style = 0)
{
    HXUIOBJ visual = NULL;
    if (label && SUCCEEDED(XuiControlGetVisual(label, &visual)) && visual)
        return DarkTextIn(visual, argb, bold, style);
    return -1;
}

// A story cut to what its box holds (about seven lines): at a word, then "...".
std::wstring LaunchStory(const std::wstring& text)
{
    size_t caps = 0;
    for (size_t i = 0; i < text.size(); i++)
        caps += text[i] >= L'A' && text[i] <= L'Z';
    const size_t kMost = caps * 2 > text.size() ? 200 : 270;    // (capitals are wider: fewer of them)
    if (text.size() <= kMost)
        return text;
    size_t cut = text.rfind(L' ', kMost);
    return text.substr(0, cut == std::wstring::npos || cut < kMost / 2 ? kMost : cut) + L"...";
}

// A flat colour (main.cpp's slopdash://solid/ texture, stretched). (A XuiFigure
// made in code crashed the console in XuiFigureSetFill, 2026-11-02.)
HXUIOBJ LaunchSolid(HXUIOBJ scene, const Box& b, DWORD argb, bool fade = false)
{
    HXUIOBJ img = MakeElement(scene, L"XuiImage", NULL);
    if (!img)
        return NULL;
    SetUintProperty(img, L"SizeMode", 0x4);        // XUI_IMAGE_PRESENTER_MODE_STRETCH
    wchar_t path[40];
    _snwprintf_s(path, 40, _TRUNCATE, fade ? L"slopdash://hfade/%08X" : L"slopdash://solid/%08X", (unsigned)argb);
    XuiImageElementSetImagePath(img, path);
    Put(img, b);
    return img;
}

// A box: its fill, and an edge `edge` wide round it (inside b), into parts.
void LaunchBox(HXUIOBJ scene, const Box& b, DWORD fill, float edge, DWORD edgeColour, std::vector<HXUIOBJ>& parts)
{
    Box in = { b.x + edge, b.y + edge, b.w - 2 * edge, b.h - 2 * edge, 1.0f };
    parts.push_back(LaunchSolid(scene, in, fill));
    if (edge <= 0)
        return;
    Box sides[4] = { { b.x, b.y, b.w, edge, 1.0f }, { b.x, b.y + b.h - edge, b.w, edge, 1.0f },
                     { b.x, b.y + edge, edge, b.h - 2 * edge, 1.0f },
                     { b.x + b.w - edge, b.y + edge, edge, b.h - 2 * edge, 1.0f } };
    for (int i = 0; i < 4; i++)
        parts.push_back(LaunchSolid(scene, sides[i], edgeColour));
}

// Building Launch, step by step, each line on the stick at once: the library
// froze the console with the 2026-11-02 build (XBDM gone too), and a frozen
// run's queued lines never reach SlopDash.prev.log.
void LaunchStep(const char* what)
{
    Log("launch: %s", what);
    LogFlush();
}

// What the game is, as the row's right-hand text says it.
const wchar_t* LaunchKind(const library::Game& g)
{
    if (g.place == kPlaceApps)
        return L"APPLICATION";
    if (g.place == kPlaceEmulators)
        return L"EMULATOR";
    switch (g.kind)
    {
    case library::kXbox360: return L"XBOX 360";
    case library::kArcade: return L"XBOX LIVE ARCADE";
    case library::kXboxOriginal: return L"XBOX";
    default: return L"HOMEBREW";
    }
}

// dashcomm's badge for an ESRB rating (library::XexEsrb's values), "" if none.
const wchar_t* LaunchEsrbFile(int esrb)
{
    switch (esrb)
    {
    case 0: return L"ESRB_EC.png";
    case 2: return L"ESRB_E.png";
    case 4: return L"ESRB_E10.png";
    case 6: return L"ESRB_T.png";
    case 8: return L"ESRB_M.png";
    default: return L"";            // (AO: 1888 has no badge for it)
    }
}

// Downloadable content for the title on either drive (looked at once a title).
bool LaunchHasContent(unsigned titleId)
{
    static std::map<unsigned, bool> known;
    std::map<unsigned, bool>::iterator it = known.find(titleId);
    if (it != known.end())
        return it->second;
    bool has = false;
    static const char* const kDrives[] = { "hdd:", "usb:" };
    for (int d = 0; d < 2 && titleId && !has; d++)
    {
        char path[96];
        _snprintf_s(path, sizeof(path), _TRUNCATE, "%s\\Content\\0000000000000000\\%08X\\00000002\\*", kDrives[d],
                    titleId);
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(path, &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
                has = !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
            while (!has && FindNextFileA(h, &fd));
            FindClose(h);
        }
    }
    known[titleId] = has;
    return has;
}

// Row k where it goes: out to the left as the tab, or in the list.
void LaunchPlaceRow(LaunchRow& r, int k, bool tab)
{
    if (r.tab == (tab ? 1 : 0))
        return;
    r.tab = tab ? 1 : 0;
    float y = kLaunchTop + k * kLaunchRowH;
    float x = tab ? kLaunchX - kLaunchTabOut : kLaunchX, w = tab ? kLaunchW + kLaunchTabOut : kLaunchW;
    if (r.bg)
    {
        Box b = { x, y, kLaunchRowVisualW, kLaunchRowVisualH, 1.0f };
        Put(r.bg, b);
        D3DXVECTOR3 scale(w / kLaunchRowVisualW, kLaunchRowH / kLaunchRowVisualH, 1.0f);
        XuiElementSetScale(r.bg, &scale);
    }
    Box c = { x + 5, y + 5, 59, 59, 1.0f };
    Box name = { x + 74, y + 5, 280, 32, 1.0f };
    Box maker = { x + 74, y + 34, 280, 30, 1.0f };
    if (r.cover)
        Put(r.cover, c);
    if (r.name)
        Put(r.name, name);
    if (r.maker)
        Put(r.maker, maker);
}

// The list's panel in two, round the tab at row k (of `shown` rows).
void LaunchPanes(int k, int shown)
{
    HXUIOBJ panes[2] = { g_launch.paneAbove, g_launch.paneBelow };
    int from[2] = { 0, k + 1 }, to[2] = { k, shown };
    for (int i = 0; i < 2; i++)
    {
        if (!panes[i])
            continue;
        if (to[i] <= from[i])
        {
            XuiElementSetShow(panes[i], FALSE);
            continue;
        }
        float y0 = kLaunchTop + from[i] * kLaunchRowH - (i == 0 ? 6.0f : 0.0f);
        float y1 = kLaunchTop + to[i] * kLaunchRowH + (i == 1 ? 6.0f : 0.0f);
        Box b = { kLaunchX - 4, y0, kLaunchW + 8, y1 - y0, 1.0f };
        Put(panes[i], b);
    }
}

void BuildLaunch(HXUIOBJ scene)
{
    MakeMask(scene, kFaceY, kFaceH);
    g_launch.rows.clear();
    g_launch.top = 0;
    g_launch.shotGame = -1;
    g_launch.ratingShown = -2;
    LaunchStep("build");
    // (No panel round the list: lines between the rows only, the user, 2026-11-02.)
    g_launch.paneAbove = g_launch.paneBelow = NULL;
    std::wstring logoFile = DashFile(L"dashcomm", L"xboxLogo.png");
    LaunchStep("panel");
    for (int k = 0; k < kLaunchRows; k++)
    {
        float y = kLaunchTop + k * kLaunchRowH;
        LaunchRow r;
        r.game = -1;
        r.focus = -1;
        r.visual = NULL;
        r.tab = -1;
        r.mark = NULL;
        r.bg = MakeElement(scene, L"XuiControl", L"btn_twoline-icon_RightText");
        if (r.bg && SUCCEEDED(XuiControlGetVisual(r.bg, &r.visual)) && r.visual)
            if (HXUIOBJ gscore = Child(r.visual, L"XuiImage1"))
                XuiElementSetShow(gscore, FALSE);
        Box c = { kLaunchX + 5, y + 5, 59, 59, 1.0f };
        r.cover = LaunchImage(scene, c, L"");
        r.name = MakeLabel(scene, L"Label_BodySmall", kLaunchX + 74, y + 5, 280, 32, 14);
        r.maker = MakeLabel(scene, L"Label_BodySmall", kLaunchX + 74, y + 34, 280, 30, 12);
        const unsigned oneLine = XUI_FONT_STYLE_NO_WORDWRAP | XUI_FONT_STYLE_SINGLE_LINE | XUI_FONT_STYLE_ELLIPSIS;
        LaunchDarkText(r.name, kLaunchStoryColour, false, oneLine);
        LaunchDarkText(r.maker, kLaunchStoryColour, false, oneLine);
        // The kind's plaque, at the row's right (where the tab's right is too).
        float px = kLaunchX + kLaunchW - 8 - kLaunchTagW, py = y + (kLaunchRowH - kLaunchTagH) / 2;
        Box fill = { px, py, kLaunchTagW, kLaunchTagH, 1.0f };
        Box lit = { px + 2, py, kLaunchTagW - 4, 1.5f, 1.0f };
        Box shade = { px + 2, py + kLaunchTagH - 2, kLaunchTagW - 4, 2.0f, 1.0f };
        r.tag.push_back(LaunchSolid(scene, fill, 0x14FFFFFF, true));
        r.tag.push_back(LaunchSolid(scene, lit, 0x59FFFFFF, true));
        r.tag.push_back(LaunchSolid(scene, shade, 0x330F0F0F, true));
        Box mark = { px + 10, py + 8, kLaunchTagW - 20, kLaunchTagH - 16, 1.0f };
        r.mark = LaunchImage(scene, mark, logoFile.empty() ? L"" : kLaunchWordmarkWhite + logoFile);
        if (r.mark)
            XuiElementSetOpacity(r.mark, 0.85f);    // (the reference's tag: the wordmark a little faded)
        r.kind = MakeLabel(scene, L"Label_SubRight", px + 2, py + 1, kLaunchTagW - 6, kLaunchTagH - 2, 8);
        LaunchPlaceRow(r, k, false);
        g_launch.rows.push_back(r);
    }
    LaunchStep("rows");
    Box up = { kLaunchX + kLaunchW - 40, kLaunchTop - 18, 33, 18, 1.0f };
    Box down = { kLaunchX + kLaunchW - 40, kLaunchTop + kLaunchRows * kLaunchRowH + 1, 33, 17, 1.0f };
    g_launch.up = MakeElement(scene, L"XuiControl", L"scr_ScrollEndUp");
    g_launch.down = MakeElement(scene, L"XuiControl", L"scr_ScrollEndDown");
    if (g_launch.up)
        Put(g_launch.up, up);
    if (g_launch.down)
        Put(g_launch.down, down);
    // The screenshot in its white edge, dark behind a picture that doesn't fill it.
    std::vector<HXUIOBJ> frame;
    Box edge = { kLaunchRightX - 2, kLaunchTop, kLaunchRightW + 4, kLaunchShotH + 4, 1.0f };
    LaunchBox(scene, edge, 0xFF0F0F0F, 2.0f, 0xEBFFFFFF, frame);
    Box shot = { kLaunchRightX, kLaunchTop + 2, kLaunchRightW, kLaunchShotH, 1.0f };
    g_launch.shot = LaunchImage(scene, shot, L"");
    // The story: 1888's dark text (skin Label_Body's colour), bold.
    g_launch.desc = MakeLabel(scene, L"Label_BodySmall", kLaunchRightX, kLaunchTop + kLaunchShotH + 12, kLaunchRightW,
                              150, kDescriptionPointSize);
    LaunchDarkText(g_launch.desc, kLaunchStoryColour, true);
    LaunchStep("shot");
    Box rating = { kLaunchRightX, 525, 43, 64, 1.0f };
    g_launch.rating = LaunchImage(scene, rating, L"");
    if (g_launch.rating)
        XuiElementSetShow(g_launch.rating, FALSE);
    // Available Content: a pale box, its caption, the disc.
    Box box = { kLaunchRightX + 139, 528, kLaunchRightW - 139, 59, 1.0f };
    g_launch.contentBox.clear();
    LaunchBox(scene, box, 0x30FFFFFF, 1.0f, 0x73FFFFFF, g_launch.contentBox);
    g_launch.contentLabel = MakeLabel(scene, L"Label_Body_1line", box.x + 9, box.y + 1, box.w - 12, 26, 11);
    if (g_launch.contentLabel)
        XuiControlSetText(g_launch.contentLabel, L"Available Content");
    Box disc = { box.x + 8, box.y + 25, 30, 30, 1.0f };
    g_launch.disc = LaunchImage(scene, disc, DashFile(L"gamesbla", L"ico_32x_demos.png"));
    // The logo in the header's right: the orb, then the wordmark, ending over the
    // screenshot's right edge.
    float right = kLaunchRightX + kLaunchRightW;
    Box words = { right - 126, 103, 126, 26, 1.0f };
    Box orb = { right - 126 - 46, 95, 42, 41, 1.0f };
    g_launch.logo = LaunchImage(scene, words, logoFile.empty() ? L"" : kLaunchWordmark + logoFile);
    g_launch.orb = LaunchImage(scene, orb, logoFile.empty() ? L"" : kLaunchOrb + logoFile);
    LaunchStep("built");
    // The screen's header: "Select a Game" while it's this view.
    if (HXUIOBJ head = Child(scene, L"labTitle"))
    {
        LPCWSTR now = XuiControlGetText(head);
        g_launch.header = now ? now : L"";
        XuiControlSetText(head, L"Select a Game");
    }
}

void LaunchSelect(int sel, int n)
{
    static int logged = 0;          // (the first two selections, step by step)
    bool log = logged < 2;
    if (log)
        logged++;
    if (log)
        LaunchStep("select");
    if (sel < g_launch.top)
        g_launch.top = sel;
    if (sel >= g_launch.top + kLaunchRows)
        g_launch.top = sel - kLaunchRows + 1;
    const std::vector<library::Game>& games = Games();
    for (int k = 0; k < (int)g_launch.rows.size(); k++)
    {
        LaunchRow& r = g_launch.rows[k];
        int game = g_launch.top + k;
        bool shown = game < n;
        if (shown)
            LaunchPlaceRow(r, k, game == sel);
        std::vector<HXUIOBJ> parts = r.tag;
        HXUIOBJ own[] = { r.bg, r.cover, r.name, r.maker };
        parts.insert(parts.end(), own, own + 4);
        for (size_t p = 0; p < parts.size(); p++)
            if (parts[p])
                XuiElementSetShow(parts[p], shown);
        if (!shown)
        {
            if (r.kind)
                XuiElementSetShow(r.kind, FALSE);
            if (r.mark)
                XuiElementSetShow(r.mark, FALSE);
            continue;
        }
        if (r.game != game)
        {
            r.game = game;
            const library::Game& g = games[game];
            // The game's own square tile (its title image), as the reference's
            // rows; the cover only for a game without one.
            if (r.cover)
                XuiImageElementSetImagePath(
                    r.cover, (g.icon.empty() ? CoverOrIcon(game) : IconLocator((size_t)game)).c_str());
            catalog::Details d;
            std::wstring maker = GameDetails((size_t)game, d) ? (d.developer.empty() ? d.publisher : d.developer)
                                                               : L"";
            if (r.name)
                XuiControlSetText(r.name, g.name.c_str());
            if (r.maker)
                XuiControlSetText(r.maker, maker.c_str());
            if (r.kind)
                XuiControlSetText(r.kind, LaunchKind(g));
        }
        // Dark after every show: made dark with the row, and again with its
        // text, it was still white (showing a label sets its skin colour back?).
        const unsigned oneLine = XUI_FONT_STYLE_NO_WORDWRAP | XUI_FONT_STYLE_SINGLE_LINE | XUI_FONT_STYLE_ELLIPSIS;
        int a = LaunchDarkText(r.name, kLaunchStoryColour, false, oneLine);
        int b = LaunchDarkText(r.maker, kLaunchStoryColour, false, oneLine);
        if (log && k == 0)
            Log("launch: row text presenters %d %d", a, b);
        // An Xbox 360 game's tag is the wordmark; anything else's, its kind in words.
        bool is360 = r.mark && games[game].kind == library::kXbox360 && games[game].place == kPlaceGames;
        if (r.mark)
            XuiElementSetShow(r.mark, is360);
        if (r.kind)
            XuiElementSetShow(r.kind, !is360);
        int focus = game == sel ? 1 : 0;
        HXUIOBJ anim = r.visual ? r.visual : r.bg;      // (the visual has the Focus / Normal frames)
        if (anim && r.focus != focus)
        {
            r.focus = focus;
            if (log)
                Log("launch: row %d %s", k, focus ? "Focus" : "Normal");
            PlayRange(anim, focus ? L"Focus" : L"Normal", focus ? L"EndFocus" : L"EndNormal", true);
        }
    }
    int rowsShown = n - g_launch.top < kLaunchRows ? n - g_launch.top : kLaunchRows;
    LaunchPanes(sel - g_launch.top, rowsShown);
    // Lines between the rows only: the row visual's own top line (its first
    // child) off on the first row, its bottom line (its second) on the last.
    for (int k = 0; k < (int)g_launch.rows.size(); k++)
    {
        HXUIOBJ v = g_launch.rows[k].visual, topLine = NULL, bottomLine = NULL;
        if (!v || FAILED(XuiElementGetFirstChild(v, &topLine)) || !topLine)
            continue;
        XuiElementGetNext(topLine, &bottomLine);
        XuiElementSetShow(topLine, k > 0);
        if (bottomLine)
            XuiElementSetShow(bottomLine, k < rowsShown - 1);
    }
    if (g_launch.up)
        XuiElementSetShow(g_launch.up, g_launch.top > 0);
    if (g_launch.down)
        XuiElementSetShow(g_launch.down, g_launch.top + kLaunchRows < n);
    if (log)
        LaunchStep("rows shown");
    // The highlighted game's side.
    const library::Game& g = games[sel];
    if (g_launch.shot && g_launch.shotGame != sel)
    {
        g_launch.shotGame = sel;
        std::wstring shot = ShotLocator((size_t)sel);
        XuiImageElementSetImagePath(g_launch.shot, (shot.empty() ? CoverOrIcon(sel) : shot).c_str());
    }
    catalog::Details d;
    bool details = GameDetails((size_t)sel, d);
    std::wstring about = details ? d.description : (IsBoilerplate(g.description) ? L"" : g.description);
    if (g_launch.desc)
        XuiControlSetText(g_launch.desc, LaunchStory(about).c_str());
    bool content = LaunchHasContent(g.titleId);
    std::vector<HXUIOBJ> box = g_launch.contentBox;
    box.push_back(g_launch.contentLabel);
    box.push_back(g_launch.disc);
    for (size_t i = 0; i < box.size(); i++)
        if (box[i])
            XuiElementSetShow(box[i], content);
    if (log)
        LaunchStep("rating");
    int esrb = GameEsrb((size_t)sel);
    if (log)
    {
        Log("launch: esrb %d", esrb);
        LogFlush();
    }
    if (g_launch.rating && esrb != g_launch.ratingShown)
    {
        g_launch.ratingShown = esrb;
        std::wstring file = LaunchEsrbFile(esrb);
        std::wstring path = file.empty() ? L"" : DashFile(L"dashcomm", file.c_str());
        XuiElementSetShow(g_launch.rating, !path.empty());
        if (!path.empty())
            XuiImageElementSetImagePath(g_launch.rating, path.c_str());
        if (log)
        {
            Log("launch: rating image %S", path.c_str());
            LogFlush();
        }
    }
    if (log)
        LaunchStep("selected");
}

void ClearLaunch()
{
    if (g_launch.header.size() && g_lv.scene)
        if (HXUIOBJ head = Child(g_lv.scene, L"labTitle"))
            XuiControlSetText(head, g_launch.header.c_str());
    g_launch.header.clear();
    g_launch.rows.clear();
    g_launch.contentBox.clear();
    g_launch.shot = g_launch.desc = g_launch.rating = g_launch.contentLabel = g_launch.disc = NULL;
    g_launch.logo = g_launch.orb = g_launch.up = g_launch.down = NULL;
    g_launch.paneAbove = g_launch.paneBelow = NULL;
}

// The highlighted game is now `sel` (was `prev`): covers keep their games and
// slide to their new places; only a cover coming into view loads a new one.
void ViewSelect(int sel, int prev)
{
    const std::vector<library::Game>& games = Games();
    int n = (int)games.size();
    g_lv.sel = sel;
    if (n == 0)
    {
        for (size_t i = 0; i < g_lv.covers.size(); i++)
            XuiElementSetShow(g_lv.covers[i].obj, FALSE);
        if (g_lv.frame.obj)
            XuiElementSetShow(g_lv.frame.obj, FALSE);
        ShowViewText(-1);
        return;
    }
    // The shortest way round from prev to sel (the list wraps).
    int delta = sel - prev;
    if (delta > n / 2)
        delta -= n;
    if (delta < -n / 2)
        delta += n;
    const std::string& v = g_lv.id;
    if (v == "coverflow")
    {
        int slots = (int)g_lv.covers.size();
        // The slot that showed the game now at offset o was at offset o + delta:
        // turn the slots round by delta, so each keeps its cover.
        if (delta != 0 && delta > -slots && delta < slots)
            std::rotate(g_lv.covers.begin(), g_lv.covers.begin() + WrapIndex(delta, slots), g_lv.covers.end());
        for (int i = 0; i < slots; i++)
        {
            int o = i - kFlowSide;
            ViewItem& c = g_lv.covers[i];
            int game = WrapIndex(sel + o, n);
            bool fresh = c.game != game;    // coming into view (or the first time)
            SetCover(c, game);
            c.target = FlowBox(o);
            if (!Visible(o, n))
                c.target.a = 0;
            if (fresh)
            {
                // It comes in from beyond the edge it enters by.
                int from = o + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
                c.now = FlowBox(from);
                c.now.a = 0;
            }
        }
        // Back to front, so nearer covers draw over farther ones; text on top.
        for (int d = kFlowSide; d >= 0; d--)
        {
            int side[2] = { kFlowSide - d, kFlowSide + d };
            for (int k = 0; k < (d ? 2 : 1); k++)
            {
                HXUIOBJ obj = g_lv.covers[side[k]].obj;
                XuiElementUnlink(obj);
                XuiElementAddChild(ViewParent(), obj);
            }
        }
        RaiseText();
    }
    else if (v == "tiles")
    {
        // Tiles: the highlighted game's row kept in the middle row where it can
        // be, the rows rolling up and down past it; a row above and below the
        // three on show (faded) for the rows coming in.
        GridShape g = Shape(v);
        int rows = (n + g.cols - 1) / g.cols;
        int row = sel / g.cols, prevTop = g_lv.top;
        int top = row - g.rows / 2;
        if (top > rows - g.rows)
            top = rows - g.rows;
        if (top < 0)
            top = 0;
        g_lv.top = top;
        int slots = (int)g_lv.covers.size();       // (rows + 2) x cols
        int shift = (top - prevTop) * g.cols;
        if (shift != 0 && shift > -slots && shift < slots)
            std::rotate(g_lv.covers.begin(), g_lv.covers.begin() + WrapIndex(shift, slots), g_lv.covers.end());
        for (int k = 0; k < slots; k++)
        {
            int r = k / g.cols - 1, col = k % g.cols;
            int game = (top + r) * g.cols + col;
            ViewItem& c = g_lv.covers[k];
            bool shown = game >= 0 && game < n;
            bool fresh = c.game != game;
            if (shown)
                SetCover(c, game);
            c.target = GridBox(g, col, r, game == sel);
            if (!shown)
                c.target.a = 0;
            if (fresh || !c.now.w)
            {
                // A row coming in starts a row further out, faded.
                c.now = GridBox(g, col, r + (top > prevTop ? 1 : top < prevTop ? -1 : 0), false);
                c.now.a = 0;
            }
        }
        g_lv.frame.target = Around(GridBox(g, sel % g.cols, row - top, true), 8);
        if (!g_lv.frame.now.w)
            g_lv.frame.now = g_lv.frame.target;
    }
    else if (IsGrid(v))
    {
        GridShape g = Shape(v);
        int row = sel / g.cols;
        if (row < g_lv.top)
            g_lv.top = row;
        if (row >= g_lv.top + g.rows)
            g_lv.top = row - g.rows + 1;
        for (size_t k = 0; k < g_lv.covers.size(); k++)
        {
            int game = g_lv.top * g.cols + (int)k;
            ViewItem& c = g_lv.covers[k];
            bool shown = game < n;
            if (shown)
                SetCover(c, game);
            c.target = GridBox(g, (int)k % g.cols, (int)k / g.cols, game == sel);
            if (!shown)
                c.target.a = 0;
            if (!c.now.w)
                c.now = c.target;
        }
        int k = sel - g_lv.top * g.cols;
        g_lv.frame.target = Around(GridBox(g, k % g.cols, k / g.cols, true), 8);
        if (!g_lv.frame.now.w)
            g_lv.frame.now = g_lv.frame.target;
    }
    else if (v == "marquee")
    {
        ViewItem& c = g_lv.covers[0];
        SetCover(c, sel);
        c.target = kMarqueeCover;
        // A slide in from the side it came from.
        c.now = kMarqueeCover;
        c.now.x += delta > 0 ? 60.0f : delta < 0 ? -60.0f : 0.0f;
        c.now.a = delta ? 0.2f : 1.0f;
        g_lv.frame.target = Around(kMarqueeCover, 10);
        g_lv.frame.now = g_lv.frame.target;
    }
    else if (v == "index")
        ShowIndex(sel, n);
    else if (v == "launch")
    {
        LaunchSelect(sel, n);
        return;                     // (nothing of its eases: no animation)
    }
    ShowViewText(sel);
    StartAnimation();
}

// Sets up the chosen view on the library screen (again after a change of view,
// of its options, or a rescan).
void InstallLibraryKeyFilter();

void ApplyView(HXUIOBJ scene)
{
    InstallLibraryKeyFilter();
    ClearView();
    g_lv.scene = scene;
    g_lv.id = CurrentLibraryView();
    g_lv.stamp = LibraryViewStamp();
    g_lv.top = 0;
    g_listCoverMode = g_lv.id == "list" && ListShowsCover();
    HXUIOBJ list = Descendant(scene, L"listTitles");
    HXUIOBJ panel = Descendant(scene, L"scnTitle");
    HXUIOBJ totals = Descendant(scene, L"lblTotals");
    bool standard = IsListView(g_lv.id);
    if (totals)
        XuiElementSetShow(totals, standard || g_lv.id == "marquee");
    // The list keeps the focus and the selection; in the other views it's invisible.
    if (list)
        XuiElementSetOpacity(list, standard ? 1.0f : 0.0f);
    if (panel)
        XuiElementSetShow(panel, standard);
    Log("library view: %s", g_lv.stamp.c_str());
    if (standard)
    {
        if (list)
            ShowSelectedGame(scene, XuiListGetCurSel(list, NULL));   // the panel for this list view
        return;
    }
    if (g_lv.id == "launch")
    {
        BuildLaunch(scene);
        int sel = list ? XuiListGetCurSel(list, NULL) : 0;
        ViewSelect(sel < 0 ? 0 : sel, sel < 0 ? 0 : sel);
        return;
    }

    if (IsGrid(g_lv.id))
        MakeMask(scene, kGridTop - 12, kGridHeight + 24);
    else
        MakeMask(scene, kFaceY, kFaceH);
    // The highlight frame first (behind the covers), then the covers.
    // (Cover Flow has none: the user found the frame out of keeping there.)
    g_lv.frame.obj = g_lv.id == "coverflow" ? NULL : MakeElement(scene, L"XuiLabel", L"Metapane");
    memset(&g_lv.frame.now, 0, sizeof(Box));
    g_lv.frame.placed = false;
    int slots = 0;
    if (g_lv.id == "tiles")
        slots = (Shape("tiles").rows + 2) * Shape("tiles").cols;
    else if (IsGrid(g_lv.id))
        slots = Shape(g_lv.id).cols * Shape(g_lv.id).rows;
    else if (g_lv.id == "marquee")
        slots = 1;
    else if (g_lv.id == "index")
        slots = IndexIcons() ? kIndexRows * kIndexCols : 0;
    else
        slots = 2 * kFlowSide + 1;
    for (int i = 0; i < slots; i++)
    {
        ViewItem c;
        c.obj = MakeElement(scene, L"XuiImage", NULL);
        if (c.obj)
            SetUintProperty(c.obj, L"SizeMode", 0x10);      // fit, keeping the cover's shape
        memset(&c.now, 0, sizeof(Box));
        memset(&c.target, 0, sizeof(Box));
        c.game = -1;
        c.placed = false;
        g_lv.covers.push_back(c);
    }
    if (g_lv.id == "marquee")
    {
        g_lv.title = MakeLabel(scene, L"Label_MetaHead_1line", 420, 160, 580, 47, 0);
        g_lv.sub = MakeLabel(scene, L"Label_Body", 420, 210, 580, 40, kInfoPointSize);
        g_lv.body = MakeLabel(scene, L"Label_BodySmall", 420, 256, 580, 262, kDescriptionPointSize);
    }
    else if (g_lv.id == "index")
    {
        // Names only: one label a place, the skin's one-line body style, small.
        bool icons = IndexIcons();
        for (int k = 0; k < kIndexRows * kIndexCols; k++)
        {
            Box at = IndexBox(k / kIndexRows, k % kIndexRows, icons);
            HXUIOBJ l = MakeLabel(scene, L"Label_Body_1line", at.x, at.y, at.w, at.h, kIndexPoints);
            if (l)
                g_lv.names.push_back(l);
        }
        g_lv.count = MakeLabel(scene, L"XuiLabelCenterJustify", 110, 552, 900, 34, kInfoPointSize);
    }
    else if (IsGrid(g_lv.id))
    {
        // The grids: the covers take the room; only the game's name, small, at
        // the foot of the blade (the user, 2026-10-15).
        // (Outside the mask, under it.)
        g_lv.title = MakeLabelIn(scene, L"XuiLabelCenterJustify", 110, kGridTitleY, 900, 28, kGridTitlePoints,
                                 g_lv.made);
    }
    else
    {
        float y = TitleY(g_lv.id);
        g_lv.title = MakeLabel(scene, L"XuiLabelCenterJustify", 110, y, 900, 40, 18);
        g_lv.sub = MakeLabel(scene, L"XuiLabelCenterJustify", 110, y + 34, 900, 32, kInfoPointSize);
        g_lv.count = MakeLabel(scene, L"XuiLabelCenterJustify", 110, 572, 900, 34, kInfoPointSize);
    }
    int sel = list ? XuiListGetCurSel(list, NULL) : 0;
    ViewSelect(sel < 0 ? 0 : sel, sel < 0 ? 0 : sel);
}

// The pad on the invisible list: moves along it. True if the key was taken.
bool ViewKey(HXUIOBJ list, DWORD key)
{
    if (IsListView(g_lv.id))
        return false;
    int n = (int)Games().size();
    if (n == 0)
        return false;
    int cur = XuiListGetCurSel(list, NULL);
    int next = cur;
    bool left = key == VK_PAD_DPAD_LEFT || key == VK_PAD_LTHUMB_LEFT;
    bool right = key == VK_PAD_DPAD_RIGHT || key == VK_PAD_LTHUMB_RIGHT;
    bool up = key == VK_PAD_DPAD_UP || key == VK_PAD_LTHUMB_UP;
    bool down = key == VK_PAD_DPAD_DOWN || key == VK_PAD_LTHUMB_DOWN;
    if (g_lv.id == "launch")
    {
        // Up and down a game, the shoulders and triggers a page; the ends stop it.
        if (up || down)
            next = up ? cur - 1 : cur + 1;
        else if (key == VK_PAD_LSHOULDER || key == VK_PAD_LTRIGGER)
            next = cur - kLaunchRows;
        else if (key == VK_PAD_RSHOULDER || key == VK_PAD_RTRIGGER)
            next = cur + kLaunchRows;
        else
            return false;
        if (next < 0)
            next = 0;
        if (next >= n)
            next = n - 1;
    }
    else if (IsGrid(g_lv.id) && (up || down))
    {
        // A row up or down (staying put at the first and last rows).
        int cols = Shape(g_lv.id).cols;
        next = up ? cur - cols : cur + cols;
        if (next < 0 || next >= n)
            next = cur;
    }
    else if (g_lv.id == "index" && (left || right))
    {
        // A column across.
        next = left ? cur - kIndexRows : cur + kIndexRows;
        if (next < 0)
            next = 0;
        if (next >= n)
            next = n - 1;
    }
    else if (left)
        next = WrapIndex(cur - 1, n);
    else if (right)
        next = WrapIndex(cur + 1, n);
    else if (IsGrid(g_lv.id) && (key == VK_PAD_LSHOULDER || key == VK_PAD_RSHOULDER || key == VK_PAD_LTRIGGER ||
                                 key == VK_PAD_RTRIGGER))
        return true;
    else
        return false;               // up/down elsewhere: the list's own move
    if (next != cur)
    {
        XuiListSetCurSel(list, next);
        ViewSelect(next, cur);
    }
    return true;
}

// Up and down in the grids: the list's focused row takes them itself (a game
// at a time) before the list's own code sees them, so the grids moved by one
// game, not a row (0.0.121). XUI's message filter sees every message first:
// up/down for the library's list, in Grid or Tiles, go to ViewKey there.
PFN_MESSAGE_FILTER g_prevFilter = NULL;
bool g_filterOn = false;

HRESULT APIENTRY LibraryKeyFilter(HXUIOBJ obj, XUIMessage* msg)
{
    if (msg->dwMessage == XM_KEYDOWN && g_lv.scene && (IsGrid(g_lv.id) || g_lv.id == "launch"))
    {
        DWORD key = ((XUIMessageInput*)msg->pvData)->dwKeyCode;
        bool vertical = key == VK_PAD_DPAD_UP || key == VK_PAD_DPAD_DOWN || key == VK_PAD_LTHUMB_UP ||
                        key == VK_PAD_LTHUMB_DOWN;
        HXUIOBJ list = vertical ? Descendant(g_lv.scene, L"listTitles") : NULL;
        bool inList = false;
        for (HXUIOBJ o = obj; list && o && !inList; XuiElementGetParent(o, &o))
            inList = o == list;
        if (inList && ViewKey(list, key))
        {
            msg->bHandled = TRUE;
            return S_OK;
        }
    }
    return g_prevFilter ? g_prevFilter(obj, msg) : S_OK;
}

void InstallLibraryKeyFilter()
{
    if (g_filterOn)
        return;
    g_prevFilter = XuiSetMessageFilter(LibraryKeyFilter);
    g_filterOn = true;
}

// The library screen's messages for the views; true if taken.
bool ViewMessage(HXUIOBJ scene, XUIMessage* msg)
{
    if (msg->dwMessage == XM_TIMER && ((XUIMessageTimer*)msg->pvData)->nId == kViewAnimTimer)
    {
        if (!StepAnimation())
        {
            XuiKillTimer(scene, kViewAnimTimer);
            g_lv.animating = false;
        }
        return true;
    }
    if (msg->dwMessage == XM_DESTROY && scene == g_lv.scene)
    {
        g_lv.made.clear();          // destroyed with the scene
        g_lv.covers.clear();
        g_lv.names.clear();
        g_lv.frame.obj = g_lv.title = g_lv.sub = g_lv.body = g_lv.count = g_lv.mask = NULL;
        g_launch.rows.clear();      // (Launch's parts went with the scene too)
        g_launch.header.clear();
        g_launch.shot = g_launch.desc = g_launch.rating = g_launch.contentLabel = g_launch.disc = NULL;
        g_launch.logo = g_launch.orb = g_launch.up = g_launch.down = NULL;
    g_launch.paneAbove = g_launch.paneBelow = NULL;
        g_lv.scene = NULL;
        g_lv.id.clear();
        g_lv.stamp.clear();
    }
    return false;
}
