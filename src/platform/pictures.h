// Pictures for Media > Pictures: found on a drive, and loaded as textures no
// bigger than they're shown (a camera's photo, loaded whole, would be a 48 MB
// texture for every thumbnail).
#pragma once

#include <xtl.h>
#include <xui.h>
#include <string>

namespace pictures {

// Looks for pictures (.jpg, .jpeg, .png, .bmp) in root and up to `depth`
// folders below it (the drives' own folders - Content, Apps, Games... - left
// out); they become the list the locators below name. How many.
size_t Find(const std::string& root, int depth);
size_t Count();
std::string Path(size_t i);
std::wstring Name(size_t i);                    // the file's name

// "slopdash://picture/<i>/thumb" (at most 320 x 240) or ".../full" (at most
// the screen, 1920 x 1080), for an image element.
std::wstring Locator(size_t i, bool thumb);
bool IsLocator(LPCWSTR name);

// The texture loader's part (main.cpp): one of these locators as a texture.
HRESULT Texture(IXuiDevice* device, LPCWSTR name, XUIImageInfo* info, IDirect3DTexture9** tex);

}  // namespace pictures
