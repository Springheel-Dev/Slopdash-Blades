// The NXE channel strip, rebuilt from 9199's code (see nxe_strip.h). Addresses
// are in the user's 2.0.9199 dash.xex (load address 92000000), read 2026-11-04
// with the XDK's own disassembler (dumpbin /disasm on the decrypted image).
// docs/nxe/strip_notes.md has the instance layouts and the reading of each
// function; the comments here give the address each step comes from.
//
// Floats that 9199 keeps as constants are written as their bit patterns from
// its image (Bits()), so they are the same values, not decimal look-alikes.

#include "theme/nxe/nxe_strip.h"

#include <xtl.h>
#include <xui.h>
#include <xuiapp.h>
#include <d3dx9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "platform/log.h"
#include "platform/resources.h"
#include "platform/settings.h"
#include "platform/stand_ins.h"

namespace nxe {

namespace {

float Bits(unsigned u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}

// 9199's float constants, by where they sit in its image.
const float k0 = 0.0f;                             // 920026E0
const float k1 = 1.0f;                             // 9200269C
const float kHalf = 0.5f;                          // 92003260
inline float kMinus1() { return Bits(0xBF800000); }        // 92007648
inline float kMoveBoost() { return Bits(0x3FE00000); }     // 920687C0: 1.75
inline float kTwoOverPi() { return Bits(0x3F22F983); }     // 920B03E8
inline float kHalfPi() { return Bits(0x3FC90FDB); }        // 92060044
inline float kMinusHalfPi() { return Bits(0xBFC90FDB); }   // 920B0E40
inline float kFoldScale() { return Bits(0x4082B0B5); }     // 920B0E3C: 1.3 pi
inline float kFoldStep() { return Bits(0x3EA0D97C); }      // 920B0E38: pi / 10
inline float kTiny() { return Bits(0x35800000); }          // 92007650
inline float kQuarter() { return Bits(0x3E800000); }       // 920074CC
inline float kFour() { return Bits(0x40800000); }          // 920074D8
inline float kTwo() { return Bits(0x40000000); }           // 920075F4
inline float kFive() { return Bits(0x40A00000); }          // 920075E8
inline float kMilli() { return Bits(0x3A83126F); }         // 9200DAC4: 0.001

// --- XUI helpers -------------------------------------------------------------------

HXUIOBJ Child(HXUIOBJ obj, LPCWSTR id)
{
    HXUIOBJ h = NULL;
    if (obj)
        XuiElementGetChildById(obj, id, &h);
    return h;
}

HXUIOBJ Parent(HXUIOBJ obj)
{
    HXUIOBJ h = NULL;
    if (obj)
        XuiElementGetParent(obj, &h);
    return h;
}

HXUIOBJ Prev(HXUIOBJ obj)
{
    HXUIOBJ h = NULL;
    if (obj)
        XuiElementGetPrev(obj, &h);
    return h;
}

void PlaceAt(HXUIOBJ h, float x, float y, float z)
{
    D3DXVECTOR3 v(x, y, z);
    if (h)
        XuiElementSetPosition(h, &v);
}

// The XuiVariable values 9199 reads (9218A698 float +14, 9218A6F0 integer +18,
// 9218CD98 vector +8): a variable that's unset, or no variable, reads as the
// caller's starting value, 0 (each caller clears it first).
float VarFloat(HXUIOBJ v)
{
    const XUIElementPropVal* p = v ? StandInProperty(v, L"XuiVariable", 2) : NULL;
    return p && p->type == XUI_EPT_FLOAT ? p->fVal : 0.0f;
}

int VarInt(HXUIOBJ v)
{
    const XUIElementPropVal* p = v ? StandInProperty(v, L"XuiVariable", 3) : NULL;
    return p && p->type == XUI_EPT_INTEGER ? p->nVal : 0;
}

D3DXVECTOR3 VarVector(HXUIOBJ v)
{
    const XUIElementPropVal* p = v ? StandInProperty(v, L"XuiVariable", 1) : NULL;
    if (p && p->type == XUI_EPT_VECTOR)
        return D3DXVECTOR3(p->vecVal.x, p->vecVal.y, p->vecVal.z);
    return D3DXVECTOR3(0, 0, 0);
}

// 92487DA8: plays a timeline from one named frame to another.
void PlayNamed(HXUIOBJ h, LPCWSTR from, LPCWSTR to, BOOL recurse)
{
    if (!h)
        return;
    int start = 0, end = 0;
    XuiElementFindNamedFrame(h, from, &start);
    XuiElementFindNamedFrame(h, to, &end);
    XuiElementPlayTimeline(h, start, start, end, FALSE, recurse);
}

// XUITimeline_Run(t, 0) after a play (9248B27C, 9248B4E4): applies its first
// frame now.
void RunTimeline(HXUIOBJ h)
{
    XUITimeline* t = NULL;
    if (h && SUCCEEDED(XuiElementGetTimeline(h, &t)) && t)
        XUITimeline_Run(t, 0.0f);
}

// 924883F0: from an element up, the first one with a back scene: *scene is
// that element (NULL if none), *back its back scene.
void FindBackScene(HXUIOBJ h, HXUIOBJ* scene, HXUIOBJ* back)
{
    *back = NULL;
    *scene = h;
    *back = XuiSceneGetBackScene(h);
    while (*scene)
    {
        if (*back)
            break;
        HXUIOBJ p = Parent(*scene);
        if (p)
            *back = XuiSceneGetBackScene(p);
        *scene = p;
    }
}

// 92487B58: an init text's value for a key ("KEY|value|..."), at most
// outLen - 1 characters. False if the key isn't there or the value is longer
// (then out holds it cut short).
bool GetAttr(const wchar_t* str, const wchar_t* key, wchar_t* out, int outLen)
{
    if (!str || !key || !out)
        return false;
    out[0] = 0;
    size_t n = wcslen(key);
    const wchar_t* p = wcsstr(str, key);
    if (!p)
        return false;
    while (p[n] != L'|' && p != str && p[-1] != L'|')
    {
        p = wcsstr(p + 1, key);
        if (!p)
            return false;
    }
    const wchar_t* value = p + n + 1;
    const wchar_t* bar = wcschr(value, L'|');
    int len = bar ? (int)(bar - value) : (int)wcslen(value);
    if (len > outLen - 1)
    {
        wcsncpy(out, value, outLen);
        out[outLen - 1] = 0;
        return false;
    }
    wcsncpy(out, value, len);
    out[len] = 0;
    return true;
}

bool IsTrue(const wchar_t* s)
{
    return _wcsicmp(s, L"TRUE") == 0;      // 924A6958 against 9202BE50
}

// 92489B30 -> 924899B8: the host's display is 960 wide, which 9213F2E8 makes
// it when the video mode isn't wide screen (XVIDEO_MODE +C, 92740774).
bool Narrow()
{
    XVIDEO_MODE mode;
    ZeroMemory(&mode, sizeof(mode));
    XGetVideoMode(&mode);
    return !mode.fIsWideScreen;
}

std::wstring g_backText, g_indexFormat;

// --- The scroller (40 bytes in 9199; channels, and each channel's panels) -----------

struct Scroll
{
    float pos, vel, target, accel, decel, maxVel, max;
    int dir, wrap, moving;

