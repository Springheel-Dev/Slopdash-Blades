// The NXE channel strip: 9199's MobyRootScene, MobyChannelScene and
// VariablesScene (controlp's MobyRootScene.xur, MobyChannelScene.xur,
// Variables.xur), rebuilt from its code. Addresses are in the user's 2.0.9199
// dash.xex (load address 92000000); what each function does is in
// docs/nxe/strip_notes.md.
//
// The strip shows what it's given and nothing else. In 9199 the home page
// (CEpixHomePageScene, the epix area) fills it through MobyRootScene's own
// methods: a channel with an init text "TITLE|<desc>|ICON|<icon>|STEP|<spacing>"
// (9248F280), a slot with its scene and an init text (9248E980). Those methods
// are the interface here (MobyStrip below), with the same arguments and
// results; nothing of the epix model is needed to run the strip.
#pragma once

#include <xtl.h>
#include <xui.h>

namespace nxe {

class MobyStrip;

// Init text keys are found as 9199 finds them (92487B58): "KEY|value|KEY|value";
// a key counts at the start or next to a bar, its value runs from one
// character after it to the next bar.

// 9248B380: the A / X / Y handler. Called on a key press on a settled panel
// with the key (VK_PAD_A, X or Y), the panel's command for it (ACOMMAND,
// XCOMMAND or YCOMMAND), the channel's and the panel's ids. Non-zero: handled
// (9199 then plays SoundButtonSelect).
typedef BOOL (*MobyCommandFn)(MobyStrip* strip, DWORD key, const wchar_t* command, int channelId,
                              int panelId, void* context);
// 9248B3C0: the event handler. (old state, new state) on a state change
// (9248ACB8); (4, 4) when the panel changes on a key (9248C2D0); (5, 5) when
// the channel changes (9248D158).
typedef void (*MobyEventFn)(MobyStrip* strip, int a, int b, void* context);

// The MobyRootScene behind a handle (the scene from controlp#MobyRootScene.xur),
// or NULL.
MobyStrip* MobyStripFromHandle(HXUIOBJ scene);

// 9199's MobyRootScene methods, by their addresses. Each takes the strip's
// lock as 9199's does (+A0, a critical section). Indexes are positions in the
// strip; ids are the caller's.
int MobyChannelIndex(MobyStrip* s, int channelId);                         // 9248CC18, -1 if none
int MobyChannelId(MobyStrip* s, int channel);                              // 9248CC88, -1 if none
int MobyPanelCount(MobyStrip* s, int channel);                             // 9248CCE8, -1 if none
int MobyPanelIndex(MobyStrip* s, int channel, int panelId);                // 9248CD48, -1 if none
int MobyPanelId(MobyStrip* s, int channel, int panel);                     // 9248CD98, -1 if none
HXUIOBJ MobyPanelScene(MobyStrip* s, int channel, int panel);              // 9248CDE8 (the slot's scene)
BOOL MobySetPanelText(MobyStrip* s, int channel, int panel, const wchar_t* init);   // 9248CE38
void MobyGetCurrent(MobyStrip* s, int* channel, int* panel);               // 9248CE90
// 9248F280: a channel (TITLE, STEP, PAGELENTH, PAGELENTHSD, INDEX) at
// position (0xFFFF appends). TRUE if added.
BOOL MobyAddChannel(MobyStrip* s, int channelId, const wchar_t* init, int position);
// 9248E980: a panel in a channel (SCENE, REFLECT, SHADOW, EXTERNAL, TITLE,
// ATEXT / ACOMMAND, XTEXT / XCOMMAND, YTEXT / YCOMMAND). With slotScene NULL
// the strip creates SCENE itself, with the init text as its init data.
// position < 0 appends.
BOOL MobyAddPanel(MobyStrip* s, int channel, int panelId, const wchar_t* init, HXUIOBJ slotScene, int position);
BOOL MobyRemovePanel(MobyStrip* s, int channel, int panel, BOOL settle);    // 9248E9E8
void MobyRemoveAllPanels(MobyStrip* s, int channel);                       // 9248EA38
BOOL MobyReplacePanelScene(MobyStrip* s, int channel, int panel, HXUIOBJ slotScene);   // 9248EA78
BOOL MobyGoTo(MobyStrip* s, int channel, int panel, BOOL now);             // 9248EAD0
BOOL MobyRemoveChannel(MobyStrip* s, int channel, BOOL settle);            // 9248EE90
void MobyRemoveAllChannels(MobyStrip* s);                                  // 9248EED8
void MobySetCommandHandler(MobyStrip* s, MobyCommandFn fn, void* context);  // 9248B380
void MobySetEventHandler(MobyStrip* s, MobyEventFn fn, void* context);      // 9248B3C0

// What 9199 asks its host object for (92489B30; the dashboard's host at
// 9279F63C, vtable 9200251C): two strings from the common string table
// (9280A084, the one %EvComResStr% reads): index 2, the B legend's text when
// there's a scene to go back to (9213F220), and index 27, the panel index
// format, "%d" of "%d" (9213F238). Until the caller sets them they're empty:
// no B text, no index.
void MobySetHostStrings(const wchar_t* backText, const wchar_t* indexFormat);

// Registers MobyRootScene (on XuiPerspectiveScene), MobyChannelScene and
// VariablesScene (on XuiScene), as 9199's 92489730 does. After
// RegisterNxeXuiClasses, before the pack's stand-ins.
void RegisterNxeStripClasses();

// The strip's engineering test, until the home page fills it: SlopDash.ini
// "nxe.test=strip" opens controlp#MobyRootScene.xur on its own instead of
// DashBkgnd, and NxeStripTestFill gives it two channels of the user's slot
// scenes (slots package), named "Test 1" and "Test 2". Test data, not NXE's:
// the real channels and slots come from emb_homepage.xml through the epix area.
bool NxeStripTest();
void NxeStripTestFill(HXUIOBJ scene);

}  // namespace nxe
