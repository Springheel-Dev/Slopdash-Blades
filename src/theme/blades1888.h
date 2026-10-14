// The launch dashboard theme (Blades, 2.0.1888): SlopDash's own versions of
// the dashboard's classes, for the 1888 scenes in dash.xex and xam.xex.
// Kept apart from the 6717 theme (theme/blades.h); only one runs at a time.
#pragma once

#include <xtl.h>
#include <xui.h>

// Registers the implemented classes. Call before RegisterStandIns, which then
// skips them.
HRESULT RegisterBlades1888Classes();
void UnregisterBlades1888Classes();

// The element the main scene sits in: screens opened from the blades and the
// Guide (xam's hudbkgnd) go in it too, so they share its scale.
void SetBlades1888Layer(HXUIOBJ layer);

// B in a screen opened over the blades that nothing handled: back (main.cpp
// calls it when the focus hasn't moved two frames after B).
void Blades1888Back();

// A screen was opened from one open over the blades: play its frames now.
void Blades1888ScreenOpened();

// Test automation: the console's box SlopDash has open, if any, closed unanswered.
void Blades1888CancelBox();
