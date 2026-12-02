#pragma once
#include "levels/ArchivePopulation.h"
#include "levels/BasePopulation.h"
#include "levels/CitadelPopulation.h"
#include "levels/FoundryPopulation.h"
#include "levels/GlacierPopulation.h"
#include "levels/InfernoPopulation.h"
#include "levels/OrbitalPopulation.h"
#include "levels/ReservoirPopulation.h"
#include "levels/TemplePopulation.h"

#include <algorithm>
namespace population {
template <class T, std::size_t... N> consteval auto combine(const std::array<T, N> &...parts) {
    std::array<T, (N + ...)> result{};
    auto end = result.begin();
    ((end = std::ranges::copy(parts, end).out), ...);
    return result;
}
} // namespace population
inline constexpr auto authoredSpawns =
    population::combine(population::base::spawns, population::foundry::spawns, population::temple::spawns,
                        population::glacier::spawns, population::orbital::spawns, population::inferno::spawns,
                        population::reservoir::spawns, population::archive::spawns, population::citadel::spawns);
inline constexpr auto authoredPickups =
    population::combine(population::base::pickups, population::foundry::pickups, population::temple::pickups,
                        population::glacier::pickups, population::orbital::pickups, population::inferno::pickups,
                        population::reservoir::pickups, population::archive::pickups, population::citadel::pickups);

inline constexpr int kLevels = 9;
inline constexpr std::size_t originalRosterSize = authoredSpawns.size() + sector::authoredCount + 9;
constexpr std::size_t rosterSize(LayoutVersion version) {
    return originalRosterSize * (version >= LayoutVersion::Strongholds ? 2 : 1);
}
inline std::vector<Spawn> spawns(originalRosterSize);
inline std::vector<Spawn> plannedPatrols; // pre-furnishing positions for repeatable scene builds
inline constexpr int suppliesPerRoom = 4;
inline constexpr auto pickupCapacity = authoredPickups.size() + (suppliesPerRoom + 2) * sector::authoredCount;
inline std::vector<Pickup> pickups(pickupCapacity);
inline std::vector<int> spawnRooms(originalRosterSize);
inline std::array<std::vector<std::size_t>, kLevels> levelPatrols;
inline std::array<int, pickupCapacity> pickupRooms{};
