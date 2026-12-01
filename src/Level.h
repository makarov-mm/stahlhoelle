#pragma once
// Floor plan of the base: rectangular sectors joined by sliding doors.

#include "Vec3.h"

#include <array>
#include <string_view>

// A sector between the centre planes of its four walls.
struct Sector {
    std::string_view name;
    float x0, x1, z0, z1;
    float roof;  // underside of the ceiling
    int level{}; // 0: the base, 1: the foundry, 2: the temple, 3: the glacier, 4: the orbital, 5: the inferno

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
    cellar,
    warehouse,
    yard,
    foundry,
    workshop,
    boilers,
    crypt,
    railyard,
    mine,
    stables,
    antechamber,
    pillars,
    atrium,
    firepit,
    treasury,
    sanctum,
    tomb,
    catacombs,
    library,
    landing,
    icefield,
    radio,
    icecave,
    crevasse,
    drillhall,
    icevault,
    airlock,
    concourse,
    hydroponics,
    cryobay,
    observatory,
    engine,
    jumpgate,
    threshold,
    plain,
    fleshpits,
    soulforge,
    cathedral,
    ossuary,
    throne,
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
    // The second level, an old foundry, lies south of the base and is reached through the portal.
    {"CELLAR", 20.f, 44.f, 100.f, 124.f, 6.f, 1},
    {"WAREHOUSE", 44.f, 80.f, 96.f, 128.f, 9.f, 1},
    {"COURTYARD", 44.f, 80.f, 128.f, 164.f, 15.f, 1},
    {"FOUNDRY", 80.f, 116.f, 124.f, 160.f, 12.f, 1},
    {"WORKSHOP", 14.f, 44.f, 132.f, 164.f, 7.f, 1},
    {"BOILER HOUSE", 80.f, 112.f, 96.f, 124.f, 10.f, 1},
    {"CRYPT", 50.f, 74.f, 164.f, 188.f, 9.f, 1},
    {"RAIL YARD", 116.f, 148.f, 124.f, 160.f, 11.f, 1},
    {"COAL MINE", 112.f, 148.f, 92.f, 124.f, 6.2f, 1},
    {"STABLES", 14.f, 50.f, 164.f, 192.f, 7.2f, 1},
    // The third level, a temple of sandstone and marble, lies further south.
    {"ANTECHAMBER", 52.f, 76.f, 220.f, 240.f, 7.f, 2},
    {"HALL OF PILLARS", 40.f, 88.f, 240.f, 276.f, 12.f, 2},
    {"ATRIUM", 88.f, 120.f, 244.f, 272.f, 14.f, 2},
    {"FIRE PIT", 8.f, 40.f, 244.f, 276.f, 10.f, 2},
    {"TREASURY", 88.f, 116.f, 272.f, 296.f, 7.f, 2},
    {"SANCTUM", 48.f, 80.f, 276.f, 312.f, 13.f, 2},
    {"TOMB OF KINGS", 116.f, 148.f, 272.f, 300.f, 8.f, 2},
    {"CATACOMBS", 8.f, 48.f, 276.f, 304.f, 6.f, 2},
    {"LIBRARY", 8.f, 48.f, 304.f, 332.f, 9.f, 2},
    // The fourth level: an outpost on a glacier, under the polar night.
    {"LANDING", 52.f, 76.f, 360.f, 384.f, 7.f, 3},
    {"ICE FIELD", 36.f, 92.f, 384.f, 424.f, 15.f, 3},
    {"RADIO HUT", 92.f, 120.f, 388.f, 416.f, 6.6f, 3},
    {"ICE CAVE", 4.f, 36.f, 388.f, 420.f, 8.f, 3},
    {"CREVASSE", 4.f, 36.f, 420.f, 456.f, 12.f, 3},
    {"DRILL HALL", 36.f, 92.f, 424.f, 460.f, 13.f, 3},
    {"ICE VAULT", 48.f, 80.f, 460.f, 494.f, 11.f, 3},
    // The fifth: a station in orbit.
    {"AIRLOCK", 52.f, 76.f, 520.f, 540.f, 6.4f, 4},
    {"CONCOURSE", 36.f, 92.f, 540.f, 572.f, 9.f, 4},
    {"HYDROPONICS", 92.f, 124.f, 540.f, 572.f, 8.f, 4},
    {"CRYO BAY", 4.f, 36.f, 540.f, 572.f, 7.f, 4},
    {"OBSERVATORY", 92.f, 124.f, 572.f, 604.f, 12.f, 4},
    {"ENGINE ROOM", 36.f, 92.f, 572.f, 608.f, 12.f, 4},
    {"JUMP GATE", 48.f, 80.f, 608.f, 642.f, 11.f, 4},
    // The sixth and last: the inferno.
    {"THRESHOLD", 52.f, 76.f, 670.f, 690.f, 8.f, 5},
    {"BURNING PLAIN", 36.f, 92.f, 690.f, 730.f, 16.f, 5},
    {"FLESH PITS", 4.f, 36.f, 694.f, 726.f, 9.f, 5},
    {"FORGE OF SOULS", 4.f, 36.f, 726.f, 762.f, 11.f, 5},
    {"CATHEDRAL", 36.f, 92.f, 730.f, 770.f, 16.f, 5},
    {"OSSUARY", 92.f, 124.f, 734.f, 766.f, 9.f, 5},
    {"THRONE", 48.f, 80.f, 770.f, 806.f, 13.f, 5},
}};

