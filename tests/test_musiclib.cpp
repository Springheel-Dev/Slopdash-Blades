// Tests core/musiclib.cpp on the PC: tags from hand-made ID3v2 (2.2, 2.3, 2.4),
// ID3v1 and ASF headers, grouping into albums / artists / genres, and .m3u.
//
//   g++ -O2 -I src -o build/pc/test_musiclib.exe tests/test_musiclib.cpp src/core/musiclib.cpp
//   build/pc/test_musiclib.exe
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "core/musiclib.h"

using namespace musiclib;

static int g_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); g_failed++; } } while (0)

typedef std::vector<unsigned char> Bytes;

static void Put(Bytes& b, const void* p, size_t n) { b.insert(b.end(), (const unsigned char*)p, (const unsigned char*)p + n); }
static void Be32(Bytes& b, unsigned v) { unsigned char x[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v}; Put(b, x, 4); }
static void Safe32(Bytes& b, unsigned v) { unsigned char x[4] = {(unsigned char)((v >> 21) & 0x7F), (unsigned char)((v >> 14) & 0x7F), (unsigned char)((v >> 7) & 0x7F), (unsigned char)(v & 0x7F)}; Put(b, x, 4); }
static void Le16(Bytes& b, unsigned v) { unsigned char x[2] = {(unsigned char)v, (unsigned char)(v >> 8)}; Put(b, x, 2); }
static void Le32(Bytes& b, unsigned v) { Le16(b, v & 0xFFFF); Le16(b, v >> 16); }
static void Le64(Bytes& b, unsigned v) { Le32(b, v); Le32(b, 0); }
static void Utf16(Bytes& b, const char* s) { for (; *s; s++) Le16(b, (unsigned char)*s); Le16(b, 0); }

// An ID3v2 tag of text frames (Latin-1, encoding 0) in the given version.
static Bytes Id3(int version, const std::vector<std::pair<std::string, std::string> >& frames)
{
    Bytes body;
    for (size_t i = 0; i < frames.size(); i++)
    {
        const std::string& id = frames[i].first;
        Bytes text(1, 0);
        Put(text, frames[i].second.data(), frames[i].second.size());
        Put(body, id.data(), id.size());
        if (version == 2)
        {
            unsigned char s[3] = {0, 0, (unsigned char)text.size()};
            Put(body, s, 3);
        }
        else
        {
            if (version == 4)
                Safe32(body, (unsigned)text.size());
            else
                Be32(body, (unsigned)text.size());
            unsigned char flags[2] = {0, 0};
            Put(body, flags, 2);
        }
        Put(body, &text[0], text.size());
    }
    Bytes tag;
    Put(tag, "ID3", 3);
    unsigned char v[3] = {(unsigned char)version, 0, 0};
    Put(tag, v, 3);
    Safe32(tag, (unsigned)body.size() + 16);
    Put(tag, &body[0], body.size());
    tag.resize(tag.size() + 16, 0);            // padding
    return tag;
}

static std::vector<std::pair<std::string, std::string> > Frames(bool v2)
{
    std::vector<std::pair<std::string, std::string> > f;
    f.push_back(std::make_pair(std::string(v2 ? "TT2" : "TIT2"), std::string("Halo Theme")));
    f.push_back(std::make_pair(std::string(v2 ? "TP1" : "TPE1"), std::string("Marty O'Donnell")));
    f.push_back(std::make_pair(std::string(v2 ? "TAL" : "TALB"), std::string("Halo 2")));
    f.push_back(std::make_pair(std::string(v2 ? "TCO" : "TCON"), std::string("(24)")));
    f.push_back(std::make_pair(std::string(v2 ? "TRK" : "TRCK"), std::string("3/12")));
    return f;
}

