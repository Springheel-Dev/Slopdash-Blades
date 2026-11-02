// The web build's core: what the importer's native and Python steps do with
// an .xex, as plain C calls for WebAssembly (built with emcc, importer/build.sh).
//
//   sd_resources(file, size)   an .xex's resource packages, by name: what
//                              tools/xexres.py's xex_image gives the pipeline
//   sd_upgrade(file, size)     its scenes upgraded, by <package>#<file>: what
//                              upgrade_scenes.exe writes
//
// Each call replaces the previous call's results, which are read with
// sd_count / sd_name / sd_data / sd_size. sd_error is why a call returned -1;
// sd_failures lists the scenes that wouldn't upgrade (one "FAIL: ..." a line).
// The caller copies `file` into memory from sd_alloc and frees it with sd_free.
#include "scenes.h"

#include "core/xex.h"

#include <stdlib.h>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

static std::vector<scenes::Scene> g_items;
static std::string g_error;
static std::string g_failures;

API unsigned char* sd_alloc(size_t size)
{
    return (unsigned char*)malloc(size ? size : 1);
}

API void sd_free(unsigned char* p)
{
    free(p);
}

API int sd_resources(const unsigned char* file, size_t size)
{
    g_items.clear();
    g_error.clear();
    g_failures.clear();
    xex::Image img;
    if (!xex::Load(file, size, img, g_error))
        return -1;
    for (size_t r = 0; r < img.resources.size(); r++)
    {
        const xex::Resource& res = img.resources[r];
        if ((size_t)res.offset + res.size > img.data.size())
        {
            g_error = "resource " + res.name + " runs past the image";
            g_items.clear();
            return -1;
        }
        scenes::Scene s;
        s.name = res.name;
        s.data.assign(img.data.begin() + res.offset, img.data.begin() + res.offset + res.size);
        g_items.push_back(s);
    }
    return (int)g_items.size();
}

API int sd_upgrade(const unsigned char* file, size_t size)
{
    g_items.clear();
    g_error.clear();
    g_failures.clear();
    std::vector<std::string> failures;
    if (!scenes::Upgrade(file, size, g_items, failures, g_error))
        return -1;
    for (size_t i = 0; i < failures.size(); i++)
        g_failures += failures[i] + "\n";
    return (int)g_items.size();
}

API int sd_count()
{
    return (int)g_items.size();
}

API const char* sd_name(int i)
{
    return i >= 0 && i < (int)g_items.size() ? g_items[i].name.c_str() : "";
}

API const unsigned char* sd_data(int i)
{
    return i >= 0 && i < (int)g_items.size() && !g_items[i].data.empty() ? &g_items[i].data[0] : NULL;
}

API size_t sd_size(int i)
{
    return i >= 0 && i < (int)g_items.size() ? g_items[i].data.size() : 0;
}

API const char* sd_error()
{
    return g_error.c_str();
}

API const char* sd_failures()
{
    return g_failures.c_str();
}
