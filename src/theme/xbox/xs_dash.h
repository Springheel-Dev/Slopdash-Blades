// The original Xbox dashboard's world (xboxdash.xbe 5960), as its scripts see
// it: the node classes (the xbe's own lists of their fields), the files the
// Inlines load, the Levels, the camera and the pad's focus. It runs the
// scripts (xs.h) and keeps the state the renderer draws (xbox_dash.cpp). It
// has no Direct3D in it: tools/xstest runs it on the PC too.
//
// What it follows in the xbe (addresses in 5960):
//   - Level.GoTo (5CF90) / GoBackTo (5D040), the switch (5CE90): the pad's
//     focus cleared, the level current and the one before it "previous"
//     until 0.5 s on (a switch already running: its previous deactivated at
//     once, OnDeactivate, and the level it was going to just dropped), the
//     camera bound to the level's path Viewpoint, OnActivate. Each frame
//     (5D120): when the switch ends, the previous one's OnDeactivate (5D200),
//     then the focus to the level's control and OnArrival.
//   - The pad's focus (17E73C, 40790, 40830): one Joystick has it; a
//     Joystick gets it by isBound = true (the one before remembered) and
//     gives it back by isBound = false; a level's control gets it on
//     arrival. Its events (On...) only while it has the focus and its
//     enableGamepad is on (41494).
//   - Transform (4DF30 SetScale, 4E010 SetTranslation, 4E0F0 SetRotation,
//     4E200 SetAlpha, 4E0C0 SetCenter, 4E250 DisappearAfter): scale,
//     translation, rotation (slerped) and alpha go from where they are to
//     the new value over its fade; the center at once.
//   - Spinner (4E980): angle += rpm / 60 * 2 pi per second; Waver (4EAF0):
//     angle = sin(rpm * t * pi / 60) * field / 2.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "theme/xbox/xs.h"

namespace dash {

class World;

// A field's value: numbers, a string, a bool, a node or nodes.
struct Field
{
    enum Kind { kNone, kFloats, kString, kBool, kNode, kNodes };
    Kind kind;
    std::vector<float> f;
    std::wstring s;
    bool b;
    xs::Ref node;
    std::vector<xs::Ref> nodes;
    Field() : kind(kNone), b(false) {}
};

struct Node : xs::Obj
{
    std::wstring type, def;
    World* world;
    xs::Scope* scope;           // the file it was written in
    std::wstring archive;       // its file's archive (its meshes' and textures')
    Node* parent;               // the first that holds it
    std::map<std::wstring, Field> fields;
    std::map<std::wstring, const xs::Func*> handlers;
    xs::Behavior behavior;
    void* cache;                // the renderer's (a mesh, a material, a text's buffer)
    std::wstring cached;        // what the cache was made for
    double hideAt;              // DisappearAfter's (0: none)

    Node() : world(NULL), scope(NULL), parent(NULL), cache(NULL), hideAt(0) {}
    const wchar_t* Class() const { return type.c_str(); }
    bool Get(xs::Engine& e, const std::wstring& name, xs::Value& out);
    bool Put(xs::Engine& e, const std::wstring& name, const xs::Value& v);
    bool Call(xs::Engine& e, const std::wstring& name, xs::Args& args, xs::Value& out);
    bool Own(xs::Engine& e, const std::wstring& name, xs::Value& out);
    bool PutOwn(xs::Engine& e, const std::wstring& name, const xs::Value& v);

    // The class's own: a field changed by a script, made (fields set), a method.
    virtual void Changed(const std::wstring& name) { (void)name; }
    virtual void Made() {}
    virtual bool Method(const std::wstring& name, xs::Args& args, xs::Value& out)
    {
        (void)name; (void)args; (void)out;
        return false;
    }