    // 92487F48
    void Init()
    {
        pos = vel = target = 0.0f;
        accel = Bits(0x42700000);       // 9200C6D4: 60
        decel = Bits(0x42C80000);       // 92007494: 100
        maxVel = Bits(0x41200000);      // 920075E0: 10
        max = 0.0f;
        dir = wrap = moving = 0;
    }
    // 92487F98
    void SetRange(int n, int w)
    {
        if (n < 0)
            n = 0;
        wrap = w;
        max = (float)n;
        if (target > max)
            target = max;
    }
    // 92487FD8
    void SetParams(float a, float d, float v)
    {
        accel = a;
        decel = d;
        maxVel = v;
    }
    bool Settled() const { return pos == target; }     // 92487FE8
    // 92488008
    void Jump(float p)
    {
        pos = p;
        vel = 0.0f;
    }
    // 92488020
    void Offset(float d)
    {
        if (d > 0.0f)
        {
            float t = pos + d;
            pos = t > max ? max : t;
            t = d + target;
            target = t > max ? max : t;
        }
        else if (d < 0.0f)
        {
            float t = pos + d;
            float u = d + target;
            pos = t >= 0.0f ? t : 0.0f;
            target = u >= 0.0f ? u : 0.0f;
        }
    }
    // 92488098
    void SetTarget(float t)
    {
        dir = t > target;
        if (wrap)
        {
            if (t > max)
            {
                float lim = max;
                float span = max + k1;
                do
                    t -= span;
                while (t > lim);
            }
            if (t < 0.0f)
            {
                float span = max + k1;
                do
                    t = span + t;
                while (t < 0.0f);
            }
            target = t;
        }
        else if (t < 0.0f)
            target = 0.0f;
        else if (t > max)
            target = max;
        else
            target = t;
        moving = 1;
    }
    // 92488158: pos and target in one space, the target behind
    void UnwrapA(float* a, float* b) const
    {
        *a = pos;
        *b = target;
        if (!wrap || target == pos)
            return;
        if (dir)
        {
            if (target >= pos)
                return;
            *a = *a - (max + k1);
        }
        else
        {
            if (target <= pos)
                return;
            *b = *b - (max + k1);
        }
    }
    // 924881E0: the same, the target ahead
    void UnwrapB(float* a, float* b) const
    {
        *a = pos;
        *b = target;
        if (!wrap || target == pos)
            return;
        if (dir)
        {
            if (target >= pos)
                return;
            *b = max + k1 + *b;
        }
        else
        {
            if (target <= pos)
                return;
            *a = max + k1 + *a;
        }
    }
    // 92488730
    void Next()
    {
        float a, b;
        UnwrapB(&a, &b);
        if (b - a >= k1)
            return;
        float t = b + k1;
        dir = t > a;
        if (t > max)
            t = wrap ? t - (max + k1) : max;
        target = t;
    }
    // 924887B8
    void Prev()
    {
        float a, b;
        UnwrapA(&a, &b);
        if (b - a <= kMinus1())
            return;
        float t = b - k1;
        dir = t > a;
        if (t < 0.0f)
            t = wrap ? max + k1 + t : 0.0f;
        target = t;
    }
    // 92488850
    void Update(float dt)
    {
        float limit = maxVel;
        if (moving)
        {
            dt = dt * kMoveBoost();
            limit = limit * kMoveBoost();
        }
        float a, b;
        UnwrapB(&a, &b);
        bool accelerate = false;
        if (target != pos)
        {
            float v = fabsf(vel);
            float stop = v / decel;
            float reach = fabsf(b - a) / v;
            accelerate = reach > stop;
        }
        if (accelerate)
        {
            if (b > a)
            {
                vel = accel * dt + vel;
                if (vel > limit)
                    vel = limit;
            }
            else
            {
                vel = vel - accel * dt;
                if (vel < -limit)
                    vel = -limit;
            }
        }
        else if (vel > 0.0f)
        {
            vel = vel - decel * dt;
            if (vel < 0.0f)
                vel = 0.0f;
        }
        else if (vel < 0.0f)
        {
            vel = decel * dt + vel;
            if (vel > 0.0f)
                vel = 0.0f;
        }
        float v = vel;
        float d0 = b - a;
        float np = v * dt + a;
        float d1 = b - np;
        if ((d0 > 0.0f && d1 <= 0.0f) || (!(d0 >= 0.0f) && d1 >= 0.0f) || v == 0.0f)
        {
            vel = 0.0f;
            np = b;
            moving = 0;
        }
        if (wrap && np >= max + k1)
            pos = np - (max + k1);
        else
            pos = np;
    }
};

// --- Folding an element (92488480) ----------------------------------------------------
// Turned by `angle` about its left or right edge, 128 from its origin: yaw
// `angle`, moved by R(angle) * -v + v (v = (-128, 0, 0) for angle >= 0, else
// (0, 0, 128)), and its opacity times 1 - min(|angle| * 2/pi, 1). It works on
// the position and opacity the caller has just set.
void FoldElement(HXUIOBJ h, float angle)
{
    if (!h)
        return;
    float k = fabsf(angle) * kTwoOverPi();
    if (k > k1)
        k = k1;
    float opacity = 0.0f;
    XuiElementGetOpacity(h, &opacity);
    XuiElementSetOpacity(h, (k1 - k) * opacity);
    D3DXQUATERNION q;
    D3DXQuaternionRotationYawPitchRoll(&q, angle, 0.0f, 0.0f);     // 924DC488
    XuiElementSetRotation(h, &q);
    D3DXMATRIX m;
    D3DXMatrixRotationY(&m, angle);                                 // 924DC148
    D3DXVECTOR3 v(0, 0, 0);
    if (angle < 0.0f)
        v.z = Bits(0x43000000);                                     // 920B03E4: 128
    else
        v.x = Bits(0xC3000000);                                     // 920B03E0: -128
    D3DXVECTOR3 n(-v.x, -v.y, -v.z), w;
    D3DXVec3TransformCoord(&w, &n, &m);                             // 924DBB58
    D3DXVECTOR3 p(0, 0, 0);
    XuiElementGetPosition(h, &p);
    p.x = p.x + w.x + v.x;
    p.z = p.z + w.z + v.z;
    XuiElementSetPosition(h, &p);
}

// --- VariablesScene (controlp's Variables.xur) -------------------------------------------

// 927F7108: the ids 92488D48 finds, into +8..+B0 in this order.
const wchar_t* const kVariableIds[] = {
    L"SceneTransitions/TransitionScene", L"SceneTransitions/TransitionSubElements",
    L"SceneTransitions/TransitionChannel", L"SceneTransitions/TransitionPanel",
    L"MobyDefaultSpacing", L"MobyFoldSpeed", L"MobyFoldNextRange", L"MobyUnfoldSpeed",
    L"MobyUnfoldEaseRange", L"MobyUnfoldNextRange", L"MobyUnfoldMinSpeed", L"MobyFrontPosition",
    L"MobyBackPosition", L"MobyVisiblePanelDistance", L"MobyVisiblePanelDistanceSD",
    L"MobyChannelInputAcceleration", L"MobyChannelInputDeceleration", L"MobyChannelInputMaxVelocity",
    L"MobyPanelInputAcceleration", L"MobyPanelInputDeceleration", L"MobyPanelInputMaxVelocity",
    L"RomeDefaultSpacing", L"RomeFoldSpeed", L"RomeFoldNextRange", L"RomeUnfoldSpeed",
    L"RomeUnfoldEaseRange", L"RomeUnfoldNextRange", L"RomeUnfoldMinSpeed", L"RomeFrontPosition",
    L"RomeBackPosition", L"RomeVisiblePanelDistance", L"RomeVisiblePanelDistanceSD",
    L"RomeInputAcceleration", L"RomeInputDeceleration", L"RomeInputMaxVelocity",
};
const wchar_t* const kSoundIds[] = {
    L"SoundButtonBack", L"SoundButtonSelect", L"SoundChannelUp", L"SoundChannelDown",
    L"SoundPanelLeft", L"SoundPanelRight", L"SoundPanelFold", L"SoundPanelUnfold",
};

// Indexes into v[] (9199's offset is 8 + 4 * index).
enum
{
    vTransitionScene, vTransitionSubElements, vTransitionChannel, vTransitionPanel,
    vDefaultSpacing, vFoldSpeed, vFoldNextRange, vUnfoldSpeed, vUnfoldEaseRange, vUnfoldNextRange,
    vUnfoldMinSpeed, vFrontPosition, vBackPosition, vVisiblePanelDistance, vVisiblePanelDistanceSD,
    vChannelAccel, vChannelDecel, vChannelMaxVel, vPanelAccel, vPanelDecel, vPanelMaxVel,
    kVariableCount = 35
};
enum { sBack, sSelect, sChannelUp, sChannelDown, sPanelLeft, sPanelRight, sPanelFold, sPanelUnfold };

// Registered at 92489270 on XuiScene (create 92488E40, 188 bytes; proc 92488DD8).
class CVariablesScene : public CXuiSceneImpl
{
public:
    XUI_IMPLEMENT_CLASS(CVariablesScene, L"VariablesScene", XUI_CLASS_SCENE)

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_INIT(OnInit)
        XUI_ON_XM_TIMELINE_START(OnTimelineStart)
        XUI_ON_XM_TIMELINE_END(OnTimelineEnd)
    XUI_END_MSG_MAP()

    CVariablesScene() : m_transitions(NULL), m_playing(FALSE)
    {
        ZeroMemory(v, sizeof(v));
        ZeroMemory(sound, sizeof(sound));
    }

    // 92488D48
    HRESULT OnInit(XUIMessageInit*, BOOL&)
    {
        m_transitions = Child(m_hObj, L"SceneTransitions");
        for (int i = 0; i < kVariableCount; i++)
            v[i] = Child(m_hObj, kVariableIds[i]);
        for (int i = 0; i < 8; i++)
            sound[i] = Child(m_hObj, kSoundIds[i]);
        return S_OK;
    }
    // 92488DF0: a timeline starting or ending on SceneTransitions (+B4) sets
    // or clears +B8. Not marked handled.
    HRESULT OnTimelineStart(HXUIOBJ source, BOOL&)
    {
        if (source == m_transitions)
            m_playing = TRUE;
        return S_OK;
    }
    HRESULT OnTimelineEnd(HXUIOBJ source, BOOL&)
    {
        if (source == m_transitions)
            m_playing = FALSE;
        return S_OK;
    }

    float Float(int i) const { return VarFloat(v[i]); }

    // 9248B220: plays sound n's timeline, then its "Sound" to "SoundEnd".
    void PlaySound(int n)
    {
        HXUIOBJ h = sound[n];
        if (!h)
            return;
        XuiElementPlayTimeline(h, 0, 0, 0, FALSE, FALSE);
        RunTimeline(h);
        PlayNamed(h, L"Sound", L"SoundEnd", FALSE);
        RunTimeline(h);
    }

    HXUIOBJ v[kVariableCount];          // +8..+90
    HXUIOBJ sound[8];                   // +94..+B0
    HXUIOBJ m_transitions;              // +B4
    BOOL m_playing;                     // +B8
};

// --- MobyChannelScene (controlp's MobyChannelScene.xur) ----------------------------------

// The channel names' places (9248B5B4-9248B680): (y, scale, opacity) for
// e0..e9; item k sits at e[k+1].
struct NamePlace { unsigned y, scale, opacity; };
const NamePlace kNamePlaces[10] = {
    { 0xC30C0000, 0x3EB33333, 0x00000000 },     // -140, 0.35, 0
    { 0xC30C0000, 0x3EB33333, 0x00000000 },
    { 0xC30C0000, 0x3EB33333, 0x00000000 },
    { 0xC2F00000, 0x3ECCCCCD, 0x3DCCCCCD },     // -120, 0.4, 0.1
    { 0xC2BE0000, 0x3EE66666, 0x3E4CCCCD },     // -95, 0.45, 0.2
    { 0xC28C0000, 0x3F0CCCCD, 0x3EB33333 },     // -70, 0.55, 0.35
    { 0xC2200000, 0x3F400000, 0x3F000000 },     // -40, 0.75, 0.5
    { 0x00000000, 0x3F800000, 0x3F800000 },     // 0, 1, 1
    { 0x42200000, 0x3F400000, 0x00000000 },     // 40, 0.75, 0
    { 0x42200000, 0x3F400000, 0x00000000 },
};

// Registered at 92489568 on XuiScene (create 924890F0, ctor 9248CA50, 58h
// bytes); its proc (9248B9F0) handles XM_INIT only.
class CMobyChannelScene : public CXuiSceneImpl
{
public:
    XUI_IMPLEMENT_CLASS(CMobyChannelScene, L"MobyChannelScene", XUI_CLASS_SCENE)

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_INIT(OnInit)
    XUI_END_MSG_MAP()

