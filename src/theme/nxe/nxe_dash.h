// The New Xbox Experience theme (2.0.9199, the user's choice): docs/NXE_PLAN.md.
//
// It runs the user's own 9199 dashboard files, from <Themes>\nxe.pak
// (tools/nxepak.py makes it on the PC); SlopDash ships none of them. The
// theme stays unavailable in platform/themes.cpp until it works; meanwhile an
// engineering test runs NXE's pieces as they're rebuilt (nxe_xui.h).
#pragma once

#include <string>

// Runs the NXE theme from its pack (ThemePack("nxe"), "" if none) or its
// folder (ThemeFolder("nxe")). Returns -1 when it can't run, and SlopDash
// starts Blades instead; otherwise the value main() returns.
int RunNxeDash(const std::string& pack, const std::string& folder);

// The engineering test: SlopDash.ini has "nxe.test=1". SlopDash then starts
// on NXE's packages instead of a theme, and opens kNxeTestScene.
bool NxeTestRequested();

// Loads <Themes>\nxe.pak (platform/resources.h) and its class table. False
// (logged) if there's no pack or it can't be read.
bool LoadNxe();

// Registers 9199's XUI classes rebuilt so far (nxe_xui.h), then a stand-in
// for every other class the pack's table lists (the dashboard's own and the
// rest of 9199's XUI), bases first.
void RegisterNxeClasses();

// The scene the test opens: dash.xex's dashmain#DashBkgnd.xur, the background
// the dashboard keeps behind everything (DashBkgnd: dash.xex 9213F0E8, a
// class of its own on XuiPerspectiveScene; its file named at 9279F644).
static const wchar_t* const kNxeTestPackage = L"dashmain";
static const wchar_t* const kNxeTestScene = L"DashBkgnd.xur";

// The test's scene: SlopDash.ini "nxe.test.scene=<package>#<file>" (e.g.
// "slots#GamesSlotScene.xur", "arcade#ArcadeFilterScene.xur") opens that one
// instead of kNxeTestPackage / kNxeTestScene.
const wchar_t* NxeTestPackage();
const wchar_t* NxeTestScene();

// 9199's design canvas: MobyRootScene and DashBkgnd are 1280 x 720.
static const float kNxeDesignWidth = 1280.0f;
static const float kNxeDesignHeight = 720.0f;
