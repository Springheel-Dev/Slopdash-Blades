// The .xap language (see xs.h): lexer, parser, interpreter and the built-ins
// xboxdash.xbe gives its scripts (its own lists of names, 5960):
//   Array: length concat join reverse slice sort
//   Date: getDate getDay getFullYear getHours getMilliseconds getMinutes
//     getMonth getSeconds (and getUTC...), toGMTString toLocaleString
//     toUTCString isLeapYear getDaysInMonth SetSystemClock
//   String: length charCodeAt charAt indexOf lastIndexOf substr substring
//     toLowerCase toUpperCase
//   Math: abs acos asin atan atan2 ceil cos exp floor log max min pow random
//     round sin sqrt tan
//   alert, DebugBreak, eval, log (and the host's: launch, EnableInput)
#include "theme/xbox/xs.h"

#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>        // (the PC test: tools/xstest)
#endif
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>

#include "platform/log.h"

#undef min                  // (the platform's macros: std::min and std::max here)
#undef max

namespace xs {

// --- the syntax tree -----------------------------------------------------------------------
enum ExprKind
{
    eNumber, eString, eIdent, eThis, eNull, eTrue, eFalse, eArray,
    eMember,        // kids[0].str
    eIndex,         // kids[0][kids[1]]
    eCall,          // kids[0](kids[1..])
    eNew,           // new kids[0](kids[1..])
    eUnary,         // op kids[0]: ! - + ~
    ePreInc, ePreDec, ePostInc, ePostDec,
    eBinary,        // kids[0] op kids[1]
    eAnd, eOr, eCond, eAssign, eComma
};

// Operators (a token's text is matched to one of these).
enum Op
{
    oNone, oAdd, oSub, oMul, oDiv, oMod, oEq, oNe, oSeq, oSne, oLt, oGt, oLe, oGe,
    oBitAnd, oBitOr, oBitXor, oShl, oShr, oUshr, oNot, oNeg, oPlus, oBitNot
};

struct Expr
{
    ExprKind k;
    int op;
    double num;
    std::wstring str;
    std::vector<Expr*> kids;
    int line;
    Expr(ExprKind kind, int ln) : k(kind), op(oNone), num(0), line(ln) {}
};

enum StmtKind { sExpr, sVar, sIf, sFor, sWhile, sDo, sReturn, sBreak, sContinue, sBlock, sSleep, sNode, sEmpty };

struct Stmt
{
    StmtKind k;
    int line;
    Expr* e;                    // the expression, condition, or return value
    Expr* step;                 // for: its step
    const Stmt* init;           // for: its first part
    const Stmt* body;           // if: then; loops: the body
    const Stmt* other;          // if: else
    std::vector<const Stmt*> list;          // a block
    std::vector<std::wstring> names;        // var
    std::vector<Expr*> inits;               // var (NULL: none)
    NodeDecl* node;
    Stmt(StmtKind kind, int ln) : k(kind), line(ln), e(NULL), step(NULL), init(NULL), body(NULL), other(NULL),
                                  node(NULL) {}
};

struct Func
{
    std::wstring name;
    std::vector<std::wstring> params;
    const Stmt* body;
    int line;
    std::wstring file;
};

const std::wstring& FuncName(const Func* f)
{
    return f->name;
}

// --- values ---------------------------------------------------------------------------------
bool Value::Truthy() const
{
    switch (type)
    {
    case kBool: return n != 0;
    case kNumber: return n != 0 && n == n;
    case kString: return !s.empty();
    case kObject: return o != NULL;
    default: return false;
    }
}

double Value::ToNumber() const
{
    switch (type)
    {
    case kBool:
    case kNumber: return n;
    case kNull: return 0;
    case kString:
    {
        const wchar_t* p = s.c_str();
        while (*p == L' ' || *p == L'\t' || *p == L'\n' || *p == L'\r') p++;
        if (!*p)
            return 0;
        wchar_t* end = NULL;
        double d;
        if (p[0] == L'0' && (p[1] == L'x' || p[1] == L'X'))
            d = (double)wcstoul(p + 2, &end, 16);
        else
            d = wcstod(p, &end);
        while (end && (*end == L' ' || *end == L'\t' || *end == L'\n' || *end == L'\r')) end++;
        if (end && *end)
        {
            double zero = 0;
            return zero / zero;
        }
        return d;
    }
    default:
    {
        double zero = 0;
        return zero / zero;
    }
    }
}

std::wstring NumberText(double d)
{
    if (d != d)
        return L"NaN";
    if (d > 1.7e308)
        return L"Infinity";
    if (d < -1.7e308)
        return L"-Infinity";
    wchar_t b[64];
    if (d == floor(d) && fabs(d) < 1e15)
        _snwprintf_s(b, 64, _TRUNCATE, L"%.0f", d);
    else
        _snwprintf_s(b, 64, _TRUNCATE, L"%.15g", d);
    return b;
}

std::wstring Value::ToString() const
{
    switch (type)
    {
    case kUndefined: return L"undefined";
    case kNull: return L"null";
    case kBool: return n != 0 ? L"true" : L"false";
    case kNumber: return NumberText(n);
    case kString: return s;
    default:
        return o ? o->Text() : std::wstring(L"null");
    }
}

std::wstring Obj::Text() const
{
    return std::wstring(L"[object ") + Class() + L"]";
}

std::wstring Array::Text() const
{
    std::wstring out;
    for (size_t i = 0; i < items.size(); i++)
    {
        if (i) out += L",";
        if (items[i].type != Value::kUndefined && items[i].type != Value::kNull)
            out += items[i].ToString();
    }
    return out;
}

std::wstring Vector3::Text() const
{
    return Value::Number(v[0]).ToString() + L" " + Value::Number(v[1]).ToString() + L" " +
           Value::Number(v[2]).ToString();
}

bool Vector3::Get(Engine& e, const std::wstring& name, Value& out)
{
    if (name == L"x" || name == L"y" || name == L"z")
    {
        out = Value::Number(v[name[0] - L'x']);
        return true;
    }
    return Obj::Get(e, name, out);
}

bool Vector3::Put(Engine& e, const std::wstring& name, const Value& val)
{
    if (name == L"x" || name == L"y" || name == L"z")
    {
        v[name[0] - L'x'] = val.ToNumber();
        return true;
    }
    return Obj::Put(e, name, val);
}

bool Obj::Get(Engine& e, const std::wstring& name, Value& out)
{
    (void)e;
    std::map<std::wstring, Value>::const_iterator i = props.find(name);
    if (i == props.end())
        return false;
    out = i->second;
    return true;
}

bool Obj::Put(Engine& e, const std::wstring& name, const Value& v)
{
    (void)e;
    props[name] = v;
    return true;
}

bool Obj::Call(Engine& e, const std::wstring& name, Args& args, Value& out)
{
    (void)e; (void)name; (void)args; (void)out;
    return false;
}

bool Obj::Invoke(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)e; (void)self; (void)args; (void)out;
    return false;
}

bool Obj::Own(Engine& e, const std::wstring& name, Value& out)
{
    (void)e;
    std::map<std::wstring, Value>::const_iterator i = props.find(name);
    if (i == props.end())
        return false;
    out = i->second;
    return true;
}

Value* Scope::Find(const std::wstring& name)
{
    for (Scope* s = this; s; s = s->parent)
    {
        std::map<std::wstring, Value>::iterator i = s->vars.find(name);
        if (i != s->vars.end())
            return &i->second;
    }
    return NULL;
}

bool Function::Invoke(Engine& e, const Value& self, Args& args, Value& out)
{
    e.CallFunc(f, scope, self, args, out);      // (its errors are told where they happen)
    return true;
}

// --- arrays ----------------------------------------------------------------------------------
bool IndexOf(const Value& key, size_t& i)
{
    double d = key.ToNumber();
    if (d != d || d < 0 || d != floor(d))
        return false;
    i = (size_t)d;
    return true;
}

bool Array::Get(Engine& e, const std::wstring& name, Value& out)
{
    if (name == L"length")
    {
        out = Value::Number((double)items.size());
        return true;
    }
    size_t i;
    if (IndexOf(Value::String(name), i))
        return GetIndex(e, Value::Number((double)i), out);
    return Obj::Get(e, name, out);
}