    CMobyChannelScene() : m_currentY(0), m_description(NULL)
    {
        ZeroMemory(m_names, sizeof(m_names));
        ZeroMemory(m_first, sizeof(m_first));
        ZeroMemory(m_markers, sizeof(m_markers));
    }

    // 9248B8D0
    HRESULT OnInit(XUIMessageInit*, BOOL&)
    {
        static const wchar_t* const kIds[8] = {
            L"Queue\\Next6", L"Queue\\Next5", L"Queue\\Next4", L"Queue\\Next3",
            L"Queue\\Next2", L"Queue\\Next1", L"Queue\\Current", L"Queue\\Prev1",
        };
        for (int k = 0; k < 8; k++)
            m_names[k] = Child(m_hObj, kIds[k]);
        D3DXVECTOR3 p(0, 0, 0);
        if (m_names[6])
            XuiElementGetPosition(m_names[6], &p);
        m_currentY = p.y;
        m_description = Child(m_hObj, L"Description");
        m_markers[0] = Child(m_hObj, L"Queue\\Marker1");
        m_markers[1] = Child(m_hObj, L"Queue\\Marker2");
        return S_OK;
    }

    // 9248AF00
    void Clear()
    {
        for (int k = 0; k < 8; k++)
        {
            if (m_names[k])
                XuiTextElementSetText(m_names[k], L"");
            m_first[k] = 0;
        }
    }

    // 9248AE00: channel i's name in its place, counted from the current one.
    void SetName(unsigned i, unsigned cur, unsigned count, const wchar_t* title)
    {
        unsigned d = i - cur;
        if ((int)d < 0)
            d += count;
        int k = d >= 6 ? 0 : 6 - (int)d;
        if (m_names[k])
            XuiTextElementSetText(m_names[k], title);
        m_first[k] = count > 1 && i == 0;
        if (d == count - 1)
        {
            if (m_names[7])
                XuiTextElementSetText(m_names[7], title);
            m_first[7] = count > 1 && i == 0;
        }
    }

    // 9248B548
    void Layout(float frac)
    {
        if (m_markers[0])
            XuiElementSetOpacity(m_markers[0], 0.0f);
        if (m_markers[1])
            XuiElementSetOpacity(m_markers[1], 0.0f);
        float t = fabsf(frac);
        unsigned marker = 0;
        for (int k = 0; k < 8; k++)
        {
            const NamePlace& c = kNamePlaces[k + 1];
            const NamePlace& g = frac < 0.0f ? kNamePlaces[k + 2] : kNamePlaces[k];
            float cy = Bits(c.y), cs = Bits(c.scale), co = Bits(c.opacity);
            float y = (Bits(g.y) - cy) * t + cy;
            float s = (Bits(g.scale) - cs) * t + cs;
            float o = (Bits(g.opacity) - co) * t + co;
            D3DXVECTOR3 pos(0.0f, y + m_currentY, 0.0f);
            D3DXVECTOR3 scale(s, s, 1.0f);
            if (m_names[k])
            {
                XuiElementSetPosition(m_names[k], &pos);
                XuiElementSetOpacity(m_names[k], o);
                XuiElementSetScale(m_names[k], &scale);
            }
            if (m_first[k] && marker <= 1)
            {
                scale.x = scale.x * kMinus1();
                if (m_markers[marker])
                {
                    XuiElementSetPosition(m_markers[marker], &pos);
                    XuiElementSetOpacity(m_markers[marker], o);
                    XuiElementSetScale(m_markers[marker], &scale);
                }
                marker++;
            }
        }
    }

    // 9248B7A8: the names fold away as the channel changes.
    void Fold(float f)
    {
        float offset = 0.0f;
        float a = f;
        if (f < 0.0f)
        {
            a = f + k1;
            offset = kMinusHalfPi();
        }
        float base = a * kFoldScale();
        for (unsigned i = 0; i < 8; i++)
        {
            float x = base - (float)i * kFoldStep();
            if (f == 0.0f)
                x = 0.0f;
            else
            {
                x = x >= 0.0f ? x : 0.0f;
                if (x > kHalfPi())
                    x = kHalfPi();
            }
            FoldElement(m_names[i], x + offset);
        }
        for (int m = 0; m < 2; m++)
            if (m_markers[m])
            {
                float o = 0.0f;
                XuiElementGetOpacity(m_markers[m], &o);
                XuiElementSetOpacity(m_markers[m], (k1 - fabsf(f)) * o);
            }
        if (m_description)
            XuiElementSetOpacity(m_description, k1 - fabsf(f));
    }

    HXUIOBJ m_names[8];                 // +8..+24
    BOOL m_first[8];                    // +28..+44
    float m_currentY;                   // +48
    HXUIOBJ m_description;              // +4C
    HXUIOBJ m_markers[2];               // +50, +54
};

// --- The strip's records -------------------------------------------------------------------

// A panel (2020 bytes in 9199; 9248B0F8).
struct Panel
{
    int id;                             // +0
    HXUIOBJ panelScene;                 // +4 controlpack://PanelScene.xur
    HXUIOBJ panel;                      // +8 its "Panel"
    HXUIOBJ slot;                       // +C the slot's scene
    HXUIOBJ items;                      // +10 ReflectedItems or NonReflectedItems
    wchar_t title[512];                 // +14
    wchar_t atext[32], acommand[128];   // +414, +454
    wchar_t xtext[32], xcommand[128];   // +554, +594
    wchar_t ytext[32], ycommand[128];   // +694, +6D4
    BOOL reflect, shadow, external;     // +7D4 (1), +7D8 (1), +7DC (0)
    float fold;                         // +7E0: 0 folded, 1 open
    Panel() : id(0), panelScene(NULL), panel(NULL), slot(NULL), items(NULL), reflect(TRUE),
              shadow(TRUE), external(FALSE), fold(0.0f)
    {
        title[0] = atext[0] = acommand[0] = xtext[0] = xcommand[0] = ytext[0] = ycommand[0] = 0;
    }
};

// A channel (204 bytes in 9199; 9248BA10).
struct Channel
{
    int id;                             // +0
    float step;                         // +4 STEP
    int page, pageSD;                   // +8 PAGELENTH, +C PAGELENTHSD (-1: from the distance)
    wchar_t title[64];                  // +10 TITLE
    BOOL index;                         // +90 INDEX (1)
    std::vector<Panel> panels;          // +94
    Scroll scroll;                      // +A4
    Channel() : id(0), step(0.0f), page(-1), pageSD(-1), index(TRUE)
    {
        title[0] = 0;
        scroll.Init();
    }
};

}  // namespace

// --- MobyRootScene ---------------------------------------------------------------------------

// Registered at 924894D0 on XuiPerspectiveScene (create 92489070, ctor
// 9248BAD8, 188 bytes; proc 9248EDD8).
class MobyStrip : public CXuiSceneImpl
{
public:
    XUI_IMPLEMENT_CLASS(MobyStrip, L"MobyRootScene", L"XuiPerspectiveScene")

    XUI_BEGIN_MSG_MAP()
        XUI_ON_XM_INIT(OnInit)
        XUI_ON_XM_DESTROY(OnDestroy)
        XUI_ON_XM_KEYDOWN(OnKeyDown)
        XUI_ON_XM_KEYUP(OnKeyUp)
        XUI_ON_XM_TIMER(OnTimer)
        XUI_ON_XM_TRANSITION_START(OnTransitionStart)
        if (pMessage->dwMessage == XM_TRANSITION_END)
        {
            pMessage->bHandled = TRUE;
            return S_OK;
        }
        if (pMessage->dwMessage == XM_TRANSITION_INTERRUPT)
            return OnTransitionInterrupt();
        if (pMessage->dwMessage == XM_GET_DISCARD_FLAGS)
        {
            ((XUIMessageGetDiscardFlags*)pMessage->pvData)->dwFlags = 0;
            pMessage->bHandled = TRUE;
            return S_OK;
        }
    XUI_END_MSG_MAP()

    MobyStrip() : m_anchor(NULL), m_channelLayer(NULL), m_panelLayer(NULL), m_channelScene(NULL),
                  m_variablesScene(NULL), m_vars(NULL), m_channel(0), m_panel(0), m_pendingPanel(0),
                  m_held(0), m_command(NULL), m_commandContext(NULL), m_event(NULL), m_eventContext(NULL),
                  m_state(0), m_stateTime(0.0f), m_lastTick(0)
    {
        ZeroMemory(m_legends, sizeof(m_legends));
        m_scroll.Init();
        InitializeCriticalSection(&m_lock);
    }
    ~MobyStrip() { DeleteCriticalSection(&m_lock); }

