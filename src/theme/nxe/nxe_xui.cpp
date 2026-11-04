// 9199's own XUI classes, rebuilt (see nxe_xui.h). Addresses are in the user's
// 2.0.9199 dash.xex (load address 92000000), read 2026-11-04 with the XDK's
// own disassembler (dumpbin /disasm on the decrypted image, its sections'
// raw offsets set to their addresses).

#include "theme/nxe/nxe_xui.h"

#include <xtl.h>
#include <xui.h>
#include <xuiapp.h>
#include <d3dx9.h>

#include "platform/log.h"
#include "platform/stand_ins.h"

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

}  // namespace

void RegisterNxeXuiClasses()
{
    bool ok = RegisterStandInWithProc(kPerspectiveScene, PerspectiveProc);
    Log("nxe: XuiPerspectiveScene %s", ok ? "registered" : "NOT registered (already there, or no slot)");
    ok = RegisterStandIns(&kVariable, 1) == 1;
    Log("nxe: XuiVariable %s", ok ? "registered" : "NOT registered");
}
