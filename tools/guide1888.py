"""Builds the Blades (launch) Guide for the console's own Guide code (system
2.0.17559): blades1888.xzp, everything the 2.0.1888 Guide drew, in the format
17559's xam reads (XUIB version 8, tools/xur5to8.py). RetroGuide (plugin/)
hands xam these scenes in place of its own, so no 17559 art is shown:

  hudbkgnd.xur   1888 xam's Guide blade (the frame xam hosts every Guide
                 screen in), fitted to 17559's 852 x 480 Guide canvas. 17559
                 drives it with the same named frames (ClosedToHalf...). The
                 parts 17559's code looks up that 1888 never had (Legend,
                 GamerPic, Spinner, imgPlayTimerIcon) are there, off-screen.
                 1888's GamerTag is renamed Gamertag (17559's name), so xam
                 writes the gamertag into 1888's own vertical text.
  *.xur          1888 hud.xex's screens (MainMenuSignedIn/Out, Options...):
                 1888's own code isn't on the console, so their classes are
                 dropped to plain HUDScenes, and the buttons whose action
                 17559's Guide has take 17559's button class for it. Each
                 screen shows its own legend buttons (btnA..btnY), the scene's
                 legend text in them.
  skin.xur       1888's Guide skin (huduiskin), every visual renamed PREFIX+name
                 (tools/guidens.py) so it loads beside 17559's skin without
                 replacing it; the scenes above point at the renamed visuals.
  images, sounds 1888's own (hud, huduiskin, xam's shared images and sounds):
                 "sharedres://" paths become files in this package, so 17559's
                 shared art never shows.

The input scenes are 1888's, already renumbered for the current XuiControl
(tests/test_xur.cpp writes them: <package>#<file>.xur).

    python tools/guide1888.py <upgraded scenes dir> <1888 extracted modules dir> <out blades1888.xzp>

<1888 extracted modules dir> holds tools/xexres.py's output per module:
hud/hud.bin, huduiskin/skin.bin, xam/xam.bin, xam/shrdres.bin. The package
holds Microsoft's art: built from the user's own files, never committed.
"""
import copy
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import guidens  # noqa: E402
import xur  # noqa: E402
import xur5to8  # noqa: E402
import xurlearn  # noqa: E402
import xzp  # noqa: E402

guidens.PREFIX = "B8_"          # the 1888 skin's names (6717's used RD_)
SCHEMA = xur.Schema(os.path.join(HERE, "xui_schema.txt"))
LEARNED = json.load(open(os.path.join(HERE, "blades1888_classes.json")))
EXTRA = {c: (v["base"], xurlearn.props(v["types"])) for c, v in LEARNED.items()}

OLD_CANVAS = (1120.0, 770.0)
NEW_CANVAS = (852.0, 480.0)
# Where 2.0.1888's xam put the Guide on screen (its view transform, sub_818D0248
# in the 1888 xam disassembly, Assets/Guidelines .txt): a uniform scale of the
# render target's height / 770 (the constant at 8187125C is 1/770), x moved by
# -40 pixels on a widescreen display (-60 on 4:3: sub_818D0CF0, XGetVideoMode),
# y not moved. In 17559's Guide canvas (852 x 480, drawn at 1.5x on 720 lines):
FIT_XY = (480.0 / 770.0, 480.0 / 770.0)
FIT_AT = (-40.0 * 480.0 / 720.0, 0.0)
OFF = ("V", -4000.0, -4000.0, 0.0)          # off-screen
SHARED = "sharedres://"

# The 17559 Guide's own button classes, for 1888 buttons that do the same:
# behaviour only (they draw with the 1888 visuals the scene gives them).
BUTTON_CLASSES = {
    "btnQuickChat": "QuickChatNavButton",
    "btnSignInLive": "ConnectToLiveNavButton",
    "btnRecoverProfile": "RecoverGamerTagNavButton",
    "btnFriends": "FriendsNavButton",
    "btnMessages": "MessagesNavButton",
    "btnRecentPlayers": "FriendsNavButton",
    "btnY": "GuideDashCommandNavButton",        # "Xbox Dashboard" (the main screens only: screen())
}
# Legend keys: the hidden legend buttons answer their controller button.
VK_PAD = {"btnA": 0x5800, "btnB": 0x5801, "btnX": 0x5802, "btnY": 0x5803}
LEGEND_PROPS = ("P1", "P2", "P3", "P4")       # HUDScene: LegendA, B, X, Y
LEGEND_BUTTONS = {"btnA": "P1", "btnB": "P2", "btnX": "P3", "btnY": "P4"}


def read(path):
    r = xur.Reader(open(path, "rb").read(), SCHEMA, dict(EXTRA))
    root = r.obj()
    return r, xur5to8.resolve(r, root)


