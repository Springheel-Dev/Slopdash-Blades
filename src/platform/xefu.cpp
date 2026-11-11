#include "platform/xefu.h"

#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
    USHORT Length, MaximumLength;
    PCHAR Buffer;
} XEFU_STRING;
extern "C" LONG ObCreateSymbolicLink(XEFU_STRING* link, XEFU_STRING* device);
extern "C" LONG ObDeleteSymbolicLink(XEFU_STRING* link);
extern "C" VOID RtlInitAnsiString(XEFU_STRING* dest, const char* src);

namespace xefu {

namespace {

const char kCompat[] = "xefusys:\\Compatibility\\";
const char kBackup[] = "xefusys:\\Compatibility\\XefuBackup\\";
const char kMarker[] = "xefusys:\\Compatibility\\xefu_spoofer.txt";
const char kDir[] = "xefuhdd:\\XefuSwitch";
const char kIni[] = "xefuhdd:\\XefuSwitch\\XefuSwitch.ini";

// The emulator files, as the console has them (Derf's script's lists).
const char* const kXefu[] = { "xefu.xex", "xefu2.xex", "xefu3.xex", "xefu5.xex", "xefu1_1.xex",
                              "xefu6.xex", "xefu7.xex", "xefu7b.xex" };
const char* const kTitle[] = { "xefutitle5.xex", "xefutitle6.xex", "xefutitle7.xex", "xefutitle7b.xex" };
// Newer ones some consoles have (copied into the backup when they're there).
const char* const kExtra[] = { "xefu2019.xex", "xefu2021.xex", "xefutitle2019.xex", "xefutitle2021.xex" };
const int kXefuCount = sizeof(kXefu) / sizeof(kXefu[0]);
const int kTitleCount = sizeof(kTitle) / sizeof(kTitle[0]);
const int kExtraCount = sizeof(kExtra) / sizeof(kExtra[0]);

bool Exists(const std::string& path)
{
    return GetFileAttributesA(path.c_str()) != (DWORD)-1;
}

bool Link(const char* drive, const char* device)
{
    char name[32];
    _snprintf_s(name, sizeof(name), _TRUNCATE, "\\??\\%s", drive);
    XEFU_STRING l, d;
    RtlInitAnsiString(&l, name);
    RtlInitAnsiString(&d, device);
    ObDeleteSymbolicLink(&l);
    return ObCreateSymbolicLink(&l, &d) >= 0;
}

bool AllIn(const std::string& folder, const char* const* names, int count)
{
    for (int i = 0; i < count; i++)
        if (!Exists(folder + names[i]))
            return false;
    return true;
}

// The version's own title file ("xefu7b.xex" -> "xefutitle7b.xex"; the early
// ones have none: "").
std::string TitleFor(const std::string& version)
{
    if (version == "xefu5.xex" || version == "xefu6.xex" || version == "xefu7.xex" || version == "xefu7b.xex" ||
        version == "xefu2019.xex" || version == "xefu2021.xex")
        return "xefutitle" + version.substr(4);
    return "";
}

bool Copy(const std::string& from, const std::string& to, std::string& why)
{
    if (CopyFileA(from.c_str(), to.c_str(), FALSE))
        return true;
    char b[96];
    _snprintf_s(b, sizeof(b), _TRUNCATE, " (error %u)", (unsigned)GetLastError());
    why = "Couldn't copy " + from.substr(from.find_last_of('\\') + 1) + b;
    return false;
}

// --- the settings file (key=value lines) ---------------------------------------
typedef std::vector<std::pair<std::string, std::string> > Lines;

Lines Load()
{
    Lines out;
    HANDLE f = CreateFileA(kIni, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return out;
    DWORD size = GetFileSize(f, NULL), got = 0;
    std::string text;
    if (size && size < 64 * 1024)
    {
        text.resize(size);
        if (!ReadFile(f, &text[0], size, &got, NULL))
            got = 0;
        text.resize(got);
    }
    CloseHandle(f);
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        while (!line.empty() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == ' '))
            line.erase(line.size() - 1);
        size_t eq = line.find('=');
        if (eq != std::string::npos && eq > 0)
            out.push_back(std::make_pair(line.substr(0, eq), line.substr(eq + 1)));
    }
    return out;
}

bool Save(const Lines& lines)
{
    CreateDirectoryA(kDir, NULL);
    std::string text;
    for (size_t i = 0; i < lines.size(); i++)
        text += lines[i].first + "=" + lines[i].second + "\r\n";
    HANDLE f = CreateFileA(kIni, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD done = 0;
    BOOL ok = text.empty() || WriteFile(f, text.data(), (DWORD)text.size(), &done, NULL);
    CloseHandle(f);
    return ok && done == text.size();
}

std::string GetKey(const std::string& key)
{
    Lines l = Load();
    for (size_t i = 0; i < l.size(); i++)
        if (l[i].first == key)
            return l[i].second;
    return "";
}

bool SetKey(const std::string& key, const std::string& value)
{
    Lines l = Load(), out;
    for (size_t i = 0; i < l.size(); i++)
        if (l[i].first != key)
            out.push_back(l[i]);
    if (!value.empty())
        out.push_back(std::make_pair(key, value));
    return Save(out);
}

std::string GameKey(unsigned titleId)
{
    char b[24];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "game.%08X", titleId);
    return b;
}

bool IsVersion(const std::string& v)
{
    std::vector<std::string> all = Versions();
    for (size_t i = 0; i < all.size(); i++)
        if (all[i] == v)
            return true;
    return false;
}

}  // namespace

