// PC test: HTTP parsing and catalog parsing against real responses.
//   build/pc/test_catalog.exe <catalog-response.xml> <raw-chunked-http-response>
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
    if (argc > 1)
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
    if (argc > 2)
    {
        std::vector<unsigned char> raw = ReadAll(argv[2]), body;
        int status = 0;
        std::string err;
        if (!http::ParseResponse(raw, status, body, err)) { printf("FAIL: http %s\n", err.c_str()); bad++; }
        else printf("http %d, %u-byte body, starts %.4s\n", status, (unsigned)body.size(), body.empty() ? "" : (const char*)&body[0] + 1);
    }
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad ? 1 : 0;
}
