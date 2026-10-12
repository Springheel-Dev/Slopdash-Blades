// Games Library settings (Games Library > Y): where to look for games, and how
// the library shows them. Kept in game:\RetroDash.ini.
#pragma once

#include <string>
#include <vector>

// The folders the scanner searches (each to a depth of 4). Until the user
// changes them: the console's content folders and Games folders, HDD and USB.
std::vector<std::string> ScanPaths();
std::vector<std::string> DefaultScanPaths();
bool SetScanPaths(const std::vector<std::string>& paths);

// Set when the paths change: the library rescans when it next shows.
bool TakeLibraryChanged();

// Library views: ways to show the games. "default" is the list with each
// game's icon and its cover and details beside it. Each view is a plug-in in
// the library code; ones not built yet are listed as "coming soon".
struct LibraryView
{
    const char* id;
    const wchar_t* name;
    const wchar_t* description;
    bool available;
};

const std::vector<LibraryView>& LibraryViews();
std::string CurrentLibraryView();
bool SetLibraryView(const std::string& id);

// A name the user gave a game (Game Settings > Rename), by title ID; "" if none.
std::wstring CustomGameName(unsigned titleId);
bool SetCustomGameName(unsigned titleId, const std::wstring& name);   // "" goes back to its own

// The library rescans when it next shows (after a rename or a delete too).
void MarkLibraryChanged();