def find(node, id_):
    if node["props"].get("Id") == id_:
        return node
    for c in node["children"]:
        f = find(c, id_)
        if f:
            return f
    return None


def local_paths(node, shared):
    """sharedres:// paths (properties and timeline keys) become package files."""
    def fix(v):
        if isinstance(v, str) and v.startswith(SHARED):
            shared.add(v[len(SHARED):])
            return v[len(SHARED):]
        if isinstance(v, dict):
            return {k: fix(x) for k, x in v.items()}
        if isinstance(v, list):
            return [fix(x) for x in v]
        return v
    node["props"] = fix(node["props"])
    raw = node.get("raw_timelines")
    if raw:
        for tl in raw["timelines"]:
            tl["keys"] = [(t, i, e, fix(vals)) for t, i, e, vals in tl["keys"]]
    for c in node["children"]:
        local_paths(c, shared)


# --- the frame -----------------------------------------------------------------
def node(cls, id_, w, h, **props):
    p = {"Id": id_, "Width": float(w), "Height": float(h)}
    p.update(props)
    return {"class": cls, "props": p, "children": []}


def frame(scenes, shared):
    r, root = read(os.path.join(scenes, "xam#hudbkgnd.xur"))
    scene = root["children"][0]
    assert scene["props"].get("Id") == "HUDRootScene"
    # 1888's legends were filled by 1888 xam's code; 17559's fills its own
    # Legend group instead. The screens show their own legends (screen()).
    drop = {"Legend_A", "Legend_B", "Legend_X", "Legend_Y"}
    scene["children"] = [c for c in scene["children"] if c["props"].get("Id") not in drop]
    raw = scene["raw_timelines"]
    raw["timelines"] = [t for t in raw["timelines"] if t["target"] not in drop]
    for c in scene["children"]:
        if c["props"].get("Id") == "GamerTag":
            c["props"]["Id"] = "Gamertag"
            c["props"]["Text"] = ""
        if c["props"].get("Id") == "DateTimeTextId":
            c["props"]["Text"] = ""
    for t in raw["timelines"]:
        if t["target"] == "GamerTag":
            t["target"] = "Gamertag"
    # The screens hosted here are 1888's OpenType 1 ones: 420-wide content for the
    # Half layout (teardown, hudbkgnd: graphic-base -397, blade 583.5, clock 402);
    # Full (blade 991) is for 855-wide ones. The console opens its Guide in Full,
    # so Full's named frames play Half's keyframes (teardown named_frames.csv:
    # ClosedToHalf 1-44, HalfToClosed 45-74, HalfToError 299-358, ErrorToHalf 359-418).
    times = {f[0]: f[1] for f in raw["frames"]}
    as_half = {"ClosedToFull": "ClosedToHalf", "EndClosedToFull": "EndClosedToHalf",
               "FullToClosed": "HalfToClosed", "EndFullToClosed": "EndHalfToClosed",
               "FullToError": "HalfToError", "EndFullToError": "EndHalfToError",
               "ErrorToFull": "ErrorToHalf", "EndErrorToFull": "EndErrorToHalf",
               # Half <-> Full: no move (both are Half here): the end of ClosedToHalf.
               "HalfToFull": "EndClosedToHalf", "EndHalfToFull": "EndClosedToHalf",
               "FullToHalf": "EndClosedToHalf", "EndFullToHalf": "EndClosedToHalf"}
    raw["frames"] = [(n, times[as_half[n]] if n in as_half else t, c, tg) for n, t, c, tg in raw["frames"]]
    # Half <-> Full: 17559 gives these real length (its frame: HalfToFull 35-74,
    # FullToHalf 75-98). Zero length (start and stop both at 1888's open pose)
    # may never report finishing, and the Guide then stayed "open" (0.29): one
    # frame into the open pose instead, ending where it was.
    pose = times["EndClosedToHalf"]
    for i, (n, t, c, tg) in enumerate(raw["frames"]):
        if n in ("HalfToFull", "FullToHalf"):
            raw["frames"][i] = (n, pose - 1, c, tg)
    # 1888's own Half <-> Full, under names of RetroGuide's: it plays them for
    # the one 855-wide screen, the keyboard (1888 vk's CKeyboardScene: P0 2, Full).
    for n in ("HalfToFull", "EndHalfToFull", "FullToHalf", "EndFullToHalf"):
        raw["frames"].append(("RG_" + n, times[n], 1 if n.startswith("End") else 0, None))
    raw["frames"].sort(key=lambda f: f[1])
    # What 17559's HUDBkgndScene looks up that 1888 never had: present, off-screen.
    legend = node("XuiGroup", "Legend", 560, 24, Position=OFF)
    for k in "YXBA":
        legend["children"].append(node("XuiText", k + "Text", 64, 18))
        legend["children"].append(node("XuiGroup", k + "Button", 22, 18))
    scene["children"] += [
        node("XuiImage", "imgPlayTimerIcon", 18, 18, Position=OFF),
        node("XuiButton", "GamerPic", 32, 32, Position=OFF, ClassOverride="GamerPicButton"),
        legend,
        node("XuiControl", "Spinner", 40, 40, Position=OFF),
    ]
    # Fitted to 17559's canvas: the canvas takes 17559's size; the scene keeps
    # 1888's and is scaled into it.
    root["props"]["Width"], root["props"]["Height"] = NEW_CANVAS
    scene["props"]["Scale"] = ("V", FIT_XY[0], FIT_XY[1], 1.0)
    scene["props"]["Position"] = ("V", FIT_AT[0], FIT_AT[1], 0.0)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- the screens ---------------------------------------------------------------
