// The original Xbox dashboard's world (see xs_dash.h).
#include "theme/xbox/xs_dash.h"

#include <math.h>
#include <string.h>
#include <algorithm>

#include "platform/log.h"

#undef min
#undef max

namespace dash {

using xs::Value;
using xs::Args;
using xs::Ref;

const float kPi = 3.14159265f;

// --- quaternions (x, y, z, w: as D3DX keeps them) -------------------------------------
void QuatAxis(float x, float y, float z, float angle, float* q)
{
    float n = sqrtf(x * x + y * y + z * z);
    if (n > 0) { x /= n; y /= n; z /= n; }
    float s = sinf(angle / 2);
    q[0] = x * s;
    q[1] = y * s;
    q[2] = z * s;
    q[3] = cosf(angle / 2);
}

// D3DXQuaternionSlerp's: the shorter way round.
void Slerp(const float* a, const float* b, float u, float* out)
{
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    float sign = 1;
    if (d < 0) { d = -d; sign = -1; }
    float ka, kb;
    if (1 - d > 1e-5f)
    {
        float th = acosf(d), s = sinf(th);
        ka = sinf((1 - u) * th) / s;
        kb = sinf(u * th) / s;
    }
    else
    {
        ka = 1 - u;
        kb = u;
    }
    for (int i = 0; i < 4; i++)
        out[i] = ka * a[i] + sign * kb * b[i];
}

// --- the classes' fields (the xbe's lists, 174xxx-176xxx), and their defaults ----------
struct Spec
{
    const wchar_t* cls;         // NULL: every class
    const wchar_t* name;
    Field::Kind kind;
    const char* def;            // numbers, a string, "1"/"0" for a bool
};

const Spec kSpecs[] = {
    { NULL, L"visible", Field::kBool, "1" },
    // The groups' children (CGroup's, 174C5C: an Inline's before it loads too).
    { L"Group", L"children", Field::kNodes, "" },
    { L"Transform", L"children", Field::kNodes, "" },
    { L"Inline", L"children", Field::kNodes, "" },
    { L"Spinner", L"children", Field::kNodes, "" },
    { L"Level", L"children", Field::kNodes, "" },
    { L"Layer", L"children", Field::kNodes, "" },
    { L"HUD", L"children", Field::kNodes, "" },
    { L"Billboard", L"children", Field::kNodes, "" },
    { L"Layout", L"children", Field::kNodes, "" },
    { L"PeriodicAudioGroup", L"children", Field::kNodes, "" },
    { L"Transform", L"translation", Field::kFloats, "0 0 0" },
    { L"Transform", L"rotation", Field::kFloats, "0 0 1 0" },
    { L"Transform", L"scale", Field::kFloats, "1 1 1" },
    { L"Transform", L"center", Field::kFloats, "0 0 0" },
    { L"Transform", L"scaleOrientation", Field::kFloats, "0 0 1 0" },
    { L"Transform", L"fade", Field::kFloats, "0" },
    { L"Transform", L"alpha", Field::kFloats, "1" },
    { L"Transform", L"moving", Field::kBool, "0" },
    { L"Spinner", L"rpm", Field::kFloats, "1" },
    { L"Spinner", L"axis", Field::kFloats, "0 1 0" },
    { L"Spinner", L"angle", Field::kFloats, "0" },
    { L"Waver", L"rpm", Field::kFloats, "1" },              // (4EA20)
    { L"Waver", L"axis", Field::kFloats, "0 1 0" },
    { L"Waver", L"field", Field::kFloats, "0.7853982" },
    { L"Viewpoint", L"fieldOfView", Field::kFloats, "0.785398" },
    { L"Viewpoint", L"position", Field::kFloats, "0 0 10" },
    { L"Viewpoint", L"orientation", Field::kFloats, "0 0 1 0" },
    { L"Viewpoint", L"jump", Field::kBool, "1" },
    { L"Viewpoint", L"isBound", Field::kBool, "0" },
    { L"Joystick", L"isBound", Field::kBool, "0" },
    { L"Joystick", L"enableGamepad", Field::kBool, "1" },
    { L"Joystick", L"enableRemote", Field::kBool, "1" },
    { L"Joystick", L"enableSecretKey", Field::kBool, "0" },
    { L"Joystick", L"secretKey", Field::kString, "" },
    { L"Joystick", L"LastActivePort", Field::kFloats, "0" },
    { L"Text", L"text", Field::kString, "" },
    { L"Text", L"font", Field::kString, "" },
    { L"Text", L"justify", Field::kString, "" },
    { L"Text", L"translate", Field::kBool, "0" },
    { L"Text", L"width", Field::kFloats, "0" },
    { L"Sphere", L"radius", Field::kFloats, "1" },
    { L"MaxMaterial", L"name", Field::kString, "" },
    { L"MaxMaterial", L"param", Field::kFloats, "0" },
    { L"ImageTexture", L"url", Field::kString, "" },
    { L"ImageTexture", L"alpha", Field::kBool, "0" },
    { L"Mesh", L"url", Field::kString, "" },
    { L"Layer", L"fade", Field::kFloats, "0" },
    { L"Layer", L"transparency", Field::kFloats, "0" },
    { L"Level", L"archive", Field::kString, "" },
    { L"Level", L"unloadable", Field::kBool, "1" },
    { L"Inline", L"url", Field::kString, "" },
    { L"Inline", L"preload", Field::kBool, "0" },
    { L"AudioClip", L"isActive", Field::kBool, "0" },
    { L"AudioClip", L"transportMode", Field::kFloats, "0" },
    { L"AudioClip", L"progress", Field::kFloats, "0" },
    { L"AudioClip", L"volume", Field::kFloats, "1" },
    { L"AudioClip", L"url", Field::kString, "" },
    { L"TimeSensor", L"cycleInterval", Field::kFloats, "1" },
    { L"TimeSensor", L"enabled", Field::kBool, "1" },
    { L"TimeSensor", L"isActive", Field::kBool, "0" },
    { L"DiscDrive", L"discType", Field::kString, "" },
    { L"DiscDrive", L"locked", Field::kBool, "0" },
    { L"DiscDrive", L"bDeferNotification", Field::kBool, "0" },
    { L"MemoryMonitor", L"curDevUnit", Field::kFloats, "8" },      // (the hard disk)
    { L"MemoryMonitor", L"invalidDevUnit", Field::kFloats, "0" },
    { L"MemoryMonitor", L"blockInsertion", Field::kBool, "0" },
    { L"MemoryMonitor", L"enumerationOn", Field::kBool, "1" },
    { L"LiveAccounts", L"currentAccount", Field::kFloats, "0" },
    { L"LiveAccounts", L"newAccountFromMU", Field::kFloats, "0" },
    { L"LiveAccounts", L"bLogon", Field::kBool, "0" },
    { L"ScreenSaver", L"enabled", Field::kBool, "1" },
    { L"ScreenSaver", L"isActive", Field::kBool, "0" },
    { L"ScreenSaver", L"delay", Field::kFloats, "300" },        // (400F0's)
    { L"Screen", L"brightness", Field::kFloats, "1" },
    { L"Background", L"skyColor", Field::kFloats, "0 0 0" },
    { L"Background", L"isBound", Field::kBool, "0" },
    { L"Background", L"alpha", Field::kFloats, "1" },
    { L"MusicCollection", L"copyProgress", Field::kFloats, "0" },
    { L"MusicCollection", L"error", Field::kFloats, "0" },
    { L"Recovery", L"recoveryProgress", Field::kFloats, "0" },
    { L"Keyboard", L"string", Field::kString, "" },
    { L"Settings", L"file", Field::kString, "" },
    { L"Settings", L"section", Field::kString, "" },
    { L"Folder", L"path", Field::kString, "" },
    { L"Folder", L"name", Field::kString, "" },
    { L"Folder", L"files", Field::kNodes, "" },
    { L"Folder", L"subFolders", Field::kNodes, "" },
    { L"File", L"name", Field::kString, "" },
    { L"File", L"path", Field::kString, "" },
    { L"File", L"type", Field::kString, "" },
    { L"Keyboard", L"mode", Field::kFloats, "0" },
    { L"Keyboard", L"shift", Field::kBool, "0" },
    { L"Keyboard", L"caps", Field::kBool, "0" },
    { L"Box", L"size", Field::kFloats, "2 2 2" },
    // (CSavedGameGrid's, 174948; no unit till the screen gives one)
    { L"SavedGameGrid", L"curDevUnit", Field::kFloats, "-1" },
    { L"SavedGameGrid", L"curTitle", Field::kFloats, "0" },
    { L"SavedGameGrid", L"curGridItem", Field::kFloats, "-1" },
    { L"SavedGameGrid", L"nPrefColumn", Field::kFloats, "-1" },
    { L"SavedGameGrid", L"iconRowScroll", Field::kFloats, "0" },
    { L"SavedGameGrid", L"iconsPerRow", Field::kFloats, "4" },
    { L"SavedGameGrid", L"scroll", Field::kFloats, "0" },
    { L"SavedGameGrid", L"smallIconSpacing", Field::kFloats, "0.227" },
    { L"SavedGameGrid", L"renderIcons", Field::kBool, "0" },
    { L"SavedGameGrid", L"detachIcon", Field::kBool, "0" },
    { L"SavedGameGrid", L"isActive", Field::kBool, "0" },
    { L"SavedGameGrid", L"deleteUserContent", Field::kBool, "0" },
    { NULL, NULL, Field::kNone, NULL }
};

void Default(Field& f, const Spec& s)
{
    f.kind = s.kind;
    if (s.kind == Field::kFloats)
    {
        const char* p = s.def;
        while (*p)
        {
            char* end = NULL;
            double d = strtod(p, &end);
            if (end == p)
                break;
            f.f.push_back((float)d);
            p = end;
        }
    }
    else if (s.kind == Field::kString)
        for (const char* p = s.def; *p; p++) f.s += (wchar_t)*p;
    else if (s.kind == Field::kBool)
        f.b = s.def[0] == '1';
}

// --- nodes ----------------------------------------------------------------------------------
// A node's list field, live, as the scripts index it (c.children[0]).
struct NodeList : xs::Obj
{
    Ref owner;
    std::wstring field;
    NodeList(const Ref& o, const std::wstring& f) : owner(o), field(f) {}
    const wchar_t* Class() const { return L"Array"; }
    const std::vector<Ref>* List() const { return ((Node*)owner.get())->Children(field.c_str()); }
    bool Get(xs::Engine& e, const std::wstring& name, Value& out)
    {
        if (name == L"length")
        {
            const std::vector<Ref>* l = List();
            out = Value::Number(l ? (double)l->size() : 0);
            return true;
        }
        return xs::Obj::Get(e, name, out);
    }
    bool Call(xs::Engine& e, const std::wstring& name, Args& args, Value& out)
    {
        (void)args;
        return name == L"length" && Get(e, name, out);
    }
    bool GetIndex(xs::Engine& e, const Value& key, Value& out)
    {
        (void)e;
        const std::vector<Ref>* l = List();
        int i = key.ToInt();
        out = l && i >= 0 && i < (int)l->size() ? Value::Object((*l)[i]) : Value();
        return true;
    }
};

const Field* Node::F(const wchar_t* name) const
{
    std::map<std::wstring, Field>::const_iterator i = fields.find(name);
    return i != fields.end() ? &i->second : NULL;
}

float Node::Num(const wchar_t* name, float def, size_t i) const
{
    const Field* f = F(name);
    return f && f->kind == Field::kFloats && i < f->f.size() ? f->f[i] : def;
}

const std::wstring& Node::Str(const wchar_t* name) const
{
    static const std::wstring kNone;
    const Field* f = F(name);
    return f && f->kind == Field::kString ? f->s : kNone;
}

bool Node::Bool(const wchar_t* name, bool def) const
{
    const Field* f = F(name);
    return f && f->kind == Field::kBool ? f->b : f && f->kind == Field::kFloats && !f->f.empty() ? f->f[0] != 0 : def;
}

Node* Node::Child(const wchar_t* name) const
{
    const Field* f = F(name);
    return f && f->kind == Field::kNode ? (Node*)f->node.get() : NULL;
}

const std::vector<Ref>* Node::Children(const wchar_t* name) const
{
    const Field* f = F(name);
    return f && f->kind == Field::kNodes ? &f->nodes : NULL;
}

void Node::SetBool(const wchar_t* name, bool b)
{
    Field& f = fields[name];
    f.kind = Field::kBool;
    f.b = b;
}

void Node::SetNum(const wchar_t* name, float v)
{
    Field& f = fields[name];
    f.kind = Field::kFloats;
    f.f.assign(1, v);
}

void Node::SetStr(const wchar_t* name, const std::wstring& s)
{
    Field& f = fields[name];
    f.kind = Field::kString;
    f.s = s;
}

bool Node::Fire(const wchar_t* name, Args* args)
{
    std::map<std::wstring, const xs::Func*>::const_iterator h = handlers.find(name);
    if (h == handlers.end())
        return false;
    Args none;
    Value out;
    world->CallFunc(h->second, scope, Value::Object(shared_from_this()), args ? *args : none, out);
    return true;
}

Node* FindIn(Node* n, const std::wstring& def, int depth)
{
    if (!n || depth > 64)
        return NULL;
    for (std::map<std::wstring, Field>::iterator i = n->fields.begin(); i != n->fields.end(); ++i)
    {
        Field& f = i->second;
        if (f.kind == Field::kNode && f.node)
        {
            Node* c = (Node*)f.node.get();
            if (c->def == def)
                return c;
            if (Node* r = FindIn(c, def, depth + 1))
                return r;
        }
        else if (f.kind == Field::kNodes)
            for (size_t k = 0; k < f.nodes.size(); k++)
            {
                Node* c = (Node*)f.nodes[k].get();
                if (!c)
                    continue;
                if (c->def == def)
                    return c;
                if (Node* r = FindIn(c, def, depth + 1))
                    return r;
            }
    }
    return NULL;
}

Node* Node::Find(const std::wstring& def)
{
    std::map<std::wstring, Node*>::iterator i = found.find(def);
    if (i != found.end())
        return i->second;
    Node* n = FindIn(this, def, 0);
    found[def] = n;
    return n;
}

Value FieldToValue(Node* n, const std::wstring& name, const Field& f)
{
    switch (f.kind)
    {
    case Field::kFloats:
    {
        if (f.f.size() == 1)
            return Value::Number(f.f[0]);
        if (f.f.size() == 3)
            return Value::Object(Ref(new xs::Vector3(f.f[0], f.f[1], f.f[2])));
        std::shared_ptr<xs::Array> a(new xs::Array);
        for (size_t i = 0; i < f.f.size(); i++)
            a->items.push_back(Value::Number(f.f[i]));
        return Value::Object(a);
    }
    case Field::kString: return Value::String(f.s);
    case Field::kBool: return Value::Bool(f.b);
    case Field::kNode: return f.node ? Value::Object(f.node) : Value::Null();
    case Field::kNodes: return Value::Object(Ref(new NodeList(n->shared_from_this(), name)));
    default: return Value();
    }
}

bool Node::Get(xs::Engine& e, const std::wstring& name, Value& out)
{
    std::map<std::wstring, Field>::const_iterator f = fields.find(name);
    if (f != fields.end())
    {
        out = FieldToValue(this, name, f->second);
        return true;
    }
    std::map<std::wstring, const xs::Func*>::const_iterator h = handlers.find(name);
    if (h != handlers.end())
    {
        out = Value::Object(Ref(new xs::Function(h->second, scope)));
        return true;
    }
    if (xs::Obj::Get(e, name, out))
        return true;
    if (Node* d = Find(name))
    {
        out = Value::Object(d->shared_from_this());
        return true;
    }
    return false;
}

// A bare name in its own handler: its fields, handlers and properties (not
// the DEFs under it).
bool Node::Own(xs::Engine& e, const std::wstring& name, Value& out)
{
    std::map<std::wstring, Field>::const_iterator f = fields.find(name);
    if (f != fields.end())
    {
        out = FieldToValue(this, name, f->second);
        return true;
    }
    std::map<std::wstring, const xs::Func*>::const_iterator h = handlers.find(name);
    if (h != handlers.end())
    {
        out = Value::Object(Ref(new xs::Function(h->second, scope)));
        return true;
    }
    return xs::Obj::Own(e, name, out);
}

bool Node::PutOwn(xs::Engine& e, const std::wstring& name, const Value& v)
{
    return fields.count(name) && Put(e, name, v);
}

bool Node::Put(xs::Engine& e, const std::wstring& name, const Value& v)
{
    (void)e;
    std::map<std::wstring, Field>::iterator i = fields.find(name);
    if (i == fields.end())
    {
        // A handler given another function (SlopDash's add-ons wrap the
        // dashboard's: theSettingsJoystick.OnADown = SlopDashOnADown).
        std::map<std::wstring, const xs::Func*>::iterator h = handlers.find(name);
        xs::Function* fn = v.IsObject() ? v.o->AsFunction() : NULL;
        if (h != handlers.end() && fn)
        {
            h->second = fn->f;
            return true;
        }
        // (or one it hadn't: theFilesMenu's joystick given OnLeftDown)
        if (fn && name.size() > 2 && name[0] == L'O' && name[1] == L'n' && iswupper(name[2]))
        {
            handlers[name] = fn->f;
            return true;
        }
        return false;                   // (the engine keeps it as a property)
    }
    Field& f = i->second;
    switch (f.kind)
    {
    case Field::kFloats:
        f.f.clear();
        if (v.IsObject() && v.o->AsArray())
        {
            xs::Array* a = v.o->AsArray();
            for (size_t k = 0; k < a->items.size(); k++)
                f.f.push_back((float)a->items[k].ToNumber());
        }
        else if (v.IsObject() && wcscmp(v.o->Class(), L"Vector3") == 0)
        {
            const xs::Vector3* p = (const xs::Vector3*)v.o.get();
            for (int k = 0; k < 3; k++)
                f.f.push_back((float)p->v[k]);
        }
        else
            f.f.push_back((float)v.ToNumber());
        break;
    case Field::kString: f.s = v.ToString(); break;
    case Field::kBool: f.b = v.Truthy(); break;
    case Field::kNode:
        f.node = v.IsObject() ? v.o : Ref();
        break;
    default:
        return false;
    }
    Changed(name);
    return true;
}

bool Node::Call(xs::Engine& e, const std::wstring& name, Args& args, Value& out)
{
    (void)e;
    if (Method(name, args, out))
        return true;
    // Every node's: none the scripts use but the classes' own.
    return false;
}

// --- Transform -------------------------------------------------------------------------------
void Transform::Made()
{
    for (int k = 0; k < 3; k++)
    {
        t.from[k] = t.to[k] = Num(L"translation", 0, k);
        s.from[k] = s.to[k] = Num(L"scale", 1, k);
    }
    a.from[0] = a.to[0] = Num(L"alpha", 1);
    QuatAxis(Num(L"rotation", 0, 0), Num(L"rotation", 0, 1), Num(L"rotation", 1, 2), Num(L"rotation", 0, 3), qTo);
    memcpy(qFrom, qTo, sizeof(qTo));
}

float Progress(float fade, double started, double now)
{
    return fade > 0 ? (float)((now - started) / fade) : 1.0f;
}

void Now3(const Moving& m, float fade, double now, float* out)
{
    float u = Progress(fade, m.started, now);
    for (int k = 0; k < 3; k++)
        out[k] = u < 1 ? m.from[k] + (m.to[k] - m.from[k]) * u : m.to[k];
}

void Transform::Translation(double now, float* out) const { Now3(t, Fade(), now, out); }
void Transform::Scale(double now, float* out) const { Now3(s, Fade(), now, out); }

float Transform::Alpha(double now) const
{
    float u = Progress(Fade(), a.started, now);
    return u < 1 ? a.from[0] + (a.to[0] - a.from[0]) * u : a.to[0];
}

void Transform::Rotation(double now, float* q) const
{
    float u = Progress(Fade(), qStarted, now);
    if (u < 1)
        Slerp(qFrom, qTo, u, q);
    else
        memcpy(q, qTo, sizeof(qTo));
}

// A move over the fade: from where it is now to the new value (at once with no fade).
void MoveTo(Moving& m, float fade, double now, const float* to, int n)
{
    float cur[4];
    Now3(m, fade, now, cur);
    if (n == 1)
    {
        float u = Progress(fade, m.started, now);
        cur[0] = u < 1 ? m.from[0] + (m.to[0] - m.from[0]) * u : m.to[0];
    }
    for (int k = 0; k < n; k++)
    {
        m.from[k] = fade > 0 ? cur[k] : to[k];
        m.to[k] = to[k];
    }
    m.started = now;
}

// A script setting the field itself (c.thing.translation = ...): there at once.
void Transform::Changed(const std::wstring& name)
{
    Moving* m = name == L"translation" ? &t : name == L"scale" ? &s : name == L"alpha" ? &a : NULL;
    if (!m)
        return;
    const std::vector<float>& f = fields[name].f;
    for (size_t k = 0; k < 3 && k < f.size(); k++)
        m->from[k] = m->to[k] = f[k];
    m->started = -1e9;
}

bool Transform::Method(const std::wstring& name, Args& args, Value& out)
{
    (void)out;
    float v[4];
    for (int k = 0; k < 4; k++)
        v[k] = k < (int)args.size() ? (float)args[k].ToNumber() : 0;
    double now = world->Now();
    float fade = Fade();
    // (the field too: a script reading .translation gets where it's going, as
    // the xbe's +8C is: UIX Lite's Launcher reads its rows' back to move them)
    if (name == L"SetTranslation")
    {
        MoveTo(t, fade, now, v, 3);
        fields[L"translation"].f.assign(v, v + 3);
    }
    else if (name == L"SetScale")
    {
        MoveTo(s, fade, now, v, 3);
        fields[L"scale"].f.assign(v, v + 3);
    }
    else if (name == L"SetAlpha")
    {
        MoveTo(a, fade, now, v, 1);
        fields[L"alpha"].f.assign(v, v + 1);
    }
    else if (name == L"SetRotation")
    {
        float cur[4];
        Rotation(now, cur);
        QuatAxis(v[0], v[1], v[2], v[3], qTo);
        memcpy(qFrom, fade > 0 ? cur : qTo, sizeof(cur));
        qStarted = now;
    }
    else if (name == L"SetCenter" || name == L"SetScaleOrientation")
    {
        Field& f = fields[name == L"SetCenter" ? L"center" : L"scaleOrientation"];
        f.kind = Field::kFloats;
        f.f.assign(v, v + (name == L"SetCenter" ? 3 : 4));
    }
    else if (name == L"DisappearAfter")
        hideAt = now + v[0];
    else
        return false;
    return true;
}

// --- Spinner, Waver, Layer -----------------------------------------------------------------------
float Spinner::Angle(double now) const
{
    if (type == L"Waver")       // 4EAF0: sin(rpm * t * pi / 60) * field / 2
        return sinf((float)(Num(L"rpm", 1) * now * kPi / 60)) * Num(L"field", kPi / 4) * 0.5f;
    return (float)angle;
}

void Layer::Made()
{
    clear.from[0] = clear.to[0] = Num(L"transparency");
}

void Layer::Changed(const std::wstring& name)
{
    if (name == L"transparency")
    {
        float to = Num(L"transparency");
        MoveTo(clear, Num(L"fade"), world->Now(), &to, 1);
    }
}

float Layer::Alpha(double now) const
{
    float fade = Num(L"fade");
    float u = Progress(fade, clear.started, now);
    float t = u < 1 ? clear.from[0] + (clear.to[0] - clear.from[0]) * u : clear.to[0];
    return 1 - t;
}

// --- Inline, Scene, Level, Joystick, Material ------------------------------------------------------
void Inline::Changed(const std::wstring& name)
{
    (void)name;                 // (World::Update loads it once it shows)
}

bool Scene::Get(xs::Engine& e, const std::wstring& name, Value& out)
{
    std::map<std::wstring, Value>::const_iterator i = own->vars.find(name);
    if (i != own->vars.end())
    {
        out = i->second;
        return true;
    }
    return Node::Get(e, name, out);
}

bool Level::Method(const std::wstring& name, Args& args, Value& out)
{
    (void)args; (void)out;
    if (name == L"GoTo" || name == L"GoBackTo")
    {
        world->GoTo(this, name == L"GoBackTo");
        return true;
    }
    return false;
}

void Joystick::Changed(const std::wstring& name)
{
    if (name == L"isBound")
        world->Focus(this, Bool(L"isBound"));
}

void Material::Changed(const std::wstring& name)
{
    if (name == L"param" && Num(L"param") > 0)
        flashed = world->Now();
}

struct ViewpointNode : Node
{
    void Changed(const std::wstring& name)
    {
        if (name == L"isBound" && Bool(L"isBound"))
            world->BindViewpoint(this);
    }
};

// --- the dashboard's own objects (theConfig and the like) ------------------------------------------
struct Builtin : Node
{
    std::map<std::wstring, bool> told;      // methods it doesn't know: logged once
    bool Method(const std::wstring& name, Args& args, Value& out);
};

std::wstring W(const char* s)
{
    std::wstring w;
    for (; *s; s++) w += (wchar_t)*s;
    return w;
}

// The time zones, in the dashboard's order (the xbe's table at 142B8, last
// first; settings3.xap's sTimeZoneElements): keys of its string table.
const wchar_t* const kTimeZoneKeys[] = {
    L"GMT-12", L"GMT-11", L"GMT-10", L"GMT-09YDT", L"GMT-09PDT", L"GMT-07MST", L"GMT-07MDT", L"GMT-06CAST",
    L"GMT-06CDT", L"GMT-06MDT", L"GMT-06CCST", L"GMT-05EDT", L"GMT-05EST", L"GMT-05SPST", L"GMT-04ADT",
    L"GMT-04SWST", L"GMT-04PSDT", L"GMT-03:30", L"GMT-03ESDT", L"GMT-03SEST", L"GMT-03GDT", L"GMT-02",
    L"GMT-01ADT", L"GMT-01WAT", L"GMT+00GST", L"GMT+00BST", L"GMT+01WEDT", L"GMT+01CEDT", L"GMT+01RDT",
    L"GMT+01SCDT", L"GMT+01WDST", L"GMT+02GTDT", L"GMT+02EEDT", L"GMT+02EDT", L"GMT+02SAST", L"GMT+02FLDT",
    L"GMT+02JST", L"GMT+03ADT", L"GMT+03AST", L"GMT+03RDT", L"GMT+03EAST", L"GMT+03:30", L"GMT+04AST",
    L"GMT+04CDT", L"GMT+04:30", L"GMT+05EDT", L"GMT+05WAST", L"GMT+05:30", L"GMT+05:45", L"GMT+06NCDT",
    L"GMT+06CAST", L"GMT+06SRST", L"GMT+06:30", L"GMT+07SAST", L"GMT+07NADT", L"GMT+08CST", L"GMT+08NEDT",
    L"GMT+08MPST", L"GMT+08AWST", L"GMT+08TST", L"GMT+09TST", L"GMT+09KST", L"GMT+09YDT", L"GMT+09:30ACDT",
    L"GMT+09:30ACST", L"GMT+10AEST", L"GMT+10AEDT", L"GMT+10WPST", L"GMT+10TDT", L"GMT+10VDT", L"GMT+11",
    L"GMT+12NZDT", L"GMT+12FST", L"GMT+13", L"GMT+14" };
const int kTimeZones = (int)(sizeof(kTimeZoneKeys) / sizeof(kTimeZoneKeys[0]));

// The zone for the console's own offset (bias: minutes west of UTC, as
// Windows keeps it): the first key of that offset; GMT's the British one.
int TimeZoneIndex(int bias)
{
    int offset = -bias, first = -1;
    for (int i = 0; i < kTimeZones; i++)
    {
        const wchar_t* k = kTimeZoneKeys[i] + 3;
        int sign = k[0] == L'-' ? -1 : 1, h = (k[1] - L'0') * 10 + (k[2] - L'0'), m = 0;
        if (k[3] == L':')
            m = (k[4] - L'0') * 10 + (k[5] - L'0');
        if (sign * (h * 60 + m) == offset)
        {
            if (offset == 0 && wcscmp(kTimeZoneKeys[i], L"GMT+00BST") == 0)
                return i;
            if (first < 0)
                first = i;
        }
    }
    return first >= 0 ? first : 24;
}

bool Builtin::Method(const std::wstring& name, Args& args, Value& out)
{
    Host* h = world->host;
    const std::wstring& c = type;
    std::wstring a0 = args.empty() ? std::wstring() : args[0].ToString();
    if (c == L"Config")
    {
        // The console's own where it has one (Host::Setting; -1: the
        // dashboard's defaults, as the PC test runs).
        int set = -1;
        if (name == L"GetLanguage")
            out = Value::Number((set = h->Setting(L"language")) >= 1 && set <= 9 ? set : h->Language());
        else if (name == L"GetVideoMode") out = Value::Number(h->VideoMode());
        else if (name == L"GetAVPackType") out = Value::String(h->AVPack());
        else if (name == L"GetAVRegion") out = Value::String(h->AVRegion());
        else if (name == L"GetGameRegion") out = Value::String(h->GameRegion());
        else if (name == L"GetAudioMode") out = Value::Number((set = h->Setting(L"audio")) >= 0 ? set : 1);
        else if (name == L"GetDolbyDigitalSupport") out = Value::Bool(h->Setting(L"dolby") > 0);
        else if (name == L"GetAutoOff") out = Value::Number(h->Setting(L"autooff") > 0 ? 1 : 0);
        else if (name == L"GetDST") out = Value::Bool(h->Setting(L"dst") != 0);
        else if (name == L"GetDSTAllowed") out = Value::Bool(h->Setting(L"dstallowed") != 0);
        else if (name == L"GetMoviePCFlags" || name == L"GetGamePCFlags") out = Value::Number(0);
        else if (name == L"GetTimeZone")
        {
            set = h->Setting(L"timezone");
            out = Value::Number(set >= 0 && set < kTimeZones ? set : TimeZoneIndex(h->TimeZoneBias()));
        }
        else if (name == L"GetLiveToday" || name == L"GetEthernetLinkStatus" ||
                 name == L"GetFontVersion" || name == L"GetLaunchParameter1" ||
                 name == L"GetLaunchParameter2") out = Value::Number(0);
        else if (name == L"GetLaunchReason" || name == L"GetLaunchContext" || name == L"GetRecoveryKey")
            out = Value::String(L"");
        else if (name == L"GetXdashVersion") out = Value::String(L"5960");
        else if (name == L"GetROMVersion")
        {
            // (System Info's "K:": the console's system version)
            std::wstring k = h->ConsoleText(L"kernel");
            out = Value::String(k.empty() ? L"1.0.5838.1" : k);
        }
        else if (name == L"GetAcceptedLegalInfo" || name == L"Get480Support" || name == L"Get720Support" ||
                 name == L"Get1080Support")
            out = Value::Bool(true);
        else if (name == L"GetPAL60Support" || name == L"GetDTSSupport" ||
                 name == L"ForceSetLanguage" || name == L"ForceSetTimeZone" || name == L"ForceSetClock" ||
                 name == L"CheckParentPassword" || name == L"CanDriveBeCleanup")
            out = Value::Bool(false);
        else if (name == L"NtFileExists" || name == L"FileExists") out = Value::Bool(h->FileExists(a0));
        else if (name == L"BackToLauncher" || name == L"BackToLauncher2" || name == L"GoToXOnlineDash")
            h->Launch(name);
        // The changes the console has a setting for, made there (as Blades'
        // Console Settings make them); the rest (video, DTS, Live Today,
        // parental control) it keeps its own way.
        else if (name == L"SetLanguage") h->ChangeSetting(L"language", args.empty() ? 1 : args[0].ToInt());
        else if (name == L"SetTimeZone") h->ChangeSetting(L"timezone", args.empty() ? 0 : args[0].ToInt());
        else if (name == L"SetDST") h->ChangeSetting(L"dst", !args.empty() && args[0].Truthy() ? 1 : 0);
        else if (name == L"SetAudioMode") h->ChangeSetting(L"audio", args.empty() ? 1 : args[0].ToInt());
        else if (name == L"SetDolbyDigitalSupport")
            h->ChangeSetting(L"dolby", !args.empty() && args[0].Truthy() ? 1 : 0);
        else if (name == L"SetAutoOff") h->ChangeSetting(L"autooff", !args.empty() && args[0].Truthy() ? 1 : 0);
        else if (name.compare(0, 3, L"Set") == 0 || name == L"ToggleNoisyCamera")
            {}
        else goto unknown;
        return true;
    }
    if (c == L"Translator")
    {
        if (name == L"Translate") out = Value::String(world->Translate(a0));
        else if (name == L"TranslateStripColon")
        {
            std::wstring t = world->Translate(a0);
            while (!t.empty() && (t[t.size() - 1] == L':' || t[t.size() - 1] == L' '))
                t.erase(t.size() - 1);
            out = Value::String(t);
        }
        else if (name == L"GetDateSeparator") out = Value::String(L"/");
        else if (name == L"GetLanguageCode") out = Value::String(L"en");
        else if (name == L"GetTimeZoneCount") out = Value::Number(kTimeZones);
        else if (name == L"GetTimeZoneText")
        {
            int n = args.empty() ? 0 : args[0].ToInt();
            out = Value::String(n >= 0 && n < kTimeZones ? world->Translate(kTimeZoneKeys[n]) : L"");
        }
        else if (name == L"FormatNumber")
        {
            // 12345 -> 12,345 (English)
            std::wstring n = xs::Value::Number(floor(args.empty() ? 0 : args[0].ToNumber())).ToString(), r;
            for (size_t i = 0; i < n.size(); i++)
            {
                if (i && (n.size() - i) % 3 == 0 && n[i - 1] != L'-')
                    r += L',';
                r += n[i];
            }
            out = Value::String(r);
        }
        else if (name == L"SetLanguage") {}
        else goto unknown;
        return true;
    }
    if (c == L"AudioClip")
    {
        if (name == L"Play" || name == L"Stop" || name == L"Pause" || name == L"PlayOrPause")
            return true;                        // (no sound yet)
        goto unknown;
    }
    if (c == L"DiscDrive")
    {
        if (name == L"getTrackCount") out = Value::Number(0);
        else if (name == L"FormatTotalTime" || name == L"FormatTrackTime") out = Value::String(L"");
        else if (name == L"LaunchDisc") {}
        else goto unknown;
        return true;
    }
    if (c == L"MemoryMonitor")
    {
        // The units: 8 the hard disk (the 360's), 0-7 the controllers' memory
        // units (none). Blocks of 16 KB; the xbe writes past 50,000 as
        // "50,000+" (4CBC0: 0xC350, "%d", "+").
        int unit = args.empty() || args[0].ToInt() < 0 ? (int)Num(L"curDevUnit", 8) : args[0].ToInt();
        double total = 0, free = 0;
        bool have = h->Disk(unit, total, free);
        if (name == L"HaveDeviceTop" || name == L"HaveDeviceBottom") out = Value::Bool(false);
        else if (name == L"GetFreeTotalRatio") out = Value::Number(have && total > 0 ? free / total : 0);
        else if (name == L"GetTotalFreeBlocks") out = Value::Number(have ? free : 0);
        else if (name == L"GetTotalFreeSlots") out = Value::Number(0);
        else if (name == L"FormatTotalBlocks" || name == L"FormatFreeBlocks")
        {
            double n = name == L"FormatTotalBlocks" ? total : free;
            std::wstring s = Value::Number(floor(n < 50000 ? n : 50000)).ToString(), r;
            for (size_t i = 0; i < s.size(); i++)
            {
                if (i && (s.size() - i) % 3 == 0)
                    r += L',';
                r += s[i];
            }
            out = Value::String(have ? r + (n > 50000 ? L"+" : L"") : L"0");
        }
        else if (name.compare(0, 6, L"Format") == 0) out = Value::String(L"");
        else if (name.compare(0, 6, L"select") == 0 || name == L"SetMUName") {}
        else goto unknown;
        return true;
    }
    if (c == L"LiveAccounts")
    {
        if (name == L"GetNumberOfAccounts" || name == L"GetNumAccountsOnHD" || name == L"GetNumberOfFriendsOnline" ||
            name == L"GetGameInvites" || name == L"GetFriendInvites" || name == L"GetResult")
            out = Value::Number(0);
        else if (name == L"GetLastLogonUser") out = Value::Number(-1);
        else if (name.compare(0, 2, L"Is") == 0 || name == L"VerifyPassword") out = Value::Bool(false);
        else if (name == L"GetAccountName" || name == L"GetMessageOfTheDayText") out = Value::String(L"");
        else if (name == L"LaunchEntryPoint" || name == L"LaunchDashUpdate") h->Launch(name);
        else if (name == L"PersistUser" || name == L"ShowIcon" || name == L"ClearMOTDCache" ||
                 name == L"ClearLastLogonUser" || name == L"Refresh" || name == L"Logon" || name == L"Logoff") {}
        else goto unknown;
        return true;
    }
    if (c == L"MusicCollection")
    {
        if (name.compare(0, 3, L"Get") == 0 && name.find(L"Count") != std::wstring::npos) out = Value::Number(0);
        else if (name.compare(0, 3, L"Get") == 0 && name.find(L"ID") != std::wstring::npos) out = Value::Number(-1);
        else if (name.compare(0, 3, L"Get") == 0 || name.compare(0, 6, L"Format") == 0 ||
                 name == L"CreateSoundtrackName") out = Value::String(L"");
        // (else: edits, with nothing to edit yet)
        return true;
    }
unknown:
    if (!told[name])
    {
        told[name] = true;
        Log("xbox: %ls.%ls: not there yet", c.c_str(), name.c_str());
    }
    return true;                                // (undefined: as if it did nothing)
}

// --- Settings, Folder, File (the xbe's CSettings 17488C, CFolder 1744C0, CFile 174468) -----------
// An ini file (UIX Lite's config.ini): Settings.file and .section, then
// GetValue(key) ("" if it has none) and SetValue(key, value), which writes
// the file back at once.
struct SettingsNode : Node
{
    bool Method(const std::wstring& name, Args& args, Value& out);
};

std::wstring Trim(const std::wstring& s)
{
    size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
}

bool SameText(const std::wstring& a, const std::wstring& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); i++)
        if (towlower(a[i]) != towlower(b[i]))
            return false;
    return true;
}