bool Array::Put(Engine& e, const std::wstring& name, const Value& v)
{
    if (name == L"length")
    {
        items.resize((size_t)std::max(0, v.ToInt()));
        return true;
    }
    size_t i;
    if (IndexOf(Value::String(name), i))
        return PutIndex(e, Value::Number((double)i), v);
    return Obj::Put(e, name, v);
}

bool Array::GetIndex(Engine& e, const Value& key, Value& out)
{
    size_t i;
    if (key.type != Value::kString && IndexOf(key, i))
    {
        out = i < items.size() ? items[i] : Value();
        return true;
    }
    return Get(e, key.ToString(), out);
}

bool Array::PutIndex(Engine& e, const Value& key, const Value& v)
{
    size_t i;
    if (key.type != Value::kString && IndexOf(key, i))
    {
        if (i >= items.size())
            items.resize(i + 1);
        items[i] = v;
        return true;
    }
    return Put(e, key.ToString(), v);
}

struct ByText
{
    bool operator()(const Value& a, const Value& b) const { return a.ToString() < b.ToString(); }
};

bool Array::Call(Engine& e, const std::wstring& name, Args& args, Value& out)
{
    (void)e;
    if (name == L"length")                      // (the xbe's arrays have it as a method too: children.length())
    {
        out = Value::Number((double)items.size());
        return true;
    }
    if (name == L"join")
    {
        std::wstring sep = args.empty() ? L"," : args[0].ToString(), s;
        for (size_t i = 0; i < items.size(); i++)
        {
            if (i) s += sep;
            if (items[i].type != Value::kUndefined && items[i].type != Value::kNull)
                s += items[i].ToString();
        }
        out = Value::String(s);
        return true;
    }
    if (name == L"concat")
    {
        std::shared_ptr<Array> a(new Array);
        a->items = items;
        for (size_t i = 0; i < args.size(); i++)
        {
            Array* b = args[i].IsObject() ? args[i].o->AsArray() : NULL;
            if (b)
                a->items.insert(a->items.end(), b->items.begin(), b->items.end());
            else
                a->items.push_back(args[i]);
        }
        out = Value::Object(a);
        return true;
    }
    if (name == L"reverse")
    {
        std::reverse(items.begin(), items.end());
        out = Value::Object(shared_from_this());
        return true;
    }
    if (name == L"slice")
    {
        int n = (int)items.size();
        int from = args.size() > 0 ? args[0].ToInt() : 0, to = args.size() > 1 ? args[1].ToInt() : n;
        if (from < 0) from += n;
        if (to < 0) to += n;
        from = std::max(0, std::min(from, n));
        to = std::max(from, std::min(to, n));
        std::shared_ptr<Array> a(new Array);
        a->items.assign(items.begin() + from, items.begin() + to);
        out = Value::Object(a);
        return true;
    }
    if (name == L"sort")
    {
        std::stable_sort(items.begin(), items.end(), ByText());
        out = Value::Object(shared_from_this());
        return true;
    }
    return false;
}

// --- dates -----------------------------------------------------------------------------------
struct Date : Obj
{
    SYSTEMTIME t;
    const wchar_t* Class() const { return L"Date"; }
    bool Call(Engine& e, const std::wstring& name, Args& args, Value& out);
};

bool LeapYear(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

int DaysInMonth(int y, int m)            // m 1..12
{
    static const int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && LeapYear(y) ? 29 : kDays[(m + 11) % 12];
}

bool Date::Call(Engine& e, const std::wstring& name, Args& args, Value& out)
{
    (void)e;
    std::wstring n = name;
    if (n.compare(0, 6, L"getUTC") == 0)
        n = L"get" + n.substr(6);
    static const wchar_t* const kMonths[12] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug",
                                                L"Sep", L"Oct", L"Nov", L"Dec" };
    if (n == L"getDate") out = Value::Number(t.wDay);
    else if (n == L"getDay") out = Value::Number(t.wDayOfWeek);
    else if (n == L"getFullYear") out = Value::Number(t.wYear);
    else if (n == L"getHours") out = Value::Number(t.wHour);
    else if (n == L"getMilliseconds") out = Value::Number(t.wMilliseconds);
    else if (n == L"getMinutes") out = Value::Number(t.wMinute);
    else if (n == L"getMonth") out = Value::Number(t.wMonth - 1);
    else if (n == L"getSeconds") out = Value::Number(t.wSecond);
    else if (n == L"isLeapYear") out = Value::Bool(LeapYear(t.wYear));
    else if (n == L"getDaysInMonth") out = Value::Number(DaysInMonth(t.wYear, t.wMonth));
    else if (n == L"toGMTString" || n == L"toUTCString" || n == L"toLocaleString")
    {
        wchar_t b[64];
        _snwprintf_s(b, 64, _TRUNCATE, L"%02d %s %d %02d:%02d:%02d GMT", t.wDay, kMonths[(t.wMonth + 11) % 12],
                     t.wYear, t.wHour, t.wMinute, t.wSecond);
        out = Value::String(b);
    }
    else if (n == L"SetSystemClock")
    {
        (void)args;                     // the console keeps its own clock
        out = Value::Bool(false);
    }
    else
        return false;
    return true;
}

// new Date: now; new Date(year, month 0-11, day, hours, minutes, seconds).
bool NewDate(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)e; (void)self;
    std::shared_ptr<Date> d(new Date);
    GetLocalTime(&d->t);
    if (!args.empty())
    {
        int y = args[0].ToInt(), m = args.size() > 1 ? args[1].ToInt() : 0, day = args.size() > 2 ? args[2].ToInt() : 1;
        while (m < 0) { m += 12; y--; }
        while (m > 11) { m -= 12; y++; }
        d->t.wYear = (WORD)y;
        d->t.wMonth = (WORD)(m + 1);
        d->t.wDay = (WORD)std::max(1, std::min(day, DaysInMonth(y, m + 1)));
        d->t.wHour = (WORD)(args.size() > 3 ? args[3].ToInt() : 0);
        d->t.wMinute = (WORD)(args.size() > 4 ? args[4].ToInt() : 0);
        d->t.wSecond = (WORD)(args.size() > 5 ? args[5].ToInt() : 0);
        d->t.wMilliseconds = 0;
        // (Zeller's) day of the week: 0 Sunday
        int yy = m < 2 ? y - 1 : y, mm = m < 2 ? m + 13 : m + 1;
        int k = yy % 100, j = yy / 100;
        int h = (day + 13 * (mm + 1) / 5 + k + k / 4 + j / 4 + 5 * j) % 7;
        d->t.wDayOfWeek = (WORD)((h + 6) % 7);
    }
    out = Value::Object(d);
    return true;
}

bool NewArray(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)e; (void)self;
    std::shared_ptr<Array> a(new Array);
    if (args.size() == 1 && args[0].type == Value::kNumber)
        a->items.resize((size_t)std::max(0, args[0].ToInt()));
    else
        a->items = args;
    out = Value::Object(a);
    return true;
}

// --- Math --------------------------------------------------------------------------------------
struct MathObj : Obj
{
    const wchar_t* Class() const { return L"Math"; }
    bool Get(Engine& e, const std::wstring& name, Value& out)
    {
        if (name == L"PI") { out = Value::Number(3.14159265358979323846); return true; }
        if (name == L"E") { out = Value::Number(2.71828182845904523536); return true; }
        return Obj::Get(e, name, out);
    }
    bool Call(Engine& e, const std::wstring& name, Args& args, Value& out)
    {
        (void)e;
        double a = args.size() > 0 ? args[0].ToNumber() : 0, b = args.size() > 1 ? args[1].ToNumber() : 0, r;
        if (name == L"abs") r = fabs(a);
        else if (name == L"acos") r = acos(a);
        else if (name == L"asin") r = asin(a);
        else if (name == L"atan") r = atan(a);
        else if (name == L"atan2") r = atan2(a, b);
        else if (name == L"ceil") r = ceil(a);
        else if (name == L"cos") r = cos(a);
        else if (name == L"exp") r = exp(a);
        else if (name == L"floor") r = floor(a);
        else if (name == L"log") r = log(a);
        else if (name == L"max") { r = a; for (size_t i = 1; i < args.size(); i++) r = std::max(r, args[i].ToNumber()); }
        else if (name == L"min") { r = a; for (size_t i = 1; i < args.size(); i++) r = std::min(r, args[i].ToNumber()); }
        else if (name == L"pow") r = pow(a, b);
        else if (name == L"random") r = rand() / (RAND_MAX + 1.0);
        else if (name == L"round") r = floor(a + 0.5);
        else if (name == L"sin") r = sin(a);
        else if (name == L"sqrt") r = sqrt(a);
        else if (name == L"tan") r = tan(a);
        else return false;
        out = Value::Number(r);
        return true;
    }
};

