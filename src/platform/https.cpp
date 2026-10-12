#include "platform/https.h"

#include <xtl.h>
#include <winsockx.h>
#include <stdio.h>
#include <string.h>

#pragma warning(push)
#pragma warning(disable : 4244)     // (its headers' inline setters narrow on purpose)
extern "C" {
#include "bearssl.h"
}
#pragma warning(pop)

#include "core/http.h"
#include "platform/log.h"
#include "platform/net.h"

// HTTPS with BearSSL (third_party/bearssl): the console's own TLS (xhttp.lib,
// XHTTP_FLAG_SECURE) fails the handshake with today's servers (80090304
// from consolemods.org, 800704CD from GitHub; 2026-10-12). Certificates are
// checked against Mozilla's root store (trust_anchors.inc).

namespace {

struct RootKey
{
    const unsigned char* dn;
    size_t dnLen;
    int curve;                      // 0: RSA
    const unsigned char* key;       // RSA modulus or EC point
    size_t keyLen;
    const unsigned char* e;         // RSA exponent
    size_t eLen;
};

#include "platform/trust_anchors.inc"

const std::vector<br_x509_trust_anchor>& Anchors()
{
    static std::vector<br_x509_trust_anchor> tas;
    if (tas.empty())
    {
        const size_t n = sizeof(kRoots) / sizeof(kRoots[0]);
        tas.resize(n);
        for (size_t i = 0; i < n; i++)
        {
            br_x509_trust_anchor& ta = tas[i];
            memset(&ta, 0, sizeof(ta));
            ta.dn.data = (unsigned char*)kRoots[i].dn;
            ta.dn.len = kRoots[i].dnLen;
            ta.flags = BR_X509_TA_CA;
            if (kRoots[i].curve == 0)
            {
                ta.pkey.key_type = BR_KEYTYPE_RSA;
                ta.pkey.key.rsa.n = (unsigned char*)kRoots[i].key;
                ta.pkey.key.rsa.nlen = kRoots[i].keyLen;
                ta.pkey.key.rsa.e = (unsigned char*)kRoots[i].e;
                ta.pkey.key.rsa.elen = kRoots[i].eLen;
            }
            else
            {
                ta.pkey.key_type = BR_KEYTYPE_EC;
                ta.pkey.key.ec.curve = kRoots[i].curve;
                ta.pkey.key.ec.q = (unsigned char*)kRoots[i].key;
                ta.pkey.key.ec.qlen = kRoots[i].keyLen;
            }
        }
    }
    return tas;
}

// Days since 1 January of year 0 (proleptic Gregorian), as BearSSL counts.
unsigned DaysSinceYear0(int y, unsigned m, unsigned d)
{
    static const unsigned kBefore[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    unsigned days = (unsigned)y * 365 + (unsigned)((y + 3) / 4 - (y + 99) / 100 + (y + 399) / 400);   // years 0..y-1
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    days += kBefore[m - 1] + (leap && m > 2 ? 1 : 0) + (d - 1);
    return days;
}

int SockRead(void* ctx, unsigned char* buf, size_t len)
{
    int n = recv((SOCKET) * (unsigned*)ctx, (char*)buf, (int)len, 0);
    return n <= 0 ? -1 : n;
}

int SockWrite(void* ctx, const unsigned char* buf, size_t len)
{
    int n = send((SOCKET) * (unsigned*)ctx, (const char*)buf, (int)len, 0);
    return n <= 0 ? -1 : n;
}

// One request over TLS: the raw response (headers and body), read until the
// server closes.
bool TlsExchange(const http::Url& u, const std::string& request, std::vector<unsigned char>& raw, size_t maxBytes,
                 std::string& error)
{
    unsigned sock = 0;
    if (!NetConnect(u.host, u.port, sock, error))
        return false;
    // (on the heap: the client context and its buffer are some 40 KB)
    struct Tls
    {
        br_ssl_client_context cc;
        br_x509_minimal_context xc;
        unsigned char iobuf[BR_SSL_BUFSIZE_BIDI];
        br_sslio_context io;
    };
    Tls* t = new Tls;
    const std::vector<br_x509_trust_anchor>& tas = Anchors();
    br_ssl_client_init_full(&t->cc, &t->xc, &tas[0], tas.size());
    SYSTEMTIME now;
    GetSystemTime(&now);
    br_x509_minimal_set_time(&t->xc, DaysSinceYear0(now.wYear, now.wMonth, now.wDay),
                             now.wHour * 3600u + now.wMinute * 60u + now.wSecond);
    unsigned char seed[32];
    XNetRandom(seed, sizeof(seed));
    br_ssl_engine_inject_entropy(&t->cc.eng, seed, sizeof(seed));
    br_ssl_engine_set_buffer(&t->cc.eng, t->iobuf, sizeof(t->iobuf), 1);
    br_ssl_client_reset(&t->cc, u.host.c_str(), 0);
    br_sslio_init(&t->io, &t->cc.eng, SockRead, &sock, SockWrite, &sock);
    bool ok = false;
    if (br_sslio_write_all(&t->io, request.c_str(), request.size()) != 0 || br_sslio_flush(&t->io) != 0)
        error = "TLS send failed";
    else
    {
        unsigned char buf[4096];
        for (;;)
        {
            int n = br_sslio_read(&t->io, buf, sizeof(buf));
            if (n <= 0)
                break;
            raw.insert(raw.end(), buf, buf + n);
            if (raw.size() > maxBytes + 64 * 1024)
            {
                error = "too large";
                break;
            }
        }
        ok = error.empty() && !raw.empty();
    }
    int err = br_ssl_engine_last_error(&t->cc.eng);
    if (!ok && error.empty())
    {
        char b[64];
        _snprintf_s(b, sizeof(b), _TRUNCATE, "TLS error %d", err);
        error = b;
    }
    else if (ok && err != BR_ERR_OK && err != BR_ERR_IO)
        Log("https: %s: TLS ended with error %d after %u bytes", u.host.c_str(), err, (unsigned)raw.size());
    br_sslio_close(&t->io);
    NetClose(sock);
    delete t;
    return ok;
}

}  // namespace

bool HttpsGet(const std::string& url, std::vector<unsigned char>& body, int& status, std::string& error,
              size_t maxBytes)
{
    body.clear();
    status = 0;
    std::string at = url;
    for (int hop = 0; hop < 5; hop++)
    {
        http::Url u;
        if (!http::ParseUrl(at, u))
        {
            error = "bad url: " + at;
            return false;
        }
        if (!u.secure)
        {
            bool ok = HttpGet(at, body, error, maxBytes);
            status = ok ? 200 : 0;
            return ok;
        }
        std::vector<unsigned char> raw;
        error.clear();
        if (!TlsExchange(u, http::Request(u), raw, maxBytes, error))
            return false;
        if (!http::ParseResponse(raw, status, body, error))
            return false;
        if (status >= 300 && status < 400)
        {
            std::string next = http::Header(raw, "Location");
            if (next.empty())
                break;
            if (next[0] == '/')
                next = "https://" + u.host + next;
            Log("https: %d -> %s", status, next.c_str());
            at = next;
            continue;
        }
        break;
    }
    if (status >= 200 && status < 300)
        return true;
    char b[32];
    _snprintf_s(b, sizeof(b), _TRUNCATE, "HTTP %d", status);
    error = b;
    return false;
}

namespace {

std::string g_probeUrl;

DWORD WINAPI ProbeThread(LPVOID)
{
    std::vector<unsigned char> body;
    int status = 0;
    std::string error;
    DWORD t0 = GetTickCount();
    bool ok = HttpsGet(g_probeUrl, body, status, error);
    std::string head(body.begin(), body.begin() + (body.size() < 120 ? body.size() : 120));
    for (size_t i = 0; i < head.size(); i++)
        if ((unsigned char)head[i] < 32)
            head[i] = ' ';
    Log("https probe %s: %s, status %d, %u bytes, %u ms%s%s | %s", g_probeUrl.c_str(), ok ? "OK" : "FAILED", status,
        (unsigned)body.size(), (unsigned)(GetTickCount() - t0), error.empty() ? "" : ", ", error.c_str(), head.c_str());
    return 0;
}

}  // namespace

void HttpsProbe(const std::string& url)
{
    g_probeUrl = url;
    // (a big stack: BearSSL's handshake code uses a few KB of it)
    HANDLE t = CreateThread(NULL, 256 * 1024, ProbeThread, NULL, 0, NULL);
    if (t)
        CloseHandle(t);
}
