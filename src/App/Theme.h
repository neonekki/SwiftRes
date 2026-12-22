#pragma once
#include <windows.h>
#include "../Core/Util.h"

namespace swiftres {

enum class Theme { Light, Dark, Oled };

struct ThemeSettings {
    DWORD appsLight = 1;
    DWORD systemLight = 1;
    DWORD colorPrevalence = 0;
    BYTE accentPalette[32] = {};
    DWORD accentPaletteSize = 0;
};

// Windows paints the taskbar from accent palette entries 4 and 5, so a black pair means a black taskbar.
constexpr Theme ResolveTheme(const ThemeSettings& s) {
    if (s.appsLight) return Theme::Light;
    bool black = !s.systemLight && s.colorPrevalence == 1 && s.accentPaletteSize == 32;
    for (int i : { 16, 17, 18, 20, 21, 22 }) black = black && s.accentPalette[i] == 0;
    return black ? Theme::Oled : Theme::Dark;
}

static_assert(ResolveTheme({}) == Theme::Light);
static_assert(ResolveTheme({ 1, 0, 1, {}, 32 }) == Theme::Light);
static_assert(ResolveTheme({ 0, 0, 1, {}, 32 }) == Theme::Oled);
static_assert(ResolveTheme({ 0, 1, 1, {}, 32 }) == Theme::Dark);
static_assert(ResolveTheme({ 0, 0, 0, {}, 32 }) == Theme::Dark);
static_assert(ResolveTheme({ 0, 0, 1, {}, 16 }) == Theme::Dark);
static_assert(ResolveTheme({ 0, 0, 1, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9 }, 32 }) == Theme::Dark);

inline Theme CurrentTheme() {
    std::wstring forced = GetEnv(L"NEONEKKI_THEME");
    if (EqualsIgnoreCase(forced, L"light")) return Theme::Light;
    if (EqualsIgnoreCase(forced, L"dark")) return Theme::Dark;
    if (EqualsIgnoreCase(forced, L"oled")) return Theme::Oled;

    constexpr wchar_t kPersonalize[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    ThemeSettings s;
    RegReadDword(HKEY_CURRENT_USER, kPersonalize, L"AppsUseLightTheme", s.appsLight);
    RegReadDword(HKEY_CURRENT_USER, kPersonalize, L"SystemUsesLightTheme", s.systemLight);
    RegReadDword(HKEY_CURRENT_USER, kPersonalize, L"ColorPrevalence", s.colorPrevalence);
    DWORD size = sizeof(s.accentPalette);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                     L"AccentPalette", RRF_RT_REG_BINARY, nullptr, s.accentPalette, &size) == ERROR_SUCCESS)
        s.accentPaletteSize = size;
    return ResolveTheme(s);
}

} // namespace swiftres
