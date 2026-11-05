#!/usr/bin/env bash
# Builds the SlopDash Importer: the scene upgrader (SlopDash's own core, g++,
# no XDK), the web build's core (the same C++ as WebAssembly, with emcc on the
# PATH or else Docker's emscripten/emsdk image), then the portable exe
# (dist/SlopDash Importer.exe).
#
#   ./importer/build.sh [release folder]    (Git Bash on Windows, MinGW g++ on the PATH)
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
CORE="native/scenes.cpp ../src/core/xex.cpp ../src/core/xur.cpp ../src/core/xzp.cpp"
g++ -std=c++11 -O2 -static -I../src native/upgrade_scenes.cpp $CORE -o build/upgrade_scenes.exe
# web/core.js + web/core.wasm, for web/core-api.js (docs/WEB_IMPORTER_PLAN.md)
EMSDK_IMAGE=emscripten/emsdk:3.1.74
WEB_CORE="emcc -std=c++11 -O2 -I../src native/web_api.cpp $CORE -o ../web/core.js
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=SlopDashCore -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web,worker,node -sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString"
if command -v emcc >/dev/null; then
    $WEB_CORE
elif docker info >/dev/null 2>&1; then
    MSYS_NO_PATHCONV=1 docker run --rm -v "$(cd .. && pwd -W):/src" -w /src/importer "$EMSDK_IMAGE" $WEB_CORE
else
    echo "no emcc and no Docker: web/core.wasm not built"
fi
# The pinned versions (requirements.txt): the versions the published exe was built with.
[ -d .venv ] || { python -m venv .venv && .venv/Scripts/pip install -q -r requirements.txt; }
.venv/Scripts/python make_manifest.py
.venv/Scripts/python build_exe.py "$@"
ls -l "dist/SlopDash Importer.exe"
