// Library categories: ways to narrow a library to some of its titles, cycled
// with LB/RB inside it. Favourites (first) holds the titles marked in a
// game's menu; they also come first in every library. Presets fill themselves from what the scan knows
// (Xbox Live Arcade, Original Xbox, Emulators); Kinect and the user's own are
// the titles ticked for them. Kept in game:\SlopDash.ini:
//   library.category.<id>.hidden = 1      (left out of the LB/RB cycle)
//   library.category.<id>.count / .N      (a ticked category's titles: GameKey)
//   library.categories.count / .N         (the user's categories' ids, c1 c2...)
//   library.category.<id>.name            (a user category's name, UTF-8)
#pragma once

#include <string>
#include <vector>

#include "core/library.h"

namespace categories {

struct Category
{
    std::string id;         // "favourites", "x360", "xbla", "original", "kinect", "emulators", or "c<n>"
    std::wstring name;
    bool automatic;         // filled from the scan; its titles can't be ticked
    bool custom;            // the user's own: renamed and deleted
    bool shown;             // in the LB/RB cycle
};

// Presets first, then the user's in the order made.
std::vector<Category> All();
bool Find(const std::string& id, Category& out);

// A title's key in the lists: its title ID ("%08X"), or "path:<path>" without one.
// Ticks are kept by location ("path:<path>": each copy of a game on its own);
// title ID keys (older ticks) still match every copy.
std::string GameKey(const library::Game& g);

bool Has(const std::string& id, const library::Game& g);
// For many titles at once: a ticked category's keys read once, then each title matched.
std::vector<std::string> Members(const std::string& id);
bool Matches(const std::string& id, const library::Game& g, const std::vector<std::string>& members);
bool SetMember(const std::string& id, const library::Game& g, bool in);
bool SetShown(const std::string& id, bool shown);

// Hidden titles: left out of every library (their own list, id "hidden",
// edited like a ticked category: Library Settings > Hidden Titles).
extern const char* const kHidden;
bool IsHidden(const library::Game& g);
bool SetHidden(const library::Game& g, bool hidden);

// Favourites: a ticked category of their own (id "favourites"), marked from
// a game's menu, listed first in every library.
extern const char* const kFavourites;
bool IsFavourite(const library::Game& g);
bool SetFavourite(const library::Game& g, bool favourite);

// Bumped by every change above and below: an open library shows it.
unsigned Generation();
// Bumped by hand: the open library made again (its order changed, Sort By).
void Touch();

// A new category of the user's: its id ("" if the name is empty).
std::string Create(const std::wstring& name);
bool Rename(const std::string& id, const std::wstring& name);
bool Delete(const std::string& id);

}  // namespace categories