KEEP_CLASSES = {"HUDScene"}


MAIN_SCREENS = ("MainMenuSignedIn.xur", "MainMenuSignedOut.xur")
MAIN_ONLY = {"btnY"}


def adapt(n, main):
    p = n["props"]
    co = p.get("ClassOverride")
    if co and co not in KEEP_CLASSES and co not in BUTTON_CLASSES.values():
        del p["ClassOverride"]
    cid = p.get("Id")
    if cid in BUTTON_CLASSES and (main or cid not in MAIN_ONLY):
        p["ClassOverride"] = BUTTON_CLASSES[cid]
        if n["class"] == "XuiButton":
            n["class"] = "XuiNavButton"
    for c in n["children"]:
        adapt(c, main)


# Where the teardown's frame shows its legends in the Half layout (hudbkgnd
# keyframes: Legend_A (154, 650), Legend_B (140, 621), Legend_X (164, 650),
# Legend_Y (180, 621); 420 x 40, visuals legend_A..legend_Y), in a hosted
# screen's own units: the screen sits in AppHostElementId at (30, 15), scale 0.96.
HOST_AT, HOST_SCALE = (30.0, 15.0), 0.96
LEGEND_AT = {"btnA": (154.0, 650.0), "btnB": (140.0, 621.0), "btnX": (164.0, 650.0), "btnY": (180.0, 621.0)}
LEGEND_SIZE = (420.0, 40.0)
LEGEND_VISUAL = {"btnA": "legend_A", "btnB": "legend_B", "btnX": "legend_X", "btnY": "legend_Y"}


def own_legend(root, first_page=False):
    """The scene's legend text in its own legend buttons, shown where and as the
    teardown's frame shows its legends (above); the scene's legend properties go,
    so the console's own (off-screen) legend gets none. On a Guide's first page
    (first_page) B is only drawn: the press goes on to the Guide, which closes
    (a back button with nothing to go back to kept it open: 0.25)."""
    for scene in root["children"]:
        if scene["class"] != "HUDScene":
            continue
        sp = scene["props"]
        texts = {k: sp.pop(k) for k in LEGEND_PROPS if k in sp}
        for c in scene["children"]:
            cid = c["props"].get("Id")
            key = LEGEND_BUTTONS.get(cid)
            if key and texts.get(key):
                c["props"]["Show"] = True
                c["props"]["Text"] = texts[key]
                fx, fy = LEGEND_AT[cid]
                sp_x, sp_y = sp.get("Position", ("V", 0.0, 0.0, 0.0))[1:3]
                c["props"]["Position"] = ("V", (fx - HOST_AT[0]) / HOST_SCALE - sp_x,
                                          (fy - HOST_AT[1]) / HOST_SCALE - sp_y, 0.0)
                # The legend visuals' parts sit at fixed places for 420 x 40 (no
                # anchoring): the button keeps that size and is scaled out of the
                # host's 0.96, so it draws exactly as the frame's legend did.
                c["props"]["Width"], c["props"]["Height"] = LEGEND_SIZE
                c["props"]["Scale"] = ("V", 1.0 / HOST_SCALE, 1.0 / HOST_SCALE, 1.0)
                c["props"]["Visual"] = LEGEND_VISUAL[cid]
                if cid == "btnB" and first_page:
                    c["class"] = "XuiControl"
                    c["props"].pop("PressKey", None)
                    c["props"].pop("ClassOverride", None)
                if c["class"] in ("XuiButton", "XuiNavButton") and cid in VK_PAD:
                    c["props"]["PressKey"] = VK_PAD[cid]


