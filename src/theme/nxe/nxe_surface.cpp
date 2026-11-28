// 9199's drawing into textures, rebuilt (see nxe_surface.h). Addresses are in
// the user's 2.0.9199 dash.xex (load address 92000000), read 2026-11-04 with
// the XDK's own disassembler as in nxe_xui.cpp; the XDK's XUI was read the
// same way from its xuirun.lib and xuirender.lib (their names from the
// libraries' own symbols and relocations).

#include "theme/nxe/nxe_surface.h"

#include <xtl.h>
#include <xui.h>
#include <d3dx9.h>
#include <math.h>
#include <stdio.h>

#include <map>
#include <string>
#include <vector>

#include "platform/log.h"
#include "platform/resources.h"
#include "platform/stand_ins.h"

// The XDK's render contexts (xuirender.lib, public symbols there though its
// headers don't declare them). Each is the 9199 function after it:
//   Create  921CC878 (9199's takes a 5th argument, 0 at every call read)
//   Select  921CC978    Unselect  921CB8E8    FromRCToDC  921CB0B0 (and a
//   3rd argument, 0 at every call read)
// Create allocates the context and calls Update; Update keeps what it has
// unless the size grows.
namespace Xui {
struct XUIRenderContext;
HRESULT __cdecl _XuiRenderCreateRenderContext(_XUIDC* dc, XUIRenderContext** rc, SIZE size);
HRESULT __cdecl _XuiRenderDestroyRenderContext(XUIRenderContext* rc);
HRESULT __cdecl _XuiRenderUpdateRenderContext(_XUIDC* dc, XUIRenderContext* rc, SIZE size);
HRESULT __cdecl _XuiRenderSelectRenderContext(_XUIDC* dc, XUIRenderContext* rc);
HRESULT __cdecl _XuiRenderUnselectRenderContext(_XUIDC* dc, XUIRenderContext* rc);
HRESULT __cdecl _XuiRenderFromRCToDC(_XUIDC* dc, XUIRenderContext* rc);
}  // namespace Xui