bool SettingsNode::Method(const std::wstring& name, Args& args, Value& out)
{
    if (name != L"GetValue" && name != L"SetValue")
        return false;
    std::wstring file = Str(L"file"), section = Str(L"section"), key = args.empty() ? L"" : args[0].ToString();
    if (section.empty())
        section = L"default";
    std::string text;
    world->host->ReadFile(file, text);
    // Its lines (Latin-1), and where the key is in its section.
    std::vector<std::wstring> lines;
    std::wstring line;
    for (size_t i = 0; i <= text.size(); i++)
    {
        if (i == text.size() || text[i] == '\n')
        {
            if (!line.empty() && line[line.size() - 1] == L'\r')
                line.erase(line.size() - 1);
            if (i < text.size() || !line.empty())
                lines.push_back(line);
            line.clear();
        }
        else
            line += (wchar_t)(unsigned char)text[i];
    }
    bool in = false;
    int at = -1, end = -1;
    for (size_t i = 0; i < lines.size(); i++)
    {
        std::wstring t = Trim(lines[i]);
        if (!t.empty() && t[0] == L'[')
        {
            if (in)
                break;
            in = SameText(Trim(t.substr(1, t.find(L']') - 1)), section);
            if (in)
                end = (int)i + 1;
            continue;
        }
        if (!in)
            continue;
        if (!t.empty())
            end = (int)i + 1;
        size_t eq = t.find(L'=');
        if (eq != std::wstring::npos && SameText(Trim(t.substr(0, eq)), key))
        {
            at = (int)i;
            break;
        }
    }
    if (name == L"GetValue")
    {
        std::wstring v;
        if (at >= 0)
            v = Trim(lines[at].substr(lines[at].find(L'=') + 1));
        out = Value::String(v);
        return true;
    }
    std::wstring entry = key + L"=" + (args.size() > 1 ? args[1].ToString() : L"");
    if (at >= 0)
        lines[at] = entry;
    else if (end >= 0)
        lines.insert(lines.begin() + end, entry);
    else
    {
        lines.push_back(L"[" + section + L"]");
        lines.push_back(entry);
    }
    std::string data;
    for (size_t i = 0; i < lines.size(); i++)
    {
        for (size_t k = 0; k < lines[i].size(); k++)
            data += (char)(lines[i][k] < 256 ? lines[i][k] : '?');
        data += "\r\n";
    }
    world->host->WriteFile(file, data);
    return true;
}

