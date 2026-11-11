// XefuSwitch's engine: which version of the console's Original Xbox emulator
// (the xefu*.xex files in the system partition's Compatibility folder) is used.
//
// It works the way Derf's Aurora script "Xefu Spoofer" does, on the same files:
// a one-time copy of the originals in Compatibility\XefuBackup\, the chosen
// version copied over every xefu*.xex (and its xefutitle*.xex), and
// Compatibility\xefu_spoofer.txt naming it. So the two agree on a console that
// has both.
//
// Choices are kept in Hdd:\XefuSwitch\XefuSwitch.ini:
//   console=xefu7b.xex             the console-wide version ("" = default)
//   game.4D530064=xefu5.xex        a game's own version, by title ID
//   pending=1                      a game's version is in place (put back next start)
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace xefu {

// The drives this needs ("xefuhdd:" and "xefusys:"). Call once before the rest.
bool Mount();

enum State
{
    kNoFolder,          // no Compatibility folder (the backward compatibility pack isn't installed)
    kMissingFiles,      // some xefu files aren't there
    kReady,
};
State Check(std::string& why);

// The originals copied to XefuBackup once (kept from then on). False with a
// reason when they can't be (say the files are switched already and there's
// no backup to go back to).
bool EnsureBackup(std::string& why);

// The versions there are to choose from (in XefuBackup), newest first:
// "xefu2021.xex", "xefu2019.xex", "xefu7b.xex" ... "xefu.xex".
std::vector<std::string> Versions();

// The version every xefu file points at now ("" = the console's own, default).
std::string Current();

// Every xefu file pointed at `version` ("" puts the originals back).
bool Apply(const std::string& version, std::string& why);

// The console-wide choice: Apply, and remembered.
std::string ConsoleChoice();
bool SetConsole(const std::string& version, std::string& why);

// A game's own version ("" = the console-wide one).
std::string GameChoice(unsigned titleId);
bool SetGameChoice(unsigned titleId, const std::string& version);
std::vector<std::pair<unsigned, std::string> > GameChoices();

// Around a game's launch (the dashboard calls these): its own version put in
// place (true if the files were switched), and at the dashboard's next start
// the console-wide choice put back.
bool PrepareLaunch(unsigned titleId, std::string& why);
void RestoreAfterLaunch();

}  // namespace xefu