// --- strings' methods -----------------------------------------------------------------------------
bool StringCall(const std::wstring& s, const std::wstring& name, Args& args, Value& out)
{
    int n = (int)s.size();
    int a = args.size() > 0 ? args[0].ToInt() : 0, b = args.size() > 1 ? args[1].ToInt() : n;
    if (name == L"length")
        out = Value::Number(n);
    else if (name == L"charAt")
        out = Value::String(a >= 0 && a < n ? s.substr(a, 1) : L"");
    else if (name == L"charCodeAt")
    {
        double zero = 0;
        out = Value::Number(a >= 0 && a < n ? (double)s[a] : zero / zero);
    }
    else if (name == L"indexOf")
    {
        size_t at = s.find(args.empty() ? L"undefined" : args[0].ToString(), args.size() > 1 ? (size_t)std::max(0, b) : 0);
        out = Value::Number(at == std::wstring::npos ? -1 : (double)at);
    }
    else if (name == L"lastIndexOf")
    {
        size_t at = s.rfind(args.empty() ? L"undefined" : args[0].ToString());
        out = Value::Number(at == std::wstring::npos ? -1 : (double)at);
    }
    else if (name == L"substr")
    {
        if (a < 0) a = std::max(0, n + a);
        a = std::min(a, n);
        int len = args.size() > 1 ? std::max(0, std::min(b, n - a)) : n - a;
        out = Value::String(s.substr(a, len));
    }
    else if (name == L"substring")
    {
        a = std::max(0, std::min(a, n));
        b = std::max(0, std::min(b, n));
        if (a > b) std::swap(a, b);
        out = Value::String(s.substr(a, b - a));
    }
    else if (name == L"toLowerCase" || name == L"toUpperCase")
    {
        std::wstring t = s;
        for (size_t i = 0; i < t.size(); i++)
            t[i] = name == L"toLowerCase" ? (wchar_t)towlower(t[i]) : (wchar_t)towupper(t[i]);
        out = Value::String(t);
    }
    else
        return false;
    return true;
}

// --- the lexer --------------------------------------------------------------------------------------
enum TokKind { tEnd, tNum, tStr, tWord, tPunct };

struct Token
{
    TokKind k;
    double num;
    std::wstring text;
    int line;
    bool newline;               // a line break before it
};

const wchar_t* const kPuncts[] = {
    L">>>=", L"===", L"!==", L">>>", L"<<=", L">>=",
    L"==", L"!=", L"<=", L">=", L"&&", L"||", L"++", L"--", L"+=", L"-=", L"*=", L"/=", L"%=", L"&=", L"|=", L"^=",
    L"<<", L">>",
    L"{", L"}", L"(", L")", L"[", L"]", L";", L",", L".", L"=", L"<", L">", L"+", L"-", L"*", L"/", L"%", L"&",
    L"|", L"^", L"!", L"~", L"?", L":", NULL };

bool Lex(const std::wstring& src, std::vector<Token>& out, std::wstring& error)
{
    size_t i = 0, n = src.size();
    int line = 1;
    bool newline = true;
    while (i < n)
    {
        wchar_t c = src[i];
        if (c == L'\n') { line++; newline = true; i++; continue; }
        if (c == L' ' || c == L'\t' || c == L'\r' || c == 0xFEFF) { i++; continue; }
        if (c == L'#' && newline)                   // #VRML V2.0 utf8
        {
            while (i < n && src[i] != L'\n') i++;
            continue;
        }
        if (c == L'/' && i + 1 < n && src[i + 1] == L'/')
        {
            while (i < n && src[i] != L'\n') i++;
            continue;
        }
        if (c == L'/' && i + 1 < n && src[i + 1] == L'*')
        {
            i += 2;
            while (i + 1 < n && !(src[i] == L'*' && src[i + 1] == L'/'))
            {
                if (src[i] == L'\n') { line++; newline = true; }
                i++;
            }
            i += 2;
            continue;
        }
        Token t;
        t.line = line;
        t.newline = newline;
        t.num = 0;
        newline = false;
        if (iswdigit(c) || (c == L'.' && i + 1 < n && iswdigit(src[i + 1])))
        {
            const wchar_t* p = src.c_str() + i;
            wchar_t* end = NULL;
            if (c == L'0' && i + 1 < n && (src[i + 1] == L'x' || src[i + 1] == L'X'))
                t.num = (double)wcstoul(p + 2, &end, 16);
            else
                t.num = wcstod(p, &end);
            i += end - p;
            t.k = tNum;
            out.push_back(t);
            continue;
        }
        if (iswalpha(c) || c == L'_' || c == L'$')
        {
            // A DEF or USE name is VRML's, up to a space or a bracket (they
            // hold '-' and '/': pod_backing-FACES, MEM_L2_text_total/freememory).
            bool named = !out.empty() && out.back().k == tWord &&
                         (out.back().text == L"DEF" || out.back().text == L"USE");
            size_t s = i;
            if (named)
                while (i < n && !iswspace(src[i]) && !wcschr(L"{}[]\",", src[i])) i++;
            else
                while (i < n && (iswalnum(src[i]) || src[i] == L'_' || src[i] == L'$')) i++;
            t.k = tWord;
            t.text = src.substr(s, i - s);
            out.push_back(t);
            continue;
        }
        if (c == L'"' || c == L'\'')
        {
            wchar_t q = c;
            i++;
            while (i < n && src[i] != q)
            {
                wchar_t d = src[i++];
                if (d == L'\n') line++;
                if (d == L'\\' && i < n)
                {
                    wchar_t x = src[i++];
                    switch (x)
                    {
                    case L'n': d = L'\n'; break;
                    case L't': d = L'\t'; break;
                    case L'r': d = L'\r'; break;
                    case L'b': d = L'\b'; break;
                    case L'f': d = L'\f'; break;
                    case L'0': d = 0; break;
                    case L'u':
                    case L'x':
                    {
                        int digits = x == L'u' ? 4 : 2, v = 0, k;
                        for (k = 0; k < digits && i < n && iswxdigit(src[i]); k++, i++)
                            v = v * 16 + (iswdigit(src[i]) ? src[i] - L'0' : (towlower(src[i]) - L'a' + 10));
                        d = (wchar_t)v;
                        break;
                    }
                    default: d = x; break;
                    }
                }
                t.text += d;
            }
            if (i >= n)
            {
                error = L"a string with no end";
                return false;
            }
            i++;
            t.k = tStr;
            out.push_back(t);
            continue;
        }
        bool found = false;
        for (int p = 0; kPuncts[p]; p++)
        {
            size_t len = wcslen(kPuncts[p]);
            if (src.compare(i, len, kPuncts[p]) == 0)
            {
                t.k = tPunct;
                t.text = kPuncts[p];
                i += len;
                found = true;
                break;
            }
        }
        if (!found)
        {
            wchar_t b[64];
            _snwprintf_s(b, 64, _TRUNCATE, L"line %d: a character it doesn't know (%04X)", line, (unsigned)c);
            error = b;
            return false;
        }
        out.push_back(t);
    }
    Token end;
    end.k = tEnd;
    end.line = line;
    end.newline = true;
    end.num = 0;
    out.push_back(end);
    return true;
}