// A folder by its path: its files and subFolders (made when the path is set).
struct FolderNode : Node
{
    void Changed(const std::wstring& name);
};

Ref MakeEntry(World* w, const wchar_t* type, const std::wstring& folder, const std::wstring& name)
{
    xs::NodeDecl d;
    d.type = type;
    Ref r = w->MakeNode(d, &w->globals);
    Node* n = (Node*)r.get();
    std::wstring path = folder;
    if (!path.empty() && path[path.size() - 1] != L'\\')
        path += L'\\';
    path += name;
    n->SetStr(L"name", name);
    n->SetStr(L"path", path);
    if (wcscmp(type, L"Folder") == 0)
        n->Changed(L"path");
    else
    {
        size_t dot = name.rfind(L'.');
        n->SetStr(L"type", dot != std::wstring::npos ? name.substr(dot + 1) : L"");
    }
    return r;
}

void FolderNode::Changed(const std::wstring& name)
{
    if (name != L"path")
        return;
    std::vector<std::wstring> folders, files;
    std::wstring path = Str(L"path");
    world->host->List(path, folders, files);
    Field& sub = fields[L"subFolders"];
    Field& fs = fields[L"files"];
    sub.kind = fs.kind = Field::kNodes;
    sub.nodes.clear();
    fs.nodes.clear();
    // (only a level down: a subfolder lists its own when asked, by its path)
    for (size_t i = 0; i < folders.size(); i++)
    {
        xs::NodeDecl d;
        d.type = L"Folder";
        Ref r = world->MakeNode(d, &world->globals);
        Node* f = (Node*)r.get();
        std::wstring p = path;
        if (!p.empty() && p[p.size() - 1] != L'\\')
            p += L'\\';
        f->SetStr(L"name", folders[i]);
        f->SetStr(L"path", p + folders[i]);
        sub.nodes.push_back(r);
    }
    for (size_t i = 0; i < files.size(); i++)
        fs.nodes.push_back(MakeEntry(world, L"File", path, files[i]));
}