    CRITICAL_SECTION m_lock;            // +A0

    // --- Messages ----------------------------------------------------------------

    // 9248E4C0
    HRESULT OnInit(XUIMessageInit*, BOOL&)
    {
        XuiElementSetBounds(m_hObj, Bits(0x44A00000), Bits(0x44340000));     // 920B119C / 11A0: 1280 x 720
        m_anchor = Child(m_hObj, L"AnchorLayer");
        m_channelLayer = Child(m_hObj, L"ChannelLayer");
        m_panelLayer = Child(m_hObj, L"PanelLayer");
        HRESULT hr = XuiSceneCreate(NULL, L"controlpack://MobyChannelScene.xur", NULL, &m_channelScene);
        Log("nxe strip: MobyChannelScene.xur: %08X", (unsigned)hr);
        hr = XuiSceneCreate(NULL, L"controlpack://Variables.xur", NULL, &m_variablesScene);
        Log("nxe strip: Variables.xur: %08X", (unsigned)hr);
        void* vars = NULL;
        if (m_variablesScene && SUCCEEDED(XuiObjectFromHandle(m_variablesScene, &vars)))
            m_vars = (CVariablesScene*)vars;
        if (m_channelScene)
        {
            if (m_channelLayer)
                XuiElementInsertChild(m_hObj, m_channelScene, Prev(m_channelLayer), m_channelLayer);
            else
                XuiElementAddChild(m_hObj, m_channelScene);
        }
        UpdateChannelScene();
        LayoutPanels(0.0f);
        // 9248B2C8: legend_a, _b, _x, _y, hidden.
        static const wchar_t* const kLegends[4] = { L"legend_a", L"legend_b", L"legend_x", L"legend_y" };
        for (int i = 0; i < 4; i++)
        {
            m_legends[i] = Child(m_hObj, kLegends[i]);
            if (m_legends[i])
                XuiElementSetShow(m_legends[i], FALSE);
        }
        XuiSetTimer(m_hObj, 9001, 1);
        return S_OK;
    }

    // 9248ED38
    HRESULT OnDestroy()
    {
        RemoveAllChannels();
        if (m_channelScene)
        {
            XuiElementUnlink(m_channelScene);
            XuiDestroyObject(m_channelScene);
        }
        if (m_variablesScene)
            XuiDestroyObject(m_variablesScene);
        m_channelScene = m_variablesScene = NULL;
        m_vars = NULL;
        return S_OK;
    }

    // 9248E5F8
    HRESULT OnTimer(XUIMessageTimer* timer, BOOL& handled)
    {
        if (timer->nId == 9002)
        {
            XuiKillTimer(m_hObj, 9002);
            HXUIOBJ scene, back;
            FindBackScene(m_hObj, &scene, &back);
            if (!back)
                scene = m_hObj;
            XuiSceneInterruptTransitions(scene);
            return S_OK;
        }
        if (timer->nId != 9001)
            return S_OK;
        // 9199's timer message carries the milliseconds since the last one
        // (+4); the XDK's has only the id, so they're counted here.
        DWORD now = GetTickCount();
        DWORD ms = m_lastTick ? now - m_lastTick : 0;
        m_lastTick = now;
        if (ms > 50)
            ms = 50;
        float dt = (float)ms * kMilli();
        bool narrow = Narrow();
        PlaceAt(m_hObj, narrow ? Bits(0xC1C00000) : 0.0f, 0.0f, 0.0f);     // 920B11A4: -24
        if (m_anchor)
        {
            PlaceAt(m_anchor, Bits(0x42C00000), Bits(0x42580000), 0.0f);    // 92010828 / 9201473C: 96, 54
            XuiElementSetBounds(m_anchor, narrow ? Bits(0x444C0000) : Bits(0x44880000),
                                Bits(0x44190000));                              // 816 / 1088, 612
        }
        if (m_vars)
        {
            m_scroll.SetParams(m_vars->Float(vChannelAccel), m_vars->Float(vChannelDecel),
                               m_vars->Float(vChannelMaxVel));
            m_scroll.Update(dt);
            float pa = m_vars->Float(vPanelAccel), pd = m_vars->Float(vPanelDecel);
            float pv = m_vars->Float(vPanelMaxVel);
            for (size_t i = 0; i < m_channels.size(); i++)
            {
                m_channels[i].scroll.SetParams(pa, pd, pv);
                m_channels[i].scroll.Update(dt);
            }
        }
        PendingAction();
        UpdateChannelScene();
        LayoutPanels(dt);
        if (m_vars)
        {
            XuiElementSetOpacity(m_hObj, m_vars->Float(vTransitionScene));
            SetSubOpacity(m_vars->Float(vTransitionSubElements));
        }
        handled = TRUE;
        return S_OK;
    }

    // 9248B400
    HRESULT OnTransitionStart(XUIMessageTransition* t, BOOL& handled)
    {
        static const wchar_t* const kFrom[4] = { L"To", L"From", L"BackTo", L"BackFrom" };
        static const wchar_t* const kTo[4] = { L"ToEnd", L"FromEnd", L"BackToEnd", L"BackFromEnd" };
        if (t->dwTransType >= XUI_TRANSITION_TO && t->dwTransType <= XUI_TRANSITION_BACKFROM)
        {
            int k = (int)t->dwTransType - XUI_TRANSITION_TO;
            SetState(6 + k);
            if (m_vars)
            {
                PlayNamed(m_vars->m_transitions, kFrom[k], kTo[k], FALSE);
                RunTimeline(m_vars->m_transitions);
            }
        }
        if (m_vars)
        {
            XuiElementSetOpacity(m_hObj, m_vars->Float(vTransitionScene));
            SetSubOpacity(m_vars->Float(vTransitionSubElements));
        }
        t->bStartedSelfTransition = TRUE;
        handled = TRUE;
        return S_OK;
    }

    // 9248E8A8: the transition's end frame now.
    HRESULT OnTransitionInterrupt()
    {
        static const wchar_t* const kEnd[4] = { L"ToEnd", L"FromEnd", L"BackToEnd", L"BackFromEnd" };
        if (m_state >= 6 && m_state <= 9 && m_vars)
        {
            PlayNamed(m_vars->m_transitions, kEnd[m_state - 6], kEnd[m_state - 6], FALSE);
            RunTimeline(m_vars->m_transitions);
        }
        UpdateChannelScene();
        LayoutPanels(0.0f);
        return S_OK;
    }

    // 92188FF8 (keyboard keys as pad keys; anything else as it is) and the
    // swap after it (9248BFD8): Start as A, Back as B.
    static void MapKey(XUIMessageInput* in)
    {
        DWORD k = in->dwKeyCode;
        switch (k)
        {
        case 8: case 27: k = VK_PAD_BACK; break;
        case 13: k = VK_PAD_START; break;
        case 37: k = VK_PAD_DPAD_LEFT; break;
        case 38: k = VK_PAD_DPAD_UP; break;
        case 39: k = VK_PAD_DPAD_RIGHT; break;
        case 40: k = VK_PAD_DPAD_DOWN; break;
        case 65: k = VK_PAD_A; break;
        case 66: k = VK_PAD_B; break;
        case 88: k = VK_PAD_X; break;
        case 89: k = VK_PAD_Y; break;
        case 188: k = VK_PAD_LSHOULDER; break;
        case 190: k = VK_PAD_RSHOULDER; break;
        case 219: k = VK_PAD_LTRIGGER; break;
        case 221: k = VK_PAD_RTRIGGER; break;
        }
        if (k == VK_PAD_START)
            k = VK_PAD_A;
        else if (k == VK_PAD_BACK)
            k = VK_PAD_B;
        in->dwKeyCode = k;
    }

    // The held directions (+84): 1 / 2 up (pad / stick), 4 / 8 down,
    // 16 / 32 left, 64 / 128 right (9248C010, 9248ABFC).
    static DWORD HeldBit(DWORD key)
    {
        switch (key)
        {
        case VK_PAD_DPAD_UP: return 1;
        case VK_PAD_LTHUMB_UP: return 2;
        case VK_PAD_DPAD_DOWN: return 4;
        case VK_PAD_LTHUMB_DOWN: return 8;
        case VK_PAD_DPAD_LEFT: return 16;
        case VK_PAD_LTHUMB_LEFT: return 32;
        case VK_PAD_DPAD_RIGHT: return 64;
        case VK_PAD_LTHUMB_RIGHT: return 128;
        }
        return 0;
    }

    // 9248ABB8
    HRESULT OnKeyUp(XUIMessageInput* in, BOOL& handled)
    {
        MapKey(in);
        DWORD bit = HeldBit(in->dwKeyCode);
        if (bit)
        {
            m_held &= ~bit;
            handled = TRUE;
        }
        return S_OK;
    }

