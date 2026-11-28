#include "core/spotify.h"

#include <string.h>

#include "core/json.h"

namespace spotify {

const char* const kClientId = "";
const char* const kAuthorizeUrl = "https://accounts.spotify.com/authorize";
const char* const kTokenUrl = "https://accounts.spotify.com/api/token";
const char* const kScopes = "user-read-playback-state user-modify-playback-state user-read-currently-playing";

namespace {

// --- SHA-256 (FIPS 180-4) -------------------------------------------------------------
const unsigned kK[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

unsigned Rotr(unsigned x, int n)
{
    return (x >> n) | (x << (32 - n));
}

void Block(unsigned h[8], const unsigned char* p)
{
    unsigned w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((unsigned)p[i * 4] << 24) | ((unsigned)p[i * 4 + 1] << 16) | ((unsigned)p[i * 4 + 2] << 8) | p[i * 4 + 3];
    for (int i = 16; i < 64; i++)
    {
        unsigned s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        unsigned s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    unsigned a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; i++)
    {
        unsigned t1 = k + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + kK[i] + w[i];
        unsigned t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += k;
}

std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (size_t i = 0; i < w.size(); i++)
        s += w[i] < 0x80 ? (char)w[i] : '?';        // (tokens and errors are ASCII)
    return s;
}

}  // namespace

void Sha256(const unsigned char* data, size_t size, unsigned char out[32])
{
    unsigned h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    size_t full = size / 64 * 64;
    for (size_t i = 0; i < full; i += 64)
        Block(h, data + i);
    unsigned char tail[128];
    size_t rest = size - full;
    memset(tail, 0, sizeof(tail));
    if (rest)
        memcpy(tail, data + full, rest);
    tail[rest] = 0x80;
    size_t len = rest + 1 + 8 <= 64 ? 64 : 128;
    unsigned long long bits = (unsigned long long)size * 8;
    for (int i = 0; i < 8; i++)
        tail[len - 1 - i] = (unsigned char)(bits >> (8 * i));
    for (size_t i = 0; i < len; i += 64)
        Block(h, tail + i);
    for (int i = 0; i < 8; i++)
    {
        out[i * 4] = (unsigned char)(h[i] >> 24);
        out[i * 4 + 1] = (unsigned char)(h[i] >> 16);
        out[i * 4 + 2] = (unsigned char)(h[i] >> 8);
        out[i * 4 + 3] = (unsigned char)h[i];
    }
}

std::string Base64Url(const unsigned char* data, size_t size)
{
    static const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    for (size_t i = 0; i < size; i += 3)
    {
        unsigned v = (unsigned)data[i] << 16;
        if (i + 1 < size)
            v |= (unsigned)data[i + 1] << 8;
        if (i + 2 < size)
            v |= data[i + 2];
        out += kAlphabet[(v >> 18) & 63];
        out += kAlphabet[(v >> 12) & 63];
        if (i + 1 < size)
            out += kAlphabet[(v >> 6) & 63];
        if (i + 2 < size)
            out += kAlphabet[v & 63];
    }
    return out;
}

std::string Verifier(const unsigned char* random, size_t size)
{
    return Base64Url(random, size);
}

std::string Challenge(const std::string& verifier)
{
    unsigned char digest[32];
    Sha256((const unsigned char*)verifier.c_str(), verifier.size(), digest);
    return Base64Url(digest, 32);
}

std::string UrlEncode(const std::string& s)
{
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (size_t i = 0; i < s.size(); i++)
    {
        unsigned char c = (unsigned char)s[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
            c == '.' || c == '~')
            out += (char)c;
        else
        {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 15];
        }
    }
    return out;
}

std::string AuthorizeUrl(const std::string& clientId, const std::string& redirectUri, const std::string& challenge,
                         const std::string& state, const std::string& scopes)
{
    return std::string(kAuthorizeUrl) + "?response_type=code&client_id=" + UrlEncode(clientId) +
           "&redirect_uri=" + UrlEncode(redirectUri) + "&code_challenge_method=S256&code_challenge=" +
           UrlEncode(challenge) + "&state=" + UrlEncode(state) + "&scope=" + UrlEncode(scopes);
}

std::string TokenRequestBody(const std::string& code, const std::string& redirectUri, const std::string& clientId,
                             const std::string& verifier)
{
    return "grant_type=authorization_code&code=" + UrlEncode(code) + "&redirect_uri=" + UrlEncode(redirectUri) +
           "&client_id=" + UrlEncode(clientId) + "&code_verifier=" + UrlEncode(verifier);
}

std::string RefreshRequestBody(const std::string& refreshToken, const std::string& clientId)
{
    return "grant_type=refresh_token&refresh_token=" + UrlEncode(refreshToken) + "&client_id=" + UrlEncode(clientId);
}

bool ParseToken(const std::string& text, Token& out)
{
    out = Token();
    json::Value v;
    std::string why;
    if (!json::Parse(text.c_str(), text.size(), v, why) || v.type != json::Value::kObject)
    {
        out.error = "not JSON: " + why;
        return false;
    }
    if (const json::Value* e = v.Get("error"))
    {
        out.error = Narrow(e->Text());
        if (const json::Value* d = v.Get("error_description"))
            out.error += ": " + Narrow(d->Text());
        return false;
    }
    if (const json::Value* a = v.Get("access_token"))
        out.access = Narrow(a->Text());
    if (const json::Value* r = v.Get("refresh_token"))
        out.refresh = Narrow(r->Text());
    if (const json::Value* s = v.Get("scope"))
        out.scope = Narrow(s->Text());
    if (const json::Value* x = v.Get("expires_in"))
        out.expiresIn = x->Unsigned();
    if (out.access.empty())
    {
        out.error = "no access token";
        return false;
    }
    return true;
}

}  // namespace spotify