// --- the parser ---------------------------------------------------------------------------------------
class Parser
{
public:
    Parser(const std::vector<Token>& toks, Program* prog) : t_(toks), i_(0), prog_(prog), ok_(true) {}
    bool ok() const { return ok_; }
    const std::wstring& error() const { return error_; }

    void File()
    {
        while (ok_ && !At(tEnd))
        {
            const Stmt* s = Statement(true);
            if (s)
                prog_->statements.push_back(s);
        }
    }

private:
    const Token& Peek(int k = 0) const { size_t j = i_ + k; return j < t_.size() ? t_[j] : t_.back(); }
    bool At(TokKind k) const { return Peek().k == k; }
    bool Is(const wchar_t* text, int k = 0) const
    {
        const Token& t = Peek(k);
        return (t.k == tPunct || t.k == tWord) && t.text == text;
    }
    const Token& Take() { const Token& t = Peek(); if (i_ < t_.size() - 1) i_++; return t; }
    bool Accept(const wchar_t* text) { if (Is(text)) { Take(); return true; } return false; }
    void Expect(const wchar_t* text)
    {
        if (!Accept(text))
            Fail(std::wstring(L"expected ") + text + L", found " + (Peek().k == tEnd ? L"the end" : Peek().text));
    }
    void Fail(const std::wstring& what)
    {
        if (!ok_)
            return;
        ok_ = false;
        wchar_t b[32];
        _snwprintf_s(b, 32, _TRUNCATE, L"line %d: ", Peek().line);
        error_ = b + what;
        i_ = t_.size() - 1;
    }
    static bool Keyword(const std::wstring& w)
    {
        static const wchar_t* const kWords[] = { L"var", L"function", L"return", L"if", L"else", L"for", L"while",
                                                 L"do", L"break", L"continue", L"new", L"null", L"this", L"sleep",
                                                 L"true", L"false", L"import", L"class", NULL };
        for (int k = 0; kWords[k]; k++)
            if (w == kWords[k])
                return true;
        return false;
    }
    // A node where a statement goes: DEF name Type, or Type { (a word that
    // isn't a keyword, followed by a brace).
    bool NodeStart() const
    {
        if (Is(L"DEF"))
            return true;
        return Peek().k == tWord && !Keyword(Peek().text) && Is(L"{", 1);
    }
    void EndStatement()
    {
        if (Accept(L";"))
            return;
        // (no ';': fine at a line's end, before '}' or at the file's end)
        if (!(Peek().newline || Is(L"}") || At(tEnd)))
            Fail(L"expected ;, found " + Peek().text);
    }

    const Stmt* Statement(bool top)
    {
        int line = Peek().line;
        if (Is(L"{"))
            return Block();
        if (Accept(L";"))
            return new Stmt(sEmpty, line);
        if (Is(L"function"))
        {
            Func* f = Function();
            if (f)
                prog_->functions.push_back(f);
            return NULL;
        }
        if (Accept(L"var"))
        {
            Stmt* s = new Stmt(sVar, line);
            do
            {
                if (!At(tWord)) { Fail(L"expected a name after var"); return s; }
                s->names.push_back(Take().text);
                s->inits.push_back(Accept(L"=") ? Assignment(true) : NULL);
            } while (ok_ && Accept(L","));
            EndStatement();
            return s;
        }
        if (Accept(L"if"))
        {
            Stmt* s = new Stmt(sIf, line);
            Expect(L"(");
            s->e = Expression(true);
            Expect(L")");
            s->body = Statement(false);
            if (Accept(L"else"))
                s->other = Statement(false);
            return s;
        }
        if (Accept(L"for"))
        {
            Stmt* s = new Stmt(sFor, line);
            Expect(L"(");
            if (!Is(L";"))
            {
                if (Is(L"var"))
                    s->init = Statement(false);         // (it eats the ';')
                else
                {
                    Stmt* init = new Stmt(sExpr, line);
                    init->e = Expression(false);
                    s->init = init;
                    Expect(L";");
                }
            }
            else
                Take();
            if (!Is(L";"))
                s->e = Expression(true);
            Expect(L";");
            if (!Is(L")"))
                s->step = Expression(true);
            Expect(L")");
            s->body = Statement(false);
            return s;
        }
        if (Accept(L"while"))
        {
            Stmt* s = new Stmt(sWhile, line);
            Expect(L"(");
            s->e = Expression(true);
            Expect(L")");
            s->body = Statement(false);
            return s;
        }
        if (Accept(L"do"))
        {
            Stmt* s = new Stmt(sDo, line);
            s->body = Statement(false);
            Expect(L"while");
            Expect(L"(");
            s->e = Expression(true);
            Expect(L")");
            Accept(L";");
            return s;
        }
        if (Accept(L"return"))
        {
            Stmt* s = new Stmt(sReturn, line);
            if (!Is(L";") && !Is(L"}") && !Peek().newline)
                s->e = Expression(true);
            EndStatement();
            return s;
        }
        if (Accept(L"break")) { EndStatement(); return new Stmt(sBreak, line); }
        if (Accept(L"continue")) { EndStatement(); return new Stmt(sContinue, line); }
        if (Accept(L"sleep"))
        {
            Stmt* s = new Stmt(sSleep, line);
            s->e = Expression(true);
            EndStatement();
            return s;
        }
        if (NodeStart())
        {
            Stmt* s = new Stmt(sNode, line);
            s->node = Node();
            return s;
        }
        // "DEF theConfig Config" with no body is caught above; a bare class
        // name at the top (NavigationInfo { ... } is) likewise.
        (void)top;
        Stmt* s = new Stmt(sExpr, line);
        s->e = Expression(true);
        EndStatement();
        return s;
    }

    const Stmt* Block()
    {
        Stmt* s = new Stmt(sBlock, Peek().line);
        Expect(L"{");
        while (ok_ && !Is(L"}") && !At(tEnd))
        {
            const Stmt* c = Statement(false);
            if (c)
                s->list.push_back(c);
        }
        Expect(L"}");
        return s;
    }

    Func* Function()
    {
        Func* f = new Func;
        f->line = Peek().line;
        f->file = prog_->name;
        Expect(L"function");
        if (!At(tWord)) { Fail(L"expected a function's name"); return NULL; }
        f->name = Take().text;
        Expect(L"(");
        while (ok_ && !Is(L")"))
        {
            if (!At(tWord)) { Fail(L"expected a parameter"); return NULL; }
            f->params.push_back(Take().text);
            if (!Is(L")"))
                Expect(L",");
        }
        Expect(L")");
        f->body = Block();
        return ok_ ? f : NULL;
    }

    // DEF name Type { fields, functions, behavior }, USE name, or Type { ... }.
    NodeDecl* Node()
    {
        NodeDecl* d = new NodeDecl;
        d->line = Peek().line;
        if (Accept(L"USE"))
        {
            d->type = L"USE";
            d->def = Take().text;
            return d;
        }
        if (Accept(L"DEF"))
            d->def = Take().text;
        if (!At(tWord)) { Fail(L"expected a class name"); return d; }
        d->type = Take().text;
        if (!Accept(L"{"))
            return d;
        while (ok_ && !Is(L"}") && !At(tEnd))
        {
            if (Is(L"function"))
            {
                Func* f = Function();
                if (f)
                    d->functions.push_back(f);
                continue;
            }
            if (Is(L"behavior") && Is(L"{", 1))
            {
                Take();
                d->behavior = Block();
                continue;
            }
            if (Accept(L",") || Accept(L";"))
                continue;
            if (!At(tWord)) { Fail(L"expected a field, found " + Peek().text); return d; }
            std::wstring field = Take().text;
            FieldValue v;
            FieldVal(v);
            d->fields.push_back(std::make_pair(field, v));
        }
        Expect(L"}");
        return d;
    }

    bool NumberNext() const
    {
        return At(tNum) || (Is(L"-") && Peek(1).k == tNum) || (Is(L"+") && Peek(1).k == tNum);
    }

    double Number()
    {
        double sign = 1;
        if (Accept(L"-")) sign = -1;
        else Accept(L"+");
        return sign * Take().num;
    }

