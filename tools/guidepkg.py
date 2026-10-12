"""Builds the Blades Guide's screens for system 17559 (guide.xzp): the 2.0.6717
Guide's scenes (hud.xex), converted to XUIB version 8 (tools/xur5to8.py), made
to run on 17559's Guide code:

  - the main screens (MainMenuSignedIn/Out) lose their 6717 classes (6717's code
    isn't there) and are plain HUDScenes; their buttons take 17559's own button
    classes, which carry the actions (sign in, friends, chat...);
  - the Community and music rows, which 6717's code filled when the screen
    opened, are merged in (CommunityBar.xur, MiniMediaPlayer.xur);
  - the other scenes keep their classes: 17559 has the same ones (Options,
    InfoMessage, Status, MiniMediaPlayer...);
  - buttons that named their icon in Text (6717's code moved it to the image)
    carry it as ImagePath, as 17559's own scenes do;
  - the shared icons 6717 took from its sharedres (some gone in 17559) come
    from 6717's shrdres.xzp, bundled into the package;
  - the gamer card is hidden: 17559's XuiGamerCard draws 17559's own card;
  - the screens are fitted to 17559's Guide canvas: 6717 drew 1120x770, 17559
    draws 852x480 at 1.5x, so each screen is scaled down, centred;
  - 17559's frame (xam's) draws its own blades, not 6717's backdrop: each
    full-size screen gets the 6717 skin's HUD_background under its contents;
  - the Blades skin's visuals carry their own names (tools/guidens.py), so the
    screens' controls are pointed at those.

    python tools/guidepkg.py <6717 hud_x folder> <6717 shrdres.xzp> <Blades skin.xur, v5> <out guide.xzp>

The package holds Microsoft's art and scenes: built from the user's own files,
never committed.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import guidens  # noqa: E402
import guideskin  # noqa: E402
import xur  # noqa: E402
import xur5to8  # noqa: E402
import xzp  # noqa: E402

SCHEMA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "xui_schema.txt")
EXTRA = {
    "HUDScene": guideskin.HUD_SCENE,
    "XuiGamerCard": ("XuiControl", [xur.Prop(1100, "Format", xur.STRING, 0),
                                    xur.Prop(1101, "ShowExtendedPanel", xur.BOOL, 0)]),
}

# Element Id -> the 17559 hud.xex class that does what the 6717 button did.
BUTTON_CLASSES = {
    "btnQuickChat": "QuickChatNavButton",
    "btnSignInLive": "ConnectToLiveNavButton",
    # Not yet (tested on the console): SignInNavButton on btnSignIn crashes when
    # the screen opens (caught by DashLaunch); CreateNewProfileNavButton on
    # btnNewProfile hangs when pressed, until the dashboard (RetroDash) restarts.
    "btnRecoverProfile": "RecoverGamerTagNavButton",
    "btnFriends": "FriendsNavButton",
    "btnMessages": "MessagesNavButton",
    "btnRecentPlayers": "FriendsNavButton",
}
# 17559's nav button classes build on XuiNavButton: the element must be one.
NAV_BASE = "XuiNavButton"
# 6717 classes 17559 doesn't have: the element keeps its own class.
DROP_CLASSES = {"MainMenuSignedInScene", "MainMenuSignedOutScene", "GameBannerButton", "CommunityBarScene",
                "CommunityBarButtonFriends", "CommunityBarButtonMessages", "CommunityBarButtonRecentPlayers"}


def read(folder, name):
    r = xur.Reader(open(os.path.join(folder, name), "rb").read(), xur.Schema(SCHEMA), EXTRA)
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


# The Blades skin's visual names (skin_names()); the screens' controls point at
# their prefixed copies.
SKIN_NAMES = set()


def skin_names(path):
    r = xur.Reader(open(path, "rb").read(), xur.Schema(SCHEMA), EXTRA)
    return guidens.visual_names(r.obj())


SHARED = "sharedres://"
TEXT_LABELS = {"btnNewProfile": "Create New Profile", "btnRecoverProfile": "Recover Gamertag"}


def local_image(path, shared):
    """A 6717 image path as one the package can serve: sharedres icons are bundled."""
    if path.startswith(SHARED):
        name = path[len(SHARED):]
        shared.add(name)
        return name
    return path


def adapt(node, shared, retargeted=None):
    p = node["props"]
    if p.get("ClassOverride") in DROP_CLASSES:
        del p["ClassOverride"]
    if p.get("Id") in BUTTON_CLASSES:
        p["ClassOverride"] = BUTTON_CLASSES[p["Id"]]
        if node["class"] == "XuiButton":
            node["class"] = NAV_BASE
            if retargeted is not None:
                retargeted.add(p["Id"])
    if node["class"] == "XuiGamerCard":
        p["Show"] = False
    text = p.get("Text")
    if isinstance(text, str) and text.lower().endswith(".png") and "ImagePath" not in p:
        p["ImagePath"] = local_image(text, shared)
        p["Text"] = TEXT_LABELS.get(p.get("Id"), "")
    if isinstance(p.get("ImagePath"), str):
        p["ImagePath"] = local_image(p["ImagePath"], shared)
    for c in node["children"]:
        adapt(c, shared, retargeted)
    raw = node.get("raw_timelines")
    if raw and retargeted:
        for tl in raw["timelines"]:
            if tl["target"] in retargeted:
                print("  note: timeline on %s, now an XuiNavButton" % tl["target"])


OLD_CANVAS = (1120.0, 770.0)
NEW_CANVAS = (852.0, 480.0)         # 17559's GuideMain.xur


# Where 6717 put its Guide on screen, measured from a 2006 capture (the corners
# of the gamer card and the banner): 6717's 1120x770 canvas was stretched to the
# screen, not scaled evenly (x 1.21 times y, as 1120x770 -> 16:9), and showed the
# part from about (87, 24). In 17559's 852x480 canvas:
SCALE = (0.826, 0.684)
ORIGIN = (-72.0, -16.4)
# The backdrop (HUD_background, 1034 wide, its rounded end on the right) ends
# just right of the content, as the 2006 blade did (about half the screen).
BACKDROP_X = -395.0
BLADE_X = BACKDROP_X + 1034.0 - 55.0
# The open sound, from the console's own xam (17559 still has 6717's).
OPEN_SOUND = "xam://HUD_open.xma"
# The blade comes in from the left: frames, and how far (in 852x480 units).
SLIDE_FRAMES = 12
SLIDE_FROM = -620.0


def backdrop(root):
    """Puts 6717's Guide backdrop (the skin's HUD_background) behind a full-size screen."""
    p = root["props"]
    if (p.get("Width"), p.get("Height")) != OLD_CANVAS:
        return
    for scene in root["children"]:
        if scene["class"] == "HUDScene" and scene["props"].get("HudStyle") == 1:
            scene["children"][0:0] = [
                {"class": "XuiControl", "children": [], "props": {
                    "Id": "ctlHudBackground", "Width": 1034.0, "Height": OLD_CANVAS[1],
                    "Position": ("V", BACKDROP_X, 0.0, 0.0), "Visual": "HUD_background"}},
                # The blade at the panel's rounded end (its notch is where the
                # gamertag tab goes), taller than the screen as 6717's was.
                {"class": "XuiControl", "children": [], "props": {
                    "Id": "ctlHudBlade", "Width": 105.0, "Height": 910.0,
                    "Position": ("V", BLADE_X, -70.0, 0.0), "Visual": "HUD_blade"}}]


LEGEND_PROPS = ("LegendA", "LegendB", "LegendX", "LegendY")
LEGEND_BUTTONS = {"btnA": "LegendA", "btnB": "LegendB", "btnX": "LegendX", "btnY": "LegendY"}


def own_legend(root):
    """The legend as 6717 drew it: the screen's own legend buttons, shown with the
    scene's legend text; the scene's Legend properties are dropped, so 17559's
    frame has nothing to put in its own legend."""
    for scene in root["children"]:
        if scene["class"] != "HUDScene":
            continue
        sp = scene["props"]
        texts = {k: sp.pop(k) for k in LEGEND_PROPS if k in sp}
        for c in scene["children"]:
            key = LEGEND_BUTTONS.get(c["props"].get("Id"))
            if key and texts.get(key):
                c["props"]["Show"] = True
                c["props"]["Text"] = texts[key]


def fit(root, slide=True):
    """Puts a 1120x770 screen into 17559's 852x480 canvas where 6717 showed it, and
    (slide) gives it a timeline that brings its contents in from the left."""
    p = root["props"]
    if (p.get("Width"), p.get("Height")) != OLD_CANVAS:
        return
    p["Width"], p["Height"] = NEW_CANVAS
    for scene in root["children"]:
        sp = scene["props"]
        _, x, y, z = sp.get("Position", ("V", 0.0, 0.0, 0.0))
        sp["Position"] = ("V", ORIGIN[0] + x * SCALE[0], ORIGIN[1] + y * SCALE[1], z)
        _, sx, sy, sz = sp.get("Scale", ("V", 1.0, 1.0, 1.0))
        sp["Scale"] = ("V", sx * SCALE[0], sy * SCALE[1], sz)
        if slide and scene["class"] == "HUDScene" and not scene.get("raw_timelines", {}).get("frames"):
            slide_in(scene)
            # Shown at once (the slide brings it in), not 6717's fade (TransOpen),
            # during which 17559's own frame showed through.
            sp.pop("TransTo", None)


_SCHEMA = xur.Schema(SCHEMA)


def prop_path(cls, name):
    """A timeline's path to a property: (level, index, Prop), level 0 being the
    element's own class (as tools/xur.py reads them), then its bases."""
    levels = []
    while cls is not None:
        if cls in EXTRA and _SCHEMA.chain(cls) is None:
            levels.append(EXTRA[cls][1])
            cls = EXTRA[cls][0]
        else:
            levels.append(_SCHEMA.props.get(cls, []))
            cls = _SCHEMA.bases.get(cls)
    for level, props in enumerate(levels):
        for i, p in enumerate(props):
            if p.name == name:
                return level, i, p
    raise KeyError("%s has no %s" % (cls, name))


