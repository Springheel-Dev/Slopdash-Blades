// Trainers in the form Aurora's are made (the trainer packs people share):
// an .xex that is a system DLL (module flags DLL | exports to title) with an
// XEX resource "aurora" holding JSON about it, found by game in
// Trainers\<TitleID>\. As Aurora 0.7b reads them (its 824641F8):
//
//   { "header":   { "framework", "engine", "icon" },
//     "execinfo": { "titleid", "mediaid", "basever", "discnum", "tuver" },
//     "metadata": { "displayname", "description", "author", "version" },
//     "cheats":   [ { "text", "type": "toggle" | "button", "default" }, ... ] }
//
// The cheats switched on are a 32-bit mask, bit n for cheat n.
//
// Portable C++: builds with the XDK compiler (VS2010) and with g++ for tests.
#pragma once

#include <string>
#include <vector>

namespace trainer {

struct Cheat
{
    std::wstring text;
    bool button;                // pressed in the game (else switched on or off before it)
    bool on;                    // on unless switched off ("default")
};

struct Info
{
    std::wstring name, author, version, description, framework, engine;
    unsigned titleId, mediaId, baseVersion, discNum, tuVersion;     // the game it's for
    std::vector<Cheat> cheats;
    std::vector<unsigned char> icon;    // its "icon" resource, if it has one

    Info() : titleId(0), mediaId(0), baseVersion(0), discNum(0), tuVersion(0) {}
    unsigned DefaultMask() const;
    int Toggles() const;                // cheats switched before the game (the rest are buttons)
};

// Reads a trainer .xex (the whole file). False, with the reason, if it isn't
// one (not a system DLL, no "aurora" resource, its JSON not as above).
bool Read(const unsigned char* file, size_t size, Info& out, std::string& error);

}  // namespace trainer
