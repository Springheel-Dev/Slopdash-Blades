// 9199's game library (EcNavToGamesLibrary), rebuilt with SlopDash's own
// library (platform/scanner.h) in it: docs/nxe/slots_notes.md.
#pragma once

#include <xtl.h>
#include <xui.h>

// EcNavToGamesLibrary (922D31B4 -> 922C5580): arcade#ArcadeFilterScene.xur
// created (9218F518, XuiSceneCreate) and navigated to from `from`
// (9218FA60, XuiSceneNavigateForward: not staying visible, user FFh).
HRESULT NxeNavToGamesLibrary(HXUIOBJ from);

// The Rome strip's panel insert (92491330: the RomeRootScene's C++ object,
// the panel's index, 0, the panel scene, -1; under the strip's lock), which
// the strip's side (nxe-strip) provides. Until it's set the library's panels
// are only added as children of the Rome scene, unlaid out (logged).
typedef HRESULT (*NxeRomeInsertPanelFn)(HXUIOBJ rome, int index, HXUIOBJ panel);
void SetNxeRomeInsertPanel(NxeRomeInsertPanelFn fn);

// Registers the library's classes: RecentGamesPanel and RecentGamesList
// before the pack's stand-ins; ArcadeFilterScene after them (its base,
// RomeRootScene, is then registered; its stand-in is replaced).
void RegisterNxeLibraryClasses();
void RegisterNxeLibraryClassesLate();
void UnregisterNxeLibraryClasses();