def open_sound(root):
    """A sound element playing OPEN_SOUND as the screen opens: 6717's visuals play
    theirs by setting the element's File on a frame of their timeline."""
    for scene in root["children"]:
        if scene["class"] != "HUDScene":
            continue
        scene["children"].append({"class": "XuiSoundXAudio", "children": [], "props": {"Id": "sndHudOpen"}})
        raw = scene.setdefault("raw_timelines", {"frames": [], "timelines": []})
        level, i, prop = prop_path("XuiSoundXAudio", "File")
        raw["timelines"].append({"target": "sndHudOpen", "paths": [([1, level, i, [], None], prop)], "keys": [
            (0, 1, (0, 0, 50), [None]), (1, 1, (0, 0, 50), [OPEN_SOUND])]})


def slide_in(scene):
    """A timeline on the scene moving each of its children in from the left; the
    distance is in the scene's own units (the scene is scaled)."""
    dx = SLIDE_FROM / SCALE[0]
    timelines = []
    for n, c in enumerate(scene["children"]):
        cid = c["props"].get("Id")
        if cid in ("ctlHudBackground", "ctlHudBlade", "sndHudOpen"):
            continue                        # there from the start: they cover 17559's own blade
        if not cid:
            cid = c["props"]["Id"] = "rdSlide%d" % n
        _, x, y, z = c["props"].get("Position", ("V", 0.0, 0.0, 0.0))
        level, i, prop = prop_path(c["class"], "Position")
        timelines.append({"target": cid, "paths": [([1, level, i, [], None], prop)], "keys": [
            (0, 0, (0, 0, 0), [("V", x + dx, y, z)]),
            (SLIDE_FRAMES, 0, (0, 0, 0), [("V", x, y, z)])]})
    # Named frames as 6717's visuals have them (command 1 = stop): it plays once.
    raw = scene.setdefault("raw_timelines", {"frames": [], "timelines": []})
    raw["frames"] = [("SlideIn", 0, 0, None), ("EndSlideIn", SLIDE_FRAMES, 1, None)]
    raw["timelines"] = timelines + raw["timelines"]


