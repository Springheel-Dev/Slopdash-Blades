// Game details from online sources, and the cache they're kept in.
// Portable: URLs, response parsing and the cache file format.
//
//   Microsoft's Xbox catalog (catalog.xboxlive.com, plain http): description,
//     developer, publisher, genre, release date, screenshot / box-art URLs.
//   XboxUnity (xboxunity.net, plain http): the title's 64x64 icon.
#pragma once

#include <string>
#include <vector>

namespace catalog {

struct Details
{
    bool found;
    std::wstring description, developer, publisher, genre, released;   // released: "2007"
    std::string screenshotUrl;      // first screenshot, else the large box art
    std::string coverUrl;           // the front cover (large box art, 219 x 300), if any

    Details() : found(false) {}
};

std::string CatalogUrl(unsigned titleId);
std::string IconUrl(unsigned titleId);

// The catalog's FindGames XML for one title.
bool ParseCatalog(const std::string& xml, Details& out);

// The cache's info.txt: UTF-8 "key=value" lines (description with \n escaped).
std::string Serialize(const Details& d);
bool Deserialize(const std::string& text, Details& out);

}  // namespace catalog
