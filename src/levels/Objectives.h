#pragma once
#include "levels/Level.h"
#include "shaders/shared.h"

// Every level has a key, and doors that stay locked until it is found.
struct Lock {
    DoorSet doors;                   // one bit per door
    std::string_view found, missing; // what the player is told with the key, and at a locked door
};
inline constexpr std::array<Lock, kLevels> originalLocks{{
    // Both ways into the hangar, and the gateway.
    {1u << 5 | 1u << 8 | 1u << 12, "KEYCARD - THE HANGAR AND THE GATEWAY ARE UNLOCKED", "KEYCARD REQUIRED"},
    // The short cut from the mine to the boiler house, and the stables on the way to the crypt.
    {1u << 25 | 1u << 26, "SILVER KEY - THE STABLES ARE UNLOCKED", "SILVER KEY REQUIRED"},
    // The fire pit, through which the way round to the sanctum leads.
    {1u << 22, "GOLD KEY - THE FIRE PIT IS UNLOCKED", "GOLD KEY REQUIRED"},
    // The drill hall, from the ice field and from the crevasse.
    {1ull << 36 | 1ull << 37, "KEYCARD - THE DRILL HALL IS UNLOCKED", "KEYCARD REQUIRED"},
    // The engine room, from the concourse and from the observatory.
    {1ull << 43 | 1ull << 44, "KEYCARD - THE ENGINE ROOM IS UNLOCKED", "KEYCARD REQUIRED"},
    // The cathedral, from the plain and from the forge.
    {1ull << 49 | 1ull << 50, "GOLD KEY - THE CATHEDRAL IS UNLOCKED", "GOLD KEY REQUIRED"},
    {DoorSet{}.set(90).set(94), "VAULT KEY - ACCESS GRANTED", "VAULT KEY REQUIRED"},
    {DoorSet{}.set(102).set(106), "VAULT KEY - ACCESS GRANTED", "VAULT KEY REQUIRED"},
    {DoorSet{}.set(114).set(118), "VAULT KEY - ACCESS GRANTED", "VAULT KEY REQUIRED"},
}};
// The level ends for whoever steps into the portal of the gateway.
inline constexpr Vec3 kPortal{gpu::kPortalX, floorY + .5f, gpu::kPortalZ};
inline constexpr float kPortalRadius = 2.f;

inline auto kLocks = originalLocks;
inline constexpr std::array<Vec3, kLevels> originalGoals{{
    kPortal,
    {gpu::kExitX, floorY + .5f, gpu::kExitZ},
    {gpu::kFinalX, floorY + .5f, gpu::kFinalZ},
    {gpu::kFinalX, floorY + .5f, gpu::kGlacierRiftZ},
    {gpu::kFinalX, floorY + .5f, gpu::kOrbitalRiftZ},
    {gpu::kFinalX, floorY + .5f, gpu::kInfernoRiftZ},
    {118, floorY, 852},
    {40, floorY, 1063},
    {100, floorY, 1114},
}};
inline auto kGoals = originalGoals;
struct Arrival {
    Vec3 feet;
    float yaw;               // radians; 0 looks north
    std::string_view notice; // what the player is told on arriving
};
inline constexpr std::array<Arrival, kLevels> kArrivals{{
    {{-4.9f, floorY, 13.18f}, .18f, "FIND THE KEYCARD AND REACH THE PORTAL"},
    {{30, floorY, 112}, 1.5708f, "THE FOUNDRY - FIND THE SILVER KEY"},
    {{64, floorY, 226}, 3.14159f, "THE TEMPLE - FIND THE GOLD KEY"},
    {{64, floorY, 366}, 3.14159f, "THE GLACIER - FIND THE KEYCARD"},
    {{64, floorY, 526}, 3.14159f, "THE ORBITAL - FIND THE KEYCARD"},
    {{64, floorY, 676}, 3.14159f, "THE INFERNO - FIND THE GOLD KEY"},
    {{40, floorY, 852}, 1.5708f, "THE RESERVOIR - FIND THE VAULT KEY"},
    {{40, floorY, 985}, 1.5708f, "THE ARCHIVE - FIND THE VAULT KEY"},
    {{40, floorY, 1140}, 1.5708f, "THE CITADEL - FIND THE VAULT KEY"},
}};

struct PortalEncounter {
    int approach, chamber;
};
inline constexpr std::array<PortalEncounter, kLevels> encounters{{
    {sector::depot, sector::gateway},
    {sector::stables, sector::crypt},
    {sector::library, sector::sanctum},
    {sector::drillhall, sector::icevault},
    {sector::engine, sector::jumpgate},
    {sector::cathedral, sector::throne},
    {sector::penstock, sector::outfall},
    {sector::custodians, sector::memoryGate},
    {sector::praetorians, sector::lastGate},
}};
