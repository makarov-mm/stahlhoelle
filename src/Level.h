#pragma once
// Floor plan of the base: sectors joined by sliding doors.

#include "Vec3.h"

#include <array>
#include <bitset>
#include <span>
#include <string_view>
#include <vector>

struct RoomRect {
    float x0{}, x1{}, z0{}, z1{};

    [[nodiscard]] constexpr Vec3 centre() const {
        return {
            .x = (x0 + x1) * .5f,
            .y = 0,
            .z = (z0 + z1) * .5f
        };
    }

    [[nodiscard]] constexpr bool contains(float x, float z, float margin = 0) const {
        return x >= x0 - margin && x <= x1 + margin && z >= z0 - margin && z <= z1 + margin;
    }
};

struct RoomJoin {
    bool alongX;
    float plane, lo, hi;

    [[nodiscard]] Vec3 centre() const {
        const float mid = (lo + hi) * .5f;
        return alongX 
            ? Vec3 {
                .x = mid, 
                .y = 0, 
                .z = plane
            }
            : Vec3 {
                .x = plane,
                .y = 0,
                .z = mid
            };
    }

    [[nodiscard]] Vec3 normal() const {
        return alongX 
            ? Vec3 {
                .x = 0, 
                .y = 0, 
                .z = 1
            } 
            : Vec3 {
                .x = 1,
                .y = 0,
                .z = 0
            };
    }
};

// A logical room occupies its main hall and, optionally, a bay sharing an open edge.
struct Sector {
    std::string_view name;
    float x0, x1, z0, z1;
    float roof;  // underside of the ceiling
    int level{}; // index into the campaign arrivals, goals and encounters

