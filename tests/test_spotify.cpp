// Tests core/spotify.cpp on the PC: SHA-256, base64url, the PKCE challenge
// (RFC 7636's own example), the URLs and bodies, and token answers.
//
//   g++ -O2 -I src -o build/pc/test_spotify.exe tests/test_spotify.cpp src/core/spotify.cpp src/core/json.cpp
//   build/pc/test_spotify.exe
#include <stdio.h>
#include <string.h>
#include <string>

#include "core/spotify.h"

using namespace spotify;

static int g_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); g_failed++; } } while (0)

static std::string Hex(const unsigned char* d, size_t n)
{
    static const char k[] = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; i++)
        s += k[d[i] >> 4], s += k[d[i] & 15];
    return s;
}

int main()
{
    unsigned char h[32];
    // FIPS 180-2 examples: "", "abc", and a two-block message.
    Sha256((const unsigned char*)"", 0, h);
    CHECK(Hex(h, 32) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    Sha256((const unsigned char*)"abc", 3, h);
    CHECK(Hex(h, 32) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const char* two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    Sha256((const unsigned char*)two, strlen(two), h);
    CHECK(Hex(h, 32) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

    // base64url, no padding.
    CHECK(Base64Url((const unsigned char*)"f", 1) == "Zg");
    CHECK(Base64Url((const unsigned char*)"fo", 2) == "Zm8");
    CHECK(Base64Url((const unsigned char*)"foo", 3) == "Zm9v");
    const unsigned char hi[] = { 0xfb, 0xff };
    CHECK(Base64Url(hi, 2) == "-_8");

    // RFC 7636, appendix B: the verifier from its 32 octets, and its challenge.
    const unsigned char octets[32] = { 116, 24, 223, 180, 151, 153, 224, 37, 79, 250, 96, 125, 216, 173, 187, 186,
                                       22, 212, 37, 77, 105, 214, 191, 240, 91, 88, 5, 88, 83, 132, 141, 121 };
    std::string verifier = Verifier(octets, 32);
    CHECK(verifier == "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk");
    CHECK(Challenge(verifier) == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");

    CHECK(UrlEncode("a b/c:d") == "a%20b%2Fc%3Ad");
    std::string url = AuthorizeUrl("abc123", "http://127.0.0.1:8888/callback", "CH", "st", "one two");
    CHECK(url == "https://accounts.spotify.com/authorize?response_type=code&client_id=abc123"
                 "&redirect_uri=http%3A%2F%2F127.0.0.1%3A8888%2Fcallback&code_challenge_method=S256"
                 "&code_challenge=CH&state=st&scope=one%20two");
    CHECK(TokenRequestBody("cd", "http://127.0.0.1:8888/callback", "id", "ver") ==
          "grant_type=authorization_code&code=cd&redirect_uri=http%3A%2F%2F127.0.0.1%3A8888%2Fcallback"
          "&client_id=id&code_verifier=ver");
    CHECK(RefreshRequestBody("rt", "id") == "grant_type=refresh_token&refresh_token=rt&client_id=id");

    Token t;
    CHECK(ParseToken("{\"access_token\":\"AT\",\"token_type\":\"Bearer\",\"scope\":\"s\",\"expires_in\":3600,"
                     "\"refresh_token\":\"RT\"}", t));
    CHECK(t.access == "AT" && t.refresh == "RT" && t.scope == "s" && t.expiresIn == 3600);
    CHECK(!ParseToken("{\"error\":\"invalid_grant\",\"error_description\":\"Invalid authorization code\"}", t));
    CHECK(t.error == "invalid_grant: Invalid authorization code");
    CHECK(!ParseToken("not json", t));
    CHECK(!ParseToken("{\"token_type\":\"Bearer\"}", t) && t.error == "no access token");

    printf(g_failed ? "%d FAILED\n" : "all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