namespace {

using Xui::XUIRenderContext;

// A render context's first fields, as _XuiRenderUpdateRenderContext fills
// them: the EDRAM target (+0, IXuiDevice::CreateRenderTarget), the texture it
// resolves to (+4, IXuiDevice::CreateTexture, 1 level, A8R8G8B8), XUI's
// wrapper of that texture (+8, the one _XuiRenderFromRCToDC draws), the
// allocated size (+0C, +10: the size asked for, rounded up to 32, as 9199's
// pool rounds it, 921CC890-921CC8B0) and the size asked for (+14, +18).
struct RenderContextView
{
    IDirect3DSurface9* target;
    IDirect3DTexture9* texture;
    IXuiTexture* xuiTexture;
    int allocWidth, allocHeight;
    SIZE size;
};

const RenderContextView* View(XUIRenderContext* rc)
{
    return (const RenderContextView*)rc;
}

// Makes or grows a context, as XuiElement::RenderToTexture does (Create when
// there's none, else Update).
bool PrepareContext(HXUIDC dc, XUIRenderContext** rc, SIZE size)
{
    HRESULT hr = *rc ? Xui::_XuiRenderUpdateRenderContext(dc, *rc, size)
                     : Xui::_XuiRenderCreateRenderContext(dc, rc, size);
    if (FAILED(hr) || !*rc)
    {
        Log("nxe: render context %dx%d: %08X", (int)size.cx, (int)size.cy, (unsigned)hr);
        return false;
    }
    return true;
}

// The DC's colour space. 9199's DC slots 98h / 9Ch (921C06D0, 921C06F0) are
// the XDK's XUIDC slots 90h / 94h (9199's DC has two more slots, 64h and 68h,
// before them: nxe_xui.cpp, XuiPerspectiveScene). The XDK's vtable
// (??_7XUIDC@Xui@@6B@ in xuirender.lib) has SetColorSpace and GetColorSpace
// there. Neither is exported, so they're called through the vtable.
typedef void (*SetColorSpaceFn)(HXUIDC, int);
typedef int (*GetColorSpaceFn)(HXUIDC);

int GetColorSpace(HXUIDC dc)
{
    return ((GetColorSpaceFn)(*(void***)dc)[0x94 / 4])(dc);
}

void SetColorSpace(HXUIDC dc, int space)
{
    ((SetColorSpaceFn)(*(void***)dc)[0x90 / 4])(dc, space);
}

// --- XuiTextureSurface ------------------------------------------------------------
// Registered at 921862C0 on XuiGroup. Its one property (GetPropDef 92183BD8):
// ShowSurface, a bool at instance +1Ch. Its instance (CreateInstance
// 9217D4F0, 20h bytes): +0 the handle, +4 the render context, +10 / +14 the
// list of images and shaders linked to it and their count, +18 how many have
// drawn it this frame, +1C ShowSurface, which starts at 1.
const StandInInfo kTextureSurface = { L"XuiTextureSurface", L"XuiGroup", 1, { XUI_EPT_BOOL } };

HXUICLASS g_surfaceClass = NULL;
HXUICLASS g_imageClass = NULL;

// 9199 takes a render context from a pool each frame (921CC488 on
// 92809D94, by size) and gives it back once every linked element has drawn
// it (92195AC0), or at once if none is linked. Here each surface keeps its
// own, which is what a pool of one size gives back.
std::map<HXUIOBJ, XUIRenderContext*> g_surfaces;

void ForgetImagesOf(HXUIOBJ surface);

// Its object proc (921798A8 -> 921AB0E0):
//   - XM_DESTROY (10) and XM_DISCARD_RESOURCES (40): the render context goes
//     (921CB870) and the linked elements are unlinked (921AB124-921AB170);
//     the message isn't marked handled;
//   - XM_RENDER (0): the surface's size (from its XuiElement instance, +0C
//     and +10) rounded up (924A6660 is ceil) gives a render context
//     (921CC878); its children are drawn into it (921AA220); if ShowSurface
//     is set it's drawn where the surface is (921AA600); the message is
//     marked handled. Nothing else draws the children.
void SurfaceRender(HXUIOBJ obj, XUIMessage* msg, bool show)
{
    XUIMessageRender* render = (XUIMessageRender*)msg->pvData;
    HXUIDC dc = render->hDC;
    float width = 0, height = 0;
    XuiElementGetBounds(obj, &width, &height);
    SIZE size = { (LONG)ceilf(width), (LONG)ceilf(height) };
    if (size.cx <= 0 || size.cy <= 0)
        return;
    XUIRenderContext*& rc = g_surfaces[obj];
    if (!PrepareContext(dc, &rc, size))
        return;

    // 921AA220 (element, render data, context, matrix 0):
    //   - the view becomes the inverse of the surface's full transform
    //     (92197DA8 gets it; 921CA808 is D3DXMatrixInverse; 921C00A8 sets
    //     it), the old one kept (921C00D0), so its children draw at their
    //     place in it;
    //   - the context is selected (921CC978: the target set, 9199's DC slot
    //     70h; separate alpha blending on, alpha ONE / INVSRCALPHA / ADD; the
    //     target cleared to 0, transparent black);
    //   - the colour space is kept and set to 0 (921C06F0, 921C06D0);
    //   - the surface's render start without its shaders (921A6A68, 4th
    //     argument 0), its children (921A0CA0: each shown child with any
    //     opacity), its render end (921A0928);
    //   - the colour space put back, the context unselected (921CB8E8: the
    //     target resolved into the texture, alpha blending back to one, the
    //     old target put back), the old view put back, the transform set
    //     (921C0080) and the DC's state restored (921BFF28: 9199's slot A0h,
    //     the XDK's XuiRenderRestoreState).
    // The XDK's XuiElement::RenderToTexture has the same steps with the same
    // render-context calls, which is where its XuiElementBeginRender /
    // RenderChildren / EndRender come in here.
    D3DXMATRIX full, saved, view;
    XuiElementGetFullXForm(obj, &full);
    XuiRenderGetViewTransform(dc, &saved);
    D3DXMatrixInverse(&view, NULL, &full);
    XuiRenderSetViewTransform(dc, &view);
    if (FAILED(Xui::_XuiRenderSelectRenderContext(dc, rc)))
    {
        XuiRenderSetViewTransform(dc, &saved);
        return;
    }
    int space = GetColorSpace(dc);
    SetColorSpace(dc, 0);
    IDirect3DPixelShader9* effect = NxeSuspendShader();
    XUIRenderStruct rs;
    XuiElementBeginRender(obj, render, &rs);
    XuiElementRenderChildren(obj, render);
    XuiElementEndRender(obj, render, &rs);
    SetColorSpace(dc, space);
    Xui::_XuiRenderUnselectRenderContext(dc, rc);
    XuiRenderSetViewTransform(dc, &saved);
    XuiRenderSetTransform(dc, &full);
    XuiRenderRestoreState(dc);
    NxeResumeShader(effect);

    // 921AA600 (ShowSurface): the render start with the shaders before the
    // surface (921A6A68, 4th argument 1: the filter in nxe_xui.cpp has made
    // them current already), the surface's full transform (921C0080 with
    // +A0h), the context drawn (921CB0B0), the render end (921A0928).
    if (show)
    {
        XUIRenderStruct shown;
        XuiElementBeginRender(obj, render, &shown);
        XuiRenderSetTransform(dc, &full);
        Xui::_XuiRenderFromRCToDC(dc, rc);
        XuiElementEndRender(obj, render, &shown);
    }
}

unsigned g_surfaceDraws = 0;

HRESULT SurfaceProc(HXUIOBJ obj, XUIMessage* msg, const XUIElementPropVal* vals, const bool* set)
{
    if (msg->dwMessage == XM_DESTROY || msg->dwMessage == XM_DISCARD_RESOURCES)
    {
        std::map<HXUIOBJ, XUIRenderContext*>::iterator it = g_surfaces.find(obj);
        if (it != g_surfaces.end())
        {
            if (it->second)
                Xui::_XuiRenderDestroyRenderContext(it->second);
            g_surfaces.erase(it);
        }
        ForgetImagesOf(obj);
        return S_OK;
    }
    if (msg->dwMessage != XM_RENDER)
        return S_OK;
    bool show = !(set[0] && vals[0].type == XUI_EPT_BOOL) || vals[0].bVal;
    SurfaceRender(obj, msg, show);
    if (++g_surfaceDraws == 1 || g_surfaceDraws == 300)
        Log("nxe: %u texture surface draws", g_surfaceDraws);
    msg->bHandled = TRUE;
    return S_OK;
}

// --- XuiImage's TextureSurfaceElement -------------------------------------------------
// 9199's XuiImage has a 4th property, TextureSurfaceElement (a string at
// instance +4). Its render (921A5288):
//   - links the image to the surface of that Id (921958F0: the image's
//     parent, 92189920 (+28h), then its child of that Id, 92189FE8, if it's
//     an XuiTextureSurface, class 928070A4; the link goes on the surface's
//     list, +10 / +14);
//   - takes the surface's texture (92195A48: its render context's, 921CB360);
//   - if there is one, draws it as the image's own picture (9218B1D0 render
//     start, 9219D020 the image's size mode against the texture's size, its
//     brush, 921C0148, the rectangle, 921C0198, 9218B238 render end), then
//     tells the surface it has drawn (92195AC0);
//   - with no texture, draws as any XuiImage.
// The XDK's XuiImage can't hold the property (tools/nxepak.py takes it out of
// the scenes and lists the links in the pack's "imagesurfaces" entry). Here
// the surface's texture is added to XUI's texture cache (XuiAddTexture) under
// a name of its own, and that name becomes the image's ImagePath, so the
// XDK's XuiImage draws it with its own size modes.
struct ImageLink
{
    std::wstring image;             // the image's Id
    std::wstring surface;           // TextureSurfaceElement
};
std::vector<ImageLink> g_links;

struct LinkedImage
{
    HXUIOBJ surface;
    IDirect3DTexture9* texture;     // the texture added, while it's the context's
    HXUITEX added;
};
std::map<HXUIOBJ, LinkedImage> g_images;

void Unlink(LinkedImage& link)
{
    if (link.added)
        XuiReleaseTexture(link.added, TRUE);
    link.added = NULL;
    link.texture = NULL;
}

void ForgetImagesOf(HXUIOBJ surface)
{
    for (std::map<HXUIOBJ, LinkedImage>::iterator it = g_images.begin(); it != g_images.end();)
    {
        if (it->second.surface == surface)
        {
            Unlink(it->second);
            g_images.erase(it++);
        }
        else
            ++it;
    }
}

// 921958F0's lookup, for an image the pack lists.
HXUIOBJ LinkedSurface(HXUIOBJ image)
{
    LPCWSTR id = NULL;
    if (FAILED(XuiElementGetId(image, &id)) || !id || !*id)
        return NULL;
    for (size_t i = 0; i < g_links.size(); i++)
    {
        if (g_links[i].image != id)
            continue;
        HXUIOBJ parent = NULL, surface = NULL;
        if (FAILED(XuiElementGetParent(image, &parent)) || !parent)
            return NULL;
        if (SUCCEEDED(XuiElementGetChildById(parent, g_links[i].surface.c_str(), &surface)) && surface &&
            XuiDynamicCast(surface, g_surfaceClass))
            return surface;
    }
    return NULL;
}

void ImageRender(HXUIOBJ image)
{
    std::map<HXUIOBJ, LinkedImage>::iterator it = g_images.find(image);
    if (it == g_images.end())
    {
        HXUIOBJ surface = LinkedSurface(image);
        if (!surface)
            return;
        LinkedImage link = { surface, NULL, NULL };
        it = g_images.insert(std::make_pair(image, link)).first;
        Log("nxe: an image linked to its texture surface");
    }
    LinkedImage& link = it->second;
    std::map<HXUIOBJ, XUIRenderContext*>::iterator s = g_surfaces.find(link.surface);
    const RenderContextView* rc = s != g_surfaces.end() && s->second ? View(s->second) : NULL;
    if (!rc || !rc->texture || rc->texture == link.texture)
        return;
    // The context's texture is new (its first frame, or it grew): it goes
    // into the cache under the surface's own name, at the size asked for.
    Unlink(link);
    wchar_t name[48];
    swprintf_s(name, 48, L"nxe-surface://%08X", (unsigned)(UINT_PTR)link.surface);
    XUIImageInfo info;
    memset(&info, 0, sizeof(info));
    info.Width = rc->size.cx;
    info.Height = rc->size.cy;
    info.Depth = 1;
    info.MipLevels = 1;
    info.Format = D3DFMT_A8R8G8B8;
    info.ResourceType = D3DRTYPE_TEXTURE;
    HRESULT hr = XuiAddTexture(name, rc->texture, &info, &link.added);
    HRESULT hp = SUCCEEDED(hr) ? XuiImageElementSetImagePath(image, name) : E_FAIL;
    Log("nxe: surface texture %S (%dx%d of %dx%d) for an image: %08X, ImagePath %08X", name, (int)rc->size.cx,
        (int)rc->size.cy, rc->allocWidth, rc->allocHeight, (unsigned)hr, (unsigned)hp);
    link.texture = SUCCEEDED(hr) ? rc->texture : NULL;
    if (FAILED(hr))
        link.added = NULL;
}

// --- The compositing path -------------------------------------------------------------
// Each shader on the path keeps a render context (9199: at its +130h).
std::map<HXUIOBJ, XUIRenderContext*> g_composites;
unsigned g_compositeDraws = 0;

}  // namespace