    RoomRect bay{};
    int plots = 1; // Number of complete building plots united behind this room's perimeter.
    RoomRect mainSection{}; // Explicit bounds for halls assembled from variable runs of plots.
    std::array<RoomRect, 5> hallPlots{}; // Footprints for staging patrols and furniture.
    [[nodiscard]] constexpr bool compound() const { return bay.x1 > bay.x0; }
    [[nodiscard]] constexpr RoomRect hall() const {
        if (mainSection.x0 < mainSection.x1)
            return mainSection;
        if (!compound())
            return {x0, x1, z0, z1};
        return bay.x0 == x0 ? RoomRect{bay.x1, x1, z0, z1} : RoomRect{x0, bay.x0, z0, z1};
    }
    // The full open edge shared by the two sections of a compound room.
    [[nodiscard]] RoomJoin join() const {
        const auto core = hall();
        if (core.z1 == bay.z0 || core.z0 == bay.z1)
            return {true, std::min(core.z1, bay.z1), std::max(core.x0, bay.x0), std::min(core.x1, bay.x1)};
        return {false, std::min(core.x1, bay.x1), std::max(core.z0, bay.z0), std::min(core.z1, bay.z1)};
    }
    // Each run is a boundary plane, its two endpoints and the sign of its inward normal.
    template <class Visitor> void perimeter(Visitor visit) const {
        const auto core = hall();
        if (mainSection.x0 < mainSection.x1) {
            const auto open = join();
            const auto edge = [&](bool alongX, float plane, float lo, float hi, float inward) {
                if (alongX != open.alongX || plane != open.plane)
                    visit(alongX, plane, lo, hi, inward);
                else {
                    if (lo < open.lo)
                        visit(alongX, plane, lo, open.lo, inward);
                    if (hi > open.hi)
                        visit(alongX, plane, open.hi, hi, inward);
                }
            };
            for (auto part : {core, bay}) {
                edge(true, part.z0, part.x0, part.x1, 1.f);
                edge(true, part.z1, part.x0, part.x1, -1.f);
                edge(false, part.x0, part.z0, part.z1, 1.f);
                edge(false, part.x1, part.z0, part.z1, -1.f);
            }
            return;
        }
        const auto ends = [&](const RoomRect &part) {
            visit(true, part.z0, part.x0, part.x1, 1.f);
            visit(true, part.z1, part.x0, part.x1, -1.f);
        };
        ends(core);
        if (!compound()) {
            visit(false, x0, z0, z1, 1.f);
            visit(false, x1, z0, z1, -1.f);
            return;
        }
        ends(bay);
        const bool west = bay.x0 == x0;
        visit(false, x0, west ? bay.z0 : z0, west ? bay.z1 : z1, 1.f);
        visit(false, x1, west ? z0 : bay.z0, west ? z1 : bay.z1, -1.f);
        const float seam = west ? core.x0 : core.x1, inward = west ? 1.f : -1.f;
        if (bay.z0 > z0)
            visit(false, seam, z0, bay.z0, inward);
        if (bay.z1 < z1)
            visit(false, seam, bay.z1, z1, inward);
    }
    [[nodiscard]] constexpr Vec3 centre() const { return hall().centre(); }
    [[nodiscard]] constexpr bool contains(float x, float z, float margin = 0) const {
        const auto core = hall();
        if (!compound())
            return core.contains(x, z, margin);
        if (margin >= 0)
            return core.contains(x, z, margin) || bay.contains(x, z, margin);
        for (float dx : {margin, -margin})
            for (float dz : {margin, -margin})
                if (!core.contains(x + dx, z + dz) && !bay.contains(x + dx, z + dz))
                    return false;
        return true;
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
    signalRelay,
    switchyard,
    cableGallery,
    batteryVault,
    dispatch,
    oreSorter,
    crusherHall,
    castingBay,
    dieStorage,
    assayOffice,
    processional,
    offeringHall,
    reliquary,
    scribesGallery,
    oracle,
    surveyCamp,
    meltwaterLab,
    pumpGallery,
    coreSamples,
    weatherWatch,
    relayBridge,
    commsArray,
    serverAisle,
    beaconLab,
    flightControl,
    ashGallery,
    chainMill,
    cinderVault,
    bonePress,
    brandingHall,
    spillway,
    valveGallery,
    filterBeds,
    siltTrap,
    turbineShop,
    pressureWell,
    gaugeHouse,
    floodControl,
    surgeTank,
    overflow,
    penstock,
    outfall,
    receiving,
    catalogHall,
    coldStacks,
    scriptorium,
    readingRoom,
    indexVault,
    bindery,
    cipherLab,
    records,
    stacksBridge,
    custodians,
    memoryGate,
    breach,
    outerWard,
    shieldWorks,
    bellTower,
    drumHall,
    ironChapel,
    warCouncil,
    crownVault,
    arsenalWalk,
    innerWard,
    praetorians,
    lastGate,
    authoredCount,
    previousCount = authoredCount * 2,
    extraPerLevel = 8,
    count = previousCount + 9 * extraPerLevel
};
}

