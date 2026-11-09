// SlopDash's loader: a tiny title DashLaunch starts as the Default. It puts a
// "Loading SlopDash" screen up at once, asks the system to keep that picture on
// the screen (PersistDisplay), then launches SlopDash.xex from its own folder,
// so the screen isn't black while SlopDash itself is being started.

#include <xtl.h>
#include <stdio.h>
#include "text_image.h"
#include "shaders_vs.h"
#include "shaders_ps_colour.h"
#include "shaders_ps_text.h"

struct Vertex
{
    float x, y, z;
    D3DCOLOR colour;
    float u, v;
};

static float g_w, g_h;

// Each step to game:\SlopDashLoader.log, written straight through, so a crash
// still leaves the step it got to.
static void Step(const char* what, HRESULT hr = S_OK)
{
    HANDLE f = CreateFileA("game:\\SlopDashLoader.log", FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                           FILE_FLAG_WRITE_THROUGH, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    SetFilePointer(f, 0, NULL, FILE_END);
    char line[128];
    int n = _snprintf_s(line, sizeof(line), _TRUNCATE, "[%u] %s: %08X\r\n", GetTickCount(), what, (unsigned)hr);
    DWORD done = 0;
    if (n > 0)
        WriteFile(f, line, (DWORD)n, &done, NULL);
    CloseHandle(f);
}

// A screen-pixel rectangle as a strip of two triangles, a colour at its top and bottom.
static void Rect(D3DDevice* dev, float x0, float y0, float x1, float y1, D3DCOLOR top, D3DCOLOR bottom)
{
    float l = x0 / g_w * 2 - 1, r = x1 / g_w * 2 - 1, t = 1 - y0 / g_h * 2, b = 1 - y1 / g_h * 2;
    Vertex v[4] = {
        { l, t, 0, top, 0, 0 },
        { r, t, 0, top, 1, 0 },
        { l, b, 0, bottom, 0, 1 },
        { r, b, 0, bottom, 1, 1 },
    };
    dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(Vertex));
}

static void Draw(D3DDevice* dev, D3DVertexShader* vs, D3DPixelShader* psColour, D3DPixelShader* psText,
                 D3DTexture* text)
{
    dev->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    dev->BeginScene();
    dev->SetVertexShader(vs);
    dev->SetPixelShader(psColour);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    // A silver backdrop and a green blade across the middle.
    Rect(dev, 0, 0, g_w, g_h, D3DCOLOR_XRGB(232, 234, 236), D3DCOLOR_XRGB(176, 180, 184));
    float bx0 = g_w * 0.18f, bx1 = g_w * 0.82f, by0 = g_h * 0.36f, by1 = g_h * 0.64f;
    Rect(dev, bx0 + 6, by0 + 8, bx1 + 6, by1 + 8, D3DCOLOR_XRGB(150, 154, 158), D3DCOLOR_XRGB(140, 144, 148));
    Rect(dev, bx0, by0, bx1, by1, D3DCOLOR_XRGB(118, 208, 70), D3DCOLOR_XRGB(58, 152, 32));
    // The words, with a soft dark shadow under them.
    float tw = (float)kTextW * g_h / 720.0f, th = (float)kTextH * g_h / 720.0f;
    float tx = (g_w - tw) / 2, ty = (by0 + by1 - th) / 2;
    dev->SetPixelShader(psText);
    dev->SetTexture(0, text);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    Rect(dev, tx + 2, ty + 3, tx + tw + 2, ty + th + 3, D3DCOLOR_ARGB(140, 30, 80, 14), D3DCOLOR_ARGB(140, 30, 80, 14));
    Rect(dev, tx, ty, tx + tw, ty + th, D3DCOLOR_XRGB(255, 255, 255), D3DCOLOR_XRGB(255, 255, 255));
    dev->EndScene();
    dev->Present(NULL, NULL, NULL, NULL);
}

void __cdecl main()
{
    XVIDEO_MODE mode;
    ZeroMemory(&mode, sizeof(mode));
    XGetVideoMode(&mode);
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp, sizeof(pp));
    pp.BackBufferWidth = mode.fIsWideScreen ? 1280 : 640;
    pp.BackBufferHeight = mode.fIsWideScreen ? 720 : 480;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.FrontBufferFormat = D3DFMT_LE_X8R8G8B8;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    pp.BackBufferCount = 1;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    g_w = (float)pp.BackBufferWidth;
    g_h = (float)pp.BackBufferHeight;

    Step("=== loader started");
    D3DDevice* dev = NULL;
    HRESULT hr = Direct3D_CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev);
    Step("device", hr);
    if (SUCCEEDED(hr))
    {
        static const D3DVERTEXELEMENT9 kDecl[] = {
            { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            D3DDECL_END()
        };
        D3DVertexDeclaration* decl = NULL;
        D3DVertexShader* vs = NULL;
        D3DPixelShader* psColour = NULL;
        D3DPixelShader* psText = NULL;
        D3DTexture* text = NULL;
        dev->CreateVertexDeclaration(kDecl, &decl);
        dev->CreateVertexShader((const DWORD*)g_xvs_VS, &vs);
        dev->CreatePixelShader((const DWORD*)g_xps_PSColour, &psColour);
        dev->CreatePixelShader((const DWORD*)g_xps_PSText, &psText);
        if (SUCCEEDED(dev->CreateTexture(kTextW, kTextH, 1, 0, D3DFMT_LIN_L8, 0, &text, NULL)))
        {
            D3DLOCKED_RECT lr;
            if (SUCCEEDED(text->LockRect(0, &lr, NULL, 0)))
            {
                for (unsigned y = 0; y < kTextH; y++)
                    memcpy((BYTE*)lr.pBits + y * lr.Pitch, kText + y * kTextW, kTextW);
                text->UnlockRect(0);
            }
        }
        Step("shaders and text made", (vs && psColour && psText && text && decl) ? S_OK : E_FAIL);
        dev->SetVertexDeclaration(decl);
        if (vs && psColour && psText && text)
        {
            // Twice, so the picture is on the front buffer whatever the swap.
            Draw(dev, vs, psColour, psText, text);
            Draw(dev, vs, psColour, psText, text);
            dev->BlockUntilIdle();
            Step("drawn");
            D3DTexture* front = NULL;
            if (SUCCEEDED(dev->GetFrontBuffer(&front)) && front)
            {
                Step("persist", dev->PersistDisplay(front, NULL));
                front->Release();
            }
        }
        // XLaunchNewImage can't be called from the thread that owns the device
        // (the XDK's XLaunchNewImage page): everything is let go of first. The
        // persisted picture stays on the screen through the device's end.
        dev->SetTexture(0, NULL);
        dev->SetVertexShader(NULL);
        dev->SetPixelShader(NULL);
        dev->SetVertexDeclaration(NULL);
        if (text) text->Release();
        if (psText) psText->Release();
        if (psColour) psColour->Release();
        if (vs) vs->Release();
        if (decl) decl->Release();
        dev->BlockUntilIdle();
        dev->Release();
        Step("device released");
    }
    Step("launching SlopDash");
    XLaunchNewImage("game:\\SlopDash.xex", 0);     // (doesn't return)
}
