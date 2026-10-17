#include "platform/music.h"

#include <xtl.h>
#include <xmp.h>
#include <string.h>
#include <vector>

#include "platform/log.h"

namespace music {

namespace {

struct Song
{
    std::string path;
    std::wstring title, artist, album;
    bool mp3;
};
std::vector<Song> g_songs;
const size_t kMost = 2000;
XMP_HANDLE g_playlist = NULL;           // the title playlist playing (replaced by the next Play)

bool IsSong(const char* name, bool& mp3)
{
    const char* dot = strrchr(name, '.');
    if (!dot)
        return false;
    mp3 = !_stricmp(dot, ".mp3");
    return mp3 || !_stricmp(dot, ".wma");
}

// The drives' own folders, where songs aren't kept (as pictures.cpp's).
bool SkipFolder(const char* name)
{
    static const char* const kSkip[] = { "Content", "Apps", "Games", "Emulators", "Cache", "Xbox360",
                                         "$SystemUpdate", "RetroDash", "StoreDownloads", "Compatibility" };
    for (size_t i = 0; i < sizeof(kSkip) / sizeof(kSkip[0]); i++)
        if (!_stricmp(name, kSkip[i]))
            return true;
    return name[0] == '.' || name[0] == '$';
}

std::wstring Widen(const std::string& s)
{
    std::wstring w;
    for (size_t i = 0; i < s.size(); i++)
        w += (wchar_t)(unsigned char)s[i];
    return w;
}

// An ID3v2 text frame's text: its encoding byte, then the text (0 Latin-1,
// 1 UTF-16 with a byte-order mark, 2 UTF-16 big-endian, 3 UTF-8).
std::wstring FrameText(const unsigned char* p, size_t n)
{
    std::wstring out;
    if (n < 1)
        return out;
    unsigned char enc = p[0];
    p++, n--;
    if (enc == 1 || enc == 2)
    {
        bool little = false;
        if (enc == 1 && n >= 2)
        {
            little = p[0] == 0xFF && p[1] == 0xFE;
            p += 2, n -= 2;
        }
        for (size_t i = 0; i + 1 < n; i += 2)
        {
            wchar_t c = little ? (wchar_t)(p[i] | (p[i + 1] << 8)) : (wchar_t)((p[i] << 8) | p[i + 1]);
            if (!c)
                break;
            out += c;
        }
    }
    else
    {
        for (size_t i = 0; i < n && p[i]; i++)
        {
            unsigned c = p[i];
            if (enc == 3 && (c & 0xE0) == 0xC0 && i + 1 < n)
                c = ((c & 0x1F) << 6) | (p[++i] & 0x3F);
            else if (enc == 3 && (c & 0xF0) == 0xE0 && i + 2 < n)
            {
                c = ((c & 0x0F) << 12) | ((p[i + 1] & 0x3F) << 6) | (p[i + 2] & 0x3F);
                i += 2;
            }
            out += (wchar_t)c;
        }
    }
    while (!out.empty() && (out[out.size() - 1] == L' ' || out[out.size() - 1] == 0))
        out.erase(out.size() - 1);
    return out;
}

// Title, artist and album from an MP3's ID3v2 tag (versions 3 and 4).
void ReadId3(const std::string& path, Song& s)
{
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    unsigned char head[10];
    DWORD got = 0;
    std::vector<unsigned char> tag;
    if (ReadFile(h, head, 10, &got, NULL) && got == 10 && !memcmp(head, "ID3", 3) && (head[3] == 3 || head[3] == 4))
    {
        DWORD size = ((head[6] & 0x7F) << 21) | ((head[7] & 0x7F) << 14) | ((head[8] & 0x7F) << 7) | (head[9] & 0x7F);
        if (size > 64 * 1024)
            size = 64 * 1024;           // (the frames we want come before the pictures)
        tag.resize(size);
        if (!size || !ReadFile(h, &tag[0], size, &got, NULL))
            tag.clear();
        else
            tag.resize(got);
    }
    CloseHandle(h);
    for (size_t at = 0; at + 10 <= tag.size();)
    {
        const unsigned char* f = &tag[at];
        if (!f[0])
            break;                      // padding
        size_t n = head[3] == 4 ? ((f[4] & 0x7F) << 21) | ((f[5] & 0x7F) << 14) | ((f[6] & 0x7F) << 7) | (f[7] & 0x7F)
                                : ((size_t)f[4] << 24) | (f[5] << 16) | (f[6] << 8) | f[7];
        if (at + 10 + n > tag.size())
            break;
        if (!memcmp(f, "TIT2", 4))
            s.title = FrameText(f + 10, n);
        else if (!memcmp(f, "TPE1", 4))
            s.artist = FrameText(f + 10, n);
        else if (!memcmp(f, "TALB", 4))
            s.album = FrameText(f + 10, n);
        at += 10 + n;
    }
}

void Walk(const std::string& dir, int depth)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> subdirs;
    do
    {
        bool mp3 = false;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (depth > 0 && !SkipFolder(fd.cFileName))
                subdirs.push_back(fd.cFileName);
        }
        else if (IsSong(fd.cFileName, mp3) && g_songs.size() < kMost)
        {
            Song s;
            s.path = dir + "\\" + fd.cFileName;
            s.mp3 = mp3;
            if (mp3)
                ReadId3(s.path, s);
            if (s.title.empty())
            {
                std::string n = fd.cFileName;
                s.title = Widen(n.substr(0, n.find_last_of('.')));
            }
            g_songs.push_back(s);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (size_t i = 0; i < subdirs.size() && g_songs.size() < kMost; i++)
        Walk(dir + "\\" + subdirs[i], depth - 1);
}

}  // namespace

size_t Find(const std::string& root, int depth)
{
    DWORD t0 = GetTickCount();
    g_songs.clear();
    Walk(root, depth);
    Log("music: %u songs in %s (%u ms)", (unsigned)g_songs.size(), root.c_str(), (unsigned)(GetTickCount() - t0));
    return g_songs.size();
}

size_t Count()
{
    return g_songs.size();
}

std::wstring Title(size_t i)
{
    return i < g_songs.size() ? g_songs[i].title : std::wstring();
}

std::wstring Artist(size_t i)
{
    return i < g_songs.size() ? g_songs[i].artist : std::wstring();
}

bool Play(size_t from)
{
    if (g_songs.empty())
        return false;
    std::vector<std::wstring> paths(g_songs.size());
    std::vector<XMP_SONGDESCRIPTOR> d(g_songs.size());
    for (size_t i = 0; i < g_songs.size(); i++)
    {
        paths[i] = Widen(g_songs[i].path);     // (SlopDash's own drive names: the player takes them)
        ZeroMemory(&d[i], sizeof(d[i]));
        d[i].pwszFilePath = paths[i].c_str();
        d[i].pwszTitle = g_songs[i].title.c_str();
        d[i].pwszArtist = g_songs[i].artist.c_str();
        d[i].pwszAlbum = g_songs[i].album.c_str();
        d[i].pwszAlbumArtist = g_songs[i].artist.c_str();
        d[i].pwszGenre = L"";
        d[i].eSongFormat = g_songs[i].mp3 ? XMP_SONGFORMAT_MP3 : XMP_SONGFORMAT_WMA;
    }
    std::vector<XMP_HANDLE> songs(g_songs.size());
    XMP_HANDLE list = NULL;
    DWORD r = XMPCreateTitlePlaylist(&d[0], (DWORD)d.size(), XMP_CREATETITLEPLAYLISTFLAG_NONE, L"SlopDash", &songs[0],
                                     &list);
    if (r != ERROR_SUCCESS)
    {
        Log("music: playlist of %u: %u", (unsigned)d.size(), (unsigned)r);
        return false;
    }
    r = XMPPlayTitlePlaylist(list, from < songs.size() ? songs[from] : NULL, NULL);
    Log("music: playing %S (%u of %u) from %S: %u", Title(from).c_str(), (unsigned)(from + 1), (unsigned)d.size(),
        from < paths.size() ? paths[from].c_str() : L"", (unsigned)r);
    if (r != ERROR_SUCCESS)
    {
        XMPDeleteTitlePlaylist(list);
        return false;
    }
    if (g_playlist)
        XMPDeleteTitlePlaylist(g_playlist);     // (the one before, no longer playing)
    g_playlist = list;
    return true;
}

bool NowPlaying(std::wstring& title, std::wstring& artist)
{
    XMP_STATE state = XMP_STATE_IDLE;
    // (a song just started reads idle for a moment)
    if (XMPGetStatus(&state) != ERROR_SUCCESS || state == XMP_STATE_IDLE)
        return false;
    XMP_SONGINFO info;
    ZeroMemory(&info, sizeof(info));
    if (XMPGetCurrentSong(&info, NULL) != ERROR_SUCCESS)
        return false;
    title = info.Details.wszTitle;
    artist = info.Details.wszArtist;
    return true;
}

}  // namespace music
