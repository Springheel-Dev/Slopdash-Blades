// 9199's own XUI classes, rebuilt (see nxe_xui.h). Addresses are in the user's
// 2.0.9199 dash.xex (load address 92000000), read 2026-11-04 with the XDK's
// own disassembler (dumpbin /disasm on the decrypted image, its sections'
// raw offsets set to their addresses).

#include "theme/nxe/nxe_xui.h"

#include <xtl.h>
#include <xui.h>
#include <xuiapp.h>
#include <d3dx9.h>

#include <map>
#include <string>

#include "platform/log.h"
#include "platform/resources.h"
#include "platform/stand_ins.h"
#include "theme/nxe/nxe_surface.h"

namespace {

// --- XuiPerspectiveScene -----------------------------------------------------
// Registered at 92185FD0 on XuiScene. Its properties (GetPropDef 9217F508):
// ProjectionScale, ProjectionCenterU, ProjectionCenterV, all floats. Its
// instance (CreateInstance 9217D338) starts them at 1, 0.5 and 0.5 (the
// constants at 9200269C and 92003260).
const StandInInfo kPerspectiveScene = { L"XuiPerspectiveScene", L"XuiScene", 3,
                                        { XUI_EPT_FLOAT, XUI_EPT_FLOAT, XUI_EPT_FLOAT } };

float FloatProp(const XUIElementPropVal* vals, const bool* set, int i, float fallback)
{
    return set[i] && vals[i].type == XUI_EPT_FLOAT ? vals[i].fVal : fallback;
}

// Its object proc (92179870) hands every message to 9219E788, which acts on
// XM_RENDER only (the message number at +4 must be 0):
//   - the scene's size (92291128, XuiElementGetBounds) gives the centre,
//     (CenterU * width, CenterV * height, 0);
//   - that point goes through the scene's full transform (92189C18: the
//     element's cached matrix at +A0h, its own times its parent's, 92197B28)
//     and then the DC's view transform (DC slot 60h, 921C00D0: the slot the
//     XDK's XuiRenderGetViewTransform calls);
//   - a matrix is built: a translation to that point (921CA458), an identity
//     whose row 2, column 3 (_34) is ProjectionScale * 0.001 (9219E858-
//     9219E960; 0.001 at 9200DAC4), and the translation back: T(-c) P T(c)
//     (921CA4E8 multiplies);
//   - it's set on the DC through slot 64h (921C00F8), the scene is drawn by
//     its base class (92178EB0 gets the base object: it clears the result
//     and looks the handle up, as the XDK's XuiGetBaseObject does; 9217FBF8
//     sends it the message, clearing bHandled first, as XuiSendMessage
//     does), and slot 64h gets back what slot 68h (921C0120) held before.
//     The message is marked handled (9219E7BC).
// Slots 64h and 68h are a set / get pair 9199's XUI has and the XDK's doesn't
// (the XDK's DC thunks run 54h SetTransform, 5Ch SetViewTransform, 60h
// GetViewTransform, then 20h SelectBrushEx; 9199's run 54h, 5Ch, 60h, 64h,
// 68h, 20h). The centre is taken through the view transform before it's
// used, so the matrix works on points after the view transform: here it's
// applied as view x M through the view transform the XDK's XUI has.
// Slot 64h is replaced, not multiplied, by a perspective scene inside another
// (DashBkgnd holds AuraScene, both perspective scenes): so the view without
// any perspective is kept while one is drawing, and each works from that.
D3DXMATRIX g_plainView;
int g_perspectiveDepth = 0;
// The scenes being drawn now. If XUI hands this handler a handle whose base
// object is this class again (a stand-in built on XuiPerspectiveScene), the
// message comes back here: it's passed on then, to the base class.
HXUIOBJ g_drawing[16];

HRESULT PerspectiveProc(HXUIOBJ obj, XUIMessage* msg, const XUIElementPropVal* vals, const bool* set)
{
    if (msg->dwMessage != XM_RENDER)
        return S_OK;
    for (int i = 0; i < g_perspectiveDepth && i < 16; i++)
        if (g_drawing[i] == obj)
            return S_OK;
    if (g_perspectiveDepth >= 16)
        return S_OK;
    XUIMessageRender* render = (XUIMessageRender*)msg->pvData;
    HXUIDC dc = render->hDC;
    float width = 0, height = 0;
    XuiElementGetBounds(obj, &width, &height);
    D3DXMATRIX full, current;
    XuiElementGetFullXForm(obj, &full);
    XuiRenderGetViewTransform(dc, &current);
    if (g_perspectiveDepth == 0)
        g_plainView = current;
    D3DXMATRIX view = g_plainView;
    D3DXVECTOR3 centre(FloatProp(vals, set, 1, 0.5f) * width, FloatProp(vals, set, 2, 0.5f) * height, 0.0f);
    D3DXVec3TransformCoord(&centre, &centre, &full);
    D3DXVec3TransformCoord(&centre, &centre, &view);
    D3DXMATRIX to, projection, back, m;
    D3DXMatrixTranslation(&to, -centre.x, -centre.y, 0.0f);
    D3DXMatrixIdentity(&projection);
    projection._34 = FloatProp(vals, set, 0, 1.0f) * 0.001f;
    D3DXMatrixTranslation(&back, centre.x, centre.y, 0.0f);
    D3DXMatrixMultiply(&m, &to, &projection);
    D3DXMatrixMultiply(&m, &m, &back);
    D3DXMATRIX perspective;
    D3DXMatrixMultiply(&perspective, &view, &m);
    XuiRenderSetViewTransform(dc, &perspective);
    g_drawing[g_perspectiveDepth++] = obj;
    HXUIOBJ base = NULL;
    XuiGetBaseObject(obj, &base);
    if (base)
        XuiSendMessage(base, msg);
    g_perspectiveDepth--;
    XuiRenderSetViewTransform(dc, &current);
    msg->bHandled = TRUE;
    return S_OK;
}

// --- XuiVariable --------------------------------------------------------------
// Registered at 921863D0 on XuiElement. Its properties (GetPropDef 92184168):
// Id (string), VectorVariable (vector), FloatVariable (float),
// IntegerVariable (integer). Its object proc is 92436568, "li r3, 0; blr": it
// handles no message and draws nothing. It only holds values, which the
// scenes' timelines animate (controlp's Variables.xur, 40 of them) for code to
// read. Its instance (CreateInstance 9217D638, constructor 9217BEB8) starts
// Id empty, the vector (0, 0, 0) (9218E288), the float 0 (920026E0) and the
// integer 0: what a reader takes for a value the scene doesn't set.
const StandInInfo kVariable = { L"XuiVariable", L"XuiElement", 4,
                                { XUI_EPT_STRING, XUI_EPT_VECTOR, XUI_EPT_FLOAT, XUI_EPT_INTEGER } };

// --- XuiShader ------------------------------------------------------------------
// Registered at 92186310 on XuiElement. Its properties (GetPropDef 92183C90,
// instance offsets in brackets): Id [4], ShaderFile [8], TextureFileName [C],
// TextureSurfaceElement [10] (strings); WrapX [20], WrapY [24], BrushFlags
// [28] (unsigned); CompositeEdge [2C] (float); ForceComposite [30] (bool);
// EffectParams1-5 [34, 40, 4C, 58, 64] (vectors).
const StandInInfo kShader = { L"XuiShader", L"XuiElement", 14,
                              { XUI_EPT_STRING, XUI_EPT_STRING, XUI_EPT_STRING, XUI_EPT_STRING, XUI_EPT_UNSIGNED,
                                XUI_EPT_UNSIGNED, XUI_EPT_UNSIGNED, XUI_EPT_FLOAT, XUI_EPT_BOOL, XUI_EPT_VECTOR,
                                XUI_EPT_VECTOR, XUI_EPT_VECTOR, XUI_EPT_VECTOR, XUI_EPT_VECTOR } };
enum { kShaderFile = 1, kShaderTexture = 2, kShaderSurface = 3, kShaderWrapX = 4, kShaderWrapY = 5, kShaderBrushFlags = 6,
       kShaderCompositeEdge = 7, kShaderForceComposite = 8, kShaderParams1 = 9 };

// The shader draws nothing of its own. Its object proc (921798B0 -> 921A05D0)
// on XM_RENDER only (re)loads its effect and texture when flagged and marks
// the message handled (921A06C8-921A06FC). What it does is done to the
// element after it (below, ShaderFilter).
HRESULT ShaderProc(HXUIOBJ, XUIMessage* msg, const XUIElementPropVal*, const bool*)
{
    if (msg->dwMessage == XM_RENDER)
        msg->bHandled = TRUE;
    return S_OK;
}

// Its effect: the ShaderFile's "UXFX" file (92195B30: magic 55584658h,
// version 1, then a count of sections, each a 4-byte tag, offset and size)
// gives the section tagged "XB" (5842h << 16), a compiled Xenon shader, made
// into the effect's pixel shader (921CC408 -> the cache at 92809DA4, keyed by
// the file). Kept here per file, for the run.
std::map<std::wstring, IDirect3DPixelShader9*> g_effects;

unsigned Be32(const unsigned char* p)
{
    return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
}

// A file named by a shader, found as 9199 finds it: beside the scene
// (9219B328 joins a base path and the name). The XDK's XUI keeps a base path
// on the scene, not on every element (test 2: the shader's own gave nothing),
// so the nearest ancestor's is used.
std::wstring ShaderLocator(HXUIOBJ shader, LPCWSTR name, LPCWSTR* basePathOut)
{
    LPCWSTR basePath = NULL;
    for (HXUIOBJ o = shader; o && !(basePath && *basePath);)
    {
        basePath = XuiElementGetBasePath(o);
        HXUIOBJ parent = NULL;
        XuiElementGetParent(o, &parent);
        o = parent;
    }
    if (basePathOut)
        *basePathOut = basePath;
    return std::wstring(basePath ? basePath : L"") + name;
}

IDirect3DPixelShader9* ShaderEffect(HXUIOBJ shader, HXUIDC dc)
{
    const XUIElementPropVal* file = StandInProperty(shader, L"XuiShader", kShaderFile);
    if (!file || file->type != XUI_EPT_STRING || !file->szVal || !*file->szVal)
        return NULL;
    LPCWSTR basePath = NULL;
    std::wstring locator = ShaderLocator(shader, file->szVal, &basePath);
    std::map<std::wstring, IDirect3DPixelShader9*>::iterator it = g_effects.find(locator);
    if (it != g_effects.end())
        return it->second;
    IDirect3DPixelShader9* ps = NULL;
    std::wstring resolved;
    const unsigned char* data = NULL;
    unsigned size = 0;
    if (!ResolveLocator(locator.c_str(), resolved))
        resolved = locator;
    if (!LocatorBytes(resolved.c_str(), &data, &size) && !PackageFileBytes(file->szVal, &data, &size))
        Log("nxe: shader %S: not found (base path %S, locator %S)", file->szVal, basePath ? basePath : L"(none)",
            resolved.c_str());
    else if (size < 12 || memcmp(data, "UXFX", 4) != 0 || Be32(data + 4) != 1)
        Log("nxe: shader %S: not a UXFX version 1 file (%u bytes)", file->szVal, size);
    else
    {
        unsigned count = Be32(data + 8);
        for (unsigned i = 0; i < count && 12 + 12 * i + 12 <= size; i++)
        {
            const unsigned char* s = data + 12 + 12 * i;
            if (Be32(s) != 0x58420000)
                continue;
            unsigned off = Be32(s + 4), len = Be32(s + 8);
            if (off + len > size || len < 4)
                break;
            IDirect3DDevice9* device = NULL;
            if (SUCCEEDED(XuiRenderGetDevice(dc, &device)) && device)
            {
                // An aligned copy, kept for the run (the file can sit at any
                // offset in its package).
                DWORD* code = (DWORD*)XPhysicalAlloc((len + 3) & ~3u, MAXULONG_PTR, 0, PAGE_READWRITE);
                HRESULT hr = E_OUTOFMEMORY;
                if (code)
                {
                    memcpy(code, data + off, len);
                    hr = device->CreatePixelShader(code, &ps);
                }
                Log("nxe: shader %S: XB section %u bytes: %08X", file->szVal, len, (unsigned)hr);
                if (FAILED(hr))
                    ps = NULL;
            }
            break;
        }
    }
    g_effects[locator] = ps;
    return ps;
}

// The shader's own texture: TextureFileName, loaded beside the scene as the
// effect is (921A0560: 9219B328 joins the base path and the name, 921C2850
// makes a texture brush of it, kept at +148h). The XDK's
// XuiCreateTextureBrush is that call. Kept here per file, for the run.
std::map<std::wstring, HXUIBRUSH> g_textures;

HXUIBRUSH ShaderTexture(HXUIOBJ shader)
{
    const XUIElementPropVal* file = StandInProperty(shader, L"XuiShader", kShaderTexture);
    if (!file || file->type != XUI_EPT_STRING || !file->szVal || !*file->szVal)
        return NULL;
    std::wstring locator = ShaderLocator(shader, file->szVal, NULL);
    std::map<std::wstring, HXUIBRUSH>::iterator it = g_textures.find(locator);
    if (it != g_textures.end())
        return it->second;
    std::wstring resolved;
    if (!ResolveLocator(locator.c_str(), resolved))
        resolved = locator;
    HXUIBRUSH brush = NULL;
    HRESULT hr = XuiCreateTextureBrush(resolved.c_str(), &brush);
    Log("nxe: shader texture %S (%S): %08X", file->szVal, resolved.c_str(), (unsigned)hr);
    if (FAILED(hr))
        brush = NULL;
    g_textures[locator] = brush;
    return brush;
}

unsigned UnsignedProp(HXUIOBJ shader, int index)
{
    const XUIElementPropVal* v = StandInProperty(shader, L"XuiShader", index);
    return v && v->type == XUI_EPT_UNSIGNED ? v->uVal : 0;
}

// --- Drawing an element through a shader ------------------------------------------
// 9199's element drawing (921A6A68, from every element's render start,
// 921A7188, with its 4th argument set by 9218B1D0) walks the element's
// previous siblings (92189B00: +24h, the XDK's XuiElementGetPrev) while they
// are XuiShaders (class handle 928070A8), counting them (921A70C0-921A711C).
// One shader with ForceComposite off (shader +30h) takes 92197360:
//   - the effect becomes the renderer's current one (921CB400 -> 92809D88),
//     which its pixel shader choice (921BDBA8) then uses in place of its own
//     (the device's slot 40h, IXuiDevice::SetPixelShader);
//   - the shader's texture goes on sampler 1 (921CB430, below) with
//     ((WrapY << 2) | WrapX) & 0Fh | BrushFlags;
//   - eight constants go to the pixel shader from register 10 (921CB5D8 ->
//     92167938 with 10): the element's Position (+2C), (Width, Height, a, b)
//     (+C, +10), its Scale (+38), then EffectParams1-5, each with w 0. a and
//     b are 92197360's last two arguments: 0 here, the render context's
//     texture size on the compositing path (92197520).
// The element then draws as it would; at its render end (921A0928) the
// effect is cleared (921CB400(0), 921CB430(0, 0)).
// More than one shader, or ForceComposite, takes the compositing path
// (921A09E8, nxe_surface.cpp).
//
// The XDK's XUI has no current-effect slot. Here its device's
// SetPixelShader (XuiRenderGetXuiDevice; the same IXuiDevice slot) is
// wrapped: while an effect is current, the shader set is the effect's.
typedef HRESULT (STDMETHODCALLTYPE* SetPixelShaderFn)(IXuiDevice*, IDirect3DPixelShader9*);
enum { kSetPixelShaderSlot = 16 };     // IXuiDevice: AddRef, Release, ..., SetVertexShader, SetPixelShader
IXuiDevice* g_xuiDevice = NULL;
void* g_deviceVtbl[64];
SetPixelShaderFn g_setPixelShader = NULL;
IDirect3DPixelShader9* g_effect = NULL;         // the current effect's pixel shader
IDirect3DPixelShader9* g_xuiShader = NULL;      // the last one XUI asked for
HXUIOBJ g_shaded = NULL;                        // the element drawing through it
HXUICLASS g_shaderClass = NULL;
PFN_MESSAGE_FILTER g_prevFilter = NULL;

// For the first console test: whether XUI sets its pixel shader through the
// device at all, and whether it does so while an effect is current.
unsigned g_wrappedCalls = 0, g_substituted = 0, g_effectDraws = 0;

HRESULT STDMETHODCALLTYPE WrappedSetPixelShader(IXuiDevice* self, IDirect3DPixelShader9* shader)
{
    if (++g_wrappedCalls == 1 || g_wrappedCalls == 1000)
        Log("nxe: XUI's SetPixelShader called (%u calls; %u during an effect; %u elements drawn through one)",
            g_wrappedCalls, g_substituted, g_effectDraws);
    if (g_effect)
        g_substituted++;
    g_xuiShader = shader;
    return g_setPixelShader(self, g_effect ? g_effect : shader);
}

void HookDevice(HXUIDC dc)
{
    if (g_xuiDevice)
        return;
    IXuiDevice* device = NULL;
    if (FAILED(XuiRenderGetXuiDevice(dc, &device)) || !device)
        return;
    void** vtbl = *(void***)device;
    memcpy(g_deviceVtbl, vtbl, sizeof(g_deviceVtbl));
    g_setPixelShader = (SetPixelShaderFn)vtbl[kSetPixelShaderSlot];
    g_deviceVtbl[kSetPixelShaderSlot] = (void*)WrappedSetPixelShader;
    *(void***)device = g_deviceVtbl;
    g_xuiDevice = device;
    Log("nxe: XUI's device: SetPixelShader wrapped for 9199's shaders");
}

// 921CB430 (dc, the shader's brush, flags): the brush's D3D texture on
// sampler 1 (921B1100 is XuiBrushGetTexture, then IXuiTexture::
// GetD3D9Texture; 9215CFA8 is the device's SetTexture), then sampler 1's
// MINFILTER (14h) linear unless flags & 10h (921BE6A0), MAGFILTER (10h)
// linear unless flags & 20h (921BE6B0), ADDRESSU (0) and ADDRESSV (4) from
// flags & 3 and (flags >> 2) & 3 through the table at 920103E8 (0, 1, 2, 3:
// D3DTADDRESS_WRAP, MIRROR, CLAMP, MIRRORONCE; 921BE670, 921BE688). These are
// XUI's brush flags (xuirender.h: XUI_TEXTURE_U_*, V_*, MIN_POINT 16,
// MAG_POINT 32). With no brush, only the texture is cleared.
void ShaderSampler(HXUIBRUSH brush, DWORD flags)
{
    IXuiTexture* texture = NULL;
    if (brush && SUCCEEDED(XuiBrushGetTexture(brush, &texture)) && texture)
    {
        g_xuiDevice->SetTexture(1, texture->GetD3D9Texture());
        texture->Release();
        static const DWORD kAddress[4] = { D3DTADDRESS_WRAP, D3DTADDRESS_MIRROR, D3DTADDRESS_CLAMP,
                                           D3DTADDRESS_MIRRORONCE };
        g_xuiDevice->SetSamplerState(1, D3DSAMP_MINFILTER, (flags & 16) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
        g_xuiDevice->SetSamplerState(1, D3DSAMP_MAGFILTER, (flags & 32) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
        g_xuiDevice->SetSamplerState(1, D3DSAMP_ADDRESSU, kAddress[flags & 3]);
        g_xuiDevice->SetSamplerState(1, D3DSAMP_ADDRESSV, kAddress[(flags >> 2) & 3]);
    }
    else
        g_xuiDevice->SetTexture(1, NULL);
}

void SetEffect(IDirect3DPixelShader9* effect, HXUIOBJ element, HXUIOBJ shader, int texW, int texH)
{
    D3DXVECTOR3 position(0, 0, 0), scale(1, 1, 1);
    float width = 0, height = 0;
    XuiElementGetPosition(element, &position);
    XuiElementGetScale(element, &scale);
    XuiElementGetBounds(element, &width, &height);
    float c[8][4] = { { position.x, position.y, position.z, 0 }, { width, height, (float)texW, (float)texH },
                      { scale.x, scale.y, scale.z, 0 } };
    for (int i = 0; i < 5; i++)
    {
        const XUIElementPropVal* v = StandInProperty(shader, L"XuiShader", kShaderParams1 + i);
        bool ok = v && v->type == XUI_EPT_VECTOR;
        c[3 + i][0] = ok ? v->vecVal.x : 0;
        c[3 + i][1] = ok ? v->vecVal.y : 0;
        c[3 + i][2] = ok ? v->vecVal.z : 0;
        c[3 + i][3] = 0;
    }
    g_xuiDevice->SetPixelShaderConstantF(10, &c[0][0], 8);
    DWORD flags = (((UnsignedProp(shader, kShaderWrapY) << 2) | UnsignedProp(shader, kShaderWrapX)) & 0xF) |
                  UnsignedProp(shader, kShaderBrushFlags);
    ShaderSampler(ShaderTexture(shader), flags);
    g_effect = effect;
    g_setPixelShader(g_xuiDevice, effect);
}

void ClearEffect()
{
    g_effect = NULL;
    if (g_xuiDevice)
    {
        g_xuiDevice->SetTexture(1, NULL);
        g_setPixelShader(g_xuiDevice, g_xuiShader);
    }
}

// The shaders before an element, if any (see above): the one farthest back,
// how many, and whether that one has ForceComposite set (921A713C reads the
// farthest one's +30h).
HXUIOBJ ShaderBefore(HXUIOBJ element, int* count, bool* force)
{
    *count = 0;
    *force = false;
    if (!g_shaderClass)
        return NULL;
    HXUIOBJ prev = NULL, last = NULL;
    XuiElementGetPrev(element, &prev);
    while (prev && XuiDynamicCast(prev, g_shaderClass))
    {
        last = prev;
        (*count)++;
        HXUIOBJ p = NULL;
        XuiElementGetPrev(prev, &p);
        prev = p;
    }
    if (!last)
        return NULL;
    const XUIElementPropVal* v = StandInProperty(last, L"XuiShader", kShaderForceComposite);
    *force = v && v->type == XUI_EPT_BOOL && v->bVal;
    return last;
}

HRESULT APIENTRY ShaderFilter(HXUIOBJ obj, XUIMessage* msg)
{
    if (msg->dwMessage == XM_DESTROY)
        NxeImageSurface(obj, msg);
    if (msg->dwMessage == XM_RENDER && obj != g_shaded)
    {
        NxeImageSurface(obj, msg);
        if (!g_effect)
        {
            int count = 0;
            bool force = false;
            HXUIOBJ shader = ShaderBefore(obj, &count, &force);
            if (shader)
            {
                XUIMessageRender* render = (XUIMessageRender*)msg->pvData;
                HookDevice(render->hDC);
                if (g_xuiDevice && (count > 1 || force))
                {
                    // 921A7164: the compositing path.
                    g_shaded = obj;
                    bool drawn = NxeCompositeRender(obj, msg, shader, count);
                    g_shaded = NULL;
                    if (drawn)
                    {
                        msg->bHandled = TRUE;
                        return S_OK;
                    }
                }
                else if (g_xuiDevice)
                {
                    IDirect3DPixelShader9* effect = ShaderEffect(shader, render->hDC);
                    if (effect)
                    {
                        SetEffect(effect, obj, shader, 0, 0);
                        if (++g_effectDraws == 1 || g_effectDraws == 500)
                            Log("nxe: %u elements drawn through a shader (XUI's SetPixelShader: %u calls, %u during one)",
                                g_effectDraws, g_wrappedCalls, g_substituted);
                        g_shaded = obj;
                        XuiSendMessage(obj, msg);
                        g_shaded = NULL;
                        ClearEffect();
                        msg->bHandled = TRUE;
                        return S_OK;
                    }
                }
            }
        }
    }
    return g_prevFilter ? g_prevFilter(obj, msg) : S_OK;
}

}  // namespace

void RegisterNxeXuiClasses()
{
    bool ok = RegisterStandInWithProc(kPerspectiveScene, PerspectiveProc);
    Log("nxe: XuiPerspectiveScene %s", ok ? "registered" : "NOT registered (already there, or no slot)");
    ok = RegisterStandIns(&kVariable, 1) == 1;
    Log("nxe: XuiVariable %s", ok ? "registered" : "NOT registered");
    ok = RegisterStandInWithProc(kShader, ShaderProc);
    g_shaderClass = XuiFindClass(L"XuiShader");
    g_prevFilter = XuiSetMessageFilter(ShaderFilter);
    Log("nxe: XuiShader %s", ok ? "registered" : "NOT registered");
    RegisterNxeSurfaceClasses();
}

// --- For nxe_surface.cpp (see nxe_surface.h) ------------------------------------------
HXUIOBJ NxeShaderBefore(HXUIOBJ element, int* count, bool* force)
{
    return ShaderBefore(element, count, force);
}

float NxeShaderCompositeEdge(HXUIOBJ shader)
{
    // CompositeEdge [2C], 0 unless set (the constructor, 9217BC98).
    const XUIElementPropVal* v = StandInProperty(shader, L"XuiShader", kShaderCompositeEdge);
    return v && v->type == XUI_EPT_FLOAT ? v->fVal : 0.0f;
}

// 92197360 (element, dc, shader, texW, texH): nothing if the shader isn't an
// XuiShader; else its effect, texture and constants (above).
bool NxeApplyShader(HXUIOBJ element, HXUIDC dc, HXUIOBJ shader, int texW, int texH)
{
    if (!shader || !g_shaderClass || !XuiDynamicCast(shader, g_shaderClass))
        return false;
    HookDevice(dc);
    IDirect3DPixelShader9* effect = g_xuiDevice ? ShaderEffect(shader, dc) : NULL;
    if (!effect)
        return false;
    SetEffect(effect, element, shader, texW, texH);
    g_effectDraws++;
    return true;
}

void NxeClearShader()
{
    ClearEffect();
}

IDirect3DPixelShader9* NxeSuspendShader()
{
    IDirect3DPixelShader9* effect = g_effect;
    if (effect)
    {
        g_effect = NULL;
        g_setPixelShader(g_xuiDevice, g_xuiShader);
    }
    return effect;
}

void NxeResumeShader(IDirect3DPixelShader9* effect)
{
    if (effect && g_xuiDevice)
    {
        g_effect = effect;
        g_setPixelShader(g_xuiDevice, effect);
    }
}