def main_screen(folder, name, shared):
    r, root = read(folder, name)
    for slot, sub in (("scnCommunity", "CommunityBar.xur"), ("scnMusic", "MiniMediaPlayer.xur")):
        target = find(root, slot)
        if target is None:
            continue
        _, subroot = read(folder, sub)
        target["children"] = subroot["children"]      # the sub-scene itself, under the slot
    adapt(root, shared, set())
    backdrop(root)
    own_legend(root)
    open_sound(root)
    guidens.point(r, root, SKIN_NAMES)
    fit(root)
    return xur5to8.Converter(r).convert(root)


def build(folder, shrdres):
    files = []
    shared = set()
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if os.path.isdir(path):
            continue
        if name.lower().endswith(".xur"):
            if name in ("MainMenuSignedIn.xur", "MainMenuSignedOut.xur"):
                data = main_screen(folder, name, shared)
            else:
                r, root = read(folder, name)
                adapt(root, shared, set())
                backdrop(root)
                own_legend(root)
                guidens.point(r, root, SKIN_NAMES)
                fit(root)
                data = xur5to8.Converter(r).convert(root)
            files.append((name, data))
            print("  %-30s %6d bytes" % (name, len(data)))
        else:
            files.append((name, open(path, "rb").read()))
    have = {n.lower() for n, _ in files}
    pkg = open(shrdres, "rb").read()
    icons = {n.lower(): (o, sz) for n, o, sz in xzp.entries(pkg)}
    for name in sorted(shared):
        if name.lower() in have:
            continue
        if name.lower() not in icons:
            print("  missing shared icon %s" % name)
            continue
        o, sz = icons[name.lower()]
        files.append((name, pkg[o:o + sz]))
        print("  %-30s %6d bytes (shared icon)" % (name, sz))
    return xzp.build(files, 3)


if __name__ == "__main__":
    SKIN_NAMES.update(skin_names(sys.argv[3]))
    pkg = build(sys.argv[1], sys.argv[2])
    open(sys.argv[4], "wb").write(pkg)
    print("guide.xzp: %d bytes" % len(pkg))
