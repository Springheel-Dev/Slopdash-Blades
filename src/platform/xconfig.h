// The console's own settings store (XConfig): what the System blade shows and
// changes. Categories, setting IDs and flag bits as documented by Xenia
// (src/xenia/kernel/xconfig.h); the calls are the kernel's ExGetXConfigSetting
// and ExSetXConfigSetting.
#pragma once

#include <xtl.h>
#include <string>

namespace xconfig {

enum Category
{
    kUser = 0x03,
    kConsole = 0x07,
};

enum UserSetting
{
    kTimeZoneBias = 0x01,
    kTimeZoneStdName = 0x02,
    kTimeZoneDltName = 0x03,
    kTimeZoneStdDate = 0x04,
    kTimeZoneDltDate = 0x05,
    kTimeZoneStdBias = 0x06,
    kTimeZoneDltBias = 0x07,
    kLanguage = 0x09,
    kVideoFlags = 0x0A,
    kAudioFlags = 0x0B,
    kRetailFlags = 0x0C,
    kCountry = 0x0E,
};

enum ConsoleSetting
{
    kScreenSaver = 0x01,
    kAutoShutOff = 0x02,
};

// XCONFIG_USER_RETAIL_FLAGS bits.
const DWORD kRetailDstOff = 0x00000002;
const DWORD kRetail24HourClock = 0x00000008;

// XCONFIG_USER_AUDIO_FLAGS.
const DWORD kAudioAnalogMask = 0x0000FFFF;
const DWORD kAudioDolbyProLogic = 0x00000001;
const DWORD kAudioAnalogMono = 0x00000002;
const DWORD kAudioDigitalMask = 0xFFFF0000 & ~0x80000000;
const DWORD kAudioDolbyDigital = 0x00010000;
const DWORD kAudioDolbyDigitalWmaPro = 0x00030000;

bool Read(WORD category, WORD setting, void* buffer, WORD size);
bool Write(WORD category, WORD setting, const void* buffer, WORD size);
DWORD ReadU32(WORD category, WORD setting, DWORD fallback = 0);
short ReadS16(WORD category, WORD setting, short fallback = 0);

// What the System screens show as "Current Setting".
std::wstring DisplayText();
std::wstring AudioText();
std::wstring LanguageText();
std::wstring LocaleText();
std::wstring ClockText();           // date and time now, format, zone
std::wstring TimeZoneText();
bool Is24HourClock();
bool IsDaylightSaving();
bool IsAutoOffOn();
bool IsScreensaverOn();
std::wstring SystemInfoText();

}  // namespace xconfig
