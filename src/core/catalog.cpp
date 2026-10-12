#include "core/catalog.h"

#include <stdio.h>
#include <string.h>

namespace catalog {

namespace {

std::wstring FromUtf8(const std::string& s)
{
    std::wstring w;
    for (size_t k = 0; k < s.size();)
    {
        unsigned char c = (unsigned char)s[k];
        if (c < 0x80) { w += (wchar_t)c; k += 1; }
        else if ((c & 0xE0) == 0xC0 && k + 1 < s.size()) { w += (wchar_t)(((c & 0x1F) << 6) | (s[k + 1] & 0x3F)); k += 2; }
        else if ((c & 0xF0) == 0xE0 && k + 2 < s.size()) { w += (wchar_t)(((c & 0x0F) << 12) | ((s[k + 1] & 0x3F) << 6) | (s[k + 2] & 0x3F)); k += 3; }
        else k += 1;
    }
    return w;
}

std::string ToUtf8(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++)
    {
        unsigned c = (unsigned)w[i];
        if (c < 0x80) s += (char)c;
        else if (c < 0x800) { s += (char)(0xC0 | (c >> 6)); s += (char)(0x80 | (c & 0x3F)); }
        else { s += (char)(0xE0 | (c >> 12)); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
    }
    return s;
}

std::string Unescape(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] != '&') { out += s[i]; continue; }
        size_t semi = s.find(';', i);
        if (semi == std::string::npos) { out += s[i]; continue; }
        std::string e = s.substr(i + 1, semi - i - 1);
        if (e == "amp") out += '&';
        else if (e == "lt") out += '<';
        else if (e == "gt") out += '>';
        else if (e == "quot") out += '"';
        else if (e == "apos") out += '\'';
        else if (!e.empty() && e[0] == '#')
        {
            unsigned code = e.size() > 1 && (e[1] == 'x' || e[1] == 'X') ? (unsigned)strtoul(e.c_str() + 2, NULL, 16)
                                                                         : (unsigned)strtoul(e.c_str() + 1, NULL, 10);
            out += ToUtf8(std::wstring(1, (wchar_t)code));
        }
        else { out += s.substr(i, semi - i + 1); }
        i = semi;
    }
    return out;
}

// The text of the first <live:tag>...</live:tag> at or after `from`.
std::string Tag(const std::string& xml, const char* tag, size_t from = 0)
{
    std::string open = std::string("<live:") + tag + ">", close = std::string("</live:") + tag + ">";
    size_t a = xml.find(open, from);
    if (a == std::string::npos)
        return "";
    a += open.size();
    size_t b = xml.find(close, a);
    return b == std::string::npos ? "" : Unescape(xml.substr(a, b - a));
}

std::string Hex8(unsigned v)
{
    char b[9];
    sprintf(b, "%08x", v);
    return b;
}

}  // namespace

std::string CatalogUrl(unsigned titleId)
{
    return "http://catalog.xboxlive.com/Catalog/Catalog.asmx/Query?methodName=FindGames"
           "&Names=Locale&Values=en-US&Names=LegalLocale&Values=en-US&Names=Store&Values=1"
           "&Names=PageSize&Values=1&Names=PageNum&Values=1&Names=DetailView&Values=5"
           "&Names=OfferFilterLevel&Values=1&Names=MediaIds&Values=66acd000-77fe-1000-9115-d802" +
           Hex8(titleId) +
           "&Names=UserTypes&Values=2&Names=MediaTypes&Values=1&Names=MediaTypes&Values=21"
           "&Names=MediaTypes&Values=23&Names=MediaTypes&Values=37&Names=MediaTypes&Values=46";
}

std::string IconUrl(unsigned titleId)
{
    char b[80];
    sprintf(b, "http://xboxunity.net/Resources/Lib/Icon.php?tid=%08X", titleId);
    return b;
}

bool ParseCatalog(const std::string& xml, Details& out)
{
    out = Details();
    size_t entry = xml.find("<entry");
    if (entry == std::string::npos)
        return false;
    out.found = true;
    std::string desc = Tag(xml, "fullDescription", entry);
    if (desc.empty())
        desc = Tag(xml, "reducedDescription", entry);
    out.description = FromUtf8(desc);
    out.developer = FromUtf8(Tag(xml, "developer", entry));
    out.publisher = FromUtf8(Tag(xml, "publisher", entry));
    std::string date = Tag(xml, "originalReleaseDate", entry);
    if (date.empty())
        date = Tag(xml, "releaseDate", entry);
    out.released = FromUtf8(date.substr(0, 4));
    // Genre: the first category under "Game Genres" (system 3000) other than the
    // "Game Genres" heading itself and "Xbox LIVE Games".
    for (size_t p = xml.find("<live:category>", entry); p != std::string::npos; p = xml.find("<live:category>", p + 1))
    {
        std::string name = Tag(xml, "name", p), system = Tag(xml, "system", p);
        if (system == "3000" && name != "Game Genres" && name.find("Xbox LIVE") == std::string::npos && !name.empty())
        {
            out.genre = FromUtf8(name);
            break;
        }
    }
    std::string screen, boxart;
    for (size_t p = xml.find("<live:fileUrl>", entry); p != std::string::npos; p = xml.find("<live:fileUrl>", p + 1))
    {
        std::string u = Tag(xml, "fileUrl", p);
        if (screen.empty() && u.find("screenlg") != std::string::npos && u.find(".jpg") != std::string::npos)
            screen = u;
        if (boxart.empty() && u.find("boxartlg") != std::string::npos)
            boxart = u;
    }
    out.screenshotUrl = !screen.empty() ? screen : boxart;
    out.coverUrl = boxart;
    return true;
}

std::string Serialize(const Details& d)
{
    std::string desc = ToUtf8(d.description), escaped;
    for (size_t i = 0; i < desc.size(); i++)
    {
        if (desc[i] == '\n') escaped += "\\n";
        else if (desc[i] != '\r') escaped += desc[i];
    }
    return std::string("found=") + (d.found ? "1" : "0") + "\ndeveloper=" + ToUtf8(d.developer) +
           "\npublisher=" + ToUtf8(d.publisher) + "\ngenre=" + ToUtf8(d.genre) + "\nreleased=" +
           ToUtf8(d.released) + "\nscreenshot=" + d.screenshotUrl +
           "\ncover=" + d.coverUrl + "\ndescription=" + escaped + "\n";
}

bool Deserialize(const std::string& text, Details& out)
{
    out = Details();
    bool any = false;
    size_t p = 0;
    while (p < text.size())
    {
        size_t eol = text.find('\n', p);
        std::string line = text.substr(p, eol == std::string::npos ? std::string::npos : eol - p);
        p = eol == std::string::npos ? text.size() : eol + 1;
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        any = true;
        if (k == "found") out.found = v == "1";
        else if (k == "developer") out.developer = FromUtf8(v);
        else if (k == "publisher") out.publisher = FromUtf8(v);
        else if (k == "genre") out.genre = FromUtf8(v);
        else if (k == "released") out.released = FromUtf8(v);
        else if (k == "screenshot") out.screenshotUrl = v;
        else if (k == "cover") out.coverUrl = v;
        else if (k == "description")
        {
            std::string un;
            for (size_t i = 0; i < v.size(); i++)
            {
                if (v[i] == '\\' && i + 1 < v.size() && v[i + 1] == 'n') { un += "\r\n"; i++; }
                else un += v[i];
            }
            out.description = FromUtf8(un);
        }
    }
    return any;
}

}  // namespace catalog
