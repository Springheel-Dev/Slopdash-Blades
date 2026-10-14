#!/usr/bin/env bash
# Builds the test trainer (SlopTestTrainer.xex) with the XDK, as plugin/build.sh
# builds RetroGuide: a system DLL, its exports by ordinal (SlopTestTrainer.def).
set -euo pipefail
cd "$(dirname "$0")"

XEDK="${XEDK:-$(cd "$(dirname "$0")/../../.." && pwd)/360Sync/xdk}"
[ -f "$XEDK/bin/win32/cl.exe" ] || { echo "XDK not found at XEDK=$XEDK" >&2; exit 1; }
BIN="$XEDK/bin/win32"
w() { cygpath -w "$1"; }
INC="$(w "$XEDK/include/xbox")"
CRT="$(w "$XEDK/TechPreview/Jul12Compiler/include/xbox")"
mkdir -p build

INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W4 -WX -Ox -MT -GR- -EHsc -TP \
    -D _XBOX -D NDEBUG \
    -FI"$INC\xbox_intellisense_platform.h" -Fobuild/SlopTestTrainer.obj SlopTestTrainer.cpp

LIB="$(w "$XEDK/lib/xbox")" "$BIN/link.exe" -nologo -RELEASE -OPT:REF -DLL \
    -ENTRY:_DllMainCRTStartup -XEX:NO -ALIGN:128,65536 -MAP:build/SlopTestTrainer.map \
    -DEF:SlopTestTrainer.def -OUT:build/SlopTestTrainer.exe build/SlopTestTrainer.obj xboxkrnl.lib xapilib.lib

"$BIN/imagexex.exe" -nologo -config:SlopTestTrainer.xex.xml -out:build/SlopTestTrainer.xex build/SlopTestTrainer.exe
ls -l build/SlopTestTrainer.xex