    // Fields, for the classes and the renderer.
    const Field* F(const wchar_t* name) const;
    float Num(const wchar_t* name, float def = 0, size_t i = 0) const;
    const std::wstring& Str(const wchar_t* name) const;
    bool Bool(const wchar_t* name, bool def = false) const;
    Node* Child(const wchar_t* name) const;                 // a node field
    const std::vector<xs::Ref>* Children(const wchar_t* name = L"children") const;
    void SetBool(const wchar_t* name, bool b);
    void SetNum(const wchar_t* name, float v);
    void SetStr(const wchar_t* name, const std::wstring& s);
    bool Visible() const { return Bool(L"visible", true); }
    // An event handler of its own (OnADown, onLoad): false if it has none.
    bool Fire(const wchar_t* name, xs::Args* args = NULL);
    // The node DEF'd with that name under it (c.theMenuItems).
    Node* Find(const std::wstring& def);
    std::map<std::wstring, Node*> found;
};

// A value moving over a Transform's fade (SetTranslation, SetScale, SetAlpha).
struct Moving
{
    float from[4], to[4];
    double started;
    Moving() : started(-1e9) { for (int i = 0; i < 4; i++) from[i] = to[i] = 0; }
};

struct Transform : Node
{
    Moving t, s, a;
    float qFrom[4], qTo[4];     // rotations as quaternions (x, y, z, w)
    double qStarted;
    Transform() : qStarted(-1e9) {}
    void Made();
    void Changed(const std::wstring& name);
    bool Method(const std::wstring& name, xs::Args& args, xs::Value& out);
    // Now, for the renderer.
    void Translation(double now, float* out) const;
    void Scale(double now, float* out) const;
    void Rotation(double now, float* q) const;
    float Alpha(double now) const;
    float Fade() const { return Num(L"fade"); }
};

struct Scene;

struct Inline : Node
{
    bool loaded;
    Inline() : loaded(false) {}
    void Changed(const std::wstring& name);
};

// A file's own top: its nodes as children, and its names (DEFs, functions,
// vars) as its properties (theMusicInline.children[0].theMusicMenu).
struct Scene : Node
{
    std::shared_ptr<xs::Scope> own;
    bool Get(xs::Engine& e, const std::wstring& name, xs::Value& out);
};

struct Level : Node
{
    bool active;                // drawn: current, or previous while the switch lasts
    bool arriving;              // the switch ended: OnArrival when it's loaded
    Level() : active(false), arriving(false) {}
    bool Method(const std::wstring& name, xs::Args& args, xs::Value& out);
};

struct Joystick : Node
{
    void Changed(const std::wstring& name);
};

struct Material : Node              // MaxMaterial
{
    double flashed;             // param set: EggGlow's flash
    Material() : flashed(-100) {}
    void Changed(const std::wstring& name);
};

// A Spinner (and a Waver, which is one): its angle now (World::Update turns
// a Spinner; a Waver's is from the clock).
struct Spinner : Node
{
    double angle;
    Spinner() : angle(0) {}
    void Made() { angle = Num(L"angle"); }
    float Angle(double now) const;
};

// A Layer: drawn over the levels with its own viewpoint; its transparency
// goes to a new value over its fade.
struct Layer : Node
{
    Moving clear;               // its transparency
    void Made();
    void Changed(const std::wstring& name);
    float Alpha(double now) const;
};

// A SavedGameGrid (Memory's files screen, CSavedGameGrid: xboxdash.xbe 5960
// vtable 267B0, its methods' table filled at CBF10): a list of titles, each a
// pod and a header with its items in rows of iconsPerRow under it, scrolled
// to the current one. What it follows (the renderer draws it, 48910):
//   - selectUp 49590 / selectDown 49650: in the items a row up or down (the
//     preferred column kept, the rows scrolled to show it), past the first or
//     last row the title before or after; on a title the one before or after.
//   - selectLeft 49740: an item to the left; from the first column, its title.
//   - selectRight 497B0: an item to the right (a row's 4 at most).
//   - a title chosen (49410): the scroll's target the height of the titles
//     before it, the scroll there over 0.25 s (47E50: each frame scroll =
//     scroll * (1 - f) + target * f, f = (now - start) * 4 to 1), its item
//     the same column in its first row (coming down) or last (coming up).
//   - curDevUnit set (48530): its first title chosen at once (an MU's header, -1).
// SlopDash's Games screen is unit kGamesUnit (Host::GridTitleCount).
const int kGamesUnit = 16;

struct SavedGrid : Node
{
    double started;             // the scroll's move (D8; 0: none)
    float target;               // (D4)
    int before;                 // the title chosen before (E0)
    int chosen;                 // the one chosen now (curTitle, before a script sets it)
    SavedGrid() : started(0), target(0), before(-1), chosen(0) {}
    bool Method(const std::wstring& name, xs::Args& args, xs::Value& out);
    void Changed(const std::wstring& name);
    void Advance(double now);
    // The grid's own fields (as numbers), and what it lists.
    int I(const wchar_t* name) const { return (int)Num(name); }
    int Unit() const { return I(L"curDevUnit"); }
    int First() const { return Unit() >= 8 ? 0 : -1; }
    int Titles() const;
    int Items(int title) const;
    int PerRow() const { return I(L"iconsPerRow") > 0 ? I(L"iconsPerRow") : 4; }
    int Rows(int title) const { return (Items(title) + PerRow() - 1) / PerRow(); }
    // The first row shown of a title's items: the current's own, those before
    // it their last three, those after their first.
    int RowScroll(int title) const;
    // How far down the titles before this one reach (48910 not drawing).
    float Height(int title) const;
    void Choose(int title, bool jump);
};

// The platform's answers to the dashboard's own objects (theConfig and the
// like); the console's own and the PC test's.
struct Host
{
    virtual ~Host() {}
    // A script file in an archive (archive "default", file "settings3.xap").
    virtual bool ReadScript(const std::wstring& archive, const std::wstring& file, std::string& out) = 0;
    // A level's archive, its meshes and textures to be ready (Level.archive).
    virtual void LoadArchive(const std::wstring& archive) { (void)archive; }
    virtual int Language() { return 1; }                    // theConfig.GetLanguage: 1 English
    virtual int TimeZoneBias() { return 0; }                // minutes west of UTC (Windows' bias)
    virtual int VideoMode() { return 2; }                   // 0 normal, 1 letterbox, 2 widescreen
    virtual std::wstring AVPack() { return L"HDTV"; }
    virtual std::wstring AVRegion() { return L"NTSC_M"; }
    virtual std::wstring GameRegion() { return L"NA"; }
    // The dashboard's own files, by its paths (C:\..., Y:\..., T:\...,
    // \Device\Harddisk0\Partition2\...): the host maps them to its own.
    virtual bool FileExists(const std::wstring& path) { (void)path; return false; }
    virtual bool ReadFile(const std::wstring& path, std::string& out) { (void)path; (void)out; return false; }
    virtual bool WriteFile(const std::wstring& path, const std::string& data) { (void)path; (void)data; return false; }
    // A folder's subfolders and files (names only).
    virtual void List(const std::wstring& path, std::vector<std::wstring>& folders, std::vector<std::wstring>& files)
    {
        (void)path; (void)folders; (void)files;
    }
    virtual void Launch(const std::wstring& what) { (void)what; }
    // SlopDash's own (its Settings items, settings3.slopdash.xap): this
    // theme's look ("" the original, "uix"), whether one is imported, to
    // change it (the theme reloads), and to switch to another theme.
    virtual std::wstring Look() { return L""; }
    virtual bool HasLook(const std::wstring& look) { (void)look; return false; }
    virtual void SetLook(const std::wstring& look) { (void)look; }
    virtual void SwitchTheme(const std::wstring& id) { (void)id; }
    // The titles with icons (UIX Lite's Launcher's icon grid,
    // theIconSelector): how many, each one's title ID (8 hex digits), and the
    // one to show (setSelImage: the SelectedIcon material draws it).
    // A memory unit's size in 16 KB blocks (unit 8: the hard disk): false if
    // there's none there.
    virtual bool Disk(int unit, double& totalBlocks, double& freeBlocks)
    {
        (void)unit; (void)totalBlocks; (void)freeBlocks;
        return false;
    }
    // The console's own settings, which the Settings screens show and change
    // (the ones Blades' Console Settings change too), by name: "language"
    // (1 English .. 9 Portuguese: the dashboard's numbers are the 360's),
    // "timezone" (the dashboard's list, kTimeZoneKeys: the 360's table, in the
    // same order), "dst", "dstallowed" (the zone has daylight saving), "24hour",
    // "audio" (0 mono, 1 stereo, 2 Dolby Surround), "dolby" (Dolby Digital),
    // "autooff", "screensaver", "remote" (0 all channels, 1 the media remote
    // only). -1: not known (the PC test's).
    virtual int Setting(const std::wstring& name) { (void)name; return -1; }
    virtual bool ChangeSetting(const std::wstring& name, int value) { (void)name; (void)value; return false; }
    // The console's clock, set from a local date and time (Date.SetSystemClock).
    virtual bool SetClock(int year, int month, int day, int hour, int minute)
    {
        (void)year; (void)month; (void)day; (void)hour; (void)minute;
        return false;
    }
    // Words about the console for SlopDash's screens: "network" (its
    // connection), "kernel" (its system version).
    virtual std::wstring ConsoleText(const std::wstring& what) { (void)what; return L""; }
    // What a SavedGameGrid lists on a unit (Memory's files screen): its
    // titles and each one's items. SlopDash's Games screen is unit kGamesUnit,
    // the library: in the List view a title for each game, in the Grid view a
    // title for each kind of game with its games as the items. (The drives
    // list none yet.) The name of a title (item -1) or an item; Play launches
    // the game it is.
    virtual int GridTitleCount(int unit) { (void)unit; return 0; }
    virtual int GridItemCount(int unit, int title) { (void)unit; (void)title; return 0; }
    virtual std::wstring GridName(int unit, int title, int item)
    {
        (void)unit; (void)title; (void)item;
        return L"";
    }
    virtual void Play(int unit, int title, int item) { (void)unit; (void)title; (void)item; }
    // A title's (item -1) or an item's size in blocks ("-1": none shown) and
    // an item's date and time (the meta panel's lines).
    virtual std::wstring GridSize(int unit, int title, int item)
    {
        (void)unit; (void)title; (void)item;
        return L"-1";
    }
    virtual std::wstring GridTime(int unit, int title, int item)
    {
        (void)unit; (void)title; (void)item;
        return L"";
    }
    // The library by name (SlopDash's List and Carousel views): how many
    // games, each one's name and kind ("Xbox 360"), the one whose icon the
    // "slopdash:shown" image shows, and the one to play.
    virtual int GameCount() { return 0; }
    virtual std::wstring GameName(int i) { (void)i; return L""; }
    virtual std::wstring GameKind(int i) { (void)i; return L""; }
    virtual void ShowGame(int i) { (void)i; }
    virtual void PlayGame(int i) { (void)i; }
    // The games as ids (AllGames' indices): the List's i-th, its place there
    // (-1 not shown), the game a grid's title or item is, a mark (favourite,
    // hidden) and setting one (the list made again: the game's place after),
    // its details (X), and the List's i-th's first letter (A-Z, else #).
    // A new scan of the drives started (Settings > Rescan Library), in the
    // background: when it's done the host calls SlopDashRescanDone(new, gone).
    virtual bool Rescan() { return false; }
    // A game's screen in Blades (its game menu's: "achievements", "saves",
    // "updates", "dlc", "trainers"): Blades started on it (RetroDash.ini
    // blades.opengame=<title ID>:<screen>, read once by Blades).
    virtual void OpenInBlades(int id, const std::wstring& screen) { (void)id; (void)screen; }
    virtual int GameId(int i) { (void)i; return -1; }
    virtual int GameIndex(int id) { (void)id; return -1; }
    virtual int GridGame(int unit, int title, int item) { (void)unit; (void)title; (void)item; return -1; }
    virtual bool GameFlag(int id, const std::wstring& flag) { (void)id; (void)flag; return false; }
    virtual int SetGameFlag(int id, const std::wstring& flag, bool on)
    {
        (void)id; (void)flag; (void)on;
        return -1;
    }
    virtual std::wstring GameDetails(int id) { (void)id; return L""; }
    virtual std::wstring GameTitle(int id) { (void)id; return L""; }
    virtual wchar_t GameLetter(int i) { (void)i; return L'#'; }
    // The game a Carousel slot shows (its pod's image "slopdash:slot:<k>"), -1 none.
    virtual void SlotGame(int slot, int i) { (void)slot; (void)i; }
    virtual int IconCount() { return 0; }
    virtual std::wstring IconTitle(int i) { (void)i; return L""; }
    virtual void SelectIcon(int i) { (void)i; }
};

// A dashboard path as a file of the look's own (its "files" folder): its C
// drive (C:\, Y:\ and \Device\Harddisk0\Partition2\: UIX Lite's "Y:\UIX
// Configs\config.ini") is "c\...", E (Partition1) "e\...", T (the title's
// data) "t\..."; "" for anywhere else.
std::wstring DashFile(const std::wstring& path);

struct Camera
{
    float from[3], to[3], at[3];
    float qFrom[4], qTo[4], q[4];
    float fov;
    double started, length;     // the flight (508E0: 1 s, or 0 for a jump)
    Camera();
    void Now(double now);
};

class World : public xs::Engine
{
public:
    explicit World(Host* host);
    ~World();