int main()
{
    for (int version = 2; version <= 4; version++)
    {
        Bytes t = Id3(version, Frames(version == 2));
        Tags tags;
        CHECK(ReadId3v2(&t[0], t.size(), tags));
        CHECK(tags.title == L"Halo Theme");
        CHECK(tags.artist == L"Marty O'Donnell");
        CHECK(tags.album == L"Halo 2");
        CHECK(tags.genre == L"Soundtrack");
        CHECK(tags.track == 3);
    }
    {
        Bytes bad(20, 0);
        Tags tags;
        CHECK(!ReadId3v2(&bad[0], bad.size(), tags));
    }
    {
        unsigned char v1[128];
        memset(v1, 0, sizeof(v1));
        memcpy(v1, "TAG", 3);
        memcpy(v1 + 3, "Old Song", 8);
        memcpy(v1 + 33, "Old Band", 8);
        memcpy(v1 + 63, "Old Album", 9);
        v1[126] = 7;
        v1[127] = 17;
        Tags tags;
        tags.title = L"Kept";
        CHECK(ReadId3v1(v1, tags));
        CHECK(tags.title == L"Kept");           // (only empty fields are filled)
        CHECK(tags.artist == L"Old Band");
        CHECK(tags.album == L"Old Album");
        CHECK(tags.track == 7);
        CHECK(tags.genre == L"Rock");
    }
    CHECK(GenreName(L"(17)Indie") == L"Indie");
    CHECK(GenreName(L"13") == L"Pop");
    CHECK(GenreName(L"Chiptune") == L"Chiptune");
    {
        // ASF: Header Object holding Content Description and Extended Content Description.
        Bytes cd, ecd, head;
        Bytes title, author, copyright, desc;
        Utf16(title, "Mind Heist");
        Utf16(author, "Zack Hemsey");
        Utf16(copyright, "(c)");
        Utf16(desc, "A trailer.");
        Le16(cd, (unsigned)title.size());
        Le16(cd, (unsigned)author.size());
        Le16(cd, (unsigned)copyright.size()); Le16(cd, (unsigned)desc.size()); Le16(cd, 0);
        Put(cd, &title[0], title.size());
        Put(cd, &author[0], author.size());
        Put(cd, &copyright[0], copyright.size());
        Put(cd, &desc[0], desc.size());
        const unsigned char cdGuid[16] = {0x33, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11, 0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C};
        const unsigned char ecdGuid[16] = {0x40, 0xA4, 0xD0, 0xD2, 0x07, 0xE3, 0xD2, 0x11, 0x97, 0xF0, 0x00, 0xA0, 0xC9, 0x5E, 0xA8, 0x50};
        const unsigned char hGuid[16] = {0x30, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11, 0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C};
        Bytes items;
        Le16(items, 3);
        const char* names[] = {"WM/AlbumTitle", "WM/Genre", "WM/TrackNumber"};
        for (int i = 0; i < 3; i++)
        {
            Bytes name;
            Utf16(name, names[i]);
            Le16(items, (unsigned)name.size());
            Put(items, &name[0], name.size());
            if (i < 2)
            {
                Bytes v;
                Utf16(v, i == 0 ? "Inception" : "Soundtrack");
                Le16(items, 0);
                Le16(items, (unsigned)v.size());
                Put(items, &v[0], v.size());
            }
            else
            {
                Le16(items, 3);
                Le16(items, 4);
                Le32(items, 5);
            }
        }
        Put(ecd, ecdGuid, 16); Le64(ecd, (unsigned)items.size() + 24); Put(ecd, &items[0], items.size());
        Bytes cdObj;
        Put(cdObj, cdGuid, 16); Le64(cdObj, (unsigned)cd.size() + 24); Put(cdObj, &cd[0], cd.size());
        Put(head, hGuid, 16); Le64(head, (unsigned)(30 + cdObj.size() + ecd.size())); Le32(head, 2);
        head.push_back(1); head.push_back(2);
        Put(head, &cdObj[0], cdObj.size());
        Put(head, &ecd[0], ecd.size());
        Tags tags;
        CHECK(ReadAsf(&head[0], head.size(), tags));
        CHECK(tags.title == L"Mind Heist");
        CHECK(tags.artist == L"Zack Hemsey");
        CHECK(tags.album == L"Inception");
        CHECK(tags.genre == L"Soundtrack");
        CHECK(tags.track == 5);
        CHECK(tags.description == L"A trailer.");
    }
    {
        std::vector<Song> songs(5);
        const wchar_t* t[] = {L"Beta", L"alpha", L"Gamma", L"Delta", L"Epsilon"};
        const wchar_t* a[] = {L"Band A", L"band a", L"Band B", L"", L"Band B"};
        const wchar_t* al[] = {L"First", L"First", L"First", L"", L"Second"};
        int tr[] = {2, 1, 3, 0, 1};
        for (int i = 0; i < 5; i++)
        {
            songs[i].title = t[i];
            songs[i].artist = a[i];
            songs[i].album = al[i];
            songs[i].track = tr[i];
            songs[i].genre = i < 2 ? L"Rock" : L"";
        }
        std::vector<Group> albums = GroupBy(songs, kAlbums);
        CHECK(albums.size() == 3);
        CHECK(albums[0].name == L"First");
        CHECK(albums[0].detail == L"Various Artists");
        CHECK(albums[0].songs.size() == 3 && albums[0].songs[0] == 1 && albums[0].songs[1] == 0 && albums[0].songs[2] == 2);
        CHECK(albums[2].name == L"Unknown Album");
        std::vector<Group> artists = GroupBy(songs, kArtists);
        CHECK(artists.size() == 3);                             // Band A (both cases), Band B, Unknown
        CHECK(artists[0].songs.size() == 2);
        CHECK(artists[1].songs.size() == 2 && artists[1].songs[0] == 2);    // First before Second
        std::vector<Group> genres = GroupBy(songs, kGenres);
        CHECK(genres.size() == 2 && genres[0].name == L"Rock");
        std::vector<size_t> titles = ByTitle(songs);
        CHECK(titles[0] == 1 && titles[1] == 0 && titles[2] == 3);
    }
    {
        std::vector<std::string> p = ParseM3u("\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:1,x\r\nMusic/a.mp3\r\n\r\n  hdd:\\b.wma \n", "hdd:\\Playlists");
        CHECK(p.size() == 2);
        CHECK(p.size() == 2 && p[0] == "hdd:\\Playlists\\Music\\a.mp3");
        CHECK(p.size() == 2 && p[1] == "hdd:\\b.wma");
        std::vector<std::string> back = ParseM3u(WriteM3u(p), "");
        CHECK(back == p);
    }
    printf(g_failed ? "%d FAILED\n" : "all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
