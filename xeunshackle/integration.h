// The bridge between XeUnshackle (the exploit, the video, the CPU key screen)
// and SlopDash (the dashboard): one XEX with both. XeUnshackle's main runs
// first; on Back the ATG loop breaks, its device is released, and SlopDash's
// main runs in the same process, so there's no title switch.
#pragma once

#include <xtl.h>

// Set by XeUnshackle's Back handler; the ATG Run loop breaks when it sees it.
extern volatile LONG g_atgExitRequested;

// SlopDash's main, renamed by the build script (-Dmain=SlopDashMain). No
// extern "C": the C++ name mangling matches the rewritten main's.
int __cdecl SlopDashMain();

// A background thread kicked off after the exploit set-up: SlopDash's theme
// files read while the video plays, so the dashboard's first frame comes
// quicker once the user presses Back.
DWORD WINAPI PreLoadDashboard(LPVOID);