    void FieldVal(FieldValue& v)
    {
        if (Is(L"DEF") || Is(L"USE") || (At(tWord) && Is(L"{", 1)))
        {
            v.kind = FieldValue::kNode;
            v.node = Node();
            return;
        }
        if (Accept(L"["))
        {
            v.kind = FieldValue::kList;
            while (ok_ && !Is(L"]") && !At(tEnd))
            {
                if (Accept(L","))
                    continue;
                FieldValue item;
                if (NumberNext())
                {
                    // [1 2 3, 4 5 6]: numbers; each item a group up to a comma
                    item.kind = FieldValue::kNumbers;
                    while (NumberNext())
                        item.numbers.push_back((float)Number());
                }
                else if (At(tWord) && !Is(L"TRUE") && !Is(L"FALSE") && !Is(L"true") && !Is(L"false") &&
                         !Is(L"NULL"))
                {
                    item.kind = FieldValue::kNode;
                    item.node = Node();
                }
                else
                    FieldVal(item);
                v.list.push_back(item);
            }
            Expect(L"]");
            return;
        }
        if (NumberNext())
        {
            v.kind = FieldValue::kNumbers;
            while (NumberNext())
                v.numbers.push_back((float)Number());
            return;
        }
        if (At(tStr))
        {
            v.kind = FieldValue::kString;
            v.str = Take().text;
            return;
        }
        if (Is(L"TRUE") || Is(L"true") || Is(L"FALSE") || Is(L"false"))
        {
            v.kind = FieldValue::kBool;
            std::wstring w = Take().text;
            v.b = w == L"TRUE" || w == L"true";
            return;
        }
        if (At(tWord))
        {
            // NULL, or a class with no body (control Joystick): a capital
            // letter is a class, anything else a word.
            if (iswupper(Peek().text[0]) && Peek().text != L"NULL")
            {
                v.kind = FieldValue::kNode;
                v.node = Node();
                return;
            }
            v.kind = FieldValue::kWord;
            v.str = Take().text;
            return;
        }
        Fail(L"a field's value it can't read: " + Peek().text);
    }

    // --- expressions ---
    Expr* Expression(bool allowIn)
    {
        Expr* e = Assignment(allowIn);
        if (Is(L","))
        {
            Expr* c = new Expr(eComma, Peek().line);
            c->kids.push_back(e);
            while (ok_ && Accept(L","))
                c->kids.push_back(Assignment(allowIn));
            return c;
        }
        return e;
    }

    Expr* Assignment(bool allowIn)
    {
        Expr* left = Conditional(allowIn);
        static const wchar_t* const kAssign[] = { L"=", L"+=", L"-=", L"*=", L"/=", L"%=", L"&=", L"|=", L"^=",
                                                  L"<<=", L">>=", L">>>=", NULL };
        static const int kOps[] = { oNone, oAdd, oSub, oMul, oDiv, oMod, oBitAnd, oBitOr, oBitXor, oShl, oShr, oUshr };
        for (int k = 0; kAssign[k]; k++)
            if (Peek().k == tPunct && Peek().text == kAssign[k])
            {
                int line = Take().line;
                if (left->k != eIdent && left->k != eMember && left->k != eIndex)
                {
                    Fail(L"can't assign to that");
                    return left;
                }
                Expr* a = new Expr(eAssign, line);
                a->op = kOps[k];
                a->kids.push_back(left);
                a->kids.push_back(Assignment(allowIn));
                return a;
            }
        return left;
    }

    Expr* Conditional(bool allowIn)
    {
        Expr* c = Binary(0, allowIn);
        if (Is(L"?"))
        {
            Expr* e = new Expr(eCond, Take().line);
            e->kids.push_back(c);
            e->kids.push_back(Assignment(allowIn));
            Expect(L":");
            e->kids.push_back(Assignment(allowIn));
            return e;
        }
        return c;
    }

    // Binary operators by precedence (low to high).
    int Precedence(const Token& t, int& op, ExprKind& kind) const
    {
        kind = eBinary;
        op = oNone;
        if (t.k != tPunct)
            return -1;
        const std::wstring& s = t.text;
        if (s == L"||") { kind = eOr; return 1; }
        if (s == L"&&") { kind = eAnd; return 2; }
        if (s == L"|") { op = oBitOr; return 3; }
        if (s == L"^") { op = oBitXor; return 4; }
        if (s == L"&") { op = oBitAnd; return 5; }
        if (s == L"==") { op = oEq; return 6; }
        if (s == L"!=") { op = oNe; return 6; }
        if (s == L"===") { op = oSeq; return 6; }
        if (s == L"!==") { op = oSne; return 6; }
        if (s == L"<") { op = oLt; return 7; }
        if (s == L">") { op = oGt; return 7; }
        if (s == L"<=") { op = oLe; return 7; }
        if (s == L">=") { op = oGe; return 7; }
        if (s == L"<<") { op = oShl; return 8; }
        if (s == L">>") { op = oShr; return 8; }
        if (s == L">>>") { op = oUshr; return 8; }
        if (s == L"+") { op = oAdd; return 9; }
        if (s == L"-") { op = oSub; return 9; }
        if (s == L"*") { op = oMul; return 10; }
        if (s == L"/") { op = oDiv; return 10; }
        if (s == L"%") { op = oMod; return 10; }
        return -1;
    }

    Expr* Binary(int min, bool allowIn)
    {
        Expr* left = Unary();
        for (;;)
        {
            int op;
            ExprKind kind;
            int p = Precedence(Peek(), op, kind);
            if (p < 0 || p < min)
                return left;
            int line = Take().line;
            Expr* right = Binary(p + 1, allowIn);
            Expr* e = new Expr(kind, line);
            e->op = op;
            e->kids.push_back(left);
            e->kids.push_back(right);
            left = e;
        }
    }

    Expr* Unary()
    {
        int line = Peek().line;
        if (Is(L"!") || Is(L"-") || Is(L"+") || Is(L"~"))
        {
            std::wstring s = Take().text;
            Expr* e = new Expr(eUnary, line);
            e->op = s == L"!" ? oNot : s == L"-" ? oNeg : s == L"+" ? oPlus : oBitNot;
            e->kids.push_back(Unary());
            return e;
        }
        if (Is(L"++") || Is(L"--"))
        {
            Expr* e = new Expr(Take().text == L"++" ? ePreInc : ePreDec, line);
            e->kids.push_back(Unary());
            return e;
        }
        Expr* e = Postfix();
        if ((Is(L"++") || Is(L"--")) && !Peek().newline)
        {
            Expr* p = new Expr(Take().text == L"++" ? ePostInc : ePostDec, line);
            p->kids.push_back(e);
            return p;
        }
        return e;
    }

    Expr* Postfix()
    {
        int line = Peek().line;
        Expr* e;
        if (Accept(L"new"))
        {
            e = new Expr(eNew, line);
            Expr* callee = Primary();
            while (ok_ && Is(L"."))
            {
                Take();
                Expr* m = new Expr(eMember, line);
                m->kids.push_back(callee);
                m->str = Take().text;
                callee = m;
            }
            e->kids.push_back(callee);
            if (Accept(L"("))
                Arguments(e);
        }
        else
            e = Primary();
        for (;;)
        {
            if (Accept(L"."))
            {
                Expr* m = new Expr(eMember, Peek().line);
                m->kids.push_back(e);
                if (!At(tWord)) { Fail(L"expected a name after ."); return e; }
                m->str = Take().text;
                e = m;
            }
            else if (Accept(L"["))
            {
                Expr* x = new Expr(eIndex, Peek().line);
                x->kids.push_back(e);
                x->kids.push_back(Expression(true));
                Expect(L"]");
                e = x;
            }
            else if (Is(L"("))
            {
                Take();
                Expr* c = new Expr(eCall, Peek().line);
                c->kids.push_back(e);
                Arguments(c);
                e = c;
            }
            else
                return e;
        }
    }

    void Arguments(Expr* call)
    {
        while (ok_ && !Is(L")") && !At(tEnd))
        {
            call->kids.push_back(Assignment(true));
            if (!Is(L")"))
                Expect(L",");
        }
        Expect(L")");
    }