    // 9248BF20
    HRESULT OnKeyDown(XUIMessageInput* in, BOOL& handled)
    {
        HXUIOBJ scene, back;
        FindBackScene(m_hObj, &scene, &back);
        if (!back)
            scene = m_hObj;
        if (!ValidChannel() || m_state == 3 || XuiSceneIsInTransition(scene))
            return S_OK;
        BOOL repeat = in->dwFlags & XUI_INPUT_FLAG_REPEAT;
        int panelBefore = (int)m_channels[m_channel].scroll.target;
        MapKey(in);
        DWORD key = in->dwKeyCode;
        Scroll& ch = m_scroll;
        if (!handled)
        {
            DWORD bit = HeldBit(key);
            if (bit)
            {
                m_held |= bit;
                handled = TRUE;
            }
            switch (key)
            {
            case VK_PAD_DPAD_UP:
            case VK_PAD_LTHUMB_UP:
                if (ch.target == 0.0f && repeat)
                    break;
                if (ch.Settled())
                    SetState(1);
                ch.Next();
                break;
            case VK_PAD_DPAD_DOWN:
            case VK_PAD_LTHUMB_DOWN:
                if (ch.target == 0.0f && repeat)
                    break;
                if (ch.Settled())
                    SetState(1);
                ch.Prev();
                break;
            case VK_PAD_DPAD_RIGHT:
            case VK_PAD_LTHUMB_RIGHT:
                if (ch.Settled())
                {
                    Scroll& ps = m_channels[m_channel].scroll;
                    if (ps.target < ps.max && !(m_held & 0xF))
                    {
                        if (ps.Settled())
                            SetState(2);
                        ps.Next();
                    }
                }
                break;
            case VK_PAD_DPAD_LEFT:
            case VK_PAD_LTHUMB_LEFT:
                if (ch.Settled())
                {
                    Scroll& ps = m_channels[m_channel].scroll;
                    if (ps.target > 0.0f && !(m_held & 0xF))
                    {
                        if (ps.Settled())
                            SetState(2);
                        ps.Prev();
                    }
                }
                break;
            }
        }
        int panelNow = (int)m_channels[m_channel].scroll.target;
        if (panelBefore != panelNow && m_event)
            m_event(this, 4, 4, m_eventContext);
        if (handled || repeat)
            return S_OK;
        // 9248C2F8: a settled panel takes A / X / Y, then the key itself.
        if (ch.Settled() && m_held == 0)
        {
            Channel& c = m_channels[m_channel];
            if (panelNow >= 0 && panelNow < (int)c.panels.size())
            {
                Panel& p = c.panels[panelNow];
                const wchar_t* command = key == VK_PAD_A ? p.acommand
                                       : key == VK_PAD_X ? p.xcommand
                                       : key == VK_PAD_Y ? p.ycommand : NULL;
                if (m_command && command && m_command(this, key, command, c.id, p.id, m_commandContext))
                {
                    if (m_vars)
                        m_vars->PlaySound(sSelect);
                    handled = TRUE;
                    return S_OK;
                }
                if (p.slot)
                {
                    XUIMessage msg;
                    XuiMessage(&msg, XM_KEYDOWN);
                    msg.pvData = in;
                    msg.cbData = sizeof(XUIMessageInput);
                    XuiSendMessage(p.slot, &msg);
                    handled = handled || msg.bHandled;
                    if (handled && m_vars)
                        m_vars->PlaySound(sSelect);
                }
            }
        }
        switch (key)
        {
        case VK_PAD_B:          // 9248C73C
            if (back)
            {
                if (m_vars)
                    m_vars->PlaySound(sBack);
                XuiSceneNavigateBack(scene, back, 255);
                handled = TRUE;
            }
            break;
        case VK_PAD_LTRIGGER:   // 9248C464: five channels on
        {
            float t = ch.target + kFive();
            if (ch.target != 0.0f && t > ch.max + k1)
                t = ch.max + k1;
            if (ch.Settled())
                SetState(1);
            ch.SetTarget(t);
            break;
        }
        case VK_PAD_RTRIGGER:   // 9248C430: five channels back
        {
            float t = ch.target - kFive();
            if (ch.target != 0.0f && t < 0.0f)
                t = 0.0f;
            if (ch.Settled())
                SetState(1);
            ch.SetTarget(t);
            break;
        }
        case VK_PAD_LSHOULDER:  // 9248C4DC: a page of panels back
            if (ch.Settled() && m_channels[m_channel].scroll.target > 0.0f)
            {
                Channel& c = m_channels[m_channel];
                if (c.scroll.Settled())
                    SetState(2);
                c.scroll.SetTarget(c.scroll.target - (float)PageLength(c));
            }
            if (m_event)
                m_event(this, 4, 4, m_eventContext);
            break;
        case VK_PAD_RSHOULDER:  // 9248C61C: a page on
            if (ch.Settled() && m_channels[m_channel].scroll.target < m_channels[m_channel].scroll.max)
            {
                Channel& c = m_channels[m_channel];
                if (c.scroll.Settled())
                    SetState(2);
                c.scroll.SetTarget((float)PageLength(c) + c.scroll.target);
            }
            if (m_event)
                m_event(this, 4, 4, m_eventContext);
            break;
        }
        return S_OK;
    }

    // 9248C548: PAGELENTH (PAGELENTHSD when narrow), or if that's -1 the
    // panels the visible distance holds, less one, at least 1.
    int PageLength(const Channel& c)
    {
        bool narrow = Narrow();
        int page = narrow ? c.pageSD : c.page;
        if (page == -1)
        {
            float d = m_vars ? m_vars->Float(narrow ? vVisiblePanelDistanceSD : vVisiblePanelDistance) : 0.0f;
            page = (int)(d / c.step) - 1;
            if (page < 1)
                page = 1;
        }
        return page;
    }

    // --- The state (+98) -----------------------------------------------------------
    // 1 channels moving, 2 panels moving, 3 going to a channel then a panel
    // (+58), 6-9 a scene transition (to, from, back to, back from).

    // 9248ACB8
    void SetState(int n)
    {
        if (n == m_state)
            return;
        if (m_event)
            m_event(this, m_state, n, m_eventContext);
        if (m_state >= 6 && m_state <= 9)
            XuiSetTimer(m_hObj, 9002, 1);
        m_state = n;
        m_stateTime = 0.0f;
    }

    // 9248C780
    void PendingAction()
    {
        switch (m_state)
        {
        case 1:
            if (m_scroll.Settled())
                SetState(0);
            break;
        case 2:
            if (ValidChannel() && !m_channels[m_channel].scroll.Settled())
                break;
            SetState(0);
            break;
        case 3:
            if (m_scroll.Settled() && (int)m_scroll.pos >= 0 && (int)m_scroll.pos < (int)m_channels.size())
            {
                Scroll& ps = m_channels[(int)m_scroll.pos].scroll;
                ps.SetTarget((float)m_pendingPanel);
                if (ps.Settled())
                    SetState(0);
            }
            break;
        default:
            if (m_state > 5 && m_state <= 9 && !(m_vars && m_vars->m_playing))
                SetState(0);
            break;
        }
    }

    bool ValidChannel() const
    {
        return m_channel >= 0 && m_channel < (int)m_channels.size() && m_channels.size() >= 1;
    }

    // 9248AD48: every child but the channel scene and those with the id
    // "__PanelScene__".
    void SetSubOpacity(float f)
    {
        HXUIOBJ c = NULL;
        XuiElementGetFirstChild(m_hObj, &c);
        while (c)
        {
            if (c != m_channelScene)
            {
                LPCWSTR id = NULL;
                XuiElementGetId(c, &id);
                if (!id || _wcsicmp(id, L"__PanelScene__") != 0)
                    XuiElementSetOpacity(c, f);
            }
            HXUIOBJ n = NULL;
            XuiElementGetNext(c, &n);
            c = n;
        }
    }

    // --- Layout --------------------------------------------------------------------

    // 9248C8A0: the channel names.
    void UpdateChannelScene()
    {
        HXUIOBJ scene, back;
        FindBackScene(m_hObj, &scene, &back);
        if (!back)
            scene = m_hObj;
        if (!Parent(scene) || m_channels.size() < 1 || !m_channelScene)
            return;
        void* obj = NULL;
        if (FAILED(XuiObjectFromHandle(m_channelScene, &obj)) || !obj)
            return;
        CMobyChannelScene* cs = (CMobyChannelScene*)obj;
        unsigned cur = (unsigned)(__int64)m_scroll.pos;
        if (!m_scroll.Settled() && !m_scroll.dir)
            cur++;
        cs->Clear();
        for (unsigned i = 0; i < m_channels.size(); i++)
            cs->SetName(i, cur, (unsigned)m_channels.size(), m_channels[i].title);
        float frac;
        if (m_scroll.Settled())
            frac = 0.0f;
        else if (m_scroll.dir)
            frac = -(float)fmod((double)m_scroll.pos, 1.0);
        else
            frac = k1 - (float)fmod((double)m_scroll.pos, 1.0);
        cs->Layout(frac);
        cs->Fold(m_vars ? m_vars->Float(vTransitionChannel) : 0.0f);
    }

    // The nearest whole index to a moving scroller, and how far it is from it.
    static int Nearest(float p, float* away)
    {
        float lo = (float)floor((double)p), hi = (float)ceil((double)p);
        float dl = p - lo, dh = hi - p;
        if (dl > dh)
        {
            *away = dh;
            return (int)hi;
        }
        *away = dl;
        return (int)lo;
    }

