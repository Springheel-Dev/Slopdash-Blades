// The New Xbox Experience theme: the entry point only, so far (2026-11-03).
// What it will load and how is in docs/NXE_PLAN.md; nothing of NXE's look or
// behaviour is here until it has been read from the user's own NXE files.

#include "theme/nxe/nxe_dash.h"

#include <xtl.h>

#include "platform/log.h"

int RunNxeDash(const std::string& pack, const std::string& folder)
{
    Log("NXE theme: not built yet (pack %s, folder %s): Blades instead",
        pack.empty() ? "none" : pack.c_str(), folder.c_str());
    return -1;
}
