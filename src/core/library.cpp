#include "core/library.h"

#include <stdio.h>
#include <string.h>

#include "core/xex.h"

namespace library {

namespace {

typedef unsigned char u8;

unsigned Be32(const u8* p) { return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3]; }
unsigned Be16(const u8* p) { return ((unsigned)p[0] << 8) | p[1]; }
unsigned Le32(const u8* p) { return p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }

// A fixed-size UTF-16 field, up to the first NUL, trailing spaces trimmed.
std::wstring Utf16(const u8* p, size_t bytes, bool bigEndian)
{
    std::wstring s;
    for (size_t i = 0; i + 1 < bytes; i += 2)
    {
        wchar_t c = bigEndian ? (wchar_t)((p[i] << 8) | p[i + 1]) : (wchar_t)(p[i] | (p[i + 1] << 8));
        if (!c)
            break;
        s += c;
    }
    while (!s.empty() && (s[s.size() - 1] == L' ' || s[s.size() - 1] == L'\r' || s[s.size() - 1] == L'\n'))
        s.erase(s.size() - 1);
    return s;
}

bool IsPngAt(const u8* p, size_t n)
{
    return n >= 8 && !memcmp(p, "\x89PNG\r\n\x1a\n", 8);
}

}  // namespace

const char* KindName(Kind k)
{
    switch (k)
    {
    case kXbox360: return "Xbox 360";
    case kArcade: return "Xbox LIVE Arcade";
    case kXboxOriginal: return "Xbox";
    default: return "?";
    }
}

bool IsGameContentType(unsigned t)
{
    return t == 0x7000 || t == 0xD0000 || t == 0x5000 || t == 0x80000 /* demo */;
}

// --- STFS ------------------------------------------------------------------------
// Header fields (big endian): content type 0x344, metadata version 0x348,
// title ID 0x360, display names 0x411 (9 locales x 0x80, English first),
// description 0xD11, publisher 0x1611, title name 0x1691, thumbnail size
// 0x1712, title-thumbnail size 0x1716, thumbnail 0x171A, title thumbnail 0x571A
// (each up to 0x4000, or 0x3D00 in metadata version 2).

bool ReadStfs(const u8* data, size_t size, Game& out)
{
    if (size < 0x1000 || (memcmp(data, "CON ", 4) && memcmp(data, "LIVE", 4) && memcmp(data, "PIRS", 4)))
        return false;
    out = Game();
    out.contentType = Be32(data + 0x344);
    if (!IsGameContentType(out.contentType))
        return false;
    out.titleId = Be32(data + 0x360);
    out.kind = out.contentType == 0xD0000 ? kArcade : out.contentType == 0x5000 ? kXboxOriginal : kXbox360;
    if (size >= 0x1711)
    {
        out.name = Utf16(data + 0x411, 0x80, true);
        out.description = Utf16(data + 0xD11, 0x80 * 3, true);
        out.publisher = Utf16(data + 0x1611, 0x80, true);
        if (out.name.empty())
            out.name = Utf16(data + 0x1691, 0x80, true);
    }
    if (size >= 0x171A)
    {
        const unsigned version = Be32(data + 0x348);
        const size_t maxImage = version >= 2 ? 0x3D00 : 0x4000;
        const unsigned thumb = Be32(data + 0x1712), titleThumb = Be32(data + 0x1716);
        // The title's own tile first, then the content's thumbnail.
        if (titleThumb && titleThumb <= maxImage && 0x571A + (size_t)titleThumb <= size &&
            IsPngAt(data + 0x571A, titleThumb))
            out.icon.assign(data + 0x571A, data + 0x571A + titleThumb);
        else if (thumb && thumb <= maxImage && 0x171A + (size_t)thumb <= size && IsPngAt(data + 0x171A, thumb))
            out.icon.assign(data + 0x171A, data + 0x171A + thumb);
    }
    return true;
}

bool ReadProfileHeader(const u8* data, size_t size, std::wstring& gamertag, std::vector<unsigned char>& picture)
{
    if (size < 0x171A || (memcmp(data, "CON ", 4) && memcmp(data, "LIVE", 4) && memcmp(data, "PIRS", 4)) ||
        Be32(data + 0x344) != 0x10000)
        return false;
    gamertag = Utf16(data + 0x411, 0x80, true);
    picture.clear();
    const size_t maxImage = Be32(data + 0x348) >= 2 ? 0x3D00 : 0x4000;
    const unsigned thumb = Be32(data + 0x1712);
    if (thumb && thumb <= maxImage && 0x171A + (size_t)thumb <= size && IsPngAt(data + 0x171A, thumb))
        picture.assign(data + 0x171A, data + 0x171A + thumb);
    return true;
}

// --- XBE ---------------------------------------------------------------------------
// "XBEH"; base address 0x104 and certificate address 0x118 (virtual, little
// endian); certificate: title ID +0x8, title name +0xC (40 UTF-16LE characters).

