// PC test: HTTP parsing and catalog parsing against real responses.
//   build/pc/test_catalog.exe <catalog-response.xml> <raw-chunked-http-response> [<xdb info.json>
//     <XboxUnity title list> <XboxUnity cover list>]   ("" skips one)
#include "core/catalog.h"
#include "core/http.h"

#include <stdio.h>
#include <string>
#include <vector>

static std::vector<unsigned char> ReadAll(const char* path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) return d;
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (!d.empty() && fread(&d[0], 1, d.size(), f) != d.size()) d.clear();
    fclose(f);
    return d;
}

static std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++) s += w[i] < 128 ? (char)w[i] : '?';
    return s;
}

int main(int argc, char** argv)
{
    int bad = 0;
    http::Url u;
    if (!http::ParseUrl(catalog::CatalogUrl(0x4D5307E6), u) || u.host != "catalog.xboxlive.com" || u.port != 80)
    { printf("FAIL: url\n"); bad++; }
    if (argc > 1 && argv[1][0])
    {
        std::vector<unsigned char> x = ReadAll(argv[1]);
        catalog::Details d;
        if (x.empty() || !catalog::ParseCatalog(std::string(x.begin(), x.end()), d)) { printf("FAIL: catalog\n"); bad++; }
        else
        {
            printf("developer %s | publisher %s | genre %s | %s\nscreenshot %s\n%s\n", Narrow(d.developer).c_str(),
                   Narrow(d.publisher).c_str(), Narrow(d.genre).c_str(), Narrow(d.released).c_str(),
                   d.screenshotUrl.c_str(), Narrow(d.description).substr(0, 120).c_str());
            if (d.developer.empty() || d.description.empty() || d.screenshotUrl.empty()) { printf("FAIL: fields\n"); bad++; }
            catalog::Details back;
            if (!catalog::Deserialize(catalog::Serialize(d), back) || back.developer != d.developer ||
                back.screenshotUrl != d.screenshotUrl || back.genre != d.genre || back.coverUrl != d.coverUrl ||
                d.coverUrl.find("boxartlg") == std::string::npos)
            { printf("FAIL: cache round trip\n"); bad++; }
        }
    }
    if (argc > 2 && argv[2][0])
    {
        std::vector<unsigned char> raw = ReadAll(argv[2]), body;
        int status = 0;
        std::string err;
        if (!http::ParseResponse(raw, status, body, err)) { printf("FAIL: http %s\n", err.c_str()); bad++; }
        else printf("http %d, %u-byte body, starts %.4s\n", status, (unsigned)body.size(), body.empty() ? "" : (const char*)&body[0] + 1);
    }
    // The second look: xdb and XboxUnity, against saved responses (argv[3..]:
    // an xdb info.json, a Unity title list, a Unity cover list).
    if (catalog::XdbInfoUrl(0x4D530064) !=
            "https://raw.githubusercontent.com/xemu-project/xdb/master/titles/MS/100/info.json" ||
        catalog::XdbCoverUrl(0x4C410017).find("titles/LA/023/cover_front_thumbnail.jpg") == std::string::npos ||
        !catalog::XdbInfoUrl(0x00000166).empty())
    { printf("FAIL: xdb urls\n"); bad++; }
    if (catalog::UnitySearchUrl("Simple 360 NAND").find("search=Simple%20360%20NAND&") == std::string::npos)
    { printf("FAIL: unity search url\n"); bad++; }
    const char* folders[][2] = { { "Splinter Cell - Chaos Theory.xiso", "Splinter Cell: Chaos Theory" },
                                 { "Need for Speed - Underground 2 (USA).xiso", "Need for Speed: Underground 2" },
                                 { "Halo 2 (USA, Europe) [!]", "Halo 2" }, { "Futurama.xiso", "Futurama" } };
    for (int i = 0; i < 4; i++)
        if (Narrow(catalog::FolderTitle(folders[i][0])) != folders[i][1])
        { printf("FAIL: folder title %s -> %s\n", folders[i][0], Narrow(catalog::FolderTitle(folders[i][0])).c_str()); bad++; }
    if (argc > 3)
    {
        std::vector<unsigned char> x = ReadAll(argv[3]);
        std::wstring name;
        if (!catalog::ParseXdbName(std::string(x.begin(), x.end()), name) || name != L"Halo 2")
        { printf("FAIL: xdb name\n"); bad++; }
    }
    if (argc > 4)
    {
        std::vector<unsigned char> x = ReadAll(argv[4]);
        std::vector<catalog::UnityTitle> t;
        if (!catalog::ParseUnityTitles(std::string(x.begin(), x.end()), t) || t.empty())
        { printf("FAIL: unity titles\n"); bad++; }
        else
        {
            printf("unity: %s %s %s %u covers\n", t[0].id.c_str(), Narrow(t[0].name).c_str(), t[0].type.c_str(), t[0].covers);
            if (catalog::PickUnityTitle(t, 0x55530041, L"") != 0 ||
                catalog::PickUnityTitle(t, 0, L"splinter cell: chaos theory") != 0 ||
                catalog::PickUnityTitle(t, 0x12345678, L"Something Else") != -1)
            { printf("FAIL: unity pick\n"); bad++; }
        }
    }
    if (argc > 5)
    {
        std::vector<unsigned char> x = ReadAll(argv[5]);
        std::string u = catalog::UnityCoverUrl(std::string(x.begin(), x.end()));
        printf("unity cover: %s\n", u.c_str());
        if (u != "http://xboxunity.net/Resources/Lib/Cover.php?size=large&cid=3329")
        { printf("FAIL: unity cover pick\n"); bad++; }
    }
    {
        catalog::Details d, back;
        d.found = true;
        d.title = L"Star Wars: Episode III: Revenge of the Sith";
        d.source = "xdb";
        d.wrap = true;
        if (!catalog::Deserialize(catalog::Serialize(d), back) || back.title != d.title || back.source != "xdb" || !back.wrap)
        { printf("FAIL: second look round trip\n"); bad++; }
    }
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad ? 1 : 0;
}
