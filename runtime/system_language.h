// The language of this PC, for the port's own windows and menus and for a game disc with several languages (PAL: the
// game takes the console's language, see game_fixes.cpp). Windows' display language; PS2TK_LANGUAGE=en|fr|de|es|it
// overrides it (tests).
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <cstdlib>
#include <cstring>

enum class SystemLanguage : int
{
    English,
    French,
    German,
    Spanish,
    Italian
};
constexpr int kSystemLanguageCount = 5;

inline SystemLanguage systemLanguage()
{
    static const SystemLanguage language = []
    {
        if (const char *v = std::getenv("PS2TK_LANGUAGE"); v && *v)
        {
            static const char *const kCodes[kSystemLanguageCount] = {"en", "fr", "de", "es", "it"};
            for (int i = 0; i < kSystemLanguageCount; ++i)
                if (std::strcmp(v, kCodes[i]) == 0)
                    return static_cast<SystemLanguage>(i);
            return SystemLanguage::English;
        }
#ifdef _WIN32
        switch (PRIMARYLANGID(GetUserDefaultUILanguage()))
        {
        case LANG_FRENCH: return SystemLanguage::French;
        case LANG_GERMAN: return SystemLanguage::German;
        case LANG_SPANISH: return SystemLanguage::Spanish;
        case LANG_ITALIAN: return SystemLanguage::Italian;
        default: break;
        }
#endif
        return SystemLanguage::English;
    }();
    return language;
}
