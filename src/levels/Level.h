#pragma once
// Floor plan of the base: sectors joined by sliding doors.

#include "core/Vec3.h"
#include "levels/LevelId.h"

#include <algorithm>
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

    [[nodiscard]] constexpr Vec3 centre() const {
        const float mid = (lo + hi) * .5f;
        return alongX ? Vec3{mid, 0, plane} : Vec3{plane, 0, mid};
    }

    [[nodiscard]] constexpr Vec3 normal() const {
        return alongX ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    }
};

inline constexpr float floorY = 1.2f;
inline constexpr float storeyPitch = 10.4f;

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
    float base = floorY; // walkable floor of this sector
    int storey = 0; // building floor layer (-1, 0, 1, 2)
    bool stairwell = false; // vertical stairwell core connecting storey and storey + 1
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
    groundCount = previousCount + kLevels * extraPerLevel,
    stairsPerLevel = 3,
    count = groundCount + kLevels * stairsPerLevel
};
}

// A sliding door in the wall between sectors `a` and `b`, centred on (x, z).
inline constexpr float doorHeight = 3.5f, doorHalfWidth = 1.9f, doorTravel = 3.82f; // metres

struct Door {
    int a, b;
    float x, z;
    bool alongX; // the panel spans X in a wall of constant Z; otherwise it spans Z

    float base = floorY;
    // Horizontal distance from `p` to the opening.
    [[nodiscard]] float distance(Vec3 p) const;
};

inline constexpr std::size_t authoredDoorCount = 119;
inline constexpr std::size_t previousDoorCount = authoredDoorCount + sector::authoredCount;
inline constexpr std::size_t shapedDoorCount = previousDoorCount + sector::groundCount - sector::previousCount;
inline constexpr int extraLoopsPerLevel = 5;
inline constexpr std::size_t groundDoorCount = shapedDoorCount + kLevels * extraLoopsPerLevel;
inline constexpr std::size_t doorsPerStairwell = 1;
inline constexpr std::size_t doorCapacity = groundDoorCount + kLevels * sector::stairsPerLevel * doorsPerStairwell;
inline std::vector<Sector> sectors(sector::previousCount);
inline std::vector<Door> doors(previousDoorCount);
inline unsigned campaignSeed = 1;
enum class Difficulty : unsigned { Easy, Normal, Hard, Hell };
inline Difficulty difficulty = Difficulty::Normal;
inline std::array<int, kLevels> shellBox{};
inline float enemyHealthScale() { return std::array{.72f, 1.f, 1.22f, 1.48f}[static_cast<unsigned>(difficulty)]; }
struct Scene;
void setDifficulty(Difficulty skill, const Scene *scene = nullptr);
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
    CastHouse = 20,
    Storeys = 21,
    StairPatrols = 22
};
constexpr auto layoutDoorCount(LayoutVersion v) {
    return v >= LayoutVersion::Storeys  ? doorCapacity
           : v >= LayoutVersion::Branched ? groundDoorCount
           : v >= LayoutVersion::Compound ? shapedDoorCount
                                          : previousDoorCount;
}
inline constexpr LayoutVersion kLatestLayout = LayoutVersion::StairPatrols;
inline LayoutVersion currentLayout = kLatestLayout;
void generateCampaign(unsigned seed, Difficulty skill, std::span<const unsigned> savedRolls = {},
                      LayoutVersion version = kLatestLayout);

using SectorSet = std::bitset<sector::count>;
inline std::array<SectorSet, sector::count> neighbours{};
inline std::array<std::vector<std::size_t>, sector::count> roomDoors{};
using DoorSet = std::bitset<doorCapacity>;


// The sector that contains `p`, or the nearest one.
[[nodiscard]] int sectorAt(Vec3 p);
// True for a sector and the sectors behind its doors: what is drawn and lit from inside it.
[[nodiscard]] bool adjoining(int from, int to);
