// 9199's slot scenes: the tiles the channel strip holds (slots#*SlotScene.xur),
// each a class of its own in dash.xex, rebuilt from that code
// (docs/nxe/slots_notes.md). The strip creates them and tells them when they
// gain and lose focus; what they show, and what A does, is here.
#pragma once

#include <xtl.h>
#include <xui.h>

// A slot scene's init data (XUIMessageInit's pvInitData). 922D2EC8 fills it
// before it creates the scene: when the scene file's flags have 20h set
// (kEpixSceneFiles' flags), +4 and +8 are the epix slot's description and
// description2 (nxe::EpixSlot, +14 and +18 of 9199's slot record). What +0
// points at is open; TraySlotScene reads the word there, keeps it and plays
// its Focus timeline when it isn't 0 (922E1CF8), GamesSlotScene keeps the
// pointer itself (922E0C90).
struct NxeSlotInit
{
    const DWORD* owner;
    const wchar_t* description;
    const wchar_t* description2;
};

// 9199's own messages to a slot scene: the epix slot (922D24A0) sends Focus
// when the strip's focus comes to it (its event 8 in state 0, 922D2558) and
// KillFocus when it leaves (event 7, 922D24DC), through 922D4350 (a plain
// XUIMessage, no data). Each slot plays "Focus".."EndFocus" or
// "KillFocus".."EndKillFocus" on its scene (92487DA8, not recursive).
enum
{
    kNxeSlotFocus = 0x08000100,
    kNxeSlotKillFocus = 0x08000101,
};

// Registers the slot classes rebuilt so far (before the pack's stand-ins,
// which then skip them): GamesSlotScene, TraySlotScene, MusicSlotScene,
// PhotosSlotScene, VideoSlotScene, SettingsSlotScene, MediaCenterSlotScene.
void RegisterNxeSlotClasses();
void UnregisterNxeSlotClasses();