inline constexpr std::array<Sector, sector::authoredCount> authoredSectors{{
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
    // The sixth: the inferno.
    {"THRESHOLD", 52.f, 76.f, 670.f, 690.f, 8.f, 5},
    {"BURNING PLAIN", 36.f, 92.f, 690.f, 730.f, 16.f, 5},
    {"FLESH PITS", 4.f, 36.f, 694.f, 726.f, 9.f, 5},
    {"FORGE OF SOULS", 4.f, 36.f, 726.f, 762.f, 11.f, 5},
    {"CATHEDRAL", 36.f, 92.f, 730.f, 770.f, 16.f, 5},
    {"OSSUARY", 92.f, 124.f, 734.f, 766.f, 9.f, 5},
    {"THRONE", 48.f, 80.f, 770.f, 806.f, 13.f, 5},
    {"SIGNAL RELAY", 10, 30, -69, -49, 8, 0},
    {"SWITCHYARD", 10, 30, -89, -69, 9, 0},
    {"CABLE GALLERY", 30, 50, -89, -69, 10, 0},
    {"BATTERY VAULT", 30, 50, -69, -53, 8, 0},
    {"DISPATCH", 50, 70, -69, -53, 9, 0},
    {"ORE SORTER", 148, 168, 100, 120, 8, 1},
    {"CRUSHER HALL", 168, 188, 100, 120, 9, 1},
    {"CASTING BAY", 168, 188, 120, 140, 10, 1},
    {"DIE STORAGE", 148, 168, 120, 140, 8, 1},
    {"ASSAY OFFICE", 148, 168, 140, 160, 9, 1},
    {"PROCESSIONAL", 148, 168, 276, 296, 8, 2},
    {"OFFERING HALL", 168, 188, 276, 296, 9, 2},
    {"RELIQUARY", 168, 188, 296, 316, 10, 2},
    {"SCRIBES GALLERY", 148, 168, 296, 316, 8, 2},
    {"ORACLE", 148, 168, 316, 336, 9, 2},
    {"SURVEY CAMP", -16, 4, 434, 454, 8, 3},
    {"MELTWATER LAB", -36, -16, 434, 454, 9, 3},
    {"PUMP GALLERY", -36, -16, 454, 474, 10, 3},
    {"CORE SAMPLES", -16, 4, 454, 474, 8, 3},
    {"WEATHER WATCH", -16, 4, 474, 494, 9, 3},
    {"RELAY BRIDGE", 124, 144, 571, 591, 8, 4},
    {"COMMS ARRAY", 144, 164, 571, 591, 9, 4},
    {"SERVER AISLE", 144, 164, 591, 611, 10, 4},
    {"BEACON LAB", 124, 144, 591, 611, 8, 4},
    {"FLIGHT CONTROL", 124, 144, 611, 631, 9, 4},
    {"ASH GALLERY", -16, 4, 740, 760, 8, 5},
    {"CHAIN MILL", -36, -16, 740, 760, 9, 5},
    {"CINDER VAULT", -36, -16, 760, 780, 10, 5},
    {"BONE PRESS", -16, 4, 760, 780, 8, 5},
    {"BRANDING HALL", -16, 4, 780, 800, 9, 5},
    {"SPILLWAY", 27, 53, 838, 866, 8, 6},
    {"VALVE GALLERY", 53, 79, 838, 866, 9, 6},
    {"FILTER BEDS", 79, 105, 838, 866, 10, 6},
    {"SILT TRAP", 79, 105, 866, 894, 8, 6},
    {"TURBINE SHOP", 53, 79, 866, 894, 9, 6},
    {"PRESSURE WELL", 27, 53, 866, 894, 10, 6},
    {"GAUGE HOUSE", 27, 53, 894, 922, 8, 6},
    {"FLOOD CONTROL", 53, 79, 894, 922, 9, 6},
    {"SURGE TANK", 79, 105, 894, 922, 10, 6},
    {"OVERFLOW", 105, 131, 894, 922, 8, 6},
    {"PENSTOCK", 105, 131, 866, 894, 9, 6},
    {"OUTFALL", 105, 131, 838, 866, 10, 6},
    {"RECEIVING", 28, 52, 972, 998, 8, 7},
    {"CATALOG HALL", 28, 52, 998, 1024, 9, 7},
    {"COLD STACKS", 28, 52, 1024, 1050, 10, 7},
    {"SCRIPTORIUM", 52, 76, 1024, 1050, 8, 7},
    {"READING ROOM", 52, 76, 998, 1024, 9, 7},
    {"INDEX VAULT", 52, 76, 972, 998, 10, 7},
    {"BINDERY", 76, 100, 972, 998, 8, 7},
    {"CIPHER LAB", 76, 100, 998, 1024, 9, 7},
    {"RECORDS", 76, 100, 1024, 1050, 10, 7},
    {"STACKS BRIDGE", 76, 100, 1050, 1076, 8, 7},
    {"CUSTODIANS", 52, 76, 1050, 1076, 9, 7},
    {"MEMORY GATE", 28, 52, 1050, 1076, 10, 7},
    {"BREACH", 25, 55, 1127, 1153, 8, 8},
    {"OUTER WARD", 55, 85, 1127, 1153, 9, 8},
    {"SHIELD WORKS", 55, 85, 1153, 1179, 10, 8},
    {"BELL TOWER", 25, 55, 1153, 1179, 8, 8},
    {"DRUM HALL", -5, 25, 1153, 1179, 9, 8},
    {"IRON CHAPEL", -5, 25, 1179, 1205, 10, 8},
    {"WAR COUNCIL", 25, 55, 1179, 1205, 8, 8},
    {"CROWN VAULT", 55, 85, 1179, 1205, 9, 8},
    {"ARSENAL WALK", 85, 115, 1179, 1205, 10, 8},
    {"INNER WARD", 85, 115, 1153, 1179, 8, 8},
    {"PRAETORIANS", 85, 115, 1127, 1153, 9, 8},
    {"LAST GATE", 85, 115, 1101, 1127, 10, 8},
}};