// "new Settings", "new Folder": a class made by a script (the xbe makes any
// of its classes so; these are the ones the scripts make).
struct Constructor : xs::Obj
{
    std::wstring cls;
    explicit Constructor(const std::wstring& c) : cls(c) {}
    const wchar_t* Class() const { return L"Function"; }
    bool Invoke(xs::Engine& e, const Value& self, Args& args, Value& out)
    {
        (void)self; (void)args;
        xs::NodeDecl d;
        d.type = cls;
        World& w = (World&)e;
        int was = w.building;
        w.building = 1;                 // (not a file's own top node)
        out = Value::Object(w.MakeNode(d, &w.globals));
        w.building = was;
        return true;
    }
};

// --- the camera -------------------------------------------------------------------------------------
Camera::Camera() : fov(0.785398f), started(0), length(0)
{
    for (int i = 0; i < 3; i++) from[i] = to[i] = at[i] = 0;
    for (int i = 0; i < 4; i++) qFrom[i] = qTo[i] = q[i] = i == 3 ? 1.0f : 0.0f;
}

void Camera::Now(double now)
{
    float u = length > 0 ? (float)((now - started) / length) : 1.0f;
    if (u >= 1)
    {
        memcpy(at, to, sizeof(at));
        memcpy(q, qTo, sizeof(q));
        return;
    }
    for (int i = 0; i < 3; i++)
        at[i] = from[i] + (to[i] - from[i]) * u;
    Slerp(qFrom, qTo, u, q);
}

