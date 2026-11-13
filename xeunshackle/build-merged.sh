#!/bin/bash
# Builds the merged XEX: XeUnshackle's exploit set-up, its video and CPU-key
# screen, then SlopDash's dashboard from the same process (no title switch
# on Back). Output: xeunshackle/build/payload/default.xex.
#
# The merge, in short:
#   - XeUnshackle's sources (+ the ATG sample framework) build as before.
#   - SlopDash's sources (RetroDash/src/*.cpp) are compiled here with -Dmain=
#     SlopDashMain, so SlopDash's int __cdecl main() becomes int __cdecl
#     SlopDashMain() and XeUnshackle's main stays the entry point.
#   - integration.cpp pre-reads the theme files while the video plays, and
#     provides the exit flag that breaks the ATG Run loop on Back.
set -euo pipefail
cd "$(dirname "$0")"
XEDK="${XEDK:-$(cd ../.. && pwd)/xdk}"
[ -f "$XEDK/bin/win32/cl.exe" ] || { echo "XDK not found at XEDK=$XEDK" >&2; exit 1; }
BIN="$XEDK/bin/win32"
w() { cygpath -w "$1"; }
INC="$(w "$XEDK/include/xbox")"
CRT="$(w "$XEDK/TechPreview/Jul12Compiler/include/xbox")"
OUT=build-merged
mkdir -p "$OUT/obj" "$OUT/payload"
RD=..                                    # the RetroDash root (src/, plugin/, third_party/)

# --- The ATG sample framework (as a library: only what's used is linked). -------
COMMON=(AtgXmlParser AtgXmlWriter AtgAnimation AtgCamera AtgFrame AtgLight AtgMaterials AtgModel
        AtgNamedTypedObject AtgResourceDatabase AtgScene AtgSceneMesh AtgSkeletalAnimation AtgBound
        AtgCollision AtgAvatarRenderer AtgDebugDraw AtgFont AtgMesh AtgPostProcess AtgSimpleShaders
        AtgEnumStrings AtgMediaLocator AtgResource AtgSceneFileParser AtgUtil AtgApp
        AtgConsole AtgDevice AtgHelp AtgInput AtgAudio ATGDsp ATGSpectralDisplay AtgWavebank stdafx)
atg=()
for f in "${COMMON[@]}"; do
    if [ ! -f "$OUT/obj/common_$f.obj" ]; then
        INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W3 -Ox -MT -EHsc -TP -D NDEBUG -D _XBOX -D XBOX \
            -D _XBOX_CRT_DEPRECATE_INSECURE -I Common -Fo"$OUT/obj/common_$f.obj" "Common/$f.cpp" \
            > "$OUT/obj/common_$f.log" 2>&1 || { cat "$OUT/obj/common_$f.log"; exit 1; }
    fi
    atg+=("$OUT/obj/common_$f.obj")
done
"$BIN/lib.exe" -nologo -OUT:"$OUT/AtgFramework.lib" "${atg[@]}"

# --- XeUnshackle's own sources, and the integration layer. ---------------------
XEU=(Dashlaunch FreebootPatches HVFuncs Locale stdafx Utils XeUnshackle integration)
xobjs=()
for f in "${XEU[@]}"; do
    INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W3 -Ox -MT -EHsc -TP -D NDEBUG -D _XBOX -I Common \
        -Fo"$OUT/obj/xeu_$f.obj" "$f.cpp" > "$OUT/obj/xeu_$f.log" 2>&1 || { cat "$OUT/obj/xeu_$f.log"; exit 1; }
    xobjs+=("$OUT/obj/xeu_$f.obj")
done

# --- SlopDash's sources (RetroDash/src and third_party/). The main is renamed
# --- SlopDashMain so XeUnshackle's main stays the entry point. The public flag
# --- keeps the local automation hooks out even if local/ is present. ------------
# bearssl and lzma, the way RetroDash's own build.sh builds them ----------------
if [ ! -f "$OUT/bearssl.lib" ]; then
    mkdir -p "$OUT/bearssl"
    BR_DEFS=(-D BR_USE_URANDOM=0 -D BR_USE_WIN32_RAND=0 -D BR_USE_UNIX_TIME=0 -D BR_USE_WIN32_TIME=0
             -D BR_RDRAND=0 -D BR_AES_X86NI=0 -D BR_SSE2=0 -D BR_POWER8=0 -D BR_INT128=0 -D BR_UMUL128=0
             -D BR_LE_UNALIGNED=0 -D BR_BE_UNALIGNED=0 -D BR_64=1)
    brobjs=()
    while IFS= read -r src; do
        rel="${src#$RD/third_party/bearssl/src/}"
        obj="$OUT/bearssl/${rel//\//_}"
        obj="${obj%.c}.obj"
        INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W1 -Ox -MT -TC -D inline=__inline -D _XBOX -D NDEBUG \
            "${BR_DEFS[@]}" -I "$RD/third_party/bearssl/inc" -I "$RD/third_party/bearssl/src" \
            -FI"$INC\\xbox_intellisense_platform.h" -Fo"$obj" "$src" | grep -v "^[a-z0-9_]*\.c$" || true
        brobjs+=("$obj")
    done < <(find "$RD/third_party/bearssl/src" -name '*.c' | sort)
    "$BIN/lib.exe" -nologo -OUT:"$OUT/bearssl.lib" "${brobjs[@]}"
