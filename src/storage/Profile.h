#pragma once
#include <filesystem>
#include <string_view>

namespace profile {
inline constexpr auto kFolder = "Stahlhoelle";
inline constexpr std::string_view kSignature = "STAHLHOELLE";

// Frozen identifiers used only for importing profiles from builds before the rename.
inline constexpr auto kPreviousFolder = "Verhaengnis";
inline constexpr std::string_view kPreviousSignature = "VERHAENGNIS";

// Resolve the default per-user directory and seed it only on first creation.
[[nodiscard]] std::filesystem::path directory(const std::filesystem::path &root);
} // namespace profile
