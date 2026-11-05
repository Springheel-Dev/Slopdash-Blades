"""Everything the SlopDash Importer is made from, in one place: build_exe.py
builds the exe from these, export_public.py copies exactly these into a
self-contained source tree for review, and tests/test_package.py checks both.
Paths are relative to the SlopDash repository's root.

None of it is Microsoft's: the user brings the dashboard files, and the
importer recognises them by the hashes in slopdash_importer/manifest.json.
"""
import os

# The importer itself.
IMPORTER = ["importer/" + p for p in (
    "README.md", "REVIEW.md", "requirements.txt", "build.sh", "build_exe.py", "export_public.py",
    "make_manifest.py", "run_importer.py", "sources.py", "screenshots.py",
    "slopdash_importer/__init__.py", "slopdash_importer/__main__.py", "slopdash_importer/cli.py",
    "slopdash_importer/gui.py", "slopdash_importer/manifest.json", "slopdash_importer/pipeline.py",
    "slopdash_importer/scan.py", "slopdash_importer/usb.py",
    "native/scenes.cpp", "native/scenes.h", "native/upgrade_scenes.cpp", "native/web_api.cpp",
    "web/core_check.mjs", "web/core_reference.py",
    "tests/test_package.py")]

# SlopDash's tools the pipeline imports inside its steps (PyInstaller can't
# see those), each a module in tools/.
TOOL_MODULES = ("xexres", "xzp", "xur", "xur5to8", "xur5w", "xur8", "xurlearn", "guidens", "guideskin",
                "guide1888", "dashmain5", "marketplace5", "xboxpak", "xboxscene", "xbox_materials",
                "xbox_preview", "xap", "xip", "xpr", "x86dis", "themepak")
# (tools/stfs.py and xexpatch.py were listed until 2026-11-05: nothing the
# importer runs imports them, and stfs.py is a script that runs on import.)

# What the tools read beside themselves: lists of the dashboards' class and
# property names and part names (no code, art or text of Microsoft's).
TOOL_DATA = ("xui_schema.txt", "xui_schema_17559.txt", "blades1888_classes.json", "blades_classes.json",
             "gp17559_parts.json")

# The scene upgrader (build.sh: g++, and emcc for the web build): SlopDash's
# own core.
CORE = ("src/core/xex.cpp", "src/core/xex.h", "src/core/xur.cpp", "src/core/xur.h", "src/core/xur_schema.inc",
        "src/core/xzp.cpp", "src/core/xzp.h", "src/theme/blades1888_classes.inc")

# SlopDash's own pictures and Original Xbox scripts, packed in.
ART = ["plugin/art/" + n for n in ("recRecord.png", "recStop.png", "recShot.png", "recStream.png",
                                   "recSettings.png")]


def xbox_addons(repo):
    """SlopDash's own Original Xbox scripts (src/theme/xbox/*.slopdash.xap)."""
    d = os.path.join(repo, "src", "theme", "xbox")
    return sorted("src/theme/xbox/" + n for n in os.listdir(d) if n.endswith(".slopdash.xap"))


def all_files(repo):
    """Every source file, as repository paths."""
    return (IMPORTER + ["tools/%s.py" % m for m in TOOL_MODULES] + ["tools/" + n for n in TOOL_DATA] +
            list(CORE) + ART + xbox_addons(repo) + ["LICENSE"])


# Never in the source tree: the kinds of file the user brings, or anything built.
FORBIDDEN_SUFFIXES = (".xex", ".xzp", ".xur", ".xus", ".xtt", ".xtf", ".xip", ".xbe", ".bin", ".xma", ".wma",
                      ".exe", ".dll", ".pak", ".zip")
