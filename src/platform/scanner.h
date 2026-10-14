// The game library: found on the console's drives at startup.
#pragma once

#include <string>
#include <vector>

#include "core/library.h"

// Scans the usual places (HDD and USB content folders, Games folders). Logs a
// line per game. Synchronous for now: it only reads headers.
void ScanLibrary();

// The games the library shows: those of the current scope, by name.
const std::vector<library::Game>& Games();

// Which games the library shows (one scan; the scope picks from it): all of
// them, Xbox LIVE Arcade only (Blades (launch): Xbox Live Arcade > My Arcade
// Games), or everything else (its Game Library).
// Applications and Emulators are what's in the Apps and Emulators folders
// (HDD and USB, where the Marketplace's store installs them), apart from the
// games.
enum LibraryScope { kScopeAll, kScopeArcade, kScopeNoArcade, kScopeApps, kScopeEmulators };
enum Place { kPlaceGames, kPlaceApps, kPlaceEmulators };
void SetLibraryScope(LibraryScope scope);
LibraryScope CurrentLibraryScope();

// Everything the scan found, whatever the scope (the fetcher works on these),
// and where a game of Games() is in it ((size_t)-1 if out of range).
const std::vector<library::Game>& AllGames();
size_t AllIndex(size_t game);

// "slopdash://icon/<n>/<TitleID>": game n's own icon (a PNG), for the texture loader.
std::wstring IconLocator(size_t game);
bool IconPng(const wchar_t* locator, const unsigned char** data, unsigned* size);
