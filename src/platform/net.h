// Plain-http GETs from the console (XNet sockets).
#pragma once

#include <string>
#include <vector>

// Starts the network stack (once). False if it couldn't.
bool NetStartup();

// The outcome of the most recent request: 0 none yet, 1 succeeded, -1 failed.
int LastRequestResult();

// GET url; the body of a 200 response, or false (error says why). Blocking:
// call it from a worker thread. maxBytes caps the response.
bool HttpGet(const std::string& url, std::vector<unsigned char>& body, std::string& error,
             size_t maxBytes = 2 * 1024 * 1024);