// --- the world ---------------------------------------------------------------------------------------
namespace {

bool EnableInput_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    ((World&)e).inputEnabled = args.empty() || args[0].Truthy();
    return true;
}

bool SlopDashLook_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)args;
    out = Value::String(((World&)e).host->Look());
    return true;
}

bool SlopDashHasLook_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    out = Value::Bool(((World&)e).host->HasLook(args.empty() ? L"" : args[0].ToString()));
    return true;
}

bool SlopDashSetLook_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    ((World&)e).host->SetLook(args.empty() ? L"" : args[0].ToString());
    return true;
}

bool SlopDashTheme_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    ((World&)e).host->SwitchTheme(args.empty() ? L"" : args[0].ToString());
    return true;
}

// The console's settings (Host::Setting) for SlopDash's Settings items.
bool SlopDashSetting_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    out = Value::Number(((World&)e).host->Setting(args.empty() ? L"" : args[0].ToString()));
    return true;
}

bool SlopDashChange_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    World& w = (World&)e;
    out = Value::Bool(args.size() > 1 && w.host->ChangeSetting(args[0].ToString(), args[1].ToInt()));
    // (the ones the world keeps: in use at once)
    if (args.size() > 1 && args[0].ToString() == L"transitions")
        w.pace = args[1].ToInt() == 1 ? 2.0f : 1.0f;
    if (args.size() > 1 && args[0].ToString() == L"screensaver")
        w.saverAllowed = args[1].ToInt() != 0;
    return true;
}

bool SlopDashText_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    out = Value::String(((World&)e).host->ConsoleText(args.empty() ? L"" : args[0].ToString()));
    return true;
}

// A word of the dashboard's table changed (the main menu's "XONLINE": Games).
bool SlopDashWord_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    if (args.size() > 1)
        ((World&)e).strings[args[0].ToString()] = args[1].ToString();
    return true;
}

// The library for SlopDash's List and Carousel (Host::GameCount...).
bool SlopDashGameCount_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)args;
    out = Value::Number(((World&)e).host->GameCount());
    return true;
}

bool SlopDashGameName_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    out = Value::String(((World&)e).host->GameName(args.empty() ? 0 : args[0].ToInt()));
    return true;
}

bool SlopDashGameKind_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    out = Value::String(((World&)e).host->GameKind(args.empty() ? 0 : args[0].ToInt()));
    return true;
}

bool SlopDashShowGame_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    ((World&)e).host->ShowGame(args.empty() ? -1 : args[0].ToInt());
    return true;
}

