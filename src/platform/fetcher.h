// Online details for the library, fetched once per title and cached.
//
// The cache is game:\cache\<TitleID>\ (next to RetroDash.xex): info.txt (the
// catalog details, or found=0), icon.png (XboxUnity), cover.jpg (the catalog's
// front cover). Titles cached before covers were fetched get topped up once.
// At startup the cache is read for every game; titles without an entry are
// fetched on a background thread, so nothing waits on the network. After that
// RetroDash works offline.
#pragma once

#include <string>
#include <vector>

#include "core/catalog.h"

void StartFetcher();

// Stops the background fetch (before the library is rescanned: its entries
// follow the game list). False if it didn't stop. StartFetcher again afterwards.
bool StopFetcher();

// The cached details for library game n (false if there are none yet).
bool GameDetails(size_t game, catalog::Details& out);

// "file://game:/cache/<TitleID>/cover.jpg" if that game has a cached front cover.
std::wstring CoverLocator(size_t game);

// A fetched icon for game n (when the game's own package has none usable).
bool FetchedIcon(size_t game, std::vector<unsigned char>& png);
