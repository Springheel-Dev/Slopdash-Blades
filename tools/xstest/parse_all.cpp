// PC test: parses every .xap given and reports what fails.
//     parse_all <file.xap>...
#include "theme/xbox/xs.h"
#include <stdio.h>

struct Host : xs::Engine
{
    xs::Ref MakeNode(const xs::NodeDecl& d, xs::Scope* file) { (void)d; (void)file; return xs::Ref(new xs::Obj); }
    double Now() const { return 0; }
};

int main(int argc, char** argv)
{
    Host h;
    int bad = 0;
    for (int i = 1; i < argc; i++)
    {
        FILE* f = fopen(argv[i], "rb");
        if (!f) { printf("can't open %s\n", argv[i]); continue; }
        std::string text;
        char b[65536];
        size_t n;
        while ((n = fread(b, 1, sizeof(b), f)) > 0) text.append(b, n);
        fclose(f);
        std::wstring name;
        for (const char* p = argv[i]; *p; p++) name += (wchar_t)*p;
        xs::Program* p = h.Parse(name, text);
        if (!p->ok) bad++;
        else printf("%s: %u statements, %u functions\n", argv[i], (unsigned)p->statements.size(), (unsigned)p->functions.size());
    }
    printf("%d of %d failed\n", bad, argc - 1);
    return bad;
}