// A sliding door in the wall between sectors `a` and `b`, centred on (x, z).
struct Door {
    int a, b;
    float x, z;
    bool alongX; // the panel spans X in a wall of constant Z; otherwise it spans Z

    // Horizontal distance from `p` to the opening.
    [[nodiscard]] float distance(Vec3 p) const;
};

inline constexpr std::array<Door, 119> authoredDoors{{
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
    {sector::command, sector::signalRelay, 20, -49, true},
    {sector::signalRelay, sector::switchyard, 20, -69, true},
    {sector::switchyard, sector::cableGallery, 30, -79, false},
    {sector::cableGallery, sector::batteryVault, 40, -69, true},
    {sector::batteryVault, sector::dispatch, 50, -59, false},
    {sector::mine, sector::oreSorter, 148, 110, false},
    {sector::oreSorter, sector::crusherHall, 168, 110, false},
    {sector::crusherHall, sector::castingBay, 178, 120, true},
    {sector::castingBay, sector::dieStorage, 168, 130, false},
    {sector::dieStorage, sector::assayOffice, 158, 140, true},
    {sector::tomb, sector::processional, 148, 286, false},
    {sector::processional, sector::offeringHall, 168, 286, false},
    {sector::offeringHall, sector::reliquary, 178, 296, true},
    {sector::reliquary, sector::scribesGallery, 168, 306, false},
    {sector::scribesGallery, sector::oracle, 158, 316, true},
    {sector::crevasse, sector::surveyCamp, 4, 444, false},
    {sector::surveyCamp, sector::meltwaterLab, -16, 444, false},
    {sector::meltwaterLab, sector::pumpGallery, -26, 454, true},
    {sector::pumpGallery, sector::coreSamples, -16, 464, false},
    {sector::coreSamples, sector::weatherWatch, -6, 474, true},
    {sector::observatory, sector::relayBridge, 124, 581, false},
    {sector::relayBridge, sector::commsArray, 144, 581, false},
    {sector::commsArray, sector::serverAisle, 154, 591, true},
    {sector::serverAisle, sector::beaconLab, 144, 601, false},
    {sector::beaconLab, sector::flightControl, 134, 611, true},
    {sector::soulforge, sector::ashGallery, 4, 750, false},
    {sector::ashGallery, sector::chainMill, -16, 750, false},
    {sector::chainMill, sector::cinderVault, -26, 760, true},
    {sector::cinderVault, sector::bonePress, -16, 770, false},
    {sector::bonePress, sector::brandingHall, -6, 780, true},
    {sector::spillway, sector::valveGallery, 53, 852, false},
    {sector::valveGallery, sector::filterBeds, 79, 852, false},
    {sector::filterBeds, sector::siltTrap, 92, 866, true},
    {sector::siltTrap, sector::turbineShop, 79, 880, false},
    {sector::turbineShop, sector::pressureWell, 53, 880, false},
    {sector::pressureWell, sector::gaugeHouse, 40, 894, true},
    {sector::gaugeHouse, sector::floodControl, 53, 908, false},
    {sector::floodControl, sector::surgeTank, 79, 908, false},
    {sector::surgeTank, sector::overflow, 105, 908, false},
    {sector::overflow, sector::penstock, 118, 894, true},
    {sector::penstock, sector::outfall, 118, 866, true},
    {sector::valveGallery, sector::turbineShop, 66, 866, true},
    {sector::receiving, sector::catalogHall, 40, 998, true},
    {sector::catalogHall, sector::coldStacks, 40, 1024, true},
    {sector::coldStacks, sector::scriptorium, 52, 1037, false},
    {sector::scriptorium, sector::readingRoom, 64, 1024, true},
    {sector::readingRoom, sector::indexVault, 64, 998, true},
    {sector::indexVault, sector::bindery, 76, 985, false},
    {sector::bindery, sector::cipherLab, 88, 998, true},
    {sector::cipherLab, sector::records, 88, 1024, true},
    {sector::records, sector::stacksBridge, 88, 1050, true},
    {sector::stacksBridge, sector::custodians, 76, 1063, false},
    {sector::custodians, sector::memoryGate, 52, 1063, false},
    {sector::catalogHall, sector::readingRoom, 52, 1011, false},
    {sector::breach, sector::outerWard, 55, 1140, false},
    {sector::outerWard, sector::shieldWorks, 70, 1153, true},
    {sector::shieldWorks, sector::bellTower, 55, 1166, false},
    {sector::bellTower, sector::drumHall, 25, 1166, false},
    {sector::drumHall, sector::ironChapel, 10, 1179, true},
    {sector::ironChapel, sector::warCouncil, 25, 1192, false},
    {sector::warCouncil, sector::crownVault, 55, 1192, false},
    {sector::crownVault, sector::arsenalWalk, 85, 1192, false},
    {sector::arsenalWalk, sector::innerWard, 100, 1179, true},
    {sector::innerWard, sector::praetorians, 100, 1153, true},
    {sector::praetorians, sector::lastGate, 100, 1127, true},
    {sector::breach, sector::bellTower, 40, 1153, true},
}};

