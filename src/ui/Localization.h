#pragma once
#include <string>
#include <string_view>

enum class Language { English, Russian, German };
std::string translate(std::string_view text, Language language);
unsigned readGlyph(std::string_view &text);