    // Loads and runs the root file (default.xip's default.xap) and its
    // initialize(), as the dashboard starts.
    bool Start();
    // One frame: the Inlines that are to load, the behaviors, the Levels'
    // switch, the Spinners, DisappearAfter.
    void Update(double now);
    // A pad event to the Joystick with the focus ("OnADown", "OnMoveUp").
    void Press(const wchar_t* event);

    // The xs host.
    xs::Ref MakeNode(const xs::NodeDecl& d, xs::Scope* file);
    bool HostGlobal(const std::wstring& name, xs::Value& out);
    double Now() const { return now_; }
    bool SetClock(int year, int month, int day, int hour, int minute)
    {
        return host->SetClock(year, month, day, hour, minute);
    }

    // The levels (5CE90): GoTo.
    void GoTo(Level* l, bool back);
    float LevelFade(const Level* l) const;          // 5CD80
    void BindViewpoint(Node* vp);                   // 4F880
    void Focus(Node* joystick, bool bind);          // 40790 / 40830

    std::wstring Translate(const std::wstring& key) const;
    std::map<std::wstring, std::wstring> strings;   // the xbe's English table

    Host* host;
    std::shared_ptr<Scene> root;
    Level* current;
    Level* previous;
    double switchEnds;
    Camera camera;
    Node* focus;
    Node* focusBefore;
    bool inputEnabled;          // EnableInput
    int frames;
    bool trace;                 // log each GoTo and viewpoint (the PC test)
    Node* bound_;               // the Viewpoint bound (4F8B0)
    bool firstBind_;            // (the first: the camera starts there)

    // The dashboard's screen saver (CScreenSaver, 1745E0: its constructor
    // 400F0, its frame 401B0, the pad's wake 40320): enabled, it starts
    // (isActive, OnStart: theScreen.brightness = 0.1) delay seconds (300) after
    // the last input; any input ends it (OnEnd). A stick's move that wakes it
    // does nothing else (412F4), a button still does what it does (41203).
    // SlopDash's: it runs only while the console's own Screen Saver setting is
    // on (Settings > Screen Saver).
    Node* saver;
    double lastInput;
    bool saverAllowed;
    Node* screen;               // theScreen (CScreen): its brightness, the renderer's
    // SlopDash's Settings > Transitions: the camera's flights and the levels'
    // switches at the original's pace (1) or faster (2: halved).
    float pace;

    // (for MakeNode and the loads)
    Scene* loading;             // the file being run: its top nodes
    std::wstring loadingArchive;
    int building;               // > 0: making a node's own nodes
    std::vector<Node*> all;     // every node made, for the per-frame work
    bool LoadInline(Inline* in);

private:
    double now_, last_;
    std::map<std::wstring, xs::Program*> programs_;
};

}  // namespace dash
