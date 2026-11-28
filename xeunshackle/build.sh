#!/bin/bash
# Builds XeUnshackle with the XDK the way its XeUnshackle.vcxproj does (Release):
# the ATG sample framework as a library, the app, imagexex with
# AppConf_SectRes.xml, then the project's own xextool step (retail format).
# Output: xeunshackle/build/payload/default.xex (BadUpdatePayload's default.xex).
set -euo pipefail
cd "$(dirname "$0")"
XEDK="${XEDK:-$(cd ../.. && pwd)/xdk}"
[ -f "$XEDK/bin/win32/cl.exe" ] || { echo "XDK not found at XEDK=$XEDK" >&2; exit 1; }
BIN="$XEDK/bin/win32"
w() { cygpath -w "$1"; }
INC="$(w "$XEDK/include/xbox")"
CRT="$(w "$XEDK/TechPreview/Jul12Compiler/include/xbox")"
OUT=build
mkdir -p "$OUT/obj" "$OUT/payload"
COMMON=(AtgXmlParser AtgXmlWriter AtgAnimation AtgCamera AtgFrame AtgLight AtgMaterials AtgModel
        AtgNamedTypedObject AtgResourceDatabase AtgScene AtgSceneMesh AtgSkeletalAnimation AtgBound
        AtgCollision AtgAvatarRenderer AtgDebugDraw AtgFont AtgMesh AtgPostProcess AtgSimpleShaders
        AtgEnumStrings AtgMediaLocator AtgResource AtgSceneFileParser AtgUtil AtgApp
        AtgConsole AtgDevice AtgHelp AtgInput AtgAudio ATGDsp ATGSpectralDisplay AtgWavebank stdafx)
APP=(Dashlaunch FreebootPatches HVFuncs Locale stdafx Utils XeUnshackle)
atg=()
for f in "${COMMON[@]}"; do
    if [ ! -f "$OUT/obj/common_$f.obj" ]; then
        INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W3 -Ox -MT -EHsc -TP -D NDEBUG -D _XBOX -D XBOX \
            -D _XBOX_CRT_DEPRECATE_INSECURE -I Common -Fo"$OUT/obj/common_$f.obj" "Common/$f.cpp" \
            > "$OUT/obj/common_$f.log" 2>&1 || { cat "$OUT/obj/common_$f.log"; exit 1; }
    fi
    atg+=("$OUT/obj/common_$f.obj")
done
# The framework as a library, as the project builds it: only what's used is linked.
"$BIN/lib.exe" -nologo -OUT:"$OUT/AtgFramework.lib" "${atg[@]}"
objs=()
for f in "${APP[@]}"; do
    INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W3 -Ox -MT -EHsc -TP -D NDEBUG -D _XBOX -I Common \
        -Fo"$OUT/obj/app_$f.obj" "$f.cpp" > "$OUT/obj/app_$f.log" 2>&1 || { cat "$OUT/obj/app_$f.log"; exit 1; }
    objs+=("$OUT/obj/app_$f.obj")
done
LIB="$(w "$XEDK/lib/xbox")" "$BIN/link.exe" -nologo -RELEASE -OPT:REF -XEX:NO -OUT:"$OUT/XeUnshackle.exe" \
    "${objs[@]}" "$OUT/AtgFramework.lib" xmedia2.lib xnet.lib xaudio2.lib xmcore.lib d3d9.lib d3dx9.lib \
    xgraphics.lib xapilib.lib x3daudio.lib xboxkrnl.lib > "$OUT/link.log" 2>&1 || { cat "$OUT/link.log"; exit 1; }
"$BIN/imagexex.exe" -nologo -config:AppConf_SectRes.xml -out:"$OUT/XeUnshackle.xex" "$OUT/XeUnshackle.exe"
./xextool.exe -m r -r a -o "$(w "$OUT/payload/default.xex")" "$(w "$OUT/XeUnshackle.xex")"
ls -l "$OUT/payload/default.xex"
