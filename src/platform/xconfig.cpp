#include "platform/xconfig.h"

#include <xconfig.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#include "platform/log.h"

extern "C" {
LONG ExGetXConfigSetting(WORD category, WORD setting, PVOID buffer, WORD size, PWORD required);
LONG ExSetXConfigSetting(WORD category, WORD setting, PVOID buffer, DWORD size);
}

namespace xconfig {

namespace {

struct Zone
{
    int bias;
    const char* stdName;
    const char* dltName;
    BYTE stdDate[4], dltDate[4];
    int dltBias;
    const wchar_t* name;
};
const Zone kZones[] = {
#include "platform/timezones.inc"
};

std::wstring Format(const wchar_t* fmt, ...)
{
    wchar_t buf[256];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(buf, 256, _TRUNCATE, fmt, args);
    va_end(args);
    return buf;
}

}  // namespace

bool Read(WORD category, WORD setting, void* buffer, WORD size)
{
    WORD required = 0;
    LONG r = ExGetXConfigSetting(category, setting, buffer, size, &required);
    if (r < 0)
        Log("xconfig: read %u/%u failed %08X (needs %u bytes)", category, setting, (unsigned)r, required);
    return r >= 0;
}

bool Write(WORD category, WORD setting, const void* buffer, WORD size)
{
    LONG r = ExSetXConfigSetting(category, setting, (PVOID)buffer, size);
    Log("xconfig: write %u/%u (%u bytes): %08X", category, setting, size, (unsigned)r);
    return r >= 0;
}

DWORD ReadU32(WORD category, WORD setting, DWORD fallback)
{
    DWORD v = 0;
    return Read(category, setting, &v, sizeof(v)) ? v : fallback;
}

short ReadS16(WORD category, WORD setting, short fallback)
{
    short v = 0;
    return Read(category, setting, &v, sizeof(v)) ? v : fallback;
}

std::wstring DisplayText()
{
    XVIDEO_MODE m;
    memset(&m, 0, sizeof(m));
    XGetVideoMode(&m);
    return Format(L"%ux%u%s, %s%s", m.dwDisplayWidth, m.dwDisplayHeight, m.fIsInterlaced ? L"i" : L"p",
                  m.fIsWideScreen ? L"widescreen" : L"standard", m.fIsHiDef ? L", high definition" : L"");
}

std::wstring AudioText()
{
    DWORD f = ReadU32(kUser, kAudioFlags);
    const wchar_t* analog = (f & 0xFFFF) == kAudioDolbyProLogic ? L"Dolby Pro Logic II"
                          : (f & 0xFFFF) == kAudioAnalogMono ? L"Mono" : L"Stereo";
    DWORD d = f & 0x7FFF0000;
    const wchar_t* digital = d == kAudioDolbyDigitalWmaPro ? L"Dolby Digital with WMA Pro"
                           : d == kAudioDolbyDigital ? L"Dolby Digital 5.1" : L"Digital Stereo";
    return Format(L"Analog: %s\r\nDigital: %s", analog, digital);
}

std::wstring LanguageText()
{
    static const wchar_t* const kNames[] = { L"Auto", L"English", L"Japanese", L"German", L"French", L"Spanish",
                                             L"Italian", L"Korean", L"Chinese (Traditional)", L"Portuguese",
                                             L"Chinese (Simplified)", L"Polish", L"Russian", L"Swedish", L"Turkish",
                                             L"Norwegian", L"Dutch", L"Chinese (Simplified)" };
    DWORD l = XGetLanguage();
    return l < sizeof(kNames) / sizeof(kNames[0]) ? kNames[l] : Format(L"Language %u", l);
}

std::wstring LocaleText()
{
    static const wchar_t* const kNames[] = {
        L"Unknown", L"Australia", L"Austria", L"Belgium", L"Brazil", L"Canada", L"Chile", L"China", L"Colombia",
        L"Czech Republic", L"Denmark", L"Finland", L"France", L"Germany", L"Greece", L"Hong Kong", L"Hungary",
        L"India", L"Ireland", L"Italy", L"Japan", L"Korea", L"Mexico", L"Netherlands", L"New Zealand", L"Norway",
        L"Poland", L"Portugal", L"Singapore", L"Slovak Republic", L"South Africa", L"Spain", L"Sweden",
        L"Switzerland", L"Taiwan", L"United Kingdom", L"United States", L"Russia", L"Worldwide", L"Turkey",
        L"Argentina", L"Saudi Arabia", L"Israel", L"United Arab Emirates" };
    DWORD l = XGetLocale();
    return l < sizeof(kNames) / sizeof(kNames[0]) ? kNames[l] : Format(L"Locale %u", l);
}

bool Is24HourClock()
{
    return (ReadU32(kUser, kRetailFlags) & kRetail24HourClock) != 0;
}

bool IsDaylightSaving()
{
    return (ReadU32(kUser, kRetailFlags) & kRetailDstOff) == 0;
}

std::wstring TimeZoneText()
{
    int bias = (int)ReadU32(kUser, kTimeZoneBias);
    char stdName[5] = { 0 };
    Read(kUser, kTimeZoneStdName, stdName, 4);
    const Zone* best = NULL;
    for (size_t i = 0; i < sizeof(kZones) / sizeof(kZones[0]); i++)
        if (kZones[i].bias == bias && (!best || !strncmp(kZones[i].stdName, stdName, 4)))
            best = &kZones[i];
    if (best)
        return best->name;
    return Format(L"GMT%+d:%02d", -bias / 60, (bias < 0 ? -bias : bias) % 60);
}

std::wstring ClockText()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    int hour = t.wHour;
    bool h24 = Is24HourClock();
    const wchar_t* ampm = L"";
    if (!h24)
    {
        ampm = hour < 12 ? L" AM" : L" PM";
        hour = hour % 12 == 0 ? 12 : hour % 12;
    }
    return Format(L"%02u/%02u/%04u %u:%02u%s\r\n%s clock\r\n%s\r\nDaylight saving: %s", t.wDay, t.wMonth, t.wYear, hour,
                  t.wMinute, ampm, h24 ? L"24-hour" : L"12-hour", TimeZoneText().c_str(),
                  IsDaylightSaving() ? L"On" : L"Off");
}

bool IsAutoOffOn()
{
    return ReadS16(kConsole, kAutoShutOff) != 0;
}

bool IsScreensaverOn()
{
    return ReadS16(kConsole, kScreenSaver) != 0;
}

std::wstring SystemInfoText()
{
    ULARGE_INTEGER freeBytes, total;
    std::wstring s = L"Dashboard: RetroDash (Blades theme)";
    if (GetDiskFreeSpaceExA("hdd:\\", &freeBytes, &total, NULL))
        s += Format(L"\r\nHard drive: %.1f GB free of %.1f GB", freeBytes.QuadPart / 1e9, total.QuadPart / 1e9);
    return s;
}

}  // namespace xconfig
