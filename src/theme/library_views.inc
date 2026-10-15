// Games Library views (Games Library > Y > Library View). "default" (List) is
// the Blades screen as it is: the list, and the info panel beside it; List V2
// ("listcover") is the same with the panel showing the cover. The others are
// built on that same screen, in its look: its green panel, the skin's label
// styles, the info pane's frame (Metapane) around the highlighted game, and
// the game covers SlopDash caches. The list stays in place, invisible,
// holding the focus and the selection; these views follow it, and turn
// left/right into moves along it.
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
    HXUIOBJ scene;
    std::vector<ViewItem> covers;   // one per cover slot
    ViewItem frame;                 // Metapane behind the highlighted cover
    std::vector<HXUIOBJ> made;      // everything the view created (removed on a switch)
    HXUIOBJ title, sub, body, count;   // count: the views' own centred "N of M"
    HXUIOBJ mask;                   // the blade's face: everything above is drawn in it, clipped
    int sel, top;                   // highlighted game; the grid's first row shown
    bool animating;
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
const int kFlowSide = 4;                    // covers each side in Cover Flow / Carousel

// The grids: covers in rows, sized to fill the same area.
struct GridShape
{
    int cols, rows;
    float w, h, gx, gy, y0;
};
const GridShape kGrid25 = { 5, 2, 118, 162, 36, 22, 160 };
const GridShape kGrid37 = { 7, 3, 73, 100, 34, 14, 160 };

bool IsGrid(const std::string& v)
{
    return v == "grid" || v == "grid37";
}

const GridShape& Shape(const std::string& v)
{
    return v == "grid37" ? kGrid37 : kGrid25;
}

bool IsListView(const std::string& v)
{
    return v.empty() || v == "default" || v == "listcover" || v == "shipped";    // As It Shipped: the List here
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
        in.y -= kFaceY;
    }
    Apply(obj, in);
}

// What the views draw goes in the mask (the screen itself without one).
HXUIOBJ ViewParent()
{
    return g_lv.mask ? g_lv.mask : g_lv.scene;
}

// Shows a game's cover in a slot, only if it isn't already there: loading a
// cover (a JPEG) on every move made the Carousel lag.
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

// Carousel: covers round a ring seen from slightly above; the front one big
// and low, the far ones small, high and faint.
Box CarouselBox(float o)
{
    float angle = o * 0.62f;
    float depth = cosf(angle);                  // 1 front .. -1 back
    float s = 0.42f + 0.58f * (depth + 1) / 2;
    Box b;
    b.w = 180 * s;
    b.h = 246 * s;
    float cx = kCenterX + 380.0f * sinf(angle);
    float cy = 296 + 66.0f * depth;
    b.x = cx - b.w / 2;
    b.y = cy - b.h / 2;
    b.a = (o > kFlowSide + 0.5f || o < -kFlowSide - 0.5f) ? 0.0f : 0.25f + 0.75f * (depth + 1) / 2;
    return b;
}

// Grid: the highlighted cover a little bigger and fully opaque.
Box GridBox(const GridShape& g, int k, bool highlighted)
{
    const float x0 = kCenterX - (g.cols * g.w + (g.cols - 1) * g.gx) / 2;
    int col = k % g.cols, row = k / g.cols;
    Box b;
    float s = highlighted ? 1.08f : 1.0f;
    b.w = g.w * s;
    b.h = g.h * s;
    b.x = x0 + col * (g.w + g.gx) - (b.w - g.w) / 2;
    b.y = g.y0 + row * (g.h + g.gy) - (b.h - g.h) / 2;
    b.a = highlighted ? 1.0f : 0.75f;
    return b;
}

const Box kMarqueeCover = { 146, 160, 262, 358, 1.0f };    // (its frame inside the blade's face)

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
    return v == "grid37" ? 498.0f : v == "grid" ? 506.0f : v == "carousel" ? 500.0f : 470.0f;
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
        y -= kFaceY;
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
    g_lv.frame.obj = g_lv.title = g_lv.sub = g_lv.body = g_lv.count = NULL;
    g_lv.animating = false;
}