inline constexpr std::size_t previousDoorCount = authoredDoors.size() + sector::authoredCount;
inline constexpr std::size_t shapedDoorCount = previousDoorCount + sector::count - sector::previousCount;
inline constexpr int extraLoopsPerLevel = 5;
inline constexpr std::size_t doorCapacity = shapedDoorCount + 9 * extraLoopsPerLevel;
inline std::vector<Sector> sectors(sector::previousCount);
inline std::vector<Door> doors(previousDoorCount);
inline unsigned campaignSeed = 1;
enum class Difficulty : unsigned { Easy, Normal, Hard, Hell };
inline Difficulty difficulty = Difficulty::Normal;
inline std::array<int, 9> shellBox{};
inline float enemyHealthScale() { return std::array{.72f, 1.f, 1.22f, 1.48f}[static_cast<unsigned>(difficulty)]; }
void setDifficulty(Difficulty skill);
inline std::vector<unsigned> campaignRolls;
enum class StepSurface { Air, Concrete, Metal, Water };

enum class LayoutVersion : unsigned {
    Wings = 9,
    WholeLevel = 10,
    Compound = 11,
    Furnished = 12,
    Compact = 13,
    Shaped = 14,
    Branched = 15,
    VariableHalls = 16,
    HallInteriors = 17,
    Strongholds = 18,
    Pumpworks = 19,
    CastHouse = 20
};
constexpr auto layoutDoorCount(LayoutVersion v) {
    return v >= LayoutVersion::Branched   ? doorCapacity
           : v >= LayoutVersion::Compound ? shapedDoorCount
                                          : previousDoorCount;
}
inline LayoutVersion currentLayout = LayoutVersion::CastHouse;
void generateCampaign(unsigned seed, Difficulty skill, std::span<const unsigned> savedRolls = {},
                      LayoutVersion version = LayoutVersion::CastHouse);

using SectorSet = std::bitset<sector::count>;
inline std::array<SectorSet, sector::count> neighbours{};
inline std::array<std::vector<std::size_t>, sector::count> roomDoors{};
using DoorSet = std::bitset<doorCapacity>;

inline constexpr float floorY = 1.2f;                                               // deck level of every sector
inline constexpr float doorHeight = 3.5f, doorHalfWidth = 1.9f, doorTravel = 3.82f; // metres

// The sector that contains `p`, or the nearest one.
[[nodiscard]] int sectorAt(Vec3 p);
// True for a sector and the sectors behind its doors: what is drawn and lit from inside it.
[[nodiscard]] bool adjoining(int from, int to);
