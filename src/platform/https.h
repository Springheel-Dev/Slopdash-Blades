// HTTPS GETs through the system's own HTTP library (the XDK's xhttp.lib,
// XHTTP_FLAG_SECURE): the homebrew store's repos are all https. Blocking:
// call it from a worker thread.
#pragma once

#include <string>
#include <vector>

// GET url (http or https); true with the body of a 2xx response. status is
// the HTTP status (0 when none came back); error says what failed.
bool HttpsGet(const std::string& url, std::vector<unsigned char>& body, int& status, std::string& error,
              size_t maxBytes = 4 * 1024 * 1024);

// Test automation: fetches url on a thread of its own and logs the outcome.
void HttpsProbe(const std::string& url);
