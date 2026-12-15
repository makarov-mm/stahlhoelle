#pragma once
#include <array>
#include <string>
#include <string_view>

// Values are persisted in settings.cfg. Append new entries without reordering.
enum class Language { English, Russian, German, French, Italian, Spanish, Ukrainian, Polish, Count };
struct LanguageInfo {
    std::wstring_view code;
    std::string_view name;
};
inline constexpr std::array kLanguages{
    LanguageInfo{L"en", "ENGLISH"}, LanguageInfo{L"ru", "RUSSIAN"}, LanguageInfo{L"de", "GERMAN"},
    LanguageInfo{L"fr", "FRENCH"}, LanguageInfo{L"it", "ITALIAN"}, LanguageInfo{L"es", "SPANISH"},
    LanguageInfo{L"uk", "UKRAINIAN"}, LanguageInfo{L"pl", "POLISH"},
};
static_assert(kLanguages.size() == static_cast<unsigned>(Language::Count));
inline constexpr auto kLastLanguage = static_cast<Language>(kLanguages.size() - 1);

std::string translate(std::string_view text, Language language);
std::string translateHint(std::string_view text, Language language, std::string_view useKey);
unsigned readGlyph(std::string_view &text);