void NxeImageSurface(HXUIOBJ element, XUIMessage* msg)
{
    if (g_links.empty() || !g_imageClass)
        return;
    if (msg->dwMessage == XM_DESTROY)
    {
        std::map<HXUIOBJ, LinkedImage>::iterator it = g_images.find(element);
        if (it != g_images.end())
        {
            Unlink(it->second);
            g_images.erase(it);
        }
    }
    else if (msg->dwMessage == XM_RENDER && XuiDynamicCast(element, g_imageClass))
        ImageRender(element);
}

// 921A09E8 (element, render data, the shader farthest back), from the
// element's render start:
//   - the context's size is the element's grown by CompositeEdge on every
//     side (+2Ch, times 2.0 at 920075F4, added to width and height),
//     rounded up (924A6660); its context (921CC878, the shader's +130h);
//   - the element's transforms and the view kept (in the shader: +B0h,
//     +F0h, +70h);
//   - the view becomes the inverse of the element's full transform (921CA808)
//     times a translation by (CompositeEdge, CompositeEdge, 0) (921CA458,
//     921CA4E8), so the element draws inside the edge; the context selected
//     (921CC978); a flag (20000h at +ECh) marks the element as compositing.
// The element and its children then draw as they would, into the context.
// At its render end (921A0928 -> 92197520, while the flag is set):
//   - the first shader's context is unselected (921CB8E8); its size asked
//     for (921CB398 with 1) and its texture's size (921CB398 with 0) read;
//   - for each further shader, nearer the element (92189A88, the next
//     sibling): its own context of the same size (921CC878, selected), the
//     shader before it made current with the texture's size (92197360), the
//     transform and view the identity (921C0080, 921C00A8), the previous
//     context drawn into it (921CB0B0), unselected (921CB8E8); the previous
//     one let go (921CB870);
//   - the view put back (shader +70h), the element's transforms put back,
//     the DC's state restored (921BFF28);
//   - the last shader made current (92197360), the transform a translation
//     by (-CompositeEdge, -CompositeEdge, 0) times the element's full
//     transform, the last context drawn (921CB0B0), the transform back to the
//     element's (921C0080), the context let go.
// The render end then clears the effect as for one shader.
bool NxeCompositeRender(HXUIOBJ element, XUIMessage* msg, HXUIOBJ first, int count)
{
    XUIMessageRender* render = (XUIMessageRender*)msg->pvData;
    HXUIDC dc = render->hDC;
    float edge = NxeShaderCompositeEdge(first);
    float width = 0, height = 0;
    XuiElementGetBounds(element, &width, &height);
    SIZE size = { (LONG)ceilf(width + edge * 2.0f), (LONG)ceilf(height + edge * 2.0f) };
    if (size.cx <= 0 || size.cy <= 0)
        return false;
    XUIRenderContext*& rc = g_composites[first];
    if (!PrepareContext(dc, &rc, size))
        return false;
    D3DXMATRIX full, saved, inverse, shift, view;
    XuiElementGetFullXForm(element, &full);
    XuiRenderGetViewTransform(dc, &saved);
    D3DXMatrixInverse(&inverse, NULL, &full);
    D3DXMatrixTranslation(&shift, edge, edge, 0.0f);
    D3DXMatrixMultiply(&view, &inverse, &shift);
    XuiRenderSetViewTransform(dc, &view);
    if (FAILED(Xui::_XuiRenderSelectRenderContext(dc, rc)))
    {
        XuiRenderSetViewTransform(dc, &saved);
        return false;
    }
    XuiSendMessage(element, msg);

    // 92197520.
    Xui::_XuiRenderUnselectRenderContext(dc, rc);
    int texW = View(rc)->allocWidth, texH = View(rc)->allocHeight;
    XUIRenderContext* prev = rc;
    HXUIOBJ shader = first;
    D3DXMATRIX identity;
    D3DXMatrixIdentity(&identity);
    for (int i = 1; i < count; i++)
    {
        HXUIOBJ next = NULL;
        XuiElementGetNext(shader, &next);
        if (!next)
            break;
        XUIRenderContext*& rcNext = g_composites[next];
        if (!PrepareContext(dc, &rcNext, size) || FAILED(Xui::_XuiRenderSelectRenderContext(dc, rcNext)))
            break;
        NxeApplyShader(element, dc, shader, texW, texH);
        XuiRenderSetTransform(dc, &identity);
        XuiRenderSetViewTransform(dc, &identity);
        Xui::_XuiRenderFromRCToDC(dc, prev);
        Xui::_XuiRenderUnselectRenderContext(dc, rcNext);
        NxeClearShader();
        prev = rcNext;
        shader = next;
    }
    XuiRenderSetViewTransform(dc, &saved);
    XuiRenderRestoreState(dc);

    // The last draw happens inside the element's render (9199's render end),
    // so with its colour factor and blend mode: XuiElementBeginRender /
    // EndRender give it those.
    XUIRenderStruct rs;
    XuiElementBeginRender(element, render, &rs);
    NxeApplyShader(element, dc, shader, texW, texH);
    D3DXMATRIX back, m;
    D3DXMatrixTranslation(&back, -edge, -edge, 0.0f);
    D3DXMatrixMultiply(&m, &back, &full);
    XuiRenderSetTransform(dc, &m);
    Xui::_XuiRenderFromRCToDC(dc, prev);
    XuiRenderSetTransform(dc, &full);
    NxeClearShader();
    XuiElementEndRender(element, render, &rs);
    if (++g_compositeDraws == 1 || g_compositeDraws == 300)
        Log("nxe: %u elements drawn through the compositing path (%d shaders, %dx%d, edge %.1f)", g_compositeDraws,
            count, (int)size.cx, (int)size.cy, edge);
    return true;
}