    // 9248CED8: the panels: placed along the line from MobyFrontPosition to
    // MobyBackPosition, folded and unfolded, shown and faded.
    void LayoutPanels(float dt)
    {
        HXUIOBJ scene, back;
        FindBackScene(m_hObj, &scene, &back);
        if (!back)
            scene = m_hObj;
        if (!Parent(scene))
            return;
        int prevChannel = m_channel;
        float nearness = k1;
        if (!m_scroll.Settled())
        {
            float away;
            m_channel = Nearest(m_scroll.pos, &away);
            nearness = k1 - away * kTwo();
            if (m_channel < 0)
                m_channel = (int)m_scroll.max;
            else if (m_channel > (int)m_scroll.max)
                m_channel = 0;
        }
        else
            m_channel = (int)m_scroll.pos;
        if (!ValidChannel())
            return;
        Channel& c = m_channels[m_channel];
        if (m_channel != prevChannel)
        {
            if (m_vars)
                m_vars->PlaySound(m_channel > prevChannel ? sChannelUp : sChannelDown);
            if (prevChannel >= 0 && prevChannel < (int)m_channels.size())
            {
                std::vector<Panel>& old = m_channels[prevChannel].panels;
                for (size_t i = 0; i < old.size(); i++)
                {
                    XuiElementSetShow(old[i].panelScene, FALSE);
                    XuiElementSetShow(old[i].slot, FALSE);
                }
            }
            c.scroll.Jump(0.0f);
            c.scroll.SetTarget(0.0f);
            m_panel = 0;
            for (size_t i = 0; i < c.panels.size(); i++)
            {
                XuiElementSetShow(c.panels[i].panelScene, TRUE);
                XuiElementSetShow(c.panels[i].slot, TRUE);
                c.panels[i].fold = 0.0f;
            }
            if (m_event)
                m_event(this, 5, 5, m_eventContext);
        }
        int count = (int)c.panels.size();
        if (count < 1)
            return;
        Scroll& ps = c.scroll;
        int prevPanel = m_panel;
        if (!ps.Settled())
        {
            float away;
            m_panel = Nearest(ps.pos, &away);
        }
        else
            m_panel = (int)ps.pos;
        if (m_panel < 0)
            m_panel = 0;
        else if (m_panel >= count - 1)
            m_panel = count - 1;
        if (m_panel != prevPanel && dt > 0.0f && m_vars)
            m_vars->PlaySound(m_panel > prevPanel ? sPanelRight : sPanelLeft);
        for (int i = 0; i < 4; i++)
            if (m_legends[i])
                XuiControlSetEnable(m_legends[i], TRUE);
        if (XuiElementTreeHasFocus(m_hObj))
            SetLegends();
        SetDescription(c);

        D3DXVECTOR3 front = m_vars ? VarVector(m_vars->v[vFrontPosition]) : D3DXVECTOR3(0, 0, 0);
        D3DXVECTOR3 backPos = m_vars ? VarVector(m_vars->v[vBackPosition]) : D3DXVECTOR3(0, 0, 0);
        D3DXVECTOR3 dir = backPos - front;
        D3DXVec3Normalize(&dir, &dir);                                  // 924DBAD8
        bool narrow = Narrow();
        int first = (int)ps.pos;
        float distance = m_vars ? m_vars->Float(narrow ? vVisiblePanelDistanceSD : vVisiblePanelDistance) : 0.0f;
        int last = (int)(distance / c.step) + first + 1;
        float along = -(ps.pos * c.step);
        D3DXVECTOR3 pos(dir.x * along + front.x, dir.y * along + front.y, dir.z * along + front.z);
        BOOL inTransition = XuiSceneIsInTransition(scene);
        float foldSpeed = 0.0f, foldNext = 0.0f, unfoldSpeed = 0.0f, ease = 0.0f, unfoldNext = 0.0f, unfoldMin = 0.0f;
        int foldCount = 0;
        if (m_vars)
        {
            foldSpeed = m_vars->Float(vFoldSpeed);
            foldCount = VarInt(m_vars->v[vFoldSpeed]);
            foldNext = m_vars->Float(vFoldNextRange);
            unfoldSpeed = m_vars->Float(vUnfoldSpeed);
            ease = m_vars->Float(vUnfoldEaseRange);
            unfoldNext = m_vars->Float(vUnfoldNextRange);
            unfoldMin = m_vars->Float(vUnfoldMinSpeed);
        }
        // 9248D5D8: the fold rate, the visible count over MobyFoldSpeed's
        // integer, times its float.
        float foldRate = (float)(last - first + 1) / (float)foldCount * foldSpeed;
        bool steady = m_scroll.Settled() && !(m_held & 0xF);     // r21
        for (int i = 0; i < count; i++)
        {
            Panel& p = c.panels[i];
            if (steady)
            {
                int cur = m_panel;
                if (inTransition)
                {
                    if (i == cur + 1 && p.fold == k1 && m_vars)
                        m_vars->PlaySound(sPanelFold);
                    if (i > last)
                        p.fold = 0.0f;
                    else if (i > cur && (i == count - 1 || !(c.panels[i + 1].fold >= foldNext)))
                    {
                        p.fold = p.fold - foldRate * dt;
                        if (p.fold < 0.0f)
                            p.fold = 0.0f;
                    }
                }
                else
                {
                    if (i == cur + 1 && p.fold == 0.0f && m_vars)
                        m_vars->PlaySound(sPanelUnfold);
                    if (i <= cur)
                        p.fold = k1;
                    else if (i > 0 && c.panels[i - 1].fold > unfoldNext)
                    {
                        float speed = unfoldSpeed;
                        if (p.fold > ease)
                            speed = unfoldSpeed - (p.fold - ease) / (k1 - ease) * (unfoldSpeed - unfoldMin);
                        p.fold = speed * dt + p.fold;
                        if (p.fold > k1)
                            p.fold = k1;
                    }
                }
            }
            if (i <= m_panel)
                p.fold = k1;
            if (i > 0)
            {
                float f = p.fold * c.step;
                pos.x = f * dir.x + pos.x;
                pos.y = dir.y * f + pos.y;
                pos.z = dir.z * f + pos.z;
            }
            float w = 0.0f, h = 0.0f;
            XuiElementGetBounds(p.panelScene, &w, &h);
            D3DXVECTOR3 pivot(0.0f, h, 0.0f);
            XuiElementSetPivot(p.panelScene, &pivot);
            D3DXVECTOR3 at(pos.x - pivot.x, pos.y - pivot.y, pos.z);
            XuiElementSetPosition(p.panelScene, &at);
            float opacity = nearness;
            if (p.fold < kQuarter())
            {
                float f = p.fold * kFour();
                if (!(f > kTiny()))
                    f = kTiny();
                opacity = f * nearness;
            }
            if (pos.x < front.x)
            {
                float r = (pos.x - front.x) / c.step;
                if (r < kMinus1())
                    r = kMinus1();
                opacity = (r + k1) * opacity;
            }
            BOOL show = i >= first && i <= last;
            XuiElementSetShow(p.panelScene, show);
            XuiElementSetShow(p.slot, show);
            XuiElementSetOpacity(p.panelScene, opacity);
            float angle = 0.0f;
            if (inTransition && i == m_panel && m_vars)
                angle = m_vars->Float(vTransitionPanel) * kHalfPi();
            FoldElement(p.panelScene, angle);
        }
    }

    // 9248D27C: the legends from the panel the panel scroller is going to.
    void SetLegends()
    {
        Channel& c = m_channels[m_channel];
        int t = (int)c.scroll.target;
        const wchar_t* texts[4] = { L"", L"", L"", L"" };
        if (t >= 0 && t < (int)c.panels.size())
        {
            HXUIOBJ scene, back;
            FindBackScene(m_hObj, &scene, &back);
            Panel& p = c.panels[t];
            texts[0] = p.atext;
            texts[1] = back ? g_backText.c_str() : L"";
            texts[2] = p.xtext;
            texts[3] = p.ytext;
        }
        for (int i = 0; i < 4; i++)
            if (m_legends[i])
                XuiControlSetText(m_legends[i], texts[i]);
    }

    // 9248D398: the channel scene's Description: the panel index, then the
    // panel's title once everything has settled.
    void SetDescription(Channel& c)
    {
        void* obj = NULL;
        if (!m_channelScene || FAILED(XuiObjectFromHandle(m_channelScene, &obj)) || !obj)
            return;
        CMobyChannelScene* cs = (CMobyChannelScene*)obj;
        wchar_t text[512];
        text[0] = 0;
        if (c.index && c.panels.size() > 1 && !g_indexFormat.empty())
        {
            wchar_t index[128];
            _snwprintf(index, 128, g_indexFormat.c_str(), m_panel + 1, (int)c.panels.size());
            index[127] = 0;
            wcscat_s(text, 512, index);
        }
        if (m_scroll.Settled() && c.scroll.Settled() && c.panels[m_panel].title[0])
            wcscat_s(text, 512, c.panels[m_panel].title);
        if (cs->m_description)
            XuiControlSetText(cs->m_description, text);
    }

    // --- The methods (nxe_strip.h) ---------------------------------------------------

    // 9248F030
    BOOL AddChannel(int id, const wchar_t* init, int position)
    {
        Channel c;
        c.id = id;
        GetAttr(init, L"TITLE", c.title, 64);
        wchar_t value[32];
        if (GetAttr(init, L"STEP", value, 32))
            c.step = (float)wcstod(value, NULL);
        else
            c.step = m_vars ? m_vars->Float(vDefaultSpacing) : 0.0f;
        c.page = GetAttr(init, L"PAGELENTH", value, 32) ? (int)wcstod(value, NULL) : -1;
        c.pageSD = GetAttr(init, L"PAGELENTHSD", value, 32) ? (int)wcstod(value, NULL) : -1;
        wchar_t flag[8];
        if (GetAttr(init, L"INDEX", flag, 8))
            c.index = IsTrue(flag);
        if (m_channel == position && m_channel < (int)m_channels.size())
        {
            std::vector<Panel>& old = m_channels[m_channel].panels;
            for (size_t i = 0; i < old.size(); i++)
            {
                XuiElementSetShow(old[i].panelScene, FALSE);
                XuiElementSetShow(old[i].slot, FALSE);
            }
        }
        if (position == 0xFFFF)
            m_channels.push_back(c);
        else if (position >= 0 && position <= (int)m_channels.size())
            m_channels.insert(m_channels.begin() + position, c);
        else
            return FALSE;
        m_scroll.SetRange((int)m_channels.size() - 1, 1);
        UpdateChannelScene();
        return TRUE;
    }

