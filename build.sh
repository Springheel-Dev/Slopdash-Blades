#!/usr/bin/env bash
# Builds RetroDash.xex with the Xbox 360 XDK's own compiler (no Visual Studio).
#
#   ./build.sh            (Git Bash on Windows)
#
# XEDK: the XDK folder; defaults to the copy the 360Sync project extracted.
# Output: build/RetroDash.xex, ready to copy next to launch.ini's Default.
set -euo pipefail
cd "$(dirname "$0")"

XEDK="${XEDK:-$(cd "$(dirname "$0")/.." && pwd)/360Sync/xdk}"
[ -f "$XEDK/bin/win32/cl.exe" ] || { echo "XDK not found at XEDK=$XEDK" >&2; exit 1; }
BIN="$XEDK/bin/win32"
w() { cygpath -w "$1"; }
INC="$(w "$XEDK/include/xbox")"
# The C/C++ standard library headers live in the Tech Preview compiler folder.
CRT="$(w "$XEDK/TechPreview/Jul12Compiler/include/xbox")"

SOURCES=(src/platform/main.cpp src/platform/log.cpp src/platform/stand_ins.cpp src/platform/resources.cpp src/theme/blades.cpp src/theme/blades1888.cpp src/core/xex.cpp src/core/xzp.cpp src/core/xma.cpp src/core/xur.cpp src/core/stfs.cpp src/core/xdbf.cpp src/platform/achievements.cpp src/core/png.cpp src/core/library.cpp src/platform/scanner.cpp src/platform/net.cpp src/platform/fetcher.cpp src/core/http.cpp src/core/catalog.cpp src/platform/launcher.cpp src/platform/profiles.cpp src/platform/xconfig.cpp src/platform/themes.cpp src/platform/settings.cpp src/platform/library_settings.cpp)
mkdir -p build/obj

# -W4 -WX: all warnings as errors. -GR- -EHsc: no RTTI, C++ exceptions only.
# -MT: static CRT. -FI: the XDK platform header (the IDE normally injects it).
objs=()
for src in "${SOURCES[@]}"; do
    obj="build/obj/$(basename "${src%.*}").obj"
    INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W4 -WX -Ox -MT -GR- -EHsc -TP \
        -D _XBOX -D NDEBUG -I src \
        -FI"$INC\\xbox_intellisense_platform.h" -Fo"$obj" "$src"
    objs+=("$obj")
done

# -XEX:NO: a plain PE; imagexex turns it into the .xex below.
LIB="$(w "$XEDK/lib/xbox")" "$BIN/link.exe" -nologo -RELEASE -OPT:REF -XEX:NO \
    -MAP:build/RetroDash.map -OUT:build/RetroDash.exe "${objs[@]}" \
    xapilib.lib xboxkrnl.lib d3d9.lib d3dx9.lib xgraphics.lib xinput2.lib xmcore.lib \
    xuirun.lib xuirender.lib xonline.lib xnet.lib xaudio2.lib xmahal.lib x3daudio.lib libcpMT.lib

"$BIN/imagexex.exe" -nologo -config:RetroDash.xex.xml -out:build/RetroDash.xex build/RetroDash.exe
ls -l build/RetroDash.xex