    Expr* Primary()
    {
        const Token& t = Peek();
        int line = t.line;
        if (t.k == tNum)
        {
            Expr* e = new Expr(eNumber, line);
            e->num = Take().num;
            return e;
        }
        if (t.k == tStr)
        {
            Expr* e = new Expr(eString, line);
            e->str = Take().text;
            return e;
        }
        if (Accept(L"("))
        {
            Expr* e = Expression(true);
            Expect(L")");
            return e;
        }
        if (Accept(L"["))
        {
            Expr* e = new Expr(eArray, line);
            while (ok_ && !Is(L"]") && !At(tEnd))
            {
                e->kids.push_back(Assignment(true));
                if (!Is(L"]"))
                    Expect(L",");
            }
            Expect(L"]");
            return e;
        }
        if (t.k == tWord)
        {
            std::wstring w = Take().text;
            if (w == L"this") return new Expr(eThis, line);
            if (w == L"null" || w == L"NULL") return new Expr(eNull, line);
            if (w == L"true" || w == L"TRUE") return new Expr(eTrue, line);
            if (w == L"false" || w == L"FALSE") return new Expr(eFalse, line);
            Expr* e = new Expr(eIdent, line);
            e->str = w;
            return e;
        }
        Fail(L"unexpected " + (t.k == tEnd ? std::wstring(L"end") : t.text));
        return new Expr(eNull, line);
    }

    const std::vector<Token>& t_;
    size_t i_;
    Program* prog_;
    bool ok_;
    std::wstring error_;
    Parser& operator=(const Parser&);
};

// --- the interpreter --------------------------------------------------------------------------------
enum Flow { fNormal, fReturn, fBreak, fContinue, fFail, fSleep };

struct Engine::Frame
{
    Scope* scope;
    Value self;
    Value result;               // return's value
    const std::wstring* file;
    Frame* outer;
    double sleep;               // a sleep's seconds
};

namespace {

struct Interp
{
    Engine& e;
    explicit Interp(Engine& en) : e(en) {}
    Interp& operator=(const Interp&);

    Engine::Frame& F() { return *e.frame; }

    bool Fail(int line, const wchar_t* fmt, const std::wstring& a)
    {
        e.Error(line, fmt, a.c_str());
        return false;
    }

    Scope* RootScope()
    {
        Scope* s = F().scope;
        while (s->parent && s->parent != &e.globals)
            s = s->parent;
        return s;
    }

    // A bare name: the call's own, then its object's (a node's handler sees
    // its node's fields), then the files' out to the globals.
    bool Lookup(const Expr* x, Value& out)
    {
        std::map<std::wstring, Value>::const_iterator own = F().scope->vars.find(x->str);
        if (own != F().scope->vars.end())
        {
            out = own->second;
            return true;
        }
        if (F().self.IsObject() && F().self.o->Own(e, x->str, out))
            return true;
        Value* v = F().scope->Find(x->str);
        if (v)
        {
            out = *v;
            return true;
        }
        if (e.HostGlobal(x->str, out))
            return true;
        return Fail(x->line, L"Unknown variable: %s", x->str);
    }

    bool Assign(const Expr* target, const Value& v)
    {
        if (target->k == eIdent)
        {
            if (!F().scope->vars.count(target->str) && F().self.IsObject() &&
                F().self.o->PutOwn(e, target->str, v))
                return true;
            Value* slot = F().scope->Find(target->str);
            if (slot)
                *slot = v;
            else
                RootScope()->vars[target->str] = v;     // an undeclared name: the root file's
            return true;
        }
        Value obj;
        if (!Eval(target->kids[0], obj))
            return false;
        if (!obj.IsObject())
            return Fail(target->line, L"Unknown object: %s", target->k == eMember ? target->str : L"[]");
        if (target->k == eMember)
        {
            if (!obj.o->Put(e, target->str, v))
                obj.o->props[target->str] = v;
            return true;
        }
        Value key;
        if (!Eval(target->kids[1], key))
            return false;
        if (!obj.o->PutIndex(e, key, v))
            obj.o->props[key.ToString()] = v;
        return true;
    }

    bool Member(const Value& obj, const std::wstring& name, int line, Value& out)
    {
        if (obj.type == Value::kString || obj.type == Value::kNumber || obj.type == Value::kBool)
        {
            if (name == L"length")
            {
                out = Value::Number((double)obj.ToString().size());
                return true;
            }
            out = Value();
            return true;
        }
        if (!obj.IsObject())
            return Fail(line, L"Unknown object: %s", name);
        if (!obj.o->Get(e, name, out))
        {
            std::map<std::wstring, Value>::const_iterator i = obj.o->props.find(name);
            out = i != obj.o->props.end() ? i->second : Value();
        }
        return true;
    }

    static bool IsFunction(const Value& v)
    {
        return v.IsObject() && wcscmp(v.o->Class(), L"Function") == 0;
    }

    bool CallExpr(const Expr* x, Value& out)
    {
        Args args;
        const Expr* callee = x->kids[0];
        Value self, fn;
        bool method = callee->k == eMember;
        if (method)
        {
            if (!Eval(callee->kids[0], self))
                return false;
        }
        else if (callee->k == eIdent && callee->str == L"eval")
        {
            Value text;
            if (x->kids.size() > 1 && !Eval(x->kids[1], text))
                return false;
            return e.Eval(text.ToString(), F().scope, out);
        }
        else if (!Eval(callee, fn))
            return false;
        for (size_t i = 1; i < x->kids.size(); i++)
        {
            Value a;
            if (!Eval(x->kids[i], a))
                return false;
            args.push_back(a);
        }
        if (method)
        {
            const std::wstring& name = callee->str;
            // (a number or a bool as its text: UIX Lite's StringToNumber calls
            // charCodeAt on numbers too)
            if (self.type == Value::kString || self.type == Value::kNumber || self.type == Value::kBool)
            {
                if (StringCall(self.ToString(), name, args, out))
                    return true;
                return Fail(x->line, L"unknown function: %s", name);
            }
            if (!self.IsObject())
                return Fail(x->line, L"Unknown object: %s", name);
            // A script function it holds (a node's handler, a file's
            // function by its scene), else its class's method.
            Value prop;
            if (!self.o->Get(e, name, prop))
            {
                std::map<std::wstring, Value>::const_iterator i = self.o->props.find(name);
                if (i != self.o->props.end())
                    prop = i->second;
            }
            if (IsFunction(prop))
                return Invoke(prop, self, args, out, x->line);
            out = Value();
            if (self.o->Call(e, name, args, out))
                return true;
            return Fail(x->line, L"unknown function: %s", name);
        }
        return Invoke(fn, Value(), args, out, x->line);
    }

    bool Invoke(const Value& fn, const Value& self, Args& args, Value& out, int line)
    {
        if (!fn.IsObject())
            return Fail(line, L"unknown function: %s", fn.ToString());
        out = Value();
        if (!fn.o->Invoke(e, self, args, out))
            return Fail(line, L"not a function: %s", std::wstring(fn.o->Class()));
        return true;
    }

    bool NewExpr(const Expr* x, Value& out)
    {
        Value fn;
        if (!Eval(x->kids[0], fn))
            return false;
        Args args;
        for (size_t i = 1; i < x->kids.size(); i++)
        {
            Value a;
            if (!Eval(x->kids[i], a))
                return false;
            args.push_back(a);
        }
        return Invoke(fn, Value(), args, out, x->line);
    }

    static bool LooseEqual(const Value& a, const Value& b)
    {
        bool an = a.type == Value::kUndefined || a.type == Value::kNull;
        bool bn = b.type == Value::kUndefined || b.type == Value::kNull;
        if (an || bn)
            return an && bn;
        if (a.type == Value::kObject || b.type == Value::kObject)
            return a.type == b.type && a.o == b.o;
        if (a.type == Value::kString && b.type == Value::kString)
            return a.s == b.s;
        return a.ToNumber() == b.ToNumber();
    }