// The blade's face, its children clipped to it.
void MakeMask(HXUIOBJ scene)
{
    HXUIOBJ m = NULL;
    if (FAILED(XuiCreateObject(L"XuiGroup", &m)) || !m)
        return;
    SetStringProperty(m, L"Id", L"rdViewMask");
    D3DXVECTOR3 pos(kFaceX, kFaceY, 0);
    XuiElementSetPosition(m, &pos);
    XuiElementSetBounds(m, kFaceW, kFaceH);
    SetBoolProperty(m, L"ClipChildren", true);
    XuiElementAddChild(scene, m);
    g_lv.mask = m;
}

void StartAnimation()
{
    if (!g_lv.animating && g_lv.scene)
    {
        g_lv.animating = true;
        XuiSetTimer(g_lv.scene, kViewAnimTimer, 16);
    }
}

// One animation step: everything eases towards its target. False when done.
bool StepAnimation()
{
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
        for (int k = 0; k < 5; k++)
        {
            float d = b[k] - *a[k];
            float limit = k == 4 ? 0.01f : 0.5f;
            if (d > limit || d < -limit)
            {
                *a[k] += d * 0.3f;
                changed = true;
            }
            else if (*a[k] != b[k])
            {
                *a[k] = b[k];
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
    if (v == "coverflow" || v == "carousel")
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
            c.target = v == "coverflow" ? FlowBox(o) : CarouselBox((float)o);
            if (!Visible(o, n))
                c.target.a = 0;
            if (fresh)
            {
                // It comes in from beyond the edge it enters by.
                int from = o + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
                c.now = v == "coverflow" ? FlowBox(from) : CarouselBox((float)from);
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
        if (g_lv.frame.obj)
        {
            g_lv.frame.target = Around(g_lv.covers[kFlowSide].target, 10);
            if (!g_lv.frame.now.w)
                g_lv.frame.now = g_lv.frame.target;
        }
    }
    else if (IsGrid(v))
    {
        const GridShape& g = Shape(v);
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
            c.target = GridBox(g, (int)k, game == sel);
            if (!shown)
                c.target.a = 0;
            if (!c.now.w)
                c.now = c.target;
        }
        int k = sel - g_lv.top * g.cols;
        g_lv.frame.target = Around(GridBox(g, k, true), 8);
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
    ShowViewText(sel);
    StartAnimation();
}

// Sets up the chosen view on the library screen (again after a change of view
// or a rescan).
void ApplyView(HXUIOBJ scene)
{
    ClearView();
    g_lv.scene = scene;
    g_lv.id = CurrentLibraryView();
    g_lv.top = 0;
    g_listCoverMode = g_lv.id == "listcover";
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
    Log("library view: %s", g_lv.id.c_str());
    if (standard)
    {
        if (list)
            ShowSelectedGame(scene, XuiListGetCurSel(list, NULL));   // the panel for this list view
        return;
    }

    MakeMask(scene);
    // The highlight frame first (behind the covers), then the covers.
    // (Cover Flow has none: the user found the frame out of keeping there.)
    g_lv.frame.obj = g_lv.id == "coverflow" ? NULL : MakeElement(scene, L"XuiLabel", L"Metapane");
    memset(&g_lv.frame.now, 0, sizeof(Box));
    g_lv.frame.placed = false;
    int slots = IsGrid(g_lv.id) ? Shape(g_lv.id).cols * Shape(g_lv.id).rows
              : g_lv.id == "marquee" ? 1 : 2 * kFlowSide + 1;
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

// Left/right on the invisible list: moves along it. True if the key was taken.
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
    if (left)
        next = WrapIndex(cur - 1, n);
    else if (right)
        next = WrapIndex(cur + 1, n);
    else if (IsGrid(g_lv.id) && (up || down || key == VK_PAD_LSHOULDER || key == VK_PAD_RSHOULDER ||
                                 key == VK_PAD_LTRIGGER || key == VK_PAD_RTRIGGER))
        return true;                // the grids move with left and right only
    else
        return false;               // up/down elsewhere: the list's own move
    if (next != cur)
    {
        XuiListSetCurSel(list, next);
        ViewSelect(next, cur);
    }
    return true;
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
        g_lv.frame.obj = g_lv.title = g_lv.sub = g_lv.body = g_lv.count = g_lv.mask = NULL;
        g_lv.scene = NULL;
        g_lv.id.clear();
    }
    return false;
}

// --- A miniature of a view (Library View's preview) --------------------------------
// The view's layout with the first games' covers, scaled into a box: what it
// looks like, drawn by the same rules as the view itself.
void DrawViewPreview(HXUIOBJ scene, const std::string& v, float ox, float oy, float ow, float oh,
                     std::vector<HXUIOBJ>& made)
{
    const std::vector<library::Game>& games = Games();
    int n = (int)games.size();
    // The views' area: x 110..1010, y 150..610 of the screen.
    const float ax = 110, ay = 150, aw = 900, ah = 460;
    float sc = ow / aw < oh / ah ? ow / aw : oh / ah;
    float px = ox + (ow - aw * sc) / 2, py = oy + (oh - ah * sc) / 2;
    struct Place
    {
        static Box To(const Box& b, float px, float py, float sc, float ax, float ay)
        {
            Box r = { px + (b.x - ax) * sc, py + (b.y - ay) * sc, b.w * sc, b.h * sc, b.a };
            return r;
        }
    };
    HXUIOBJ backing = MakeElementIn(scene, L"XuiLabel", L"Metapane", made);
    Box whole = { px - 4, py - 4, aw * sc + 8, ah * sc + 8, 1.0f };
    if (backing)
        Apply(backing, whole);
    if (n == 0)
        return;
    std::vector<std::pair<int, Box> > covers;      // game, place (drawn in this order)
    if (v == "coverflow" || v == "carousel")
        for (int d = kFlowSide; d >= 0; d--)
            for (int k = 0; k < (d ? 2 : 1); k++)
            {
                int o = k == 0 ? -d : d;
                if (Visible(o, n))
                    covers.push_back(std::make_pair(WrapIndex(o, n),
                                                    v == "coverflow" ? FlowBox(o) : CarouselBox((float)o)));
            }
    else if (IsGrid(v))
    {
        const GridShape& g = Shape(v);
        for (int k = 0; k < g.cols * g.rows && k < n; k++)
            covers.push_back(std::make_pair(k, GridBox(g, k, k == 0)));
    }
    else if (v == "marquee")
        covers.push_back(std::make_pair(0, kMarqueeCover));
    else
    {
        // List / List V2: rows of names on the left, the panel on the right.
        for (int r = 0; r < 8 && r < n; r++)
        {
            Box row = { 160, 158 + r * 50.0f, 390, 44, 1.0f };
            Box at = Place::To(row, px, py, sc, ax, ay);
            HXUIOBJ l = MakeLabelIn(scene, L"Label_Body_1line", at.x, at.y, at.w, at.h, 8, made);
            if (l)
                XuiControlSetText(l, games[r].name.c_str());
        }
        Box panel = { 579, 150, 405, 443, 1.0f };
        HXUIOBJ p = MakeElementIn(scene, L"XuiLabel", L"Metapane", made);
        if (p)
            Apply(p, Place::To(panel, px, py, sc, ax, ay));
        Box cover = { 591, 196, 110, 150, 1.0f };     // List: the cover small, the text beside it
        if (v == "listcover")
        {
            Box c = { 591, 196, 381, 391, 1.0f };       // List V2: the cover fills the panel
            cover = c;
        }
        else
        {
            Box text = { 713, 196, 259, 380, 1.0f };
            Box at = Place::To(text, px, py, sc, ax, ay);
            HXUIOBJ l = MakeLabelIn(scene, L"Label_BodySmall", at.x, at.y, at.w, at.h, 6, made);
            if (l)
                XuiControlSetText(l, games[0].name.c_str());
        }
        covers.push_back(std::make_pair(0, cover));
    }
    for (size_t i = 0; i < covers.size(); i++)
    {
        HXUIOBJ img = MakeElementIn(scene, L"XuiImage", NULL, made);
        if (!img)
            continue;
        SetUintProperty(img, L"SizeMode", 0x10);
        XuiImageElementSetImagePath(img, CoverOrIcon(covers[i].first).c_str());
        Apply(img, Place::To(covers[i].second, px, py, sc, ax, ay));
    }
}
