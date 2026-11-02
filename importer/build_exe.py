"""Builds "SlopDash Importer.exe": one portable file (PyInstaller --onefile),
holding the importer, SlopDash's own tools (tools/), the scene upgrader
(build/upgrade_scenes.exe, built by build.sh), the recorder icons
(plugin/art) and the SlopDash release it installs (SlopDash.xex,
SlopGuide.xex). No Microsoft files: the user brings those.

    importer/.venv/Scripts/python importer/build_exe.py [release folder]

The release folder defaults to ImporterAssets/release.
"""
import os
import sys

import PyInstaller.__main__

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
TOOLS = os.path.join(REPO, "tools")
RELEASE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "ImporterAssets", "release")
SEP = os.pathsep

# The tools the pipeline imports inside its steps (PyInstaller can't see those).
HIDDEN = ("xexres", "xzp", "xur", "xur5to8", "xur5w", "xur8", "xurlearn", "guidens", "guideskin", "guide1888",
          "dashmain5", "marketplace5", "xboxpak", "xboxscene", "xbox_materials", "xbox_preview", "xap", "xip",
          "xpr", "x86dis", "stfs", "xexpatch", "themepak")
# What the tools read beside themselves.
TOOL_DATA = ("xui_schema.txt", "xui_schema_17559.txt", "blades1888_classes.json", "blades_classes.json",
             "gp17559_parts.json")

args = [os.path.join(HERE, "run_importer.py"), "--onefile", "--noconsole", "--clean",
        "--name", "SlopDash Importer",
        "--distpath", os.path.join(HERE, "dist"), "--workpath", os.path.join(HERE, "build", "pyinstaller"),
        "--specpath", os.path.join(HERE, "build"),
        "--paths", HERE, "--paths", TOOLS,
        "--add-binary", os.path.join(HERE, "build", "upgrade_scenes.exe") + SEP + ".",
        "--add-data", os.path.join(HERE, "slopdash_importer", "manifest.json") + SEP + "slopdash_importer"]
for name in TOOL_DATA:
    args += ["--add-data", os.path.join(TOOLS, name) + SEP + "."]
for name in ("recRecord.png", "recStop.png", "recShot.png", "recStream.png", "recSettings.png"):
    args += ["--add-data", os.path.join(REPO, "plugin", "art", name) + SEP + "art"]
# SlopDash's own Original Xbox scripts, which tools/xboxpak.py adds to the packs.
for name in os.listdir(os.path.join(REPO, "src", "theme", "xbox")):
    if name.endswith(".slopdash.xap"):
        args += ["--add-data", os.path.join(REPO, "src", "theme", "xbox", name) + SEP + "xbox_addons"]
for name in ("SlopDash.xex", "SlopGuide.xex"):
    args += ["--add-data", os.path.join(RELEASE, name) + SEP + "release"]
for m in HIDDEN:
    args += ["--hidden-import", m]
PyInstaller.__main__.run(args)
