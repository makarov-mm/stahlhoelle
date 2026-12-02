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

template <class T, std::size_t N> auto homeRooms(const std::array<T, N> &entries, Vec3 T::*position) {
    std::array<int, N> rooms{};
    std::ranges::transform(entries, rooms.begin(), [&](const T &entry) { return sectorAt(entry.*position); });
    return rooms;
}
inline std::array<Spawn, authoredSpawns.size() + sector::authoredCount + 9> spawns{};
inline constexpr int suppliesPerRoom = 4;
inline std::array<Pickup, authoredPickups.size() + (suppliesPerRoom + 2) * sector::authoredCount> pickups{};
inline std::array<int, spawns.size()> spawnRooms{};
inline std::array<int, pickups.size()> pickupRooms{};
