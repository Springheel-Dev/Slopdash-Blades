// The PC test's stand-in for SlopDash's log (src/platform/log.h): to stdout.
#pragma once
#include <stdio.h>
#include <stdarg.h>
inline void Log(const char* fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    printf("\n");
}
