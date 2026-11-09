#!/bin/bash
# Builds SlopDashLoader.xex (loader/build/) with the Xbox 360 XDK.
set -euo pipefail
cd "$(dirname "$0")"
XEDK="${XEDK:-$(cd ../.. && pwd)/xdk}"
BIN="$XEDK/bin/win32"
w() { cygpath -w "$1"; }
INC="$(w "$XEDK/include/xbox")"
CRT="$(w "$XEDK/TechPreview/Jul12Compiler/include/xbox")"
mkdir -p build
python make_text.py
"$BIN/fxc.exe" -nologo -T vs_3_0 -E VS -Vn g_xvs_VS -Fh shaders_vs.h shaders.hlsl
"$BIN/fxc.exe" -nologo -T ps_3_0 -E PSColour -Vn g_xps_PSColour -Fh shaders_ps_colour.h shaders.hlsl
"$BIN/fxc.exe" -nologo -T ps_3_0 -E PSText -Vn g_xps_PSText -Fh shaders_ps_text.h shaders.hlsl
INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W4 -WX -Ox -MT -GR- -TP -D _XBOX -D NDEBUG \
    -FI"$INC\\xbox_intellisense_platform.h" -Fobuild/main.obj main.cpp
LIB="$(w "$XEDK/lib/xbox")" "$BIN/link.exe" -nologo -RELEASE -OPT:REF -XEX:NO -OUT:build/SlopDashLoader.exe \
    build/main.obj xapilib.lib xboxkrnl.lib d3d9.lib xgraphics.lib
"$BIN/imagexex.exe" -nologo -config:SlopDashLoader.xex.xml -out:build/SlopDashLoader.xex build/SlopDashLoader.exe
ls -l build/SlopDashLoader.xex
