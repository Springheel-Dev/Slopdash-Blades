#include "platform/pictures.h"

#include <xtl.h>
#include <xui.h>
#include <d3dx9.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "platform/log.h"

namespace pictures {

namespace {

std::vector<std::string> g_paths;
const size_t kMost = 1000;                      // (a whole stick of photos stops here)
const wchar_t kPrefix[] = L"slopdash://picture/";

bool IsPicture(const char* name)
{
    const char* dot = strrchr(name, '.');
    if (!dot)
        return false;
    return !_stricmp(dot, ".jpg") || !_stricmp(dot, ".jpeg") || !_stricmp(dot, ".png") || !_stricmp(dot, ".bmp");
}

// The drives' own folders, where pictures aren't kept (and walking them is slow).
bool SkipFolder(const char* name)
{
    static const char* const kSkip[] = { "Content", "Apps", "Games", "Emulators", "Cache", "Xbox360",
                                         "$SystemUpdate", "RetroDash", "StoreDownloads", "Compatibility" };
    for (size_t i = 0; i < sizeof(kSkip) / sizeof(kSkip[0]); i++)
        if (!_stricmp(name, kSkip[i]))
            return true;
    return name[0] == '.' || name[0] == '$';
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
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (depth > 0 && !SkipFolder(fd.cFileName))
                subdirs.push_back(fd.cFileName);
        }
        else if (IsPicture(fd.cFileName) && g_paths.size() < kMost)
            g_paths.push_back(dir + "\\" + fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (size_t i = 0; i < subdirs.size() && g_paths.size() < kMost; i++)
        Walk(dir + "\\" + subdirs[i], depth - 1);
}

}  // namespace

size_t Find(const std::string& root, int depth)
{
    DWORD t0 = GetTickCount();
    g_paths.clear();
    Walk(root, depth);
    Log("pictures: %u in %s (%u ms)", (unsigned)g_paths.size(), root.c_str(), (unsigned)(GetTickCount() - t0));
    return g_paths.size();
}

size_t Count()
{
    return g_paths.size();
}

std::string Path(size_t i)
{
    return i < g_paths.size() ? g_paths[i] : std::string();
}

std::wstring Name(size_t i)
{
    std::string p = Path(i);
    std::string n = p.substr(p.find_last_of('\\') + 1);
    return std::wstring(n.begin(), n.end());
}

std::wstring Locator(size_t i, bool thumb)
{
    wchar_t b[64];
    _snwprintf_s(b, 64, _TRUNCATE, L"%s%u/%s", kPrefix, (unsigned)i, thumb ? L"thumb" : L"full");
    return b;
}

bool IsLocator(LPCWSTR name)
{
    return name && !wcsncmp(name, kPrefix, ARRAYSIZE(kPrefix) - 1);
}

HRESULT Texture(IXuiDevice* device, LPCWSTR name, XUIImageInfo* info, IDirect3DTexture9** tex)
{
    const wchar_t* rest = name + ARRAYSIZE(kPrefix) - 1;
    size_t i = (size_t)_wtoi(rest);
    const wchar_t* slash = wcschr(rest, L'/');
    bool thumb = slash && !wcscmp(slash + 1, L"thumb");
    std::string path = Path(i);
    if (path.empty() || !device)
        return E_FAIL;
    D3DXIMAGE_INFO ii;
    HRESULT hr = D3DXGetImageInfoFromFileA(path.c_str(), &ii);
    if (FAILED(hr) || !ii.Width || !ii.Height)
    {
        Log("picture %s: %08X", path.c_str(), (unsigned)hr);
        return FAILED(hr) ? hr : E_FAIL;
    }
    // Scaled to fit the box, its shape kept; never enlarged.
    float boxW = thumb ? 320.0f : 1920.0f, boxH = thumb ? 240.0f : 1080.0f;
    float scale = min(boxW / ii.Width, boxH / ii.Height);
    if (scale > 1.0f)
        scale = 1.0f;
    UINT w = max(1u, (UINT)(ii.Width * scale + 0.5f)), h = max(1u, (UINT)(ii.Height * scale + 0.5f));
    DWORD t0 = GetTickCount();
    hr = D3DXCreateTextureFromFileExA(device->GetD3DDevice(), path.c_str(), w, h, 1, 0, D3DFMT_A8R8G8B8,
                                      D3DPOOL_MANAGED, D3DX_FILTER_LINEAR, D3DX_DEFAULT, 0, NULL, NULL, tex);
    DWORD ms = GetTickCount() - t0;
    if (FAILED(hr) || ms > 200)
        Log("picture %s (%ux%u as %ux%u): %08X, %u ms", path.c_str(), ii.Width, ii.Height, w, h, (unsigned)hr,
            (unsigned)ms);
    if (FAILED(hr))
        return hr;
    if (info)
    {
        ZeroMemory(info, sizeof(*info));
        info->Width = w;
        info->Height = h;
        info->Depth = 1;
        info->MipLevels = 1;
        info->ImageFileFormat = ii.ImageFileFormat;
        info->Format = D3DFMT_A8R8G8B8;
        info->ResourceType = D3DRTYPE_TEXTURE;
    }
    return S_OK;
}

}  // namespace pictures