def idle_player(player):
    """The mini player as 1888's code shows it with nothing playing (hud.xex
    913E96D8: volume mode off, so sliderVolume and imgVolume hidden; 913E9C28
    then 913E9D58: btnPlaylist reads hud string 28, the five controls disabled)."""
    for id_ in ("sliderVolume", "imgVolume"):
        find(player, id_)["props"]["Show"] = False
    find(player, "btnPlaylist")["props"]["Text"] = "Select Music"
    for id_ in ("btnPlay", "btnPrev", "btnNext", "btnPlaybackMode", "btnVolume"):
        find(player, id_)["props"]["Enabled"] = False


def screen(scenes, name, shared):
    r, root = read(os.path.join(scenes, "hud#" + name))
    # 1888's code filled these slots when the main screen opened.
    for slot, sub in (("scnCommunity", "CommunityBar.xur"), ("scnMusic", "MiniMediaPlayer.xur")):
        target = find(root, slot)
        if target is None:
            continue
        _, subroot = read(os.path.join(scenes, "hud#" + sub))
        target["children"] = subroot["children"]
        if sub == "MiniMediaPlayer.xur":
            idle_player(target)
    adapt(root, name in MAIN_SCREENS)
    own_legend(root, name in MAIN_SCREENS)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- Sign In (signin.xex) -----------------------------------------------------------
# The console's own sign-in (17559's signin.xex) creates the same three scenes
# 1888's did: signin1.xur (the Guide page, its Scene_Pane0 empty), then
# UserList.xur (or UserListSinglePane.xur) and status.xur in that pane. RetroGuide
# hands it 1888's (SI_*.xur here), so the console's code lists the profiles and
# signs in; their classes stay for it (UserListScene, UserList, StatusScene,
# SelectedProfile: the same names in both). 1888's page classes (SignIn,
# LogonPane) go: 17559's page has none.
SIGNIN_KEEP = {"UserListScene", "UserList", "StatusScene", "SelectedProfile"}


def keep_classes(n, keep):
    """adapt() for the sign-in scenes: their own classes stay."""
    saved = {}

    def take(x, path):
        co = x["props"].get("ClassOverride")
        if co in keep:
            saved[path] = co
        for i, c in enumerate(x["children"]):
            take(c, path + (i,))

    def put(x, path):
        if path in saved:
            x["props"]["ClassOverride"] = saved[path]
        for i, c in enumerate(x["children"]):
            put(c, path + (i,))

    take(n, ())
    adapt(n, False)
    put(n, ())


def signin_page(scenes, shared):
    """signin1.xur: 1888's Sign In page (header "Sign In", Scene_Pane0 for the
    console's code to fill). Its root takes 17559's id (1888's was spelt
    Scene_Sigin). Legends as signin.xex set them: A Select, B Back, X "Recover
    Gamertag", Y "Create New Profile" (its strings 40 and 5)."""
    r, root = read(os.path.join(scenes, "signin#signin1.xur"))
    page = root["children"][0]
    page["props"]["Id"] = "Scene_Signin"
    page["props"]["P3"] = "Recover Gamertag"
    page["props"]["P4"] = "Create New Profile"
    page["children"] += [node("XuiButton", "btnA", 420, 40), node("XuiBackButton", "btnB", 420, 40),
                         node("XuiNavButton", "btnX", 420, 40), node("XuiNavButton", "btnY", 420, 40)]
    adapt(root, False)
    own_legend(root, True)      # the console opens its sign-in as the Guide's first page
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


def signin_part(scenes, name, shared):
    """UserList.xur / status.xur: 1888's, their classes kept. status gets the
    one part 17559's code looks up that 1888's never had (txtDataCenterMode),
    hidden."""
    r, root = read(os.path.join(scenes, "signin#" + name))
    if name == "status.xur":
        root["children"][0]["children"].append(
            node("XuiLabel", "txtDataCenterMode", 272, 64, Show=False))
    keep_classes(root, SIGNIN_KEEP)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- Create Profile (createprofile.xex) ---------------------------------------------
# 17559's createprofile.xex makes the same three scenes as 1888's, with the same
# classes and parts (CreateGamerProfile.xur: GamerTagScene, nextButton,
# gamerTagText; AddXboxLive.xur: AddXBoxLiveScene, waitCursorControl,
# statusText, backButton; Congratulations.xur). RetroGuide hands it 1888's
# (CP_*.xur), classes kept for its code; their legends drawn as the frame did
# (display only: the scenes' own buttons take the presses).
CREATEPROFILE = ("CreateGamerProfile.xur", "AddXboxLive.xur", "Congratulations.xur")


def keep_all_classes(n):
    """adapt() for a module the console runs itself: every class stays."""
    saved = []

    def take(x):
        saved.append(x["props"].get("ClassOverride"))
        for c in x["children"]:
            take(c)

    def put(x, it):
        co = next(it)
        if co:
            x["props"]["ClassOverride"] = co
        for c in x["children"]:
            put(c, it)

    take(n)
    adapt(n, False)
    put(n, iter(saved))


