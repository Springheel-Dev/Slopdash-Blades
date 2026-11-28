// Spotify sign-in (OAuth 2.0 with PKCE, Spotify's "Authorization Code with
// PKCE" flow): the pieces SlopDash needs, as plain C++ (tested on the PC:
// tests/test_spotify.cpp). Nothing here touches the network.
//
// The flow, as planned: Spotify only sends its answer to a loopback address
// (http://127.0.0.1:<port>/...) or an HTTPS site, which a console on the local
// network can't be. So the approval happens on the PC: 360Sync opens
// AuthorizeUrl() in the PC's browser, catches the redirect on 127.0.0.1, and
// hands the code (or the token) to the console. SlopDash keeps the verifier it
// made, sends TokenRequestBody() to kTokenUrl, reads the answer with
// ParseToken(), and later renews it with RefreshRequestBody().
//
// It needs a Spotify app's client ID (developer.spotify.com, free, with the
// redirect URI registered). None is set yet: kClientId is empty.
//
// Portable C++: builds with the XDK compiler (VS2010) and with g++ for tests.
#pragma once

#include <string>

namespace spotify {

extern const char* const kClientId;         // "" until a Spotify app is registered
extern const char* const kAuthorizeUrl;     // https://accounts.spotify.com/authorize
extern const char* const kTokenUrl;         // https://accounts.spotify.com/api/token
extern const char* const kScopes;           // what SlopDash asks for (space separated)

// base64url without padding (RFC 4648 section 5), as PKCE and Spotify use it.
std::string Base64Url(const unsigned char* data, size_t size);

// The code verifier: base64url of random bytes (32 give 43 characters, the
// shortest PKCE allows). The caller supplies the randomness.
std::string Verifier(const unsigned char* random, size_t size);

// The code challenge for a verifier: base64url(SHA-256(verifier)) ("S256").
std::string Challenge(const std::string& verifier);

// SHA-256 of a byte string (32 bytes into out).
void Sha256(const unsigned char* data, size_t size, unsigned char out[32]);

// application/x-www-form-urlencoded / query escaping.
std::string UrlEncode(const std::string& s);

// The page the user approves SlopDash on.
std::string AuthorizeUrl(const std::string& clientId, const std::string& redirectUri, const std::string& challenge,
                         const std::string& state, const std::string& scopes = kScopes);

// The token request's body (POST to kTokenUrl, form-encoded): a code for a token.
std::string TokenRequestBody(const std::string& code, const std::string& redirectUri, const std::string& clientId,
                             const std::string& verifier);
// ... and a refresh token for a new one.
std::string RefreshRequestBody(const std::string& refreshToken, const std::string& clientId);

struct Token
{
    std::string access, refresh, scope;
    unsigned expiresIn;                     // seconds from when it was given
    std::string error;                      // Spotify's "error" (and description), if it refused
    Token() : expiresIn(0) {}
};

// Spotify's JSON answer to either request. False (error set) if it has no
// access token.
bool ParseToken(const std::string& json, Token& out);

}  // namespace spotify
