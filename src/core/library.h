// Reading game metadata from the files games are installed as. Portable C++
// (XDK compiler and g++): the console scanner and the PC tests share it.
//
//   STFS packages ("CON " / "LIVE" / "PIRS"): GOD installs (content type
//     0x7000), Xbox LIVE Arcade (0xD0000), original Xbox as GOD (0x5000).
//     The header holds the names, publisher, description and two PNGs.
//   default.xex (an extracted Xbox 360 game): title ID from the execution
//     info; name and icon from the title's XDBF resource.
//   default.xbe (an extracted original Xbox game): title ID and name from the
//     certificate.
#pragma once

#include <stddef.h>
#include <string>
#include <vector>

namespace library {

enum Kind
{
    kUnknown,
    kXbox360,           // GOD install or extracted default.xex
    kArcade,            // Xbox LIVE Arcade package
    kXboxOriginal,      // original Xbox: GOD install or extracted default.xbe
};

const char* KindName(Kind k);

struct Game
{
    Kind kind;
    unsigned titleId;
    unsigned contentType;           // STFS only
    std::wstring name;              // display name (title name if there's none)
    std::wstring publisher;
    std::wstring description;
    std::vector<unsigned char> icon;    // PNG, or empty
    std::string path;               // what launches it (package / default.xex / default.xbe)
    int place;                      // where it was found (the scanner's Place: games, apps, emulators)

    Game() : kind(kUnknown), titleId(0), contentType(0), place(0) {}
};

// Any STFS package's header (a saved game's, content type 1): its type, title
// ID, display name, title name, and its two images (the content's thumbnail
// and the title's), mended as ReadStfs's are.
struct ContentHeader
{
    unsigned contentType, titleId;
    std::wstring name, titleName;
    std::vector<unsigned char> icon, titleIcon;
    ContentHeader() : contentType(0), titleId(0) {}
};
bool ReadContentHeader(const unsigned char* data, size_t size, ContentHeader& out);

// STFS content types that are games (others are saves, profiles, caches...).
bool IsGameContentType(unsigned contentType);

// How many bytes of a file each reader needs (the scanner reads only these).
const size_t kStfsHeaderBytes = 0x971A;
const size_t kXbeHeaderBytes = 0x2000;

// Each returns false if the data isn't that kind of file (or not a game).
bool ReadStfs(const unsigned char* data, size_t size, Game& out);
bool ReadXbe(const unsigned char* data, size_t size, Game& out);
bool ReadXex(const unsigned char* data, size_t size, Game& out);   // needs the whole file

// An original Xbox game's title image: where its XBE keeps it (the
// $$XTIMAGE section, an XPR0 texture; the header, data, enough), and that
// texture as a PNG icon.
bool XbeTitleImage(const unsigned char* data, size_t size, size_t& offset, size_t& length);
bool IconFromXpr(const unsigned char* data, size_t size, std::vector<unsigned char>& icon);

// A gamer profile package (STFS content type 0x10000, in
// Content\<XUID>\FFFE07D1\00010000\<XUID>): its display name is the
// gamertag and its thumbnail the gamer picture (PNG, may be empty).
bool ReadProfileHeader(const unsigned char* data, size_t size, std::wstring& gamertag,
                       std::vector<unsigned char>& picture);

// Title name and icon from an XDBF (SPA) block, e.g. a title's resource.
bool ReadXdbf(const unsigned char* data, size_t size, std::wstring& name, std::vector<unsigned char>& icon);

}  // namespace library