def display_legends(root):
    """The page's legends (HUDScene P1..P4) as drawn-only controls."""
    for scene in root["children"]:
        if scene["class"] != "HUDScene":
            continue
        have = {c["props"].get("Id") for c in scene["children"]}
        for cid, key in LEGEND_BUTTONS.items():
            if scene["props"].get(key) and cid not in have:
                scene["children"].append(node("XuiControl", cid, 420, 40))
    own_legend(root)


DEVICESELECTOR = ("DeviceSelector.xur", "DeviceFull.xur")
# Parts 17559's device selector has that 1888's didn't (17559 deviceselector.xex,
# media#DeviceSelector.xur): its code may look them up, so they're there, hidden.
DS_EXTRA = {"DeviceSelector.xur": (("XuiLabel", "txtNoDevices", 420, 219, "XuiLabelCenterJustify"),
                                   ("XuiLabel", "ProgressAnimation", 40, 40, "Loading_Small"))}


def deviceselector(scenes, name, shared):
    """1888's device selector (deviceselector.xex, media#), for the console's
    own: the same classes (DeviceSelectorScene, DeviceList), which 17559's code
    drives; its legends shown as the Guide shows every screen's."""
    r, root = read(os.path.join(scenes, "media#" + name))
    keep_all_classes(root)
    scene = root["children"][0]
    have = {c["props"].get("Id") for c in scene["children"]}
    for cls, id_, w, h, visual in DS_EXTRA.get(name, ()):
        if id_ not in have:
            scene["children"].append(node(cls, id_, w, h, Show=False, Visual=visual))
    display_legends(root)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


def createprofile(scenes, name, shared):
    r, root = read(os.path.join(scenes, "cp#" + name))
    keep_all_classes(root)
    display_legends(root)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- The console's gamer profile screens (gamerprofile.xex: gp#) ------------------
# Same scene names and classes as 1888's (Edit Profile is 808_editProfile.xur,
# class EditProfileScene, in both). 17559's have parts 1888's never had (Avatar,
# Name, Location, Bio, the personal card): its code may look them up, so
# they're there, hidden and off-screen. So 1888's screen shows, and the avatar
# editor (a 17559 title, which left SlopDash for the 17559 dashboard: the user,
# 2026-10-15) can't be reached. 17559's scenes: Assets/17559/gp (from the
# console's flash).
GAMERPROFILE = ("808_editProfile.xur",)
SCHEMA_17559 = xur.Schema(os.path.join(HERE, "xui_schema_17559.txt"))


def read17559(path):
    import guideskin
    import xur8
    extra = {"HUDScene": guideskin.HUD_SCENE,
             "XuiGamerCard": ("XuiControl", [xur.Prop(0, "P0", xur.STRING, 0), xur.Prop(1, "P1", xur.STRING, 0)])}
    return xur8.Reader(open(path, "rb").read(), SCHEMA_17559, extra).root()[0]


def add_missing(mine, theirs):
    """Every part of theirs (by Id, under the same parent) that mine lacks, as a
    hidden, off-screen stand-in of the same class."""
    have = {c["props"].get("Id"): c for c in mine["children"] if c["props"].get("Id")}
    for c in theirs["children"]:
        cid = c["props"].get("Id")
        if not cid:
            continue
        if cid in have:
            add_missing(have[cid], c)
            continue
        props = {"Position": OFF, "Show": False}
        if c["props"].get("ClassOverride"):
            props["ClassOverride"] = c["props"]["ClassOverride"]
        if c["class"] in ("XuiButton", "XuiNavButton"):
            props["Enabled"] = False
        stand_in = node(c["class"] if c["class"] in SCHEMA.bases else "XuiControl", cid, 40, 40, **props)
        add_missing(stand_in, c)
        mine["children"].append(stand_in)


def gamerprofile(scenes, name, shared):
    r, root = read(os.path.join(scenes, "gp#" + name))
    keep_all_classes(root)
    theirs = read17559(os.path.join(HERE, "..", "Assets", "17559", "gp", name))
    for mine_scene, their_scene in zip(root["children"], theirs["children"]):
        add_missing(mine_scene, their_scene)
    display_legends(root)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- The keyboard (vk.xex) -------------------------------------------------------