    // 9248DA40
    BOOL AddPanel(int ci, int id, const wchar_t* init, HXUIOBJ slot, int position)
    {
        if (ci < 0 || ci >= (int)m_channels.size())
            return FALSE;
        if (!slot)
        {
            wchar_t path[128];
            GetAttr(init, L"SCENE", path, 128);
            HRESULT hr = XuiSceneCreate(NULL, path, (void*)init, &slot);
            if (!slot)
            {
                Log("nxe strip: panel scene %S: %08X", path, (unsigned)hr);
                return FALSE;
            }
        }
        HXUIOBJ panelScene = NULL;
        XuiSceneCreate(NULL, L"controlpack://PanelScene.xur", NULL, &panelScene);
        if (!panelScene)
            return FALSE;
        Panel p;
        wchar_t flag[8];
        if (GetAttr(init, L"REFLECT", flag, 8))
            p.reflect = IsTrue(flag);
        if (GetAttr(init, L"SHADOW", flag, 8))
            p.shadow = IsTrue(flag);
        if (GetAttr(init, L"EXTERNAL", flag, 8))
            p.external = IsTrue(flag);
        // 9248DBE4: the slot centred along the panel's bottom; too big for it,
        // no reflection.
        float sw = 0, sh = 0, pw = 0, ph = 0;
        XuiElementGetBounds(slot, &sw, &sh);
        XuiElementGetBounds(panelScene, &pw, &ph);
        D3DXVECTOR3 at((pw - sw) * kHalf, ph - sh, 0.0f);
        XuiElementSetPosition(slot, &at);
        if (sw > pw || sh > ph)
            p.reflect = FALSE;
        HXUIOBJ panel = Child(panelScene, L"Panel");
        PlaceAt(panel, -at.x, 0.0f, 0.0f);
        HXUIOBJ items = Child(panel, p.reflect ? L"ReflectedItems" : L"NonReflectedItems");
        XuiElementSetShow(items, TRUE);
        if (items)
            XuiElementAddChild(items, slot);
        if (p.reflect)
            XuiElementSetShow(Child(panel, L"Reflection"), TRUE);
        if (p.shadow)
            PlaceShadow(panel, at, sw, sh);
        p.id = id;
        p.panelScene = panelScene;
        p.panel = panel;
        p.slot = slot;
        p.items = items;
        GetAttr(init, L"TITLE", p.title, 512);
        GetAttr(init, L"ATEXT", p.atext, 32);
        GetAttr(init, L"ACOMMAND", p.acommand, 128);
        GetAttr(init, L"XTEXT", p.xtext, 32);
        GetAttr(init, L"XCOMMAND", p.xcommand, 128);
        GetAttr(init, L"YTEXT", p.ytext, 32);
        GetAttr(init, L"YCOMMAND", p.ycommand, 128);
        // 9248DDF0 -> 9248F568: XM_SET_DISABLEFOCUSRECURSION (2055), TRUE.
        {
            XUIMessage msg;
            XUIMessageDisableFocusRecursion data;
            XuiMessage(&msg, XM_SET_DISABLEFOCUSRECURSION);
            _XuiMessageExtra(&msg, (XUIMessageData*)&data, sizeof(data));
            data.bDisable = TRUE;
            XuiSendMessage(panelScene, &msg);
        }
        Channel* c = &m_channels[ci];
        float shift = 0.0f;
        if (position < 0)
        {
            position = (int)c->panels.size();
            c->panels.push_back(p);
        }
        else
        {
            if (position > (int)c->panels.size())
                return FALSE;
            c->panels.insert(c->panels.begin() + position, p);
            if (!((float)position > c->scroll.target))
                shift = k1;
            for (size_t i = position + 1; i < c->panels.size(); i++)
                c->panels[i].fold = shift + c->panels[i].fold;
        }
        c->scroll.SetRange((int)c->panels.size() - 1, 0);
        c->scroll.Offset(shift);
        // 9248DEF4: drawn behind the panel before it (in this channel or the
        // ones before), else behind PanelLayer.
        int rc = ci, rp = position - 1;
        while (rp < 0)
        {
            if (--rc < 0)
                break;
            rp = (int)m_channels[rc].panels.size() - 1;
        }
        HXUIOBJ next = rc >= 0 ? m_channels[rc].panels[rp].panelScene : m_panelLayer;
        if (next)
            XuiElementInsertChild(m_hObj, panelScene, Prev(next), next);
        else
            XuiElementAddChild(m_hObj, panelScene);
        XuiElementSetShow(panelScene, FALSE);
        XuiElementSetShow(slot, FALSE);
        LayoutPanels(0.0f);
        return TRUE;
    }

    // 92488668: the panel's Shadow, at the slot's right edge, the slot's height.
    static void PlaceShadow(HXUIOBJ panel, const D3DXVECTOR3& at, float sw, float sh)
    {
        HXUIOBJ shadow = Child(panel, L"Shadow");
        if (!shadow)
            return;
        float w = 0, h = 0;
        XuiElementGetBounds(shadow, &w, &h);
        XuiElementSetBounds(shadow, w, sh);
        PlaceAt(shadow, at.x + sw - k1, at.y, 0.0f);
        XuiElementSetShow(shadow, TRUE);
    }

    // 9248DFE8
    BOOL RemovePanel(int ci, int pi, BOOL settle)
    {
        if (ci < 0 || ci >= (int)m_channels.size() || pi < 0 || pi >= (int)m_channels[ci].panels.size())
            return FALSE;
        Channel& c = m_channels[ci];
        float shift = (float)pi > c.scroll.target ? 0.0f : kMinus1();
        Panel& p = c.panels[pi];
        if (p.external)
            XuiElementUnlink(p.slot);
        XuiElementUnlink(p.panelScene);
        XuiDestroyObject(p.panelScene);
        c.panels.erase(c.panels.begin() + pi);
        c.scroll.SetRange((int)c.panels.size() - 1, 0);
        c.scroll.Offset(shift);
        LayoutPanels(0.0f);
        if (settle && ci == m_channel && pi == (int)m_channels[m_channel].scroll.target)
        {
            SetState(2);
            PendingAction();
        }
        return TRUE;
    }

    // 9248E198
    void RemoveAllPanels(int ci)
    {
        if (ci < 0 || ci >= (int)m_channels.size())
            return;
        while (!m_channels[ci].panels.empty())
            RemovePanel(ci, (int)m_channels[ci].panels.size() - 1, FALSE);
    }

    // 9248E1F8
    BOOL ReplacePanelScene(int ci, int pi, HXUIOBJ slot)
    {
        if (!slot || ci < 0 || ci >= (int)m_channels.size() || pi < 0 || pi >= (int)m_channels[ci].panels.size())
            return FALSE;
        Panel& p = m_channels[ci].panels[pi];
        XuiElementUnlink(p.slot);
        if (!p.external)
            XuiDestroyObject(p.slot);
        p.slot = slot;
        float sw = 0, sh = 0, pw = 0, ph = 0;
        XuiElementGetBounds(slot, &sw, &sh);
        XuiElementGetBounds(p.panelScene, &pw, &ph);
        D3DXVECTOR3 at((pw - sw) * kHalf, ph - sh, 0.0f);
        XuiElementSetPosition(slot, &at);
        HXUIOBJ panel = Child(p.panelScene, L"Panel");
        PlaceAt(panel, -at.x, 0.0f, 0.0f);
        if (p.shadow)
            PlaceShadow(panel, at, sw, sh);
        if (p.items)
            XuiElementAddChild(p.items, slot);
        XuiElementSetShow(p.panelScene, FALSE);
        XuiElementSetShow(slot, FALSE);
        LayoutPanels(0.0f);
        return TRUE;
    }

    // 9248E390
    BOOL GoTo(int ci, int pi, BOOL now)
    {
        if (ci < 0 || ci >= (int)m_channels.size() || pi < 0 || pi >= (int)m_channels[ci].panels.size())
            return FALSE;
        m_scroll.SetTarget((float)ci);
        m_pendingPanel = pi;
        SetState(3);
        if (now)
        {
            m_scroll.Jump((float)ci);
            m_scroll.SetTarget((float)ci);
            m_channel = ci;
            Scroll& ps = m_channels[ci].scroll;
            ps.Jump((float)pi);
            ps.SetTarget((float)pi);
            m_panel = pi;
            PendingAction();
            UpdateChannelScene();
            LayoutPanels(0.0f);
        }
        return TRUE;
    }

    // 9248EB28
    BOOL RemoveChannel(int ci, BOOL settle)
    {
        if (ci < 0 || ci >= (int)m_channels.size())
            return FALSE;
        while (!m_channels[ci].panels.empty())
            RemovePanel(ci, (int)m_channels[ci].panels.size() - 1, settle);
        float shift = (float)ci > m_scroll.target ? 0.0f : kMinus1();
        m_channels.erase(m_channels.begin() + ci);
        m_scroll.SetRange((int)m_channels.size() - 1, 1);
        m_scroll.Offset(shift);
        if (m_channel == ci && m_channel < (int)m_channels.size())
        {
            Channel& c = m_channels[m_channel];
            c.scroll.Jump(0.0f);
            c.scroll.SetTarget(0.0f);
            m_panel = 0;
            for (size_t i = 0; i < c.panels.size(); i++)
                c.panels[i].fold = 0.0f;
        }
        UpdateChannelScene();
        if (settle && ci == m_channel)
        {
            SetState(1);
            PendingAction();
        }
        return TRUE;
    }

