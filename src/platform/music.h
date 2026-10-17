// Music for Media > Music (the user's request, 2026-10-15: its sources did
// nothing): songs found on a drive (.mp3, .wma), their titles and artists
// from their tags (ID3, else the file's name), played by the console's own
// music player (XMP: the Guide's player shows them, and they play on in
// games).
#pragma once

#include <string>

namespace music {

// Looks for songs in root and up to `depth` folders below it (the drives' own
// folders - Content, Apps, Games... - left out). How many.
size_t Find(const std::string& root, int depth);
size_t Count();
std::wstring Title(size_t i);
std::wstring Artist(size_t i);

// Plays every song found, from song `from` on (the console's player).
bool Play(size_t from);

// The song playing now (the console's player), if any.
bool NowPlaying(std::wstring& title, std::wstring& artist);

}  // namespace music
