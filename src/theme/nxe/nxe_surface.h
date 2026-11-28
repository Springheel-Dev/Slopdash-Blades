// 9199's drawing into textures, rebuilt: XuiTextureSurface, an XuiImage's
// TextureSurfaceElement and XuiShader's compositing path (more than one
// shader before an element, or ForceComposite). Addresses are in the user's
// 2.0.9199 dash.xex, as in nxe_xui.cpp; the notes are docs/nxe/fx_notes.md.
//
// 9199's XUI does all three with its render contexts (a render target and the
// texture it resolves to): 921CC878 creates one, 921CC978 selects it,
// 921CB8E8 unselects it (resolving it), 921CB0B0 draws it, 921CB870 lets it
// go. The XDK's XUI has the same render contexts in xuirender.lib, used by
// its own XuiElement::RenderToTexture, which follows the same steps as 9199's
// XuiTextureSurface (921AA220); they're used here.
#pragma once

#include <xtl.h>
#include <xui.h>

// Registers XuiTextureSurface (with its proc) and reads the pack's
// "imagesurfaces" entry (tools/nxepak.py). Called from RegisterNxeXuiClasses.
void RegisterNxeSurfaceClasses();

// Called from nxe_xui.cpp's message filter on XM_RENDER:
// - an element with its shaders, when 9199 takes the compositing path
//   (921A6A68 -> 921A09E8; 921A0928 -> 92197520). `first` is the shader
//   farthest back, `count` how many there are. Returns false if it couldn't
//   (the element then draws as it is).
bool NxeCompositeRender(HXUIOBJ element, XUIMessage* msg, HXUIOBJ first, int count);
// - for every element's XM_RENDER and XM_DESTROY: an XuiImage linked to a
//   surface gets the surface's texture as its image (921A5288).
void NxeImageSurface(HXUIOBJ element, XUIMessage* msg);

// From nxe_xui.cpp, for the compositing path: the shaders before an element
// (92189B00 while the class is 928070A8, 921A70C0-921A711C), and 9199's
// 92197360, which makes a shader's effect current for what's drawn next.
// `texW` / `texH` are its last two constants (ControlSize's z and w).
HXUIOBJ NxeShaderBefore(HXUIOBJ element, int* count, bool* force);
float NxeShaderCompositeEdge(HXUIOBJ shader);
bool NxeApplyShader(HXUIOBJ element, HXUIDC dc, HXUIOBJ shader, int texW, int texH);
// 921A0928's 921CB400(0) and 921CB430(0, 0): no effect, no shader texture.
void NxeClearShader();
// While a surface draws its children, no effect is current (921AA220 starts
// them with 921A6A68's 4th argument 0); these put it aside and back.
IDirect3DPixelShader9* NxeSuspendShader();
void NxeResumeShader(IDirect3DPixelShader9* effect);
