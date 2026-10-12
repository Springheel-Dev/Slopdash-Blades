#!/usr/bin/env bash
# Builds RetroGuide.xex (the DashLaunch plugin for the system Guide's skin)
# with the XDK's own compiler, as ../build.sh does for RetroDash.
set -euo pipefail
cd "$(dirname "$0")"

XEDK="${XEDK:-$(cd "$(dirname "$0")/../.." && pwd)/360Sync/xdk}"
[ -f "$XEDK/bin/win32/cl.exe" ] || { echo "XDK not found at XEDK=$XEDK" >&2; exit 1; }
BIN="$XEDK/bin/win32"
w() { cygpath -w "$1"; }
INC="$(w "$XEDK/include/xbox")"
CRT="$(w "$XEDK/TechPreview/Jul12Compiler/include/xbox")"
mkdir -p build

INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W4 -WX -Ox -MT -GR- -EHsc -TP \
    -D _XBOX -D NDEBUG \
    -FI"$INC\xbox_intellisense_platform.h" -Fobuild/RetroGuide.obj RetroGuide.cpp

# A DLL with the CRT's DLL entry point (which calls DllMain), as 360Sync's plugin.
LIB="$(w "$XEDK/lib/xbox")" "$BIN/link.exe" -nologo -RELEASE -OPT:REF -DLL \
    -ENTRY:_DllMainCRTStartup -XEX:NO -ALIGN:128,65536 -MAP:build/RetroGuide.map \
    -OUT:build/RetroGuide.exe build/RetroGuide.obj xboxkrnl.lib xapilib.lib

"$BIN/imagexex.exe" -nologo -config:RetroGuide.xex.xml -out:build/RetroGuide.xex build/RetroGuide.exe
ls -l build/RetroGuide.xex