    // 9248ECF0
    void RemoveAllChannels()
    {
        while (!m_channels.empty())
            RemoveChannel((int)m_channels.size() - 1, FALSE);
    }

    // 9248BCB8
    BOOL SetPanelText(int ci, int pi, const wchar_t* init)
    {
        if (ci < 0 || ci >= (int)m_channels.size() || pi < 0 || pi >= (int)m_channels[ci].panels.size())
            return FALSE;
        Panel& p = m_channels[ci].panels[pi];
        BOOL any = FALSE;
        wchar_t v[512];
        if (GetAttr(init, L"TITLE", v, 512)) { wcsncpy_s(p.title, 512, v, _TRUNCATE); any = TRUE; }
        if (GetAttr(init, L"ATEXT", v, 512)) { wcsncpy_s(p.atext, 32, v, _TRUNCATE); any = TRUE; }
        if (GetAttr(init, L"ACOMMAND", v, 512)) { wcsncpy_s(p.acommand, 128, v, _TRUNCATE); any = TRUE; }
        if (GetAttr(init, L"XTEXT", v, 512)) { wcsncpy_s(p.xtext, 32, v, _TRUNCATE); any = TRUE; }
        if (GetAttr(init, L"XCOMMAND", v, 512)) { wcsncpy_s(p.xcommand, 128, v, _TRUNCATE); any = TRUE; }
        if (GetAttr(init, L"YTEXT", v, 512)) { wcsncpy_s(p.ytext, 32, v, _TRUNCATE); any = TRUE; }
        if (GetAttr(init, L"YCOMMAND", v, 512)) { wcsncpy_s(p.ycommand, 128, v, _TRUNCATE); any = TRUE; }
        return any;
    }

    HXUIOBJ m_anchor, m_channelLayer, m_panelLayer;       // +8, +C, +10
    std::vector<Channel> m_channels;                      // +14
    HXUIOBJ m_channelScene, m_variablesScene;             // +24, +28
    CVariablesScene* m_vars;                              // +2C
    HXUIOBJ m_legends[4];                                 // +30..+3C
    int m_channel, m_panel, m_pendingPanel;               // +50, +54, +58
    Scroll m_scroll;                                      // +5C
    DWORD m_held;                                         // +84
    MobyCommandFn m_command;                              // +88
    void* m_commandContext;                               // +8C
    MobyEventFn m_event;                                  // +90
    void* m_eventContext;                                 // +94
    int m_state;                                          // +98
    float m_stateTime;                                    // +9C
    DWORD m_lastTick;                                     // (the XDK's timer has no elapsed time)
};

// --- The methods, locked as 9199's wrappers lock (+A0) ------------------------------------

namespace {

struct Lock
{
    MobyStrip* s;
    Lock(MobyStrip* strip) : s(strip) { EnterCriticalSection(&s->m_lock); }
    ~Lock() { LeaveCriticalSection(&s->m_lock); }
};

}  // namespace

MobyStrip* MobyStripFromHandle(HXUIOBJ scene)
{
    HXUICLASS cls = XuiFindClass(L"MobyRootScene");
    HXUIOBJ obj = cls && scene ? XuiDynamicCast(scene, cls) : NULL;
    void* p = NULL;
    if (!obj || FAILED(XuiObjectFromHandle(obj, &p)))
        return NULL;
    return (MobyStrip*)p;
}

int MobyChannelIndex(MobyStrip* s, int id)
{
    Lock l(s);
    for (size_t i = 0; i < s->m_channels.size(); i++)
        if (s->m_channels[i].id == id)
            return (int)i;
    return -1;
}

int MobyChannelId(MobyStrip* s, int i)
{
    Lock l(s);
    return i >= 0 && i < (int)s->m_channels.size() ? s->m_channels[i].id : -1;
}

int MobyPanelCount(MobyStrip* s, int i)
{
    Lock l(s);
    return i >= 0 && i < (int)s->m_channels.size() ? (int)s->m_channels[i].panels.size() : -1;
}

int MobyPanelIndex(MobyStrip* s, int ci, int id)
{
    Lock l(s);
    if (ci < 0 || ci >= (int)s->m_channels.size())
        return -1;
    const std::vector<Panel>& p = s->m_channels[ci].panels;
    for (size_t i = 0; i < p.size(); i++)
        if (p[i].id == id)
            return (int)i;
    return -1;
}

int MobyPanelId(MobyStrip* s, int ci, int pi)
{
    Lock l(s);
    if (ci < 0 || ci >= (int)s->m_channels.size() || pi < 0 || pi >= (int)s->m_channels[ci].panels.size())
        return -1;
    return s->m_channels[ci].panels[pi].id;
}

HXUIOBJ MobyPanelScene(MobyStrip* s, int ci, int pi)
{
    Lock l(s);
    if (ci < 0 || ci >= (int)s->m_channels.size() || pi < 0 || pi >= (int)s->m_channels[ci].panels.size())
        return NULL;
    return s->m_channels[ci].panels[pi].slot;
}

BOOL MobySetPanelText(MobyStrip* s, int ci, int pi, const wchar_t* init)
{
    Lock l(s);
    return s->SetPanelText(ci, pi, init);
}

void MobyGetCurrent(MobyStrip* s, int* ci, int* pi)
{
    Lock l(s);
    // 9248BEB0
    *ci = s->m_channel;
    if (s->m_channel >= 0 && s->m_channel < (int)s->m_channels.size())
        *pi = (int)s->m_channels[s->m_channel].scroll.target;
    else
        *ci = *pi = -1;
}

BOOL MobyAddChannel(MobyStrip* s, int id, const wchar_t* init, int position)
{
    Lock l(s);
    return s->AddChannel(id, init, position);
}

BOOL MobyAddPanel(MobyStrip* s, int ci, int id, const wchar_t* init, HXUIOBJ slot, int position)
{
    Lock l(s);
    return s->AddPanel(ci, id, init, slot, position);
}

BOOL MobyRemovePanel(MobyStrip* s, int ci, int pi, BOOL settle)
{
    Lock l(s);
    return s->RemovePanel(ci, pi, settle);
}

void MobyRemoveAllPanels(MobyStrip* s, int ci)
{
    Lock l(s);
    s->RemoveAllPanels(ci);
}

BOOL MobyReplacePanelScene(MobyStrip* s, int ci, int pi, HXUIOBJ slot)
{
    Lock l(s);
    return s->ReplacePanelScene(ci, pi, slot);
}

BOOL MobyGoTo(MobyStrip* s, int ci, int pi, BOOL now)
{
    Lock l(s);
    return s->GoTo(ci, pi, now);
}

BOOL MobyRemoveChannel(MobyStrip* s, int ci, BOOL settle)
{
    Lock l(s);
    return s->RemoveChannel(ci, settle);
}

void MobyRemoveAllChannels(MobyStrip* s)
{
    Lock l(s);
    s->RemoveAllChannels();
}

void MobySetCommandHandler(MobyStrip* s, MobyCommandFn fn, void* context)
{
    Lock l(s);
    s->m_command = fn;
    s->m_commandContext = context;
}

void MobySetEventHandler(MobyStrip* s, MobyEventFn fn, void* context)
{
    Lock l(s);
    s->m_event = fn;
    s->m_eventContext = context;
}

void MobySetHostStrings(const wchar_t* backText, const wchar_t* indexFormat)
{
    g_backText = backText ? backText : L"";
    g_indexFormat = indexFormat ? indexFormat : L"";
}

void RegisterNxeStripClasses()
{
    Log("nxe: VariablesScene %08X", (unsigned)CVariablesScene::Register());
    Log("nxe: MobyChannelScene %08X", (unsigned)CMobyChannelScene::Register());
    Log("nxe: MobyRootScene %08X", (unsigned)MobyStrip::Register());
}

bool NxeStripTest()
{
    return GetSetting("nxe.test") == "strip";
}

void NxeStripTestFill(HXUIOBJ scene)
{
    MobyStrip* s = MobyStripFromHandle(scene);
    Log("nxe strip test: MobyRootScene %s", s ? "found" : "NOT found");
    if (!s)
        return;
    std::wstring slots;
    if (!PackageLocator(L"slots", slots))
    {
        Log("nxe strip test: no slots package");
        return;
    }
    static const wchar_t* const kFirst[] = { L"GamesSlotScene.xur", L"VideoSlotScene.xur", L"MusicSlotScene.xur",
                                             L"PhotosSlotScene.xur", L"SettingsSlotScene.xur" };
    static const wchar_t* const kSecond[] = { L"GamerCardSlotScene.xur", L"MediaCenterSlotScene.xur",
                                              L"TraySlotScene.xur" };
    MobyAddChannel(s, 1, L"TITLE|Test 1|ICON||STEP|510", 0xFFFF);
    MobyAddChannel(s, 2, L"TITLE|Test 2|ICON||STEP|510", 0xFFFF);
    for (int c = 0; c < 2; c++)
    {
        const wchar_t* const* list = c ? kSecond : kFirst;
        int n = c ? 3 : 5;
        for (int i = 0; i < n; i++)
        {
            std::wstring init = L"SCENE|" + slots + list[i] + L"|TITLE|" + list[i];
            BOOL ok = MobyAddPanel(s, c, 100 * (c + 1) + i, init.c_str(), NULL, -1);
            Log("nxe strip test: channel %d panel %S: %s", c, list[i], ok ? "added" : "FAILED");
        }
    }
    for (BYTE u = 0; u < 4; u++)
        XuiElementSetUserFocus(scene, u);
}

}  // namespace nxe
