// game:\RetroDash.log (and the debug output). Every line is flushed at once,
// so the log shows how far a run got even if the console then crashes.
#pragma once

void Log(const char* fmt, ...);