bool Mount()
{
    Link("xefuhdd:", "\\Device\\Harddisk0\\Partition1");
    // (Aurora's "Hddx:": the system partition, where the backward
    // compatibility pack lives)
    return Link("xefusys:", "\\Device\\Harddisk0\\SystemPartition") && Exists(kCompat);
}

State Check(std::string& why)
{
    if (!Exists(kCompat))
    {
        why = "No Compatibility folder: the backward compatibility pack isn't installed.";
        return kNoFolder;
    }
    if (!AllIn(kCompat, kXefu, kXefuCount))
    {
        why = "Some xefu files are missing from the Compatibility folder.";
        return kMissingFiles;
    }
    // (switched, an early version's files have no xefutitle files)
    if (!AllIn(kCompat, kTitle, kTitleCount) && !Exists(kMarker))
    {
        why = "Some xefutitle files are missing from the Compatibility folder.";
        return kMissingFiles;
    }
    return kReady;
}

bool EnsureBackup(std::string& why)
{
    std::string backup = kBackup;
    bool complete = AllIn(backup, kXefu, kXefuCount) && AllIn(backup, kTitle, kTitleCount);
    if (!complete)
    {
        // Only the console's own files are backed up: switched, they'd all be one version.
        if (Exists(kMarker))
        {
            why = "The xefu files are switched and there's no complete backup to go back to.";
            return false;
        }
        CreateDirectoryA(backup.substr(0, backup.size() - 1).c_str(), NULL);
        for (int i = 0; i < kXefuCount; i++)
            if (!Copy(kCompat + std::string(kXefu[i]), backup + kXefu[i], why))
                return false;
        for (int i = 0; i < kTitleCount; i++)
            if (!Copy(kCompat + std::string(kTitle[i]), backup + kTitle[i], why))
                return false;
    }
    // The newer ones, whenever the console has them and the backup doesn't (as the script).
    if (!Exists(kMarker))
        for (int i = 0; i < kExtraCount; i++)
            if (Exists(kCompat + std::string(kExtra[i])) && !Exists(backup + kExtra[i]))
                Copy(kCompat + std::string(kExtra[i]), backup + kExtra[i], why);
    return true;
}

std::vector<std::string> Versions()
{
    static const char* const kOrder[] = { "xefu2021.xex", "xefu2019.xex", "xefu7b.xex", "xefu7.xex", "xefu6.xex",
                                          "xefu1_1.xex", "xefu5.xex", "xefu3.xex", "xefu2.xex", "xefu.xex" };
    std::vector<std::string> out;
    for (size_t i = 0; i < sizeof(kOrder) / sizeof(kOrder[0]); i++)
    {
        std::string v = kOrder[i], t = TitleFor(v);
        if (Exists(kBackup + v) && (t.empty() || Exists(kBackup + t)))
            out.push_back(v);
    }
    return out;
}

