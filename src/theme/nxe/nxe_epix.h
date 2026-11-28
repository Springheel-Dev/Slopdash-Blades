// The NXE home page: 9199's epix manager (the singleton at 92828B10), its
// home page parser, DashBkgnd's start-up and CEpixHomePageScene, rebuilt
// from the user's 2.0.9199 dash.xex (load address 92000000). The data it
// reads is nxe_model.h; how it was read is docs/nxe/epix_notes.md.
//
// Start-up, as 9199 runs it:
//   - dashmain#DashBkgnd.xur is created; its class, DashBkgnd (9213F0E8, on
//     XuiPerspectiveScene), on XM_INIT (921433E8) creates the home page
//     scene, homepage#homepage.xur (922CD088), and navigates to it inside
//     itself (922CD960), then adds controlpack://LegendScene.xur and
//     dashmain#DashWaiting.xur;
//   - homepage.xur's scene is CEpixHomePageScene (922C4D80, on
//     MobyRootScene: the channel strip). On XM_INIT (922D85F8) it lets
//     MobyRootScene start, hooks the strip's A / X / Y and event handlers
//     (922D9690), and puts common://MiniGamercard.xur in
//     AnchorLayer/GamercardContainer;
//   - the manager's parsed home page (emb_homepage.xml and its channel
//     files) then fills the strip (922D21F8): the channels, each with its
//     slots and their scenes (nxe_model.h, "How the strip is filled").
#pragma once

#include <xtl.h>
#include <xui.h>

#include <string>

#include "theme/nxe/nxe_model.h"

namespace nxe {

// The parsed home page: emb_homepage.xml from nxe.pak's homepage package,
// with its channel files (epix://<file>, the same package). Parsed the first
// time it's asked for; NULL (logged) if the package or file isn't there.
const EpixHomePage* EpixCurrentHomePage();

// Parses one home page file from the homepage package into out, as 922DBB88
// and 922DAEF0 do (nxe_model.h). False if the file isn't there or isn't a
// home page.
bool EpixLoadHomePage(const wchar_t* file, EpixHomePage& out);

// The strip's methods the home page calls (MobyRootScene, 9199's 9248xxxx:
// the strip area's nxe_strip.h). The strip area's functions are set here
// by whoever links both (nxe_dash.cpp); until then the home page loads and
// logs what it would add.
class MobyStrip;
struct EpixStripApi {
    MobyStrip* (*fromHandle)(HXUIOBJ scene);
    int (*channelIndex)(MobyStrip* s, int channelId);                                      // 9248CC18
    int (*channelId)(MobyStrip* s, int channel);                                           // 9248CC88
    int (*panelIndex)(MobyStrip* s, int channel, int panelId);                             // 9248CD48
    BOOL (*addChannel)(MobyStrip* s, int channelId, const wchar_t* init, int position);    // 9248F280
    BOOL (*addPanel)(MobyStrip* s, int channel, int panelId, const wchar_t* init,
                     HXUIOBJ slotScene, int position);                                     // 9248E980
    void (*removeAllChannels)(MobyStrip* s);                                               // 9248EED8
    void (*setCommandHandler)(MobyStrip* s,
                              BOOL (*fn)(MobyStrip*, DWORD key, const wchar_t* command,
                                         int channelId, int panelId, void* context),
                              void* context);                                              // 9248B380
    void (*setEventHandler)(MobyStrip* s, void (*fn)(MobyStrip*, int a, int b, void* context),
                            void* context);                                                // 9248B3C0
};
void SetEpixStripApi(const EpixStripApi& api);

// A command an EpixCmd runs (nxe_model.h, EpixCommand). Handlers are set by
// the areas that rebuild them (the game library, settings...); a command
// with none is logged and does nothing. Return TRUE if it ran.
typedef BOOL (*EpixCommandFn)(EpixCommand command, const EpixOnClick& click, const EpixSlot& slot,
                              HXUIOBJ homePageScene);
void SetEpixCommandHandler(EpixCommand command, EpixCommandFn fn);

// Runs a slot's onclick for a key, as 922D3738 does for an EpixCmd. FALSE if
// the slot has no onclick for the key or it isn't an EpixCmd (a KeyDown is
// left to the slot's own scene).
BOOL EpixRunOnClick(const EpixSlot& slot, unsigned vk, HXUIOBJ homePageScene);

// Registers DashBkgnd (on XuiPerspectiveScene) and CEpixHomePageScene (on
// MobyRootScene; a plain stand-in for MobyRootScene first if nothing has
// registered it). After RegisterNxeXuiClasses and the strip's classes,
// before the pack's stand-ins.
void RegisterNxeEpixClasses();

} // namespace nxe