fi
if [ ! -f "$OUT/lzma.lib" ]; then
    mkdir -p "$OUT/lzma"
    lzobjs=()
    for src in "$RD"/third_party/lzma/*.c; do
        obj="$OUT/lzma/$(basename "${src%.c}").obj"
        INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W3 -Ox -MT -TC -D inline=__inline -D __BIG_ENDIAN__ \
            -D Z7_PPMD_SUPPORT -D _XBOX -D NDEBUG -I "$RD/third_party/lzma" \
            -FI"$INC\\xbox_intellisense_platform.h" -Fo"$obj" "$src" | grep -v "^[a-z0-9_]*\.c$" || true
        lzobjs+=("$obj")
    done
    "$BIN/lib.exe" -nologo -OUT:"$OUT/lzma.lib" "${lzobjs[@]}"
fi
SLOP=(src/platform/main.cpp src/platform/log.cpp src/platform/stand_ins.cpp src/platform/resources.cpp
      src/theme/blades.cpp src/theme/blades1888.cpp src/core/xex.cpp src/core/xzp.cpp src/core/pak.cpp
      src/core/xma.cpp src/core/sevenzip.cpp src/core/xur.cpp src/core/stfs.cpp src/core/xdbf.cpp
      src/platform/achievements.cpp src/core/png.cpp src/core/xpr.cpp src/core/god.cpp src/core/library.cpp
      src/platform/scanner.cpp src/platform/net.cpp src/platform/https.cpp src/platform/store.cpp
      src/platform/console.cpp src/platform/pictures.cpp src/platform/trainers.cpp
      src/platform/retroachievements.cpp src/core/trainer.cpp src/core/json.cpp src/platform/fetcher.cpp
      src/core/http.cpp src/core/catalog.cpp src/platform/launcher.cpp src/platform/profiles.cpp
      src/platform/xconfig.cpp src/platform/themes.cpp src/platform/settings.cpp
      src/platform/library_settings.cpp src/platform/categories.cpp src/platform/xefu.cpp src/platform/blade_colours.cpp src/platform/music.cpp
      src/core/musiclib.cpp src/platform/videos.cpp src/platform/movie.cpp src/platform/storage.cpp
      src/platform/shotcache.cpp src/core/spotify.cpp)
sobjs=()
for src in "${SLOP[@]}"; do
    obj="$OUT/obj/slop_$(basename "${src%.*}").obj"
    SLOP_DEFS=(-D _XBOX -D NDEBUG)
    # Only SlopDash's main.cpp has int __cdecl main(). The rename makes it
    # SlopDashMain so XeUnshackle's main stays the entry point of the merged XEX.
    if [ "$src" = "src/platform/main.cpp" ]; then
        SLOP_DEFS+=(-D main=SlopDashMain)
    fi
    INCLUDE="$INC;$CRT" "$BIN/cl.exe" -nologo -c -W3 -Ox -MT -GR- -EHsc -TP "${SLOP_DEFS[@]}" \
        -I "$RD/src" -I "$RD/third_party/bearssl/inc" -I "$RD/third_party/lzma" -D __BIG_ENDIAN__ \
        -FI"$INC\\xbox_intellisense_platform.h" -Fo"$obj" "$RD/$src" > "$OUT/obj/slop_$(basename "${src%.*}").log" 2>&1 ||
        { cat "$OUT/obj/slop_$(basename "${src%.*}").log"; exit 1; }
    sobjs+=("$obj")
done

# --- Link everything into one XEX. ---------------------------------------------
LIB="$(w "$XEDK/lib/xbox")" "$BIN/link.exe" -nologo -RELEASE -OPT:REF -XEX:NO -OUT:"$OUT/XeDash.exe" \
    "${xobjs[@]}" "${sobjs[@]}" "$OUT/AtgFramework.lib" "$OUT/bearssl.lib" "$OUT/lzma.lib" \
    xapilib.lib xboxkrnl.lib d3d9.lib d3dx9.lib xgraphics.lib xinput2.lib xmcore.lib \
    xuirun.lib xuirender.lib xonline.lib xav.lib xnet.lib xaudio2.lib xmedia2.lib xmahal.lib \
    x3daudio.lib libcpMT.lib > "$OUT/link.log" 2>&1 || { tail -40 "$OUT/link.log"; exit 1; }

"$BIN/imagexex.exe" -nologo -config:AppConf_SectRes.xml -out:"$OUT/XeDash.xex" "$OUT/XeDash.exe"
./xextool.exe -m r -r a -o "$(w "$OUT/payload/default.xex")" "$(w "$OUT/XeDash.xex")"
ls -l "$OUT/payload/default.xex"
