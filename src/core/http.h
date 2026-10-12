// Minimal HTTP/1.1 (plain http only: the console has no modern TLS). Portable:
// building requests and parsing responses; the console does the socket I/O.
#pragma once

#include <stddef.h>
#include <string>
#include <vector>

namespace http {

struct Url
{
    std::string host;
    int port;
    std::string path;       // including the query
};

bool ParseUrl(const std::string& url, Url& out);

// "GET <path> HTTP/1.1" with Host, a user agent and Connection: close.
std::string Request(const Url& url);

// Splits a complete response (read until the server closed the connection)
// into status and body, undoing chunked transfer encoding.
bool ParseResponse(const std::vector<unsigned char>& raw, int& status, std::vector<unsigned char>& body,
                   std::string& error);

}  // namespace http