// A sliding door in the wall between sectors `a` and `b`, centred on (x, z).
struct Door {
    int a, b;
    float x, z;
    bool alongX; // the panel spans X in a wall of constant Z; otherwise it spans Z

    // Horizontal distance from `p` to the opening.
    [[nodiscard]] float distance(Vec3 p) const;
};

inline constexpr std::array<Door, 53> doors{{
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
    {sector::cellar, sector::warehouse, 44.f, 112.f, false},
    {sector::warehouse, sector::yard, 62.f, 128.f, true},
    {sector::yard, sector::foundry, 80.f, 146.f, false},
    {sector::yard, sector::workshop, 44.f, 146.f, false},
    {sector::warehouse, sector::boilers, 80.f, 110.f, false},
    {sector::boilers, sector::foundry, 96.f, 124.f, true},
    {sector::foundry, sector::railyard, 116.f, 143.f, false},
    {sector::antechamber, sector::pillars, 64.f, 240.f, true},
    {sector::pillars, sector::atrium, 88.f, 258.f, false},
    {sector::pillars, sector::firepit, 40.f, 258.f, false},
    {sector::atrium, sector::treasury, 104.f, 272.f, true},
    {sector::railyard, sector::mine, 132.f, 124.f, true},
    {sector::mine, sector::boilers, 112.f, 120.f, false},
    {sector::workshop, sector::stables, 29.f, 164.f, true},
    {sector::stables, sector::crypt, 50.f, 176.f, false},
    {sector::treasury, sector::tomb, 116.f, 284.f, false},
    {sector::firepit, sector::catacombs, 24.f, 276.f, true},
    {sector::catacombs, sector::library, 20.f, 304.f, true},
    {sector::library, sector::sanctum, 48.f, 308.f, false},
    {sector::landing, sector::icefield, 64.f, 384.f, true},
    {sector::icefield, sector::radio, 92.f, 402.f, false},
    {sector::icefield, sector::icecave, 36.f, 404.f, false},
    {sector::icecave, sector::crevasse, 20.f, 420.f, true},
    {sector::crevasse, sector::drillhall, 36.f, 440.f, false},
    {sector::icefield, sector::drillhall, 64.f, 424.f, true},
    {sector::drillhall, sector::icevault, 64.f, 460.f, true},
    {sector::airlock, sector::concourse, 64.f, 540.f, true},
    {sector::concourse, sector::hydroponics, 92.f, 556.f, false},
    {sector::concourse, sector::cryobay, 36.f, 556.f, false},
    {sector::hydroponics, sector::observatory, 108.f, 572.f, true},
    {sector::observatory, sector::engine, 92.f, 590.f, false},
    {sector::concourse, sector::engine, 64.f, 572.f, true},
    {sector::engine, sector::jumpgate, 64.f, 608.f, true},
    {sector::threshold, sector::plain, 64.f, 690.f, true},
    {sector::plain, sector::fleshpits, 36.f, 700.f, false},
    {sector::fleshpits, sector::soulforge, 20.f, 726.f, true},
    {sector::soulforge, sector::cathedral, 36.f, 746.f, false},
    {sector::plain, sector::cathedral, 64.f, 730.f, true},
    {sector::cathedral, sector::ossuary, 92.f, 750.f, false},
    {sector::cathedral, sector::throne, 64.f, 770.f, true},
}};

// The game keeps one bit per sector and per door.
static_assert(sector::count <= 64 && doors.size() <= 64);

inline constexpr float floorY = 1.2f;                                               // deck level of every sector
inline constexpr float doorHeight = 3.5f, doorHalfWidth = 1.9f, doorTravel = 3.82f; // metres

// The sector that contains `p`, or the nearest one.
[[nodiscard]] int sectorAt(Vec3 p);
// True for a sector and the sectors behind its doors: what is drawn and lit from inside it.
[[nodiscard]] bool adjoining(int from, int to);