bool ReadXbe(const u8* data, size_t size, Game& out)
{
    if (size < 0x178 || memcmp(data, "XBEH", 4))
        return false;
    out = Game();
    const unsigned base = Le32(data + 0x104), cert = Le32(data + 0x118);
    if (cert < base || cert - base + 0xC + 80 > size)
        return false;
    const u8* c = data + (cert - base);
    out.kind = kXboxOriginal;
    out.titleId = Le32(c + 0x8);
    out.name = Utf16(c + 0xC, 80, false);
    return true;
}

// --- XDBF (SPA) ----------------------------------------------------------------------
// "XDBF", version, entry-table length, entry count, free-table length, free
// count; entries are {u16 namespace, u64 id, u32 offset, u32 length}, the data
// after both tables. Namespace 3 = string tables by locale (id 1 = English),
// 2 = images (id 0x8000 = the title image); "XSTC" (metadata, namespace 1) names
// the default locale. A string table "XSTR": version, size, u16 count, then
// {u16 id, u16 length, UTF-8} - the title name is string 0x8000.

bool ReadXdbf(const u8* data, size_t size, std::wstring& name, std::vector<u8>& icon)
{
    name.clear();
    icon.clear();
    if (size < 24 || memcmp(data, "XDBF", 4))
        return false;
    const unsigned entryMax = Be32(data + 8), entries = Be32(data + 12), freeMax = Be32(data + 16);
    const size_t base = 24 + (size_t)entryMax * 18 + (size_t)freeMax * 8;
    if (base > size || entries > entryMax)
        return false;
    unsigned locale = 1;
    // first pass: the default locale
    for (unsigned i = 0; i < entries; i++)
    {
        const u8* e = data + 24 + i * 18;
        unsigned ns = Be16(e), off = Be32(e + 10), len = Be32(e + 14);
        if (ns == 1 && base + off + 16 <= size && !memcmp(data + base + off, "XSTC", 4) && len >= 16)
            locale = Be32(data + base + off + 12);
    }
    for (unsigned i = 0; i < entries; i++)
    {
        const u8* e = data + 24 + i * 18;
        unsigned ns = Be16(e);
        unsigned idLow = Be32(e + 6);           // the low 32 bits of the 64-bit id
        unsigned off = Be32(e + 10), len = Be32(e + 14);
        if (base + (size_t)off + len > size)
            continue;
        const u8* d = data + base + off;
        if (ns == 2 && idLow == 0x8000 && IsPngAt(d, len))
            icon.assign(d, d + len);
        else if (ns == 3 && idLow == locale && len >= 14 && !memcmp(d, "XSTR", 4))
        {
            unsigned count = Be16(d + 12);
            size_t p = 14;
            for (unsigned s = 0; s < count && p + 4 <= len; s++)
            {
                unsigned id = Be16(d + p), n = Be16(d + p + 2);
                p += 4;
                if (p + n > len)
                    break;
                if (id == 0x8000)
                {
                    // UTF-8 -> UTF-16 (BMP)
                    std::wstring w;
                    for (size_t k = p; k < p + n;)
                    {
                        unsigned ch = d[k];
                        if (ch < 0x80) { w += (wchar_t)ch; k += 1; }
                        else if ((ch & 0xE0) == 0xC0 && k + 1 < p + n) { w += (wchar_t)(((ch & 0x1F) << 6) | (d[k + 1] & 0x3F)); k += 2; }
                        else if ((ch & 0xF0) == 0xE0 && k + 2 < p + n) { w += (wchar_t)(((ch & 0x0F) << 12) | ((d[k + 1] & 0x3F) << 6) | (d[k + 2] & 0x3F)); k += 3; }
                        else k += 1;
                    }
                    name = w;
                }
                p += n;
            }
        }
    }
    return !name.empty() || !icon.empty();
}

// --- XEX -------------------------------------------------------------------------
// Title ID: execution info (optional header 0x40006, title ID at +0xC). Name
// and icon: the XDBF resource named after the title ID ("4D5307E6").

bool ReadXex(const u8* data, size_t size, Game& out)
{
    if (size < 24 || memcmp(data, "XEX2", 4))
        return false;
    out = Game();
    out.kind = kXbox360;
    const unsigned count = Be32(data + 20);
    for (unsigned i = 0; i < count && 24 + i * 8 + 8 <= size; i++)
    {
        unsigned key = Be32(data + 24 + i * 8), value = Be32(data + 28 + i * 8);
        if (key == 0x40006 && value + 0x10 <= size)
            out.titleId = Be32(data + value + 0xC);
    }
    xex::Image img;
    std::string err;
    if (xex::Load(data, size, img, err))
    {
        char want[9];
        sprintf(want, "%08X", out.titleId);
        const xex::Resource* r = img.Find(want);
        if (r)
            ReadXdbf(&img.data[r->offset], r->size, out.name, out.icon);
    }
    return out.titleId != 0;
}

}  // namespace library
