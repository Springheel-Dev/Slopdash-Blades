// The XUI classes 2.0.9199's dash.xex has in its own copy of XUI and the XDK's
// runtime (the one SlopDash runs) lacks, rebuilt from that code: one at a time,
// each cited by address (docs/NXE_PLAN.md, section 6).
//
// So far: XuiPerspectiveScene.
#pragma once

// Registers them (before the pack's stand-ins, which skip classes already
// registered). Their names and property lists are 9199's XUI's own API.
void RegisterNxeXuiClasses();