# The console's keyboard (17559 vk.xex: KeyboardMain.xur, a HUDScene of class
# CKeyboardScene with a KeyboardPlaceholder, into which its code loads
# KeyboardBase.xur, class KeyboardControl) drew 17559's in the 1888 Guide: its
# text tiny, its right column outside the blade (Create Gamer Profile's gamertag,
# the user, 2026-10-15). RetroGuide hands it these: 1888's keyboard (vk#Keyboard.xur),
# its layout and art, with every part 17559's code looks up (Assets/17559/vk,
# from the console's flash): its keys are KeysGroup\Key.<row>_<column>, 5 x 10,
# and the specials keep their names. 1888's 4 x 10 grid takes rows 0-3 (its
# letters 7 wide, then the digits 3 wide); row 4 is off-screen (RetroGuide gives
# 17559's pages 1888's characters, row 4 empty). The Japanese parts (KeysGroupJP,
# CandidateListGroup) are there, hidden.
VK_GRID = (("A", "B", "C", "D", "E", "F", "G", "1", "2", "3"),
           ("H", "I", "J", "K", "L", "M", "N", "4", "5", "6"),
           ("O", "P", "Q", "R", "S", "T", "U", "7", "8", "9"),
           ("V", "W", "X", "Y", "Z", "-", "@", "_", "0", "."))
VK_SPECIALS = ("Key.Left", "Key.Prev", "Key.Caps", "Key.Right", "Key.Next", "Key.OK", "Key.Spc", "Key.BS")
VK_LEGEND = {"legend_a": "btnA", "legend_b": "btnB", "legend_x": "btnX", "legend_y": "btnY"}


def vk_ids():
    """1888's key names to 17559's (Key.A -> Key.0_0 ...)."""
    m = {}
    for r, row in enumerate(VK_GRID):
        for c, k in enumerate(row):
            m["Key." + k] = "Key.%d_%d" % (r, c)
    return m


def vk_legends(scene, texts):
    """The keyboard's legends as every Guide screen's (own_legend), its buttons
    keeping their names and keys (17559's code uses legend_x and legend_y)."""
    for c in scene["children"]:
        cid = c["props"].get("Id")
        alias = VK_LEGEND.get(cid)
        text = texts.get(LEGEND_BUTTONS.get(alias, ""))
        if not alias or not text:
            continue
        p = c["props"]
        p["Show"], p["Text"], p["Visual"] = True, text, LEGEND_VISUAL[alias]
        fx, fy = LEGEND_AT[alias]
        p["Position"] = ("V", (fx - HOST_AT[0]) / HOST_SCALE, (fy - HOST_AT[1]) / HOST_SCALE, 0.0)
        p["Width"], p["Height"] = LEGEND_SIZE
        p["Scale"] = ("V", 1.0 / HOST_SCALE, 1.0 / HOST_SCALE, 1.0)


def vk_main(scenes, shared):
    r, root = read(os.path.join(scenes, "vk#Keyboard.xur"))
    scene = root["children"][0]
    sp = scene["props"]
    texts = {k: sp.pop(k) for k in LEGEND_PROPS if k in sp}
    keep = [c for c in scene["children"] if c["props"].get("Id") in VK_LEGEND or c["props"].get("Id") == "Text_Header"]
    sp["Id"], sp["ClassOverride"], sp["DefaultFocus"] = "XuiHUDKeyboardScene", "CKeyboardScene", "KeyboardPlaceholder"
    scene["children"] = keep + [node("XuiScene", "KeyboardPlaceholder", *OLD_CANVAS)]
    vk_legends(scene, texts)
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


