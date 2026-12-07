#pragma once
#include <string>

namespace Loc {
enum class Lang {
    EN = 0,
    AR, // Egyptian Arabic
    ES, // Spanish
    RU, // Russian
    PT, // Portuguese
    NL, // Dutch
    DE, // German
    COUNT
};

Lang GetCurrentLang();
void SetCurrentLang(Lang lang);
Lang ParseLangCode(const std::string& code);
const char* GetLangCode(Lang lang);
const char* GetLangDisplayName(Lang lang);

// Returns UTF-8 string for the active language (with Arabic shaping/RTL applied when active)
const char* T(const char* key);
} // namespace Loc
