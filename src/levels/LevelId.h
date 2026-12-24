#pragma once

// Zero-based order used by saves, level tables and the arena selector.
namespace levels {
enum Id : int { Base, Foundry, Temple, Glacier, Orbital, Inferno, Reservoir, Archive, Citadel, Count };

[[nodiscard]] constexpr bool usesMasonry(int id) { return id == Temple || id == Inferno || id == Citadel; }
} // namespace levels

inline constexpr int kLevels = levels::Count;
