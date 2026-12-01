#pragma once
// Floor plan of the base: rectangular sectors joined by sliding doors.

#include "Vec3.h"

#include <array>
#include <string_view>

// A sector between the centre planes of its four walls.
struct Sector {
    std::string_view name;
    float x0, x1, z0, z1;
    float roof; // underside of the ceiling

    [[nodiscard]] constexpr Vec3 centre() const { return {(x0 + x1) * .5f, 0, (z0 + z1) * .5f}; }
    [[nodiscard]] constexpr bool contains(float x, float z, float margin = 0) const {
        return x >= x0 - margin && x <= x1 + margin && z >= z0 - margin && z <= z1 + margin;
    }
};

namespace sector {
enum : int {
    intake,
    loadingBay,
    reactor,
    command,
    armory,
    hangar,
    barracks,
    generator,
    depot,
    laboratory,
    pumps,
    gateway,
    count
};
}

inline constexpr std::array<Sector, sector::count> sectors{{
    {"INTAKE", -11.15f, 11.15f, -18.65f, 18.65f, 12.f},
    {"LOADING BAY", 11.15f, 43.15f, -23.f, 11.f, 9.f},
    {"REACTOR CORE", 43.15f, 79.15f, -25.f, 11.f, 13.f},
    {"COMMAND DECK", 11.15f, 43.15f, -49.f, -23.f, 7.5f},
    {"ARMORY", 43.15f, 79.15f, -53.f, -25.f, 8.f},
    {"HANGAR", 79.15f, 113.15f, -22.f, 8.f, 12.f},
    {"BARRACKS", -17.15f, 11.15f, -49.f, -23.f, 6.5f},
    {"GENERATOR HALL", 79.15f, 113.15f, -53.f, -22.f, 11.f},
    {"CARGO DEPOT", 79.15f, 113.15f, 8.f, 36.f, 10.f},
    {"LABORATORY", 43.15f, 79.15f, 11.f, 37.f, 8.f},
    {"PUMP STATION", 79.15f, 113.15f, -81.f, -53.f, 10.f},
    {"GATEWAY", 86.8f, 110.8f, 36.f, 60.f, 11.f},
}};

// A sliding door in the wall between sectors `a` and `b`, centred on (x, z).
struct Door {
    int a, b;
    float x, z;
    bool alongX; // the panel spans X in a wall of constant Z; otherwise it spans Z

    // Horizontal distance from `p` to the opening.
    [[nodiscard]] float distance(Vec3 p) const;
};

inline constexpr std::array<Door, 13> doors{{
    {sector::intake, sector::loadingBay, 11.15f, -7.f, false},
    {sector::loadingBay, sector::reactor, 43.15f, -6.f, false},
    {sector::loadingBay, sector::command, 27.15f, -23.f, true},
    {sector::command, sector::armory, 43.15f, -37.f, false},
    {sector::armory, sector::reactor, 61.15f, -25.f, true},
    {sector::reactor, sector::hangar, 79.15f, -7.f, false},
    {sector::command, sector::barracks, 11.15f, -36.f, false},
    {sector::armory, sector::generator, 79.15f, -28.f, false},
    {sector::hangar, sector::depot, 103.5f, 8.f, true},
    {sector::reactor, sector::laboratory, 61.15f, 11.f, true},
    {sector::laboratory, sector::depot, 79.15f, 20.f, false},
    {sector::generator, sector::pumps, 96.15f, -53.f, true},
    {sector::depot, sector::gateway, 98.8f, 36.f, true},
}};

inline constexpr float floorY = 1.2f;                                               // deck level of every sector
inline constexpr float doorHeight = 3.5f, doorHalfWidth = 1.9f, doorTravel = 3.82f; // metres

// The sector that contains `p`, or the nearest one.
[[nodiscard]] int sectorAt(Vec3 p);
// True for a sector and the sectors behind its doors: what is drawn and lit from inside it.
[[nodiscard]] bool adjoining(int from, int to);