std::string Current()
{
    HANDLE f = CreateFileA(kMarker, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return "";
    char buf[64] = { 0 };
    DWORD got = 0;
    ReadFile(f, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(f);
    std::string first(buf, got);
    size_t end = first.find_first_of("\r\n");
    return end == std::string::npos ? first : first.substr(0, end);
}

bool Apply(const std::string& version, std::string& why)
{
    if (!EnsureBackup(why))
        return false;
    std::string backup = kBackup, compat = kCompat;
    if (version.empty())
    {
        // The originals back over every file (copied over, not deleted first:
        // a failure part way leaves every file in place).
        for (int i = 0; i < kXefuCount; i++)
            if (!Copy(backup + kXefu[i], compat + kXefu[i], why))
                return false;
        for (int i = 0; i < kTitleCount; i++)
            if (!Copy(backup + kTitle[i], compat + kTitle[i], why))
                return false;
        for (int i = 0; i < kExtraCount; i++)
            if (Exists(backup + kExtra[i]) && !Copy(backup + kExtra[i], compat + kExtra[i], why))
                return false;
        DeleteFileA((compat + "xefutitle.xex").c_str());   // (the script's own; the console has none)
        DeleteFileA(kMarker);
        return true;
    }
    if (!IsVersion(version))
    {
        why = version + " isn't one of the versions in XefuBackup.";
        return false;
    }
    for (int i = 0; i < kXefuCount; i++)
        if (!Copy(backup + version, compat + kXefu[i], why))
            return false;
    std::string title = TitleFor(version);
    if (!title.empty())
    {
        if (!Copy(backup + title, compat + "xefutitle.xex", why))
            return false;
        for (int i = 0; i < kTitleCount; i++)
            if (!Copy(backup + title, compat + kTitle[i], why))
                return false;
    }
    // The note Derf's script writes (its first line is the version), so it sees ours.
    std::string text = version +
                       "\n\nThe Xefu Spoofer script has currently set all xefu files to point to " + version +
                       " instead of their original file. If you wish to change this, run the Xefu Spoofer script "
                       "again and reset it to default OR delete the xefu files in this directory and move the ones "
                       "from XefuBackup to this directory or source a fresh copy of the xefu files.";
    HANDLE f = CreateFileA(kMarker, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE)
    {
        DWORD done = 0;
        WriteFile(f, text.data(), (DWORD)text.size(), &done, NULL);
        CloseHandle(f);
    }
    return true;
}

std::string ConsoleChoice()
{
    return GetKey("console");
}

bool SetConsole(const std::string& version, std::string& why)
{
    if (!Apply(version, why))
        return false;
    SetKey("console", version);
    SetKey("pending", "");
    return true;
}

std::string GameChoice(unsigned titleId)
{
    return GetKey(GameKey(titleId));
}

bool SetGameChoice(unsigned titleId, const std::string& version)
{
    return SetKey(GameKey(titleId), version);
}

std::vector<std::pair<unsigned, std::string> > GameChoices()
{
    std::vector<std::pair<unsigned, std::string> > out;
    Lines l = Load();
    for (size_t i = 0; i < l.size(); i++)
        if (l[i].first.compare(0, 5, "game.") == 0 && !l[i].second.empty())
            out.push_back(std::make_pair((unsigned)strtoul(l[i].first.c_str() + 5, NULL, 16), l[i].second));
    return out;
}

bool PrepareLaunch(unsigned titleId, std::string& why)
{
    std::string want = GameChoice(titleId);
    if (want.empty())
        want = ConsoleChoice();
    if (want == Current())
        return false;
    SetKey("pending", "1");                 // (before: a failure part way is put right too)
    return Apply(want, why);
}

void RestoreAfterLaunch()
{
    if (GetKey("pending").empty())
        return;
    std::string why;
    if (ConsoleChoice() == Current() || Apply(ConsoleChoice(), why))
        SetKey("pending", "");
}

}  // namespace xefu