def vk_base(scenes, shared):
    r, root = read(os.path.join(scenes, "vk#Keyboard.xur"))
    old = root["children"][0]
    by = {c["props"].get("Id"): c for c in old["children"]}
    ids = vk_ids()

    def nav(p):
        for k in ("NavLeft", "NavRight", "NavUp", "NavDown"):
            if p.get(k) in ids:
                p[k] = ids[p[k]]

    def key(src, id_, **extra):
        k = copy.deepcopy(src)
        k["props"]["Id"] = id_
        k["props"]["ClassOverride"] = "VKXuiButton"
        nav(k["props"])
        k["props"].update(extra)
        return k

    def hidden(cls, id_, **props):
        return node(cls, id_, 47, 47, Position=OFF, Show=False, **props)

    def vkbutton(id_):
        return hidden("XuiButton", id_, ClassOverride="VKXuiButton", Visual="btn_KbrdChar")

    keys = node("XuiGroup", "KeysGroup", *OLD_CANVAS)
    keys["children"].append(vkbutton("Key.Hidden"))
    for r_ in range(5):
        for c in range(10):
            id_ = "Key.%d_%d" % (r_, c)
            keys["children"].append(key(by["Key." + VK_GRID[r_][c]], id_) if r_ < len(VK_GRID) else vkbutton(id_))
    keys["children"] += [vkbutton("Key.JComma"), vkbutton("Key.JPeriod")]
    keys["children"] += [key(by[id_], id_) for id_ in VK_SPECIALS]
    sep = by["AlphaSeparator"]
    kana = copy.deepcopy(sep)
    kana["props"].update(Id="KanaSeparator", Show=False)
    keys["children"] += [sep, kana]

    def edit(id_):
        e = copy.deepcopy(by["XuiEdit1"])
        e["props"]["Id"] = id_
        nav(e["props"])
        return e
    fmt = edit("FormattedText")
    for k in ("NavUp", "NavDown"):
        fmt["props"].pop(k, None)
    text2 = copy.deepcopy(by["XuiText2"])
    text2["props"]["Show"] = False
    shader = copy.deepcopy(sep)
    shader["props"].update(Id="ShaderFigure", Show=False, Position=OFF)

    cand = node("XuiGroup", "CandidateListGroup", *OLD_CANVAS, Show=False)
    cand["children"] = [hidden("XuiList", "CandidateList", ClassOverride="ClauseList")] + \
        [vkbutton(i) for i in ("Key.Shorten", "Key.PrevClause", "Key.Unused", "Key.Extend", "Key.NextClause",
                               "Key.Determine")] + [hidden("XuiLabel", "NumberOfList")]
    modal = node("XuiGroup", "grpModalKey", 47, 47, Position=OFF)
    modal["children"] = [vkbutton("Key.ModalMenu_" + s) for s in ("right", "left", "top", "bottom", "Center")]
    jp = node("XuiGroup", "KeysGroupJP", *OLD_CANVAS, Show=False)
    jp["children"] = [hidden("XuiLabel", "labUsage"), vkbutton("Key.Hidden")] + \
        [vkbutton("Key.%d_%d" % (a, b)) for a in range(4) for b in range(3)] + \
        [vkbutton(i) for i in ("Key.Left", "Key.Prev", "Key.Modifier", "Key.Right", "Key.Next", "Key.OK")] + \
        [hidden("XuiLabel", "NumberOfList"), hidden("XuiList", "SuggestList", ClassOverride="ClauseList"),
         vkbutton("Key.Spc"), vkbutton("Key.BS"), modal]

    scene = node("XuiScene", "XuiKeyboardScene", *OLD_CANVAS, ClassOverride="KeyboardControl",
                 DefaultFocus="KeysGroup\\Key.0_0", TransTo="TransTo")
    legends = []
    for id_ in ("legend_y", "legend_b", "legend_x", "legend_a"):
        lg = copy.deepcopy(by[id_])
        lg["props"].update(Show=False, Position=OFF)
        lg["props"].pop("Text", None)
        legends.append(lg)
    legends[1]["props"]["PressKey"] = 0     # (17559's base: its B goes on to the scene)
    scene["children"] = legends + [shader, fmt, edit("XuiEdit1"), copy.deepcopy(by["XuiText1"]), text2, cand,
                                   keys, jp, hidden("XuiImage", "KanaModeRomaji"), hidden("XuiImage", "KanaModeKana")]
    root["children"] = [scene]
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- xam's other scenes: notifications and the gamer card --------------------------
def notify(scenes, shared):
    """1888's notification pop-up; 17559's NotifyPopupScene has the same parts."""
    r, root = read(os.path.join(scenes, "xam#notify.xur"))
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


def gamercard(scenes, shared):
    """1888's gamer card, for 17559's GamerCardScene code to fill. That code
    requires two parts 1888's card never had (extendedScene's richPresenceText
    and consoleTypeImage): there, hidden."""
    r, root = read(os.path.join(scenes, "gamercrd#GamerCard.xur"))
    ext = find(root, "extendedScene")
    ext["children"] += [
        node("XuiLabel", "richPresenceText", 251, 44, Show=False),
        node("XuiImage", "consoleTypeImage", 95, 95, Show=False),
        node("XuiImage", "gameImage", 42, 42, Show=False),
    ]
    local_paths(root, shared)
    guidens.point(r, root, SKIN_NAMES)
    return xur5to8.Converter(r).convert(root)


# --- the skin --------------------------------------------------------------------
SKIN_NAMES = set()


# The console's message boxes as 1888's: 17559's xam names a box's visual
# "XuiMessageBox%d" (buttons + 1), which RetroGuide changes to "B8_MessageBox%d"
# (plugin/Guide1888.inc UseBladeBoxes); these are 1888's own XuiMessageBox2-4
# under that name. RetroGuide hosts them on 1888's error blade (HostBox).
BOX_VISUALS = ("XuiMessageBox2", "XuiMessageBox3", "XuiMessageBox4")


