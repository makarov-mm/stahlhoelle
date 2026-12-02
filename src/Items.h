#pragma once
// What lies about the base to be picked up, and the player's weapons.

#include "Population.h"

#include "../shaders/shared.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

enum class Ammo { Shells, Nails, Rockets, Cells, Count };
enum class Weapon {
    Axe,
    Shotgun,
    SuperShotgun,
    Nailgun,
    SuperNailgun,
    GrenadeLauncher,
    RocketLauncher,
    Thunderbolt,
    Count
};

// What picking something up sounds like.
inline constexpr std::array weaponItems{Item::Shotgun,      Item::SuperShotgun,    Item::Nailgun,
                                        Item::SuperNailgun, Item::GrenadeLauncher, Item::RocketLauncher,
                                        Item::Thunderbolt};
inline std::size_t collectibleCount() {
    return weaponItems.size() + std::ranges::count_if(pickups, [](const Pickup &p) {
               return std::ranges::find(weaponItems, p.item) == weaponItems.end();
           });
}
enum class Take { Health, Armour, Ammo, Weapon, Key, Ward };

inline constexpr int kHealthKit = 25, kArmourSuit = 100, kMaxHealth = 100;
inline constexpr float kArmourShare = .6f; // of every wound that armour takes

// One box of each kind of ammunition, and the most that can be carried.
struct Supply {
    std::string_view name;
    int box, most;
};
inline constexpr std::array<Supply, static_cast<std::size_t>(Ammo::Count)> supplies{{
    {"SHELLS", 20, 100},
    {"NAILS", 50, 200},
    {"ROCKETS", 5, 50},
    {"CELLS", 24, 120},
}};

enum class Fire {
    Melee,
    Ray,     // one shot along the sight line
    TwinRay, // two, slightly apart
    Grenade, // a grenade that bounces and bursts after a while, or on an enemy
    Rocket,  // a rocket that bursts where it lands
    Beam     // lightning for as long as the trigger is held
};

// The pictures of a weapon are numbered from a multiple of this, so that one placement can show any of them.
inline constexpr unsigned kGunPictures = 64;

struct Gun {
    std::string_view name;
    const char *model;  // file in assets/models
    unsigned frames;    // key frames: at rest, then the shot
    float reload;       // seconds between shots
    float damage, kick; // health; radians of recoil
    bool automatic;     // fires for as long as the trigger is held
    Ammo ammo;
    int perShot;
    Fire fire;
};
inline constexpr std::array<Gun, static_cast<std::size_t>(Weapon::Count)> guns{{
    {"AXE", "v_axe.mdl", 6, .48f, 16, .015f, false, Ammo::Shells, 0, Fire::Melee},
    {"SHOTGUN", "shotgun.mdl", 7, .7f, 28, .045f, false, Ammo::Shells, 1, Fire::Ray},
    {"SUPER SHOTGUN", "supershotgun.mdl", 7, .9f, 30, .08f, false, Ammo::Shells, 2, Fire::TwinRay},
    {"NAILGUN", "nailgun.mdl", 9, .1f, 9, .008f, true, Ammo::Nails, 1, Fire::Ray},
    {"SUPER NAILGUN", "supernailgun.mdl", 9, .1f, 18, .012f, true, Ammo::Nails, 2, Fire::Ray},
    {"GRENADE LAUNCHER", "grenadelauncher.mdl", 7, .6f, 100, .05f, false, Ammo::Rockets, 1, Fire::Grenade},
    {"ROCKET LAUNCHER", "rocketlauncher.mdl", 7, .85f, 110, .06f, false, Ammo::Rockets, 1, Fire::Rocket},
    {"THUNDERBOLT", "thunderbolt.mdl", 5, .1f, 30, .004f, true, Ammo::Cells, 1, Fire::Beam},
}};
[[nodiscard]] constexpr const Gun &gunOf(Weapon weapon) { return guns[static_cast<std::size_t>(weapon)]; }
static_assert(guns.size() == gpu::kWeapons);

inline constexpr float kGrenadeSpeed = 15, kGrenadeFuse = 2.5f, kBeamReach = 22;    // m/s, seconds, metres
inline constexpr float kRocketSpeed = 26, kRocketRadius = 4.f;                      // m/s, metres
inline constexpr float kBarrelHealth = 50, kBarrelRadius = 3.6f, kBarrelDamage = 90; // a barrel takes two shells
inline constexpr float kGrenadeRadius = 2.7f;

// Every level has a key, and doors that stay locked until it is found.
struct Lock {
    DoorSet doors;                   // one bit per door
    std::string_view found, missing; // what the player is told with the key, and at a locked door
};
inline constexpr std::array<Lock, 9> originalLocks{{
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
inline constexpr int kLevels = 9;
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
inline constexpr float kLavaBurn = 12, kLavaEvery = .3f; // health lost in lava, and how often, seconds

// A fallen enemy leaves a backpack with rounds; the oldest one goes when there are too many.
inline constexpr unsigned kPacks = 12;
// With every weapon empty, a shell turns up in the player's pockets this often, seconds.
inline constexpr float kSpareShell = 2.5f;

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