// The games by id (Host::GameId...): SlopDashGameId(i), SlopDashGameIndex(id),
// SlopDashGameFlag(id, "favourite"), SlopDashSetGameFlag(id, "hidden", true),
// SlopDashGameDetails(id), SlopDashGameLetter(i).
bool SlopDashGameApi_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    Host* h = ((World&)e).host;
    std::wstring op = args.empty() ? L"" : args[0].ToString();
    int a = args.size() > 1 ? args[1].ToInt() : -1;
    std::wstring flag = args.size() > 2 ? args[2].ToString() : L"";
    if (op == L"id") out = Value::Number(h->GameId(a));
    else if (op == L"index") out = Value::Number(h->GameIndex(a));
    else if (op == L"flag") out = Value::Bool(h->GameFlag(a, flag));
    else if (op == L"set") out = Value::Number(h->SetGameFlag(a, flag, args.size() > 3 && args[3].Truthy()));
    else if (op == L"details") out = Value::String(h->GameDetails(a));
    else if (op == L"name") out = Value::String(h->GameTitle(a));
    else if (op == L"letter") out = Value::String(std::wstring(1, h->GameLetter(a)));
    else if (op == L"rescan") out = Value::Bool(h->Rescan());
    else if (op == L"blades") h->OpenInBlades(a, flag);
    return true;
}

bool SlopDashSlotGame_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    if (args.size() > 1)
        ((World&)e).host->SlotGame(args[0].ToInt(), args[1].ToInt());
    return true;
}

bool SlopDashPlayGame_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    ((World&)e).host->PlayGame(args.empty() ? -1 : args[0].ToInt());
    return true;
}

bool Launch_(xs::Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    // launch(xbe, folder): UIX Lite's titles and tools
    std::wstring what = args.empty() ? L"" : args[0].ToString();
    if (args.size() > 1)
        what = args[1].ToString() + L"\\" + what;
    ((World&)e).host->Launch(what);
    return true;
}

std::wstring Lower(const std::wstring& s)
{
    std::wstring r = s;
    for (size_t i = 0; i < r.size(); i++)
        r[i] = (wchar_t)towlower(r[i]);
    return r;
}

}  // namespace

// --- SavedGameGrid (xs_dash.h SavedGrid) ------------------------------------------------------
int SavedGrid::Titles() const
{
    return world->host->GridTitleCount(Unit());
}

int SavedGrid::Items(int title) const
{
    return title < 0 ? 0 : world->host->GridItemCount(Unit(), title);
}

int SavedGrid::RowScroll(int title) const
{
    int cur = I(L"curTitle");
    if (title == cur)
        return I(L"iconRowScroll");
    if (title < cur)
        return Rows(title) > 3 ? Rows(title) - 3 : 0;
    return 0;
}

// 48910 not drawing: each title its header (0.0092), first row (0.2455),
// second (0.24499) and a third (0.24499) when it has them, then 0.09.
float SavedGrid::Height(int title) const
{
    float y = 0;
    int per = PerRow();
    for (int t = First(); t < title; t++)
    {
        int n = Items(t);
        y -= 0.0092f;
        y -= 0.2455f;
        if (n > per)
        {
            y -= 0.24499f;
            if (n > 2 * per && Rows(t) - RowScroll(t) > 2)
                y -= 0.24499f;
        }
        y -= 0.09f;
    }
    return y;
}

// 49410
void SavedGrid::Choose(int title, bool jump)
{
    before = I(L"curTitle");
    int count = Titles();
    if (title >= count)
        title = count - 1;
    SetNum(L"curTitle", (float)title);
    chosen = title;
    int per = PerRow(), n = Items(title), rows = (n + per - 1) / per;
    float to = -Height(title);
    if (to != target)
    {
        target = to;
        if (jump)
        {
            SetNum(L"scroll", to);
            started = 0;
        }
        else
            started = world->Now();
    }
    int col = I(L"nPrefColumn"), item = I(L"curGridItem");
    if (col > -1)
        col = item != -1 ? item % per : 0;
    SetNum(L"nPrefColumn", (float)col);
    if (col == -1)
    {
        SetNum(L"curGridItem", -1);
        SetNum(L"iconRowScroll", 0);
        return;
    }
    if (title > before)
    {
        // coming down: its first row
        SetNum(L"curGridItem", (float)(col > n - 1 ? n - 1 : col));
        SetNum(L"iconRowScroll", 0);
        return;
    }
    if (n == 0)
        SetNum(L"curGridItem", -1);
    else
    {
        // coming up: its last row
        int last = (rows - 1) * per + col;
        SetNum(L"curGridItem", (float)(last > n - 1 ? n - 1 : last));
    }
    SetNum(L"iconRowScroll", (float)(rows - 3 > 0 ? rows - 3 : 0));
}

// 47E50 (the scroll's part)
void SavedGrid::Advance(double now)
{
    if (started == 0)
        return;
    float f = (float)((now - started) * 4);
    if (f >= 1)
    {
        f = 1;
        started = 0;
    }
    SetNum(L"scroll", Num(L"scroll") * (1 - f) + target * f);
}

// 48530: a unit given, its first title at once (an MU's header, -1); a
// title given, chosen. (The XBE takes the hard disk's, unit 8; the Games
// screen's is past it.)
void SavedGrid::Changed(const std::wstring& name)
{
    if (def == L"theIconSelector")
        return;                         // (UIX Lite's Launcher: its own)
    if (name == L"curDevUnit")
        Choose(Unit() < 8 ? -1 : 0, true);
    else if (name == L"curTitle")
    {
        int to = I(L"curTitle");
        SetNum(L"curTitle", (float)chosen);
        Choose(to, false);
    }
}

bool SavedGrid::Method(const std::wstring& name, Args& args, Value& out)
{
    Host* h = world->host;
    if (def == L"theIconSelector")
    {
        // UIX Lite's Launcher's icon grid: the host's titles with icons.
        if (name == L"IsDevUnitReady") out = Value::Bool(true);
        else if (name == L"GetTitleCount") out = Value::Number(h->IconCount());
        else if (name == L"GetTitleID") out = Value::String(h->IconTitle(args.empty() ? 0 : args[0].ToInt()));
        else if (name == L"setSelImage") h->SelectIcon(I(L"curTitle"));
        return true;
    }
    int per = PerRow(), cur = I(L"curTitle"), item = I(L"curGridItem"), col = I(L"nPrefColumn");
    int arg = args.empty() ? cur : args[0].ToInt();
    if (name == L"selectUp")
    {
        // 49590
        if (item != -1 && item / per > 0)
        {
            int row = item / per - 1;
            item = per * row + col;
            if (row < I(L"iconRowScroll"))
                SetNum(L"iconRowScroll", (float)row);
            SetNum(L"curGridItem", (float)item);
            SetNum(L"nPrefColumn", (float)(item % per));
            Fire(L"OnSelChange");
            return true;
        }
        if (cur > First())
        {
            Choose(cur - 1, false);
            Fire(L"OnSelChange");
        }
        SetNum(L"nPrefColumn", (float)(I(L"curGridItem") % per));
    }
    else if (name == L"selectDown")
    {
        // 49650
        if (item != -1)
        {
            int n = Items(cur), row = item / per;
            if (row < (per + n - 1) / per - 1)
            {
                item = item + per > n - 1 ? n - 1 : item + per;
                row++;
                if (row >= I(L"iconRowScroll") + 2)
                    SetNum(L"iconRowScroll", (float)(row - 2));
                SetNum(L"curGridItem", (float)item);
                SetNum(L"nPrefColumn", (float)(item % per));
                Fire(L"OnSelChange");
                return true;
            }
        }
        if (cur < Titles() - 1)
        {
            Choose(cur + 1, false);
            Fire(L"OnSelChange");
        }
        SetNum(L"nPrefColumn", (float)(I(L"curGridItem") % per));
    }
    else if (name == L"selectLeft")
    {
        // 49740
        int was = item;
        if (item >= 0)
        {
            if (col == 0)
            {
                SetNum(L"nPrefColumn", -1);
                SetNum(L"curGridItem", -1);
                SetNum(L"iconRowScroll", 0);
            }
            else
            {
                SetNum(L"curGridItem", (float)(item - 1));
                SetNum(L"nPrefColumn", (float)((item - 1) % per));
            }
        }
        if (I(L"curGridItem") != was)
            Fire(L"OnSelChange");
    }
    else if (name == L"selectRight")
    {
        // 497B0 (a row's fourth the last: its own 3)
        if (item < Items(cur) - 1 && col < 3)
        {
            item++;
            SetNum(L"curGridItem", (float)item);
            SetNum(L"nPrefColumn", (float)(item % per));
            if (item >= (I(L"iconRowScroll") + 3) * per)
                SetNum(L"iconRowScroll", (float)(item / per - 2));
            Fire(L"OnSelChange");
        }
    }
    else if (name == L"GetTitleCount") out = Value::Number(Titles());
    else if (name == L"GetTitleName") out = Value::String(h->GridName(Unit(), arg, -1));
    else if (name == L"GetGridItemCount" || name == L"GetSavedGameCount") out = Value::Number(Items(arg));
    else if (name == L"FormatGridItemName") out = Value::String(item >= 0 ? h->GridName(Unit(), cur, item) : L"");
    else if (name == L"FormatGridItemSize") out = Value::String(item >= 0 ? h->GridSize(Unit(), cur, item) : L"-1");
    else if (name == L"FormatTitleSize") out = Value::String(h->GridSize(Unit(), cur, -1));
    else if (name == L"FormatGridItemTime") out = Value::String(item >= 0 ? h->GridTime(Unit(), cur, item) : L"");
    else if (name == L"IsGameTitleSelected") out = Value::Bool(cur >= 0 && item < 0);
    else if (name == L"IsSavedGameSelected") out = Value::Bool(cur >= 0 && item >= 0);
    else if (name == L"IsDevUnitReady") out = Value::Bool(true);
    // SlopDash's: the game chosen started (the Games screen's A), and which it is
    else if (name == L"SlopDashPlay") h->Play(Unit(), cur, item);
    else if (name == L"SlopDashGameId") out = Value::Number(h->GridGame(Unit(), cur, item));
    else if (name.compare(0, 3, L"Get") == 0 && name.find(L"Count") != std::wstring::npos) out = Value::Number(0);
    else if (name.compare(0, 2, L"Is") == 0 || name.compare(0, 4, L"Does") == 0 || name == L"CanCopy" ||
             name == L"CanDetachIcon") out = Value::Bool(false);
    else if (name.compare(0, 6, L"Format") == 0 || name.compare(0, 3, L"Get") == 0) out = Value::String(L"");
    // (else: copies and deletes, with nothing to copy yet; setSelImage)
    return true;
}