    static bool StrictEqual(const Value& a, const Value& b)
    {
        bool an = a.type == Value::kNumber || a.type == Value::kBool;
        bool bn = b.type == Value::kNumber || b.type == Value::kBool;
        if (a.type != b.type && !(an && bn && a.type == b.type))
            return false;
        return LooseEqual(a, b);
    }

    static Value BinaryOp(int op, const Value& a, const Value& b)
    {
        switch (op)
        {
        case oAdd:
            if (a.type == Value::kString || b.type == Value::kString || a.type == Value::kObject ||
                b.type == Value::kObject)
                return Value::String(a.ToString() + b.ToString());
            return Value::Number(a.ToNumber() + b.ToNumber());
        case oSub: return Value::Number(a.ToNumber() - b.ToNumber());
        case oMul: return Value::Number(a.ToNumber() * b.ToNumber());
        case oDiv: return Value::Number(a.ToNumber() / b.ToNumber());
        case oMod: return Value::Number(fmod(a.ToNumber(), b.ToNumber()));
        case oEq: return Value::Bool(LooseEqual(a, b));
        case oNe: return Value::Bool(!LooseEqual(a, b));
        case oSeq: return Value::Bool(StrictEqual(a, b));
        case oSne: return Value::Bool(!StrictEqual(a, b));
        case oLt: case oGt: case oLe: case oGe:
        {
            if (a.type == Value::kString && b.type == Value::kString)
            {
                int c = a.s.compare(b.s);
                return Value::Bool(op == oLt ? c < 0 : op == oGt ? c > 0 : op == oLe ? c <= 0 : c >= 0);
            }
            double x = a.ToNumber(), y = b.ToNumber();
            return Value::Bool(op == oLt ? x < y : op == oGt ? x > y : op == oLe ? x <= y : x >= y);
        }
        case oBitAnd: return Value::Number((double)((int)(long long)a.ToNumber() & (int)(long long)b.ToNumber()));
        case oBitOr: return Value::Number((double)((int)(long long)a.ToNumber() | (int)(long long)b.ToNumber()));
        case oBitXor: return Value::Number((double)((int)(long long)a.ToNumber() ^ (int)(long long)b.ToNumber()));
        case oShl: return Value::Number((double)((int)(long long)a.ToNumber() << (b.ToInt() & 31)));
        case oShr: return Value::Number((double)((int)(long long)a.ToNumber() >> (b.ToInt() & 31)));
        case oUshr: return Value::Number((double)((unsigned)(long long)a.ToNumber() >> (b.ToInt() & 31)));
        }
        return Value();
    }

    bool Eval(const Expr* x, Value& out)
    {
        switch (x->k)
        {
        case eNumber: out = Value::Number(x->num); return true;
        case eString: out = Value::String(x->str); return true;
        case eIdent: return Lookup(x, out);
        case eThis: out = F().self; return true;
        case eNull: out = Value::Null(); return true;
        case eTrue: out = Value::Bool(true); return true;
        case eFalse: out = Value::Bool(false); return true;
        case eArray:
        {
            std::shared_ptr<Array> a(new Array);
            for (size_t i = 0; i < x->kids.size(); i++)
            {
                Value v;
                if (!Eval(x->kids[i], v))
                    return false;
                a->items.push_back(v);
            }
            out = Value::Object(a);
            return true;
        }
        case eMember:
        {
            Value obj;
            return Eval(x->kids[0], obj) && Member(obj, x->str, x->line, out);
        }
        case eIndex:
        {
            Value obj, key;
            if (!Eval(x->kids[0], obj) || !Eval(x->kids[1], key))
                return false;
            if (obj.type == Value::kString)
            {
                size_t i;
                out = IndexOf(key, i) && i < obj.s.size() ? Value::String(obj.s.substr(i, 1)) : Value();
                return true;
            }
            if (!obj.IsObject())
                return Fail(x->line, L"Unknown object: %s", key.ToString());
            if (!obj.o->GetIndex(e, key, out))
            {
                std::map<std::wstring, Value>::const_iterator i = obj.o->props.find(key.ToString());
                out = i != obj.o->props.end() ? i->second : Value();
            }
            return true;
        }
        case eCall: return CallExpr(x, out);
        case eNew: return NewExpr(x, out);
        case eUnary:
        {
            Value v;
            if (!Eval(x->kids[0], v))
                return false;
            if (x->op == oNot) out = Value::Bool(!v.Truthy());
            else if (x->op == oNeg) out = Value::Number(-v.ToNumber());
            else if (x->op == oPlus) out = Value::Number(v.ToNumber());
            else out = Value::Number((double)~(int)(long long)v.ToNumber());
            return true;
        }
        case ePreInc: case ePreDec: case ePostInc: case ePostDec:
        {
            Value v;
            if (!Eval(x->kids[0], v))
                return false;
            double before = v.ToNumber();
            double after = before + (x->k == ePreInc || x->k == ePostInc ? 1 : -1);
            if (!Assign(x->kids[0], Value::Number(after)))
                return false;
            out = Value::Number(x->k == ePreInc || x->k == ePreDec ? after : before);
            return true;
        }
        case eBinary:
        {
            Value a, b;
            if (!Eval(x->kids[0], a) || !Eval(x->kids[1], b))
                return false;
            out = BinaryOp(x->op, a, b);
            return true;
        }
        case eAnd:
            if (!Eval(x->kids[0], out))
                return false;
            return !out.Truthy() || Eval(x->kids[1], out);
        case eOr:
            if (!Eval(x->kids[0], out))
                return false;
            return out.Truthy() || Eval(x->kids[1], out);
        case eCond:
        {
            Value c;
            if (!Eval(x->kids[0], c))
                return false;
            return Eval(x->kids[c.Truthy() ? 1 : 2], out);
        }
        case eAssign:
        {
            Value v;
            if (!Eval(x->kids[1], v))
                return false;
            if (x->op != oNone)
            {
                Value old;
                if (!Eval(x->kids[0], old))
                    return false;
                v = BinaryOp(x->op, old, v);
            }
            if (!Assign(x->kids[0], v))
                return false;
            out = v;
            return true;
        }
        case eComma:
            for (size_t i = 0; i < x->kids.size(); i++)
                if (!Eval(x->kids[i], out))
                    return false;
            return true;
        }
        return false;
    }

    Flow Exec(const Stmt* s)
    {
        if (!s)
            return fNormal;
        Value v;
        switch (s->k)
        {
        case sEmpty:
            return fNormal;
        case sExpr:
            if (!Eval(s->e, v))
                return fFail;
            F().result = v;                 // (eval's value: its last expression's)
            return fNormal;
        case sVar:
            for (size_t i = 0; i < s->names.size(); i++)
            {
                Value init;
                if (s->inits[i] && !Eval(s->inits[i], init))
                    return fFail;
                std::map<std::wstring, Value>::iterator at = F().scope->vars.find(s->names[i]);
                if (at == F().scope->vars.end() || s->inits[i])
                    F().scope->vars[s->names[i]] = init;
            }
            return fNormal;
        case sIf:
            if (!Eval(s->e, v))
                return fFail;
            return v.Truthy() ? Exec(s->body) : Exec(s->other);
        case sFor:
        {
            Flow f = Exec(s->init);
            if (f != fNormal)
                return f;
            for (int guard = 0;; guard++)
            {
                if (s->e)
                {
                    if (!Eval(s->e, v))
                        return fFail;
                    if (!v.Truthy())
                        break;
                }
                f = Exec(s->body);
                if (f == fBreak)
                    break;
                if (f == fReturn || f == fFail || f == fSleep)
                    return f;
                if (s->step && !Eval(s->step, v))
                    return fFail;
                if (guard > 1000000)
                {
                    e.Error(s->line, L"a loop that doesn't end", L"");
                    return fFail;
                }
            }
            return fNormal;
        }
        case sWhile:
        case sDo:
            for (int guard = 0;; guard++)
            {
                if (s->k == sWhile || guard > 0)
                {
                    if (!Eval(s->e, v))
                        return fFail;
                    if (!v.Truthy())
                        break;
                }
                Flow f = Exec(s->body);
                if (f == fBreak)
                    break;
                if (f == fReturn || f == fFail || f == fSleep)
                    return f;
                if (guard > 1000000)
                {
                    e.Error(s->line, L"a loop that doesn't end", L"");
                    return fFail;
                }
            }
            return fNormal;
        case sReturn:
            F().result = Value();
            if (s->e && !Eval(s->e, F().result))
                return fFail;
            return fReturn;
        case sBreak: return fBreak;
        case sContinue: return fContinue;
        case sBlock:
            for (size_t i = 0; i < s->list.size(); i++)
            {
                Flow f = Exec(s->list[i]);
                if (f != fNormal)
                    return f;
            }
            return fNormal;
        case sSleep:
            if (!Eval(s->e, v))
                return fFail;
            F().sleep = v.ToNumber();
            return fSleep;
        case sNode:
        {
            Ref n = e.Instantiate(*s->node, F().scope);
            return n ? fNormal : fFail;
        }
        }
        return fNormal;
    }
};

// The globals' functions.
bool Log_(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    e.Print("log", args.empty() ? std::wstring() : args[0].ToString());
    return true;
}

bool Alert_(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self; (void)out;
    e.Print("alert", args.empty() ? std::wstring() : args[0].ToString());
    return true;
}

bool Nothing_(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)e; (void)self; (void)args; (void)out;
    return true;
}

