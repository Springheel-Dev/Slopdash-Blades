#!/usr/bin/env bash
# Builds the SlopDash Importer: the scene upgrader (SlopDash's own core, g++,
# no XDK), then the portable exe (dist/SlopDash Importer.exe).
#
#   ./importer/build.sh [release folder]    (Git Bash on Windows, MinGW g++ on the PATH)
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++11 -O2 -static -I../src native/upgrade_scenes.cpp ../src/core/xex.cpp ../src/core/xur.cpp \
    ../src/core/xzp.cpp -o build/upgrade_scenes.exe
[ -d .venv ] || { python -m venv .venv && .venv/Scripts/pip install -q cryptography pyinstaller; }
.venv/Scripts/python make_manifest.py
.venv/Scripts/python build_exe.py "$@"
ls -l "dist/SlopDash Importer.exe"