World::World(Host* h)
    : saver(NULL), lastInput(0), saverAllowed(true), screen(NULL), pace(1), host(h), current(NULL), previous(NULL),
      switchEnds(0), focus(NULL), focusBefore(NULL), inputEnabled(false),
      frames(0), trace(false), bound_(NULL), firstBind_(true), loading(NULL), building(0), now_(0), last_(0)
{
    globals.vars[L"EnableInput"] = Value::Object(Ref(new xs::Native(EnableInput_)));
    globals.vars[L"launch"] = Value::Object(Ref(new xs::Native(Launch_)));
    globals.vars[L"SlopDashLook"] = Value::Object(Ref(new xs::Native(SlopDashLook_)));
    globals.vars[L"SlopDashHasLook"] = Value::Object(Ref(new xs::Native(SlopDashHasLook_)));
    globals.vars[L"SlopDashSetLook"] = Value::Object(Ref(new xs::Native(SlopDashSetLook_)));
    globals.vars[L"SlopDashTheme"] = Value::Object(Ref(new xs::Native(SlopDashTheme_)));
    globals.vars[L"SlopDashSetting"] = Value::Object(Ref(new xs::Native(SlopDashSetting_)));
    globals.vars[L"SlopDashChange"] = Value::Object(Ref(new xs::Native(SlopDashChange_)));
    globals.vars[L"SlopDashText"] = Value::Object(Ref(new xs::Native(SlopDashText_)));
    globals.vars[L"SlopDashWord"] = Value::Object(Ref(new xs::Native(SlopDashWord_)));
    globals.vars[L"SlopDashGameCount"] = Value::Object(Ref(new xs::Native(SlopDashGameCount_)));
    globals.vars[L"SlopDashGameName"] = Value::Object(Ref(new xs::Native(SlopDashGameName_)));
    globals.vars[L"SlopDashGameKind"] = Value::Object(Ref(new xs::Native(SlopDashGameKind_)));
    globals.vars[L"SlopDashShowGame"] = Value::Object(Ref(new xs::Native(SlopDashShowGame_)));
    globals.vars[L"SlopDashPlayGame"] = Value::Object(Ref(new xs::Native(SlopDashPlayGame_)));
    globals.vars[L"SlopDashSlotGame"] = Value::Object(Ref(new xs::Native(SlopDashSlotGame_)));
    globals.vars[L"SlopDashGames"] = Value::Object(Ref(new xs::Native(SlopDashGameApi_)));
}

World::~World()
{
}

bool World::HostGlobal(const std::wstring& name, Value& out)
{
    if (name == L"Settings" || name == L"Folder" || name == L"File")
    {
        out = Value::Object(Ref(new Constructor(name)));
        globals.vars[name] = out;
        return true;
    }
    return false;
}

std::wstring DashFile(const std::wstring& path)
{
    static const wchar_t* const kDrives[][2] = {
        { L"\\device\\harddisk0\\partition2\\", L"c\\" }, { L"\\device\\harddisk0\\partition1\\", L"e\\" },
        { L"c:\\", L"c\\" }, { L"y:\\", L"c\\" }, { L"e:\\", L"e\\" }, { L"t:\\", L"t\\" },
    };
    std::wstring low = Lower(path);
    for (size_t i = 0; i < sizeof(kDrives) / sizeof(kDrives[0]); i++)
    {
        size_t n = wcslen(kDrives[i][0]);
        if (low.compare(0, n, kDrives[i][0]) == 0)
            return kDrives[i][1] + path.substr(n);
    }
    return std::wstring();
}

std::wstring World::Translate(const std::wstring& key) const
{
    std::map<std::wstring, std::wstring>::const_iterator i = strings.find(key);
    return i != strings.end() ? i->second : key;
}

Ref World::MakeNode(const xs::NodeDecl& d, xs::Scope* file)
{
    const std::wstring& t = d.type;
    Node* n;
    if (t == L"Transform") n = new Transform;
    else if (t == L"Spinner" || t == L"Waver") n = new Spinner;
    else if (t == L"Inline") n = new Inline;
    else if (t == L"Level") n = new Level;
    else if (t == L"Joystick") n = new Joystick;
    else if (t == L"MaxMaterial") n = new Material;
    else if (t == L"Viewpoint") n = new ViewpointNode;
    else if (t == L"Layer") n = new Layer;
    else if (t == L"Settings") n = new SettingsNode;
    else if (t == L"Folder") n = new FolderNode;
    else if (t == L"Config" || t == L"Translator" || t == L"AudioClip" || t == L"DiscDrive" ||
             t == L"MemoryMonitor" || t == L"LiveAccounts" || t == L"MusicCollection")
        n = new Builtin;
    else if (t == L"SavedGameGrid") n = new SavedGrid;
    else n = new Node;
    Ref ref(n);
    if (t == L"ScreenSaver")
        saver = n;
    else if (t == L"Screen")
        screen = n;
    n->type = t;
    n->def = d.def;
    n->world = this;
    n->scope = file;
    n->archive = loadingArchive;
    // The class's defaults (every class's, then its own; a Waver is a Spinner too).
    for (int i = 0; kSpecs[i].name; i++)
        if (!kSpecs[i].cls || t == kSpecs[i].cls || (t == L"Waver" && !wcscmp(kSpecs[i].cls, L"Spinner")))
            Default(n->fields[kSpecs[i].name], kSpecs[i]);
    // Its fields as the file writes them.
    bool top = building == 0;
    building++;
    for (size_t i = 0; i < d.fields.size(); i++)
    {
        const xs::FieldValue& v = d.fields[i].second;
        Field& f = n->fields[d.fields[i].first];
        switch (v.kind)
        {
        case xs::FieldValue::kNumbers:
            f.kind = Field::kFloats;
            f.f = v.numbers;
            break;
        case xs::FieldValue::kString:
            f.kind = Field::kString;
            f.s = v.str;
            break;
        case xs::FieldValue::kBool:
            f.kind = Field::kBool;
            f.b = v.b;
            break;
        case xs::FieldValue::kWord:
            if (v.str == L"NULL")
            {
                f.kind = Field::kNode;
                f.node.reset();
            }
            else
            {
                f.kind = Field::kString;
                f.s = v.str;
            }
            break;
        case xs::FieldValue::kNode:
            f.kind = Field::kNode;
            f.node = Instantiate(*v.node, file);
            if (f.node && !((Node*)f.node.get())->parent)
                ((Node*)f.node.get())->parent = n;
            break;
        case xs::FieldValue::kList:
        {
            bool nodes = false;
            for (size_t k = 0; k < v.list.size(); k++)
                nodes = nodes || v.list[k].kind == xs::FieldValue::kNode;
            if (nodes || v.list.empty())
            {
                f.kind = Field::kNodes;
                f.nodes.clear();
                for (size_t k = 0; k < v.list.size(); k++)
                    if (v.list[k].kind == xs::FieldValue::kNode)
                    {
                        Ref c = Instantiate(*v.list[k].node, file);
                        if (!c)
                            continue;
                        if (!((Node*)c.get())->parent)
                            ((Node*)c.get())->parent = n;
                        f.nodes.push_back(c);
                    }
            }
            else if (v.list[0].kind == xs::FieldValue::kString)
            {
                f.kind = Field::kString;            // (MFString: url ["x"])
                f.s = v.list[0].str;
            }
            else
            {
                f.kind = Field::kFloats;
                f.f.clear();
                for (size_t k = 0; k < v.list.size(); k++)
                    f.f.insert(f.f.end(), v.list[k].numbers.begin(), v.list[k].numbers.end());
            }
            break;
        }
        default:
            break;
        }
    }
    building--;
    for (size_t i = 0; i < d.functions.size(); i++)
        n->handlers[xs::FuncName(d.functions[i])] = d.functions[i];
    n->behavior.body = d.behavior;
    if (top && loading)
    {
        Field& kids = loading->fields[L"children"];
        kids.kind = Field::kNodes;
        kids.nodes.push_back(ref);
        if (!n->parent)
            n->parent = loading;
    }
    n->Made();
    all.push_back(n);
    return ref;
}

bool World::Start()
{
    root.reset(new Scene);
    root->own.reset(new xs::Scope);
    root->own->parent = &globals;
    root->type = L"Scene";
    root->world = this;
    root->scope = root->own.get();
    root->archive = L"default";
    root->fields[L"children"].kind = Field::kNodes;
    std::string text;
    if (!host->ReadScript(L"default", L"default.xap", text))
    {
        Log("xbox: no default.xap (tools/xboxpak.py makes default.xpk from the dashboard's files)");
        return false;
    }
    xs::Program* p = Parse(L"default.xap", text);
    if (!p->ok)
        return false;
    pace = host->Setting(L"transitions") == 1 ? 2.0f : 1.0f;
    saverAllowed = host->Setting(L"screensaver") != 0;
    lastInput = now_;
    loading = root.get();
    loadingArchive = L"default";
    Run(p, root->own.get());
    // SlopDash's add-on for it, as for the Inlines' files (LoadInline).
    std::string extra;
    if (host->ReadScript(L"default", L"+default.xap", extra))
    {
        xs::Program* add = Parse(L"+default.xap", extra);
        if (add->ok)
            Run(add, root->own.get());
    }
    loading = NULL;
    Args none;
    Value out;
    CallNamed(root->own.get(), L"initialize", none, out);
    return true;
}