bool Eval_(Engine& e, const Value& self, Args& args, Value& out)
{
    (void)self;
    return e.Eval(args.empty() ? std::wstring() : args[0].ToString(), &e.globals, out);
}

}  // namespace

// --- the engine ------------------------------------------------------------------------------------------
Engine::Engine() : frame(NULL), depth(0)
{
    globals.vars[L"Math"] = Value::Object(Ref(new MathObj));
    globals.vars[L"Array"] = Value::Object(Ref(new Native(NewArray)));
    globals.vars[L"Date"] = Value::Object(Ref(new Native(NewDate)));
    globals.vars[L"log"] = Value::Object(Ref(new Native(Log_)));
    globals.vars[L"alert"] = Value::Object(Ref(new Native(Alert_)));
    globals.vars[L"DebugBreak"] = Value::Object(Ref(new Native(Nothing_)));
    globals.vars[L"eval"] = Value::Object(Ref(new Native(Eval_)));
}

Engine::~Engine()
{
}

void Engine::Print(const char* what, const std::wstring& text)
{
    std::string s;
    for (size_t i = 0; i < text.size() && i < 400; i++)
        s += text[i] < 128 ? (char)text[i] : '?';
    Log("xap %s: %s", what, s.c_str());
}

void Engine::Error(int line, const wchar_t* fmt, ...)
{
    wchar_t b[512];
    va_list a;
    va_start(a, fmt);
    _vsnwprintf_s(b, 512, _TRUNCATE, fmt, a);
    va_end(a);
    wchar_t where[256];
    _snwprintf_s(where, 256, _TRUNCATE, L"%s line %d: ", frame && frame->file ? frame->file->c_str() : L"?", line);
    Print("error", std::wstring(where) + b);
}

Program* Engine::Parse(const std::wstring& name, const std::string& text)
{
    std::wstring src(text.size(), L' ');
    for (size_t i = 0; i < text.size(); i++)
        src[i] = (wchar_t)(unsigned char)text[i];      // Latin-1
    Program* p = new Program;
    p->name = name;
    programs.push_back(p);
    std::vector<Token> toks;
    std::wstring error;
    if (!Lex(src, toks, error))
    {
        Print("error", name + L": " + error);
        return p;
    }
    Parser parser(toks, p);
    parser.File();
    if (!parser.ok())
    {
        Print("error", name + L": " + parser.error());
        return p;
    }
    p->ok = true;
    return p;
}

bool Engine::Run(Program* p, Scope* scope)
{
    if (!p || !p->ok)
        return false;
    for (size_t i = 0; i < p->functions.size(); i++)
        scope->vars[p->functions[i]->name] = Value::Object(Ref(new Function(p->functions[i], scope)));
    Frame f;
    f.scope = scope;
    f.file = &p->name;
    f.outer = frame;
    f.sleep = 0;
    frame = &f;
    Interp r(*this);
    bool ok = true;
    for (size_t i = 0; i < p->statements.size(); i++)
    {
        Flow fl = r.Exec(p->statements[i]);
        if (fl == fFail)
            ok = false;             // (on to the next: one bad statement doesn't stop a file)
    }
    frame = f.outer;
    return ok;
}

Ref Engine::Instantiate(const NodeDecl& d, Scope* file)
{
    if (d.type == L"USE")
    {
        Value* v = file->Find(d.def);
        if (v && v->IsObject())
            return v->o;
        Error(d.line, L"Undefined USE '%s'", d.def.c_str());
        return Ref();
    }
    Ref n = MakeNode(d, file);
    if (!n)
    {
        Error(d.line, L"Unknown class: %s", d.type.c_str());
        return Ref();
    }
    if (!d.def.empty())
        file->vars[d.def] = Value::Object(n);
    return n;
}

bool Engine::CallValue(const Value& fn, const Value& self, Args& args, Value& out)
{
    out = Value();
    if (!fn.IsObject())
        return false;
    return fn.o->Invoke(*this, self, args, out);
}

bool Engine::CallNamed(Scope* scope, const std::wstring& name, Args& args, Value& out)
{
    Value* v = scope->Find(name);
    if (!v || !v->IsObject())
        return false;
    return CallValue(*v, Value(), args, out);
}

bool Engine::CallFunc(const Func* fn, Scope* scope, const Value& self, Args& args, Value& out)
{
    if (depth > 200)
    {
        Error(fn->line, L"too deep: %s", fn->name.c_str());
        return false;
    }
    Scope local;
    local.parent = scope;
    for (size_t i = 0; i < fn->params.size(); i++)
        local.vars[fn->params[i]] = i < args.size() ? args[i] : Value();
    Frame f;
    f.scope = &local;
    f.self = self;
    f.file = &fn->file;
    f.outer = frame;
    f.sleep = 0;
    frame = &f;
    depth++;
    Interp r(*this);
    Flow fl = r.Exec(fn->body);
    depth--;
    frame = f.outer;
    out = fl == fReturn ? f.result : Value();
    return fl != fFail;
}

void Engine::Step(Behavior& b, Scope* scope, const Value& self)
{
    if (!b.body || Now() < b.wakes)
        return;
    const std::vector<const Stmt*>& list = b.body->list;
    if (list.empty())
        return;
    Frame f;
    f.scope = scope;
    f.self = self;
    static const std::wstring kBehavior(L"behavior");
    f.file = &kBehavior;
    f.outer = frame;
    f.sleep = 0;
    frame = &f;
    Interp r(*this);
    // On from where it slept to its next sleep (or once round, then again).
    for (size_t steps = 0; steps <= list.size(); steps++)
    {
        if (b.next >= list.size())
            b.next = 0;
        Flow fl = r.Exec(list[b.next++]);
        if (fl == fSleep)
        {
            b.wakes = Now() + f.sleep;
            break;
        }
        if (fl != fNormal)
            break;
    }
    frame = f.outer;
}

bool Engine::Eval(const std::wstring& text, Scope* scope, Value& out)
{
    std::string bytes(text.size(), ' ');
    for (size_t i = 0; i < text.size(); i++)
        bytes[i] = (char)(text[i] < 256 ? text[i] : '?');
    Program* p = NULL;
    for (size_t i = 0; i < programs.size(); i++)
        if (programs[i]->name == L"eval: " + text)
            p = programs[i];
    if (!p)
        p = Parse(L"eval: " + text, bytes);
    if (!p->ok)
        return false;
    Frame f;
    f.scope = scope;
    f.self = frame ? frame->self : Value();
    f.file = &p->name;
    f.outer = frame;
    f.sleep = 0;
    frame = &f;
    Interp r(*this);
    bool ok = true;
    for (size_t i = 0; i < p->statements.size() && ok; i++)
        ok = r.Exec(p->statements[i]) != fFail;
    frame = f.outer;
    out = f.result;
    return ok;
}

}  // namespace xs