def skin(scenes, shared):
    r, root = read(os.path.join(scenes, "skin#skin.xur"))
    SKIN_NAMES.update(guidens.rename_skin(r, root))
    for v in list(root["children"]):
        name = v["props"].get("Id", "")
        if v["class"] == "XuiVisual" and name == guidens.PREFIX + "scr_Notification":
            # The toast's text, centred top to bottom in its border. 1888's
            # toasts were always two lines ("Gamertag / is online") filling
            # this 60-high box (no TextStyle: top-aligned); 17559's are one
            # line, which sat against the top edge (the user's report).
            for c in v["children"]:
                if c["props"].get("Id") == "TextPresenter":
                    c["props"]["TextStyle"] = 0x1000           # XUI_FONT_STYLE_VERTICAL_CENTER
                    # Centred on the pill (61 high), not 3 above it: 1888's box
                    # is at y -3, so centred text sat high, against the top
                    # border (the user, 2026-10-15).
                    c["props"]["Position"] = ("V", c["props"]["Position"][1], 0.5, 0.0)
        if v["class"] == "XuiVisual" and name[len(guidens.PREFIX):] in BOX_VISUALS:
            box = copy.deepcopy(v)
            box["props"]["Id"] = guidens.PREFIX + name[len(guidens.PREFIX) + 3:]      # B8_MessageBox3
            root["children"].append(box)
            SKIN_NAMES.add(box["props"]["Id"])
    local_paths(root, shared)
    return xur5to8.Converter(r).convert(root)


def package_files(path):
    d = open(path, "rb").read()
    return [(n, d[o:o + s]) for n, o, s in xzp.entries(d)]


def build(scenes, modules):
    files = []
    shared = set()
    skin_data = skin(scenes, shared)              # first: the screens point at its names
    files.append(("skin.xur", skin_data))
    files.append(("hudbkgnd.xur", frame(scenes, shared)))
    files.append(("notify.xur", notify(scenes, shared)))
    files.append(("GamerCard.xur", gamercard(scenes, shared)))
    files.append(("SI_signin1.xur", signin_page(scenes, shared)))
    files.append(("SI_UserList.xur", signin_part(scenes, "UserList.xur", shared)))
    files.append(("SI_status.xur", signin_part(scenes, "status.xur", shared)))
    for name in CREATEPROFILE:
        files.append(("CP_" + name, createprofile(scenes, name, shared)))
    for name in DEVICESELECTOR:
        files.append(("DS_" + name, deviceselector(scenes, name, shared)))
    for name in GAMERPROFILE:
        files.append(("GP_" + name, gamerprofile(scenes, name, shared)))
    files.append(("VK_KeyboardMain.xur", vk_main(scenes, shared)))
    files.append(("VK_KeyboardBase.xur", vk_base(scenes, shared)))
    # the keyboard's own pictures (LB, RT, Caps, Done...: 1888 vk.xex's)
    for n, data in package_files(os.path.join(modules, "vk", "vk.bin")):
        if n.lower().endswith(".png") and "\\" not in n:
            files.append((n, data))
    # deviceselector's own icons (1888's: the hard drive and the memory unit)
    for n, data in package_files(os.path.join(modules, "deviceselector", "media.bin")):
        if n.lower().endswith(".png") and "\\" not in n:
            files.append((n, data))
    for name in sorted(os.listdir(scenes)):
        if name.startswith("hud#") and name.endswith(".xur"):
            files.append((name[4:], screen(scenes, name[4:], shared)))
    have = {n.lower() for n, _ in files}
    # Their art: hud's and the skin's own files, then xam's (sounds, images).
    for pkg in (os.path.join(modules, "hud", "hud.bin"), os.path.join(modules, "huduiskin", "skin.bin"),
                os.path.join(modules, "xam", "xam.bin"), os.path.join(modules, "xam", "gamercrd.bin")):
        for n, data in package_files(pkg):
            low = n.lower()
            if low.endswith((".xur", ".xus")) or "\\" in n or low in have:
                continue
            files.append((n, data))
            have.add(low)
    shrd = {n.lower(): (n, data) for n, data in package_files(os.path.join(modules, "xam", "shrdres.bin"))}
    for name in sorted(shared):
        if name.lower() in have:
            continue
        if name.lower() not in shrd:
            print("  missing shared file %s" % name)
            continue
        files.append(shrd[name.lower()])
        have.add(name.lower())
    for n, data in files:
        print("  %-34s %7d" % (n, len(data)))
    return xzp.build(files, 3)


if __name__ == "__main__":
    pkg = build(sys.argv[1], sys.argv[2])
    open(sys.argv[3], "wb").write(pkg)
    print("%s: %d bytes, %d visuals renamed %s*" % (sys.argv[3], len(pkg), len(SKIN_NAMES), guidens.PREFIX))