bool World::LoadInline(Inline* in)
{
    in->loaded = true;
    std::wstring url = Lower(in->Str(L"url")), archive = in->archive, file = url;
    size_t slash = url.find_first_of(L"/\\");
    if (slash != std::wstring::npos)
    {
        archive = url.substr(0, slash);
        file = url.substr(slash + 1);
    }
    std::wstring key = archive + L"/" + file;
    xs::Program* p;
    std::map<std::wstring, xs::Program*>::iterator i = programs_.find(key);
    if (i != programs_.end())
        p = i->second;
    else
    {
        std::string text;
        if (!host->ReadScript(archive, file, text))
        {
            Log("xbox: Inline %ls: not found", key.c_str());
            return false;
        }
        p = programs_[key] = Parse(key, text);
    }
    if (!p->ok)
        return false;
    host->LoadArchive(archive);
    std::shared_ptr<Scene> sc(new Scene);
    sc->own.reset(new xs::Scope);
    sc->own->parent = in->scope;
    sc->type = L"Scene";
    sc->world = this;
    sc->scope = sc->own.get();
    sc->archive = archive;
    sc->parent = in;
    sc->fields[L"children"].kind = Field::kNodes;
    Field& kids = in->fields[L"children"];
    kids.kind = Field::kNodes;
    kids.nodes.assign(1, sc);
    in->found.clear();
    Scene* was = loading;
    std::wstring wasArchive = loadingArchive;
    int wasBuilding = building;
    loading = sc.get();
    loadingArchive = archive;
    building = 0;
    Run(p, sc->own.get());
    // SlopDash's add-on for the file, if it has one ("+settings3.xap" beside
    // settings3.xap): run in the file's own scope, before its initialize.
    std::string extra;
    if (host->ReadScript(archive, L"+" + file, extra))
    {
        xs::Program* add = Parse(L"+" + file, extra);
        if (add->ok)
            Run(add, sc->own.get());
    }
    loading = was;
    loadingArchive = wasArchive;
    building = wasBuilding;
    // The file's own initialize (settings3.xap's makes its monthnames), then
    // its Inline's onLoad.
    std::map<std::wstring, Value>::iterator init = sc->own->vars.find(L"initialize");
    if (init != sc->own->vars.end())
    {
        Args none;
        Value out;
        CallValue(init->second, Value(), none, out);
    }
    in->Fire(L"onLoad");
    return true;
}

// Every node up to the top shows, and every Level on the way is drawn: an
// Inline loads once it does (or with preload). (The levels' OnActivate check
// children[0].children.length() for it: theMusicPlayMenu's Inline, loaded
// with music2.xap, bound the player's camera on entering Music.)
bool Shows(const World& w, const Node* n)
{
    for (; n; n = n->parent)
    {
        if (!n->Visible())
            return false;
        if (n->type == L"Level" && n != w.current && n != w.previous)
            return false;
    }
    return true;
}

void World::Update(double now)
{
    double dt = frames ? now - last_ : 0;
    now_ = now;
    last_ = now;
    frames++;
    // The Inlines that show and haven't loaded (each may bring more).
    for (size_t i = 0; i < all.size(); i++)
    {
        Node* n = all[i];
        if (n->type == L"Inline" && !((Inline*)n)->loaded && (n->Bool(L"preload") || Shows(*this, n)))
            LoadInline((Inline*)n);
    }
    // The switch's end (5D120): the previous level's OnDeactivate, then the
    // focus to the level's control and OnArrival.
    if (current && switchEnds != 0 && now >= switchEnds)
    {
        switchEnds = 0;
        if (previous)
        {
            Level* p = previous;
            previous = NULL;
            p->active = false;
            p->Fire(L"OnDeactivate");
        }
        current->arriving = true;
    }
    if (current && current->arriving)
    {
        current->arriving = false;
        Node* control = current->Child(L"control");
        if (control && control->type == L"Joystick")
        {
            focusBefore = focus;
            focus = control;
        }
        current->Fire(L"OnArrival");
    }
    for (size_t i = 0; i < all.size(); i++)
    {
        Node* n = all[i];
        if (n->behavior.body)
            Step(n->behavior, n->scope, Value::Object(n->shared_from_this()));
        if (n->type == L"Spinner")
        {
            Spinner* s = (Spinner*)n;
            s->angle += n->Num(L"rpm", 1) / 60.0 * 2 * kPi * dt;
            while (s->angle > 2 * kPi) s->angle -= 2 * kPi;
            while (s->angle < -2 * kPi) s->angle += 2 * kPi;
        }
        if (n->type == L"SavedGameGrid")
            ((SavedGrid*)n)->Advance(now);
        if (n == saver)
        {
            // (401B0)
            bool on = n->Bool(L"enabled") && saverAllowed, active = n->Bool(L"isActive");
            if (!on && active)
            {
                n->SetBool(L"isActive", false);
                n->Fire(L"OnEnd");
            }
            else if (on && !active && now >= lastInput + n->Num(L"delay", 300))
            {
                n->SetBool(L"isActive", true);
                n->Fire(L"OnStart");
            }
        }
        if (n->hideAt > 0 && now >= n->hideAt)
        {
            n->hideAt = 0;
            n->SetBool(L"visible", false);
        }
    }
    camera.Now(now);
}

void World::Press(const wchar_t* event)
{
    // (40320: the screen saver ended; a move that woke it, swallowed)
    lastInput = now_;
    if (saver && saver->Bool(L"isActive"))
    {
        saver->SetBool(L"isActive", false);
        saver->Fire(L"OnEnd");
        if (!wcsncmp(event, L"OnMove", 6))
            return;
    }
    if (!inputEnabled || !focus || !focus->Bool(L"enableGamepad", true))
        return;
    focus->Fire(event);
}

void World::Focus(Node* joystick, bool bind)
{
    if (bind)
    {
        if (focus != joystick)
        {
            focusBefore = focus;
            focus = joystick;
        }
    }
    else if (focus == joystick)
    {
        focus = focusBefore;
        focusBefore = NULL;
    }
}

void World::GoTo(Level* l, bool back)
{
    (void)back;                 // (GoBackTo differs only for a CameraPath: none here)
    if (trace)
        Log("xbox: %.2f %s %ls (current %ls)", now_, back ? "GoBackTo" : "GoTo", l ? l->def.c_str() : L"-",
            current ? current->def.c_str() : L"-");
    if (!l || l == current)
        return;
    const std::wstring& archive = l->Str(L"archive");
    if (!archive.empty())
    {
        std::wstring a = Lower(archive);
        size_t dot = a.rfind(L'.');
        host->LoadArchive(dot != std::wstring::npos ? a.substr(0, dot) : a);
    }
    // 5CE90: a switch still running ends now (its previous deactivated, the
    // level it was going to dropped); else the current level is the previous.
    Level* keep = NULL;
    if (previous)
    {
        Level* p = previous;
        previous = NULL;
        p->active = false;
        switchEnds = 0;
        p->Fire(L"OnDeactivate");
        if (current)
            current->active = false;
    }
    else if (current && switchEnds == 0)
        keep = current;
    else if (current)
        current->active = false;
    focus = focusBefore = NULL;
    previous = keep;
    l->active = true;
    switchEnds = now_ + 0.5 / pace;
    current = l;
    Node* path = l->Child(L"path");
    if (path && path->type == L"Viewpoint")
        BindViewpoint(path);
    l->Fire(L"OnActivate");
}

float World::LevelFade(const Level* l) const
{
    float u = (float)((switchEnds - now_) * 1.3333334 * pace);
    if (u > 1) u = 1;
    if (u < 0) u = 0;
    if (l == current)
        return 1 - u;
    if (l == previous)
        return u;
    return l->active ? 1.0f : 0.0f;
}

void World::BindViewpoint(Node* vp)
{
    bool& first = firstBind_;
    // 4F8B0: the one already bound stays as it is (no new flight); the one
    // before it unbound.
    Node*& bound = bound_;
    if (vp == bound)
        return;
    if (bound)
        bound->SetBool(L"isBound", false);
    bound = vp;
    vp->SetBool(L"isBound", true);
    if (trace)
        Log("xbox: %.2f viewpoint %ls at %.1f %.1f %.1f", now_, vp->def.c_str(), vp->Num(L"position", 0, 0),
            vp->Num(L"position", 0, 1), vp->Num(L"position", 0, 2));
    camera.Now(now_);
    memcpy(camera.from, camera.at, sizeof(camera.from));
    memcpy(camera.qFrom, camera.q, sizeof(camera.qFrom));
    for (int i = 0; i < 3; i++)
        camera.to[i] = vp->Num(L"position", i == 2 ? 10.0f : 0.0f, i);
    QuatAxis(vp->Num(L"orientation", 0, 0), vp->Num(L"orientation", 0, 1), vp->Num(L"orientation", 1, 2),
             vp->Num(L"orientation", 0, 3), camera.qTo);
    camera.fov = vp->Num(L"fieldOfView", 0.785398f);
    camera.started = now_;
    // (the first: the camera starts there)
    camera.length = first || vp->Bool(L"jump", true) ? 0.0 : 1.0 / pace;
    first = false;
    camera.Now(now_);
}

}  // namespace dash