void RegisterNxeSurfaceClasses()
{
    bool ok = RegisterStandInWithProc(kTextureSurface, SurfaceProc);
    g_surfaceClass = XuiFindClass(L"XuiTextureSurface");
    g_imageClass = XuiFindClass(L"XuiImage");
    Log("nxe: XuiTextureSurface %s", ok ? "registered" : "NOT registered");
    // The pack's "imagesurfaces" (tools/nxepak.py): "<package>#<scene>\t
    // <image Id>\t<surface Id>" a line.
    g_links.clear();
    const unsigned char* data = NULL;
    unsigned size = 0;
    if (ThemePackFile("imagesurfaces", &data, &size))
    {
        std::string text((const char*)data, size);
        size_t at = 0;
        while (at < text.size())
        {
            size_t end = text.find('\n', at);
            if (end == std::string::npos)
                end = text.size();
            std::string line = text.substr(at, end - at);
            at = end + 1;
            size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
            if (b == std::string::npos)
                continue;
            std::string image = line.substr(a + 1, b - a - 1), surface = line.substr(b + 1);
            ImageLink link = { std::wstring(image.begin(), image.end()), std::wstring(surface.begin(), surface.end()) };
            g_links.push_back(link);
        }
    }
    Log("nxe: %u images linked to texture surfaces in the pack", (unsigned)g_links.size());
}
