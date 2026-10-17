// The original Xbox dashboard's scene-script language (.xap), as its
// xboxdash.xbe (5960) runs it: VRML97 nodes with the dashboard's own classes,
// and a small JavaScript (the keywords the xbe knows: var function return if
// else for while do break continue new null this sleep, plus DEF and USE; no
// switch, try or with). This is the language only: the nodes themselves, the
// files and the world are the host's (xs_dash.h).
//
// A file is a list of statements. A node written where a statement goes
// (DEF name Type { ... }, or Type { ... }) is made when the file runs, its DEF
// name a variable of the file. Each file has its own scope, inside the scope
// of the file that loaded it (its Inline's); the root file's is innermost of
// the globals (Math, Array, Date, log, alert, eval and the host's).
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace xs {

class Engine;
struct Obj;
struct Func;
struct Stmt;
struct NodeDecl;
struct Scope;
typedef std::shared_ptr<Obj> Ref;

struct Value
{
    enum Type { kUndefined, kNull, kBool, kNumber, kString, kObject };
    Type type;
    double n;                   // a number, or a bool's 0 / 1
    std::wstring s;
    Ref o;

    Value() : type(kUndefined), n(0) {}
    static Value Null() { Value v; v.type = kNull; return v; }
    static Value Bool(bool b) { Value v; v.type = kBool; v.n = b ? 1 : 0; return v; }
    static Value Number(double d) { Value v; v.type = kNumber; v.n = d; return v; }
    static Value String(const std::wstring& s) { Value v; v.type = kString; v.s = s; return v; }
    static Value Object(const Ref& o) { Value v; if (o) { v.type = kObject; v.o = o; } else v.type = kNull; return v; }

    bool IsObject() const { return type == kObject && o; }
    bool Truthy() const;
    double ToNumber() const;
    int ToInt() const { return (int)ToNumber(); }
    std::wstring ToString() const;
};

typedef std::vector<Value> Args;

// Anything a script holds: a node, an array, a date, a function, a scope.
struct Obj : std::enable_shared_from_this<Obj>
{
    virtual ~Obj() {}
    virtual const wchar_t* Class() const { return L"Object"; }
    // As text ("" + obj): "[object Class]", an array's items, a vector's "x y z".
    virtual std::wstring Text() const;
    virtual struct Array* AsArray() { return NULL; }
    virtual struct Function* AsFunction() { return NULL; }
    // obj.name: false if it has no such property.
    virtual bool Get(Engine& e, const std::wstring& name, Value& out);
    // obj.name = v: false if it can't take it (the engine then keeps it as
    // the object's own property).
    virtual bool Put(Engine& e, const std::wstring& name, const Value& v);
    // obj[i]: by default obj["i"].
    virtual bool GetIndex(Engine& e, const Value& key, Value& out) { return Get(e, key.ToString(), out); }
    virtual bool PutIndex(Engine& e, const Value& key, const Value& v) { return Put(e, key.ToString(), v); }
    // obj.name(args), a method of the object's class: false if it has none.
    virtual bool Call(Engine& e, const std::wstring& name, Args& args, Value& out);
    // obj(args): a function.
    virtual bool Invoke(Engine& e, const Value& self, Args& args, Value& out);
    // A bare name in one of its own handlers (children[0] in a node's
    // onLoad): the xbe looks there before the file's names. False if it
    // isn't its own.
    virtual bool Own(Engine& e, const std::wstring& name, Value& out);
    virtual bool PutOwn(Engine&, const std::wstring&, const Value&) { return false; }
    std::map<std::wstring, Value> props;    // properties the scripts gave it
};

// An array (new Array, new Array(n), new Array(a, b, ...)).
struct Array : Obj
{
    std::vector<Value> items;
    const wchar_t* Class() const { return L"Array"; }
    std::wstring Text() const;
    Array* AsArray() { return this; }
    bool Get(Engine& e, const std::wstring& name, Value& out);
    bool Put(Engine& e, const std::wstring& name, const Value& v);
    bool GetIndex(Engine& e, const Value& key, Value& out);
    bool PutIndex(Engine& e, const Value& key, const Value& v);
    bool Call(Engine& e, const std::wstring& name, Args& args, Value& out);
};

// A Vector3 (the xbe's CVec3Object 174508: x y z): what a script reads of a
// node's three-number field (its translation), as text "x y z".
struct Vector3 : Obj
{
    double v[3];
    Vector3(double x, double y, double z) { v[0] = x; v[1] = y; v[2] = z; }
    const wchar_t* Class() const { return L"Vector3"; }
    std::wstring Text() const;
    bool Get(Engine& e, const std::wstring& name, Value& out);
    bool Put(Engine& e, const std::wstring& name, const Value& val);
};

// A function the host gives the scripts (log, alert, a class's constructor).
struct Native : Obj
{
    typedef bool (*Fn)(Engine& e, const Value& self, Args& args, Value& out);
    Fn fn;
    explicit Native(Fn f) : fn(f) {}
    const wchar_t* Class() const { return L"Function"; }
    bool Invoke(Engine& e, const Value& self, Args& args, Value& out) { return fn(e, self, args, out); }
};

// A name space: a file's (its vars, functions and DEF names) or a call's.
struct Scope : Obj
{
    std::map<std::wstring, Value> vars;
    Scope* parent;
    Scope() : parent(NULL) {}
    const wchar_t* Class() const { return L"Scope"; }
    Value* Find(const std::wstring& name);
};

// A script function (a file's, or a node's: its event handlers).
struct Function : Obj
{
    const Func* f;
    Scope* scope;               // where it was written: its file's
    Function(const Func* fn, Scope* s) : f(fn), scope(s) {}
    const wchar_t* Class() const { return L"Function"; }
    Function* AsFunction() { return this; }
    bool Invoke(Engine& e, const Value& self, Args& args, Value& out);
};

// A field's value as a file writes it.
struct FieldValue
{
    enum Kind { kNone, kNumbers, kString, kBool, kNode, kList, kWord };
    Kind kind;
    std::vector<float> numbers;
    std::wstring str;           // a string, or a word (NULL, an enum)
    bool b;
    NodeDecl* node;
    std::vector<FieldValue> list;
    FieldValue() : kind(kNone), b(false), node(NULL) {}
};

// A node as a file writes it.
struct NodeDecl
{
    std::wstring type, def;     // def "" if none; type "USE" for USE def
    std::vector<std::pair<std::wstring, FieldValue> > fields;
    std::vector<const Func*> functions;
    const Stmt* behavior;       // its behavior { ... }, or NULL
    int line;
    NodeDecl() : behavior(NULL), line(0) {}
};

// A behavior running: where it is and when it wakes (it loops: after its
// last statement it starts again; "sleep n" waits n seconds).
struct Behavior
{
    const Stmt* body;
    size_t next;
    double wakes;
    Behavior() : body(NULL), next(0), wakes(0) {}
};

const std::wstring& FuncName(const Func* f);

// A parsed file: its statements (kept for as long as the engine lives).
struct Program
{
    std::wstring name;
    std::vector<const Stmt*> statements;
    std::vector<const Func*> functions;     // its top-level functions
    bool ok;
    Program() : ok(false) {}
};

class Engine
{
public:
    Engine();
    virtual ~Engine();

    // The host: makes a node of a class (NULL: not a class it knows).
    virtual Ref MakeNode(const NodeDecl& d, Scope* file) = 0;
    // A global the host gives (theConfig and the like are DEF'd nodes; this
    // is for the built-in functions, e.g. launch): false if none.
    virtual bool HostGlobal(const std::wstring& name, Value& out) { (void)name; (void)out; return false; }
    virtual double Now() const = 0;
    // The console's clock set to a local date and time (Date.SetSystemClock): false if it can't be.
    virtual bool SetClock(int year, int month, int day, int hour, int minute)
    {
        (void)year; (void)month; (void)day; (void)hour; (void)minute;
        return false;
    }
    virtual void Print(const char* what, const std::wstring& text);

    // Parses a file's text (Latin-1, as the dashboard's are). The program
    // stays the engine's.
    Program* Parse(const std::wstring& name, const std::string& text);
    // Runs a parsed file's statements in a scope (its functions first).
    bool Run(Program* p, Scope* scope);
    // Makes a node from its declaration in a file's scope (its DEF name the
    // file's variable).
    Ref Instantiate(const NodeDecl& d, Scope* file);
    // Calls a function value (or does nothing for anything else).
    bool CallValue(const Value& fn, const Value& self, Args& args, Value& out);
    // Calls a function by name in a scope (a file's initialize, say): false if none.
    bool CallNamed(Scope* scope, const std::wstring& name, Args& args, Value& out);
    // Runs a script function with "this" the given object.
    bool CallFunc(const Func* f, Scope* scope, const Value& self, Args& args, Value& out);
    // Runs a behavior up to its next sleep.
    void Step(Behavior& b, Scope* scope, const Value& self);
    // eval(text) in a scope.
    bool Eval(const std::wstring& text, Scope* scope, Value& out);

    void Error(int line, const wchar_t* fmt, ...);
    Scope globals;              // Math, Array, Date, log, alert, eval; the root file's scope sits inside it

    // (the interpreter's; used by xs.cpp)
    struct Frame;
    Frame* frame;
    int depth;
    std::vector<Program*> programs;
};

}  // namespace xs
