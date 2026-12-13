#include "ui/Localization.h"
#include <algorithm>
#include <array>
#include <unordered_map>

namespace {
struct Phrase {
    std::string_view english, russian, german;
};
constexpr Phrase phrases[]{
#include "ui/Phrases.inc"
};
using Index = std::unordered_multimap<std::string_view, const Phrase *>;
bool letter(char c) { return c >= 'A' && c <= 'Z'; }
std::string_view firstWord(std::string_view text) {
    std::size_t i = 0;
    while (i < text.size() && letter(text[i]))
        ++i;
    return text.substr(0, i);
}
} // namespace

std::string translate(std::string_view text, Language language) {
    if (language == Language::English)
        return std::string(text);
    static const Index index = [] {
        Index result;
        for (const auto &p : phrases)
            result.emplace(firstWord(p.english), &p);
        return result;
    }();
    // Translate separately before measuring fixed-width label/value columns.
    const auto gap = text.find("  ");
    if (gap != text.npos && gap != 0 && letter(text.front()) && text.find("   ") == gap) {
        const auto start = text.find_first_not_of(' ', gap);
        if (start != text.npos) {
            auto label = translate(text.substr(0, gap), language);
            auto value = translate(text.substr(start), language);
            const auto used = std::ranges::count_if(label + value, [](unsigned char c) { return (c & 192) != 128; });
            return label + std::string(std::max(1, int(text.size()) - int(used)), ' ') + value;
        }
    }
    std::string result;
    // Preserve scores, names, key symbols and numbers between translated phrases.
    while (!text.empty()) {
        if (!letter(text.front())) {
            result += text.front();
            text.remove_prefix(1);
            continue;
        }
        const auto word = firstWord(text);
        const Phrase *match = nullptr;
        const auto [begin, end] = index.equal_range(word);
        for (auto it = begin; it != end; ++it) {
            const auto &p = *it->second;
            const auto n = p.english.size();
            if (text.starts_with(p.english) && (text.size() == n || !letter(text[n])) &&
                (!match || n > match->english.size()))
                match = &p;
        }
        if (!match) {
            result += word;
            text.remove_prefix(word.size());
            continue;
        }
        const auto translated = language == Language::Russian ? match->russian : match->german;
        result += translated;
        text.remove_prefix(match->english.size());
        if (text.starts_with("  ")) {
            const auto spaces = text.find_first_not_of(' ');
            if (spaces == text.npos) {
                result += text;
                break;
            }
            const auto width = std::ranges::count_if(translated, [](unsigned char c) { return (c & 192) != 128; });
            result.append(std::max(1, int(spaces + match->english.size()) - int(width)), ' ');
            text.remove_prefix(spaces);
        }
    }
    return result;
}

// Atlas order matches shaders/typeface.h. All non-ASCII glyphs use two UTF-8 bytes.
unsigned readGlyph(std::string_view &text) {
    const auto a = static_cast<unsigned char>(text.front());
    text.remove_prefix(1);
    if (a >= 32 && a <= 90)
        return a;
    if (a < 192 || text.empty())
        return '?';
    const auto b = static_cast<unsigned char>(text.front());
    text.remove_prefix(1);
    const unsigned cp = ((a & 31u) << 6) | (b & 63u);
    if (cp >= 0x410 && cp <= 0x42f)
        return 92u + cp - 0x410;
    switch (cp) {
    case 0xd6:
        return 91;
    case 0x401:
        return 124;
    case 0xc4:
        return 125;
    case 0xdc:
        return 126;
    default:
        return '?';
    }
}
