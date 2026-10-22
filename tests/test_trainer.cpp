// PC test: SlopDash's trainer reader (core/trainer) and JSON reader (core/json).
//   test_trainer.exe tests/trainer/build/SlopTestTrainer.xex
// The test trainer's own aurora.json is checked field by field; JSON edge
// cases are checked from strings here.
#include "core/json.h"
#include "core/trainer.h"
#include "core/xex.h"

#include <stdio.h>
#include <string.h>
#include <vector>

static int g_bad = 0;

static void Check(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
    if (!ok)
        g_bad++;
}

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

static bool ParseText(const char* text, json::Value& v)
{
    std::string err;
    return json::Parse(text, strlen(text), v, err);
}

int main(int argc, char** argv)
{
    // JSON
    json::Value v;
    Check(ParseText("{\"a\": [1, 2.5, -3e2], \"B\": \"x\\u00e9\\n\", \"c\": true, \"d\": null}", v), "parses an object");
    Check(v.Get("A") && v.Get("a")->items.size() == 3 && v.Get("a")->items[2].n == -300, "array of numbers, key any case");
    Check(v.Get("b") && v.Get("b")->s == L"x\x00e9\n", "string escapes");
    Check(v.Get("c") && v.Get("c")->Truth(), "true");
    Check(v.Get("d") && v.Get("d")->type == json::Value::kNull, "null");
    Check(ParseText("{\"t\": \"415607E6\", \"u\": \"0x10\", \"n\": 12, \"s\": \"12\"}", v), "parses numbers as text");
    Check(v.Get("t")->Unsigned() == 0x415607E6 && v.Get("u")->Unsigned() == 16 && v.Get("n")->Unsigned() == 12 &&
              v.Get("s")->Unsigned() == 12,
          "hex and decimal numbers");
    const char trailing[] = "{\"x\": 1}\0\0\0";
    std::string err;
    Check(json::Parse(trailing, sizeof(trailing) - 1, v, err), "NUL padding after the value");
    Check(!ParseText("{\"x\": 1,}", v) && !ParseText("{\"x\" 1}", v) && !ParseText("[1, 2", v), "rejects broken JSON");
    Check(!ParseText("{\"x\": 1} y", v), "rejects text after the value");

    // Which games a trainer suits (Aurora 0.7b's rule: trainer::Check).
    {
        trainer::Info t;
        t.titleId = 0x4D5307E6;
        t.mediaId = t.baseVersion = t.discNum = 0xFFFFFFFF;    // any
        t.titleUpdates.push_back(3);
        trainer::GameVersion g;
        g.titleId = 0x4D5307E6;
        g.mediaId = 0x699E0227;
        g.discNum = 1;
        g.titleUpdate = 3;
        Check(trainer::Check(t, g) == trainer::kFits, "fits: the same title, any release, title update 3");
        g.titleUpdate = 0;
        Check(trainer::Check(t, g) == trainer::kWrongUpdate, "wrong update: the game has none");
        g.titleUpdate = -1;
        Check(trainer::Check(t, g) == trainer::kUnknownUpdate, "unknown update");
        g.titleUpdate = 3;
        t.mediaId = 0x11111111;
        Check(trainer::Check(t, g) == trainer::kOtherGame, "another release (media ID)");
        t.mediaId = 0x699E0227;
        Check(trainer::Check(t, g) == trainer::kFits, "this release");
        g.titleId = 0x4D5307DC;
        Check(trainer::Check(t, g) == trainer::kOtherGame, "another title");
        g.titleId = 0x4D5307E6;
        t.titleUpdates.clear();
        Check(trainer::Check(t, g) == trainer::kWrongUpdate, "no list: only the game without an update");
        g.titleUpdate = 0;
        Check(trainer::Check(t, g) == trainer::kFits, "no list, no update");
        Check(t.UpdatesText() == L"No Title Update", "text: none");
        unsigned list[] = { 4, 0, 1, 2, 3, 7 };
        t.titleUpdates.assign(list, list + 6);
        Check(t.UpdatesText() == L"Title Updates 0-4, 7", "text: runs");
        t.titleUpdates.assign(1, 3);
        Check(t.UpdatesText() == L"Title Update 3", "text: one");
    }

    // A shared pack's trainer (optional 2nd argument): "cheats" inside
    // "metadata", "tuver" a list, -1 for any release.
    if (argc >= 3)
    {
        std::vector<unsigned char> pack = ReadAll(argv[2]);
        trainer::Info p;
        std::string perr;
        Check(!pack.empty() && trainer::Read(&pack[0], pack.size(), p, perr), "reads a pack trainer");
        if (!perr.empty())
            printf("        (%s)\n", perr.c_str());
        printf("        %ls: %u cheats, %ls, media %08X\n", p.name.c_str(), (unsigned)p.cheats.size(),
               p.UpdatesText().c_str(), p.mediaId);
        Check(!p.cheats.empty() && p.mediaId == 0xFFFFFFFF && !p.titleUpdates.empty(),
              "its cheats (in metadata), any release, its title updates");
    }

    // The test trainer
    if (argc < 2)
    {
        printf("usage: test_trainer SlopTestTrainer.xex\n");
        return 2;
    }
    std::vector<unsigned char> file = ReadAll(argv[1]);
    Check(!file.empty(), "reads the test trainer");
    if (file.empty())
        return 1;
    trainer::Info info;
    Check(trainer::Read(&file[0], file.size(), info, err), "reads its trainer information");
    if (!err.empty())
        printf("        (%s)\n", err.c_str());
    Check(info.name == L"SlopDash Test Trainer" && info.author == L"Jakben Imbel" && info.version == L"1.0",
          "metadata");
    Check(info.titleId == 0x555307D4 && info.discNum == 1 && info.titleUpdates.size() == 1 &&
              info.titleUpdates[0] == 0,
          "execinfo");
    Check(info.cheats.size() == 4 && info.cheats[3].button && !info.cheats[0].button, "cheats and their types");
    Check(info.DefaultMask() == 0x5 && info.Toggles() == 3, "default mask 0b0101, 3 toggles");

    // Its export table (the XEX's own): ordinals 2 and 3, as Aurora calls them.
    xex::Image img;
    xex::Load(&file[0], file.size(), img, err);
    unsigned sec = (file[16] << 24) | (file[17] << 16) | (file[18] << 8) | file[19];
    unsigned table = (file[sec + 0x160] << 24) | (file[sec + 0x161] << 16) | (file[sec + 0x162] << 8) | file[sec + 0x163];
    if (table && table - img.loadAddress + 0x20 < img.data.size())
    {
        const unsigned char* t = &img.data[table - img.loadAddress];
        // (11 words: magic 'H', ..., image base >> 16, the count, the first ordinal)
        unsigned count = (t[36] << 24) | (t[37] << 16) | (t[38] << 8) | t[39];
        unsigned base = (t[40] << 24) | (t[41] << 16) | (t[42] << 8) | t[43];
        printf("        export table at %08X: magic %02X%02X%02X, %u ordinals from %u\n", table, t[0], t[1], t[2], count,
               base);
        Check(base <= 2 && base + count > 3, "export table holds ordinals 2 and 3");
    }
    else
        Check(false, "has an export table");
    printf(g_bad ? "FAILED (%d)\n" : "PASSED\n", g_bad);
    return g_bad ? 1 : 0;
}
