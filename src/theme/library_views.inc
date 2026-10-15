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

void ClearView()
{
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
    if (IsGrid(g_lv.id) && (up || down))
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
    if (msg->dwMessage == XM_KEYDOWN && g_lv.scene && IsGrid(g_lv.id))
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
        g_lv.scene = NULL;
        g_lv.id.clear();
        g_lv.stamp.clear();
    }
    return false;
}
