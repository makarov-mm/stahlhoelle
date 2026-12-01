#pragma once
// What lies about the base to be picked up, and the player's weapons.

#include "Level.h"

#include "../shaders/shared.h"

#include <array>
#include <cstddef>
#include <string_view>

enum class Ammo { Shells, Nails, Rockets, Cells, Count };
enum class Weapon { Shotgun, SuperShotgun, Nailgun, SuperNailgun, GrenadeLauncher, RocketLauncher, Thunderbolt, Count };

enum class Item {
    Health,
    Shells,
    Nails,
    Rockets,
    Cells,
    Armour,
    SuperShotgun,
    Nailgun,
    SuperNailgun,
    GrenadeLauncher,
    RocketLauncher,
    Thunderbolt,
    Keycard,
    Count
};

struct Pickup {
    Item item;
    Vec3 at; // on the floor
};

inline constexpr std::array<Pickup, 151> pickups{{
    {Item::Health, {40.5f, floorY, 2.5f}},
    {Item::Health, {56.9f, floorY + .6f, -7}},
    {Item::Health, {14.5f, floorY, -40}},
    {Item::Health, {47, floorY, -49.5f}},
    {Item::Health, {110, floorY, -9}},
    {Item::Health, {-15.5f, floorY, -36}},
    {Item::Health, {111, floorY, -24.5f}},
    {Item::Health, {111, floorY, 10.5f}},
    {Item::Shells, {36.5f, floorY + 3.15f, -17.5f}}, // on the loft of the loading bay
    {Item::Shells, {61.15f, floorY + 4.2f, 10.1f}},  // between the racks of the reactor gallery
    {Item::Shells, {48.5f, floorY + 1.2f, -29.5f}},  // on the storage platform of the armory
    {Item::Shells, {82.5f, floorY + 3.15f, -17}},    // on the control platform of the hangar
    {Item::Shells, {13.2f, floorY, 4}},
    {Item::Shells, {9, floorY, -47}},
    {Item::Shells, {82, floorY, 21}},
    {Item::Nails, {55.6f, floorY, -42.8f}},
    {Item::Nails, {47, floorY, -19}},
    {Item::Nails, {38, floorY, -45.5f}},
    {Item::Nails, {-15.5f, floorY, -30}},
    {Item::Nails, {81.5f, floorY, -37}},
    {Item::Rockets, {86, floorY, -50.5f}},
    {Item::Rockets, {107, floorY, -24}},
    {Item::Rockets, {82, floorY, 33.5f}},
    {Item::Rockets, {74.5f, floorY, 5}},
    {Item::Armour, {65.4f, floorY + .6f, -7}},
    {Item::Armour, {72.2f, floorY, -28}},
    {Item::Armour, {110.5f, floorY, 33}},
    {Item::SuperShotgun, {34.6f, floorY + 3.15f, -18.6f}}, // on the loft of the loading bay
    {Item::Nailgun, {57, floorY, -42.6f}},                 // in the cage of the armory
    {Item::RocketLauncher, {96.15f, floorY, -48.6f}},      // between the generators
    {Item::Shells, {-1, floorY, -42}},
    {Item::Health, {96, floorY, 34}},
    {Item::Nails, {110.5f, floorY, 25.5f}},
    {Item::Rockets, {96.15f, floorY, -30}},
    {Item::Armour, {-15.5f, floorY, -42}},
    // Laboratory
    {Item::SuperNailgun, {61.15f, floorY, 33.5f}},
    {Item::Health, {45.2f, floorY, 13}},
    {Item::Nails, {77, floorY, 35}},
    {Item::Nails, {45.2f, floorY, 35}},
    {Item::Cells, {70, floorY, 13.2f}},
    {Item::Armour, {52, floorY, 24}},
    // Pump station
    {Item::Thunderbolt, {96.15f, floorY, -78.5f}},
    {Item::Cells, {81.5f, floorY, -79}},
    {Item::Cells, {111, floorY, -55.5f}},
    {Item::Health, {81.5f, floorY, -55.5f}},
    {Item::Rockets, {111, floorY, -79}},
    {Item::Shells, {104, floorY, -67}},
    // Elsewhere
    {Item::GrenadeLauncher, {110.5f, floorY, 2}}, // in the hangar
    {Item::Cells, {81.5f, floorY, -24}},
    {Item::Health, {88.8f, floorY, 38}},
    {Item::Rockets, {108.8f, floorY, 38}},
    {Item::Cells, {88.8f, floorY, 58}},
    {Item::Shells, {-9, floorY, 15}},
    {Item::Shells, {41, floorY, -21}},
    {Item::Shells, {77, floorY, -51}},
    {Item::Nails, {77, floorY, -23}},
    {Item::Shells, {111, floorY, -20}},
    {Item::Nails, {81.5f, floorY, 34}},
    {Item::Shells, {108.8f, floorY, 58}},
    // ---- The foundry ----
    {Item::Shells, {24, floorY, 112}},
    {Item::Health, {42, floorY, 108}},
    {Item::Nails, {46, floorY, 101.6f}},
    {Item::Rockets, {78, floorY, 126.6f}},
    {Item::Health, {62, floorY, 98}},
    {Item::Armour, {78.5f, floorY, 97.5f}},
    {Item::Health, {46, floorY, 137}},
    {Item::Cells, {78, floorY, 138}},
    {Item::Shells, {62, floorY, 131}},
    {Item::Rockets, {114, floorY, 143}},
    {Item::Health, {82, floorY, 158.6f}},
    {Item::Nails, {112, floorY, 126}},
    {Item::Armour, {15.5f, floorY, 155}},
    {Item::Shells, {15.5f, floorY, 137}},
    {Item::Cells, {41, floorY, 158.5f}},
    {Item::Health, {110, floorY, 98}},
    {Item::Cells, {110, floorY, 122}},
    {Item::Rockets, {82, floorY, 122.6f}},
    {Item::Health, {51.6f, floorY, 166}},
    {Item::Rockets, {51.5f, floorY, 186.6f}},
    {Item::Cells, {72.5f, floorY, 186.6f}},
    {Item::Shells, {36.6f, floorY, 122.4f}},
    {Item::Shells, {46, floorY, 126}},
    {Item::Nails, {78, floorY, 162}},
    {Item::Shells, {46, floorY, 162}},
    {Item::Nails, {17.5f, floorY, 150}},
    {Item::Shells, {82, floorY, 98}},
    // Rail yard
    {Item::Shells, {125.5f, floorY, 126}},
    {Item::Nails, {146, floorY, 158}},
    {Item::Health, {118, floorY, 158}},
    {Item::Rockets, {146, floorY, 141}},
    {Item::Cells, {124, floorY, 137}},
    {Item::Armour, {136.5f, floorY, 158}},
    // Coal mine
    {Item::Health, {146, floorY, 122}},
    {Item::Shells, {130, floorY, 94}},
    {Item::Nails, {146, floorY, 106.5f}},
    {Item::Rockets, {114, floorY, 114}},
    {Item::Health, {114, floorY, 106}},
    {Item::Cells, {124, floorY, 94}},
    {Item::Keycard, {115, floorY, 95}},
    // Stables
    {Item::Shells, {16, floorY, 174.5f}},
    {Item::Nails, {48, floorY, 166}},
    {Item::Health, {16, floorY, 185}},
    {Item::Health, {48, floorY, 185}},
    {Item::Rockets, {30, floorY, 189.5f}},
    {Item::Armour, {42, floorY, 189.5f}},
    {Item::Cells, {18, floorY, 189.5f}},
    // ---- The temple ----
    {Item::Shells, {54, floorY, 222}},
    {Item::Health, {74, floorY, 222}},
    {Item::Nails, {42, floorY, 242}},
    {Item::Rockets, {86, floorY, 242}},
    {Item::Health, {42, floorY, 274}},
    {Item::Cells, {86, floorY, 274}},
    {Item::Health, {118, floorY, 246}},
    {Item::Armour, {118, floorY, 270}},
    {Item::Shells, {90, floorY, 246.5f}},
    {Item::Armour, {12, floorY + .4f, 260.6f}},
    {Item::Rockets, {10, floorY, 246}},
    {Item::Cells, {10, floorY, 270}},
    {Item::Health, {90.6f, floorY, 291.6f}},
    {Item::Rockets, {113.4f, floorY, 291.6f}},
    {Item::Cells, {114, floorY, 274}},
    {Item::Nails, {90, floorY, 283}},
    {Item::Health, {50, floorY, 278}},
    {Item::Health, {78, floorY, 278}},
    {Item::Shells, {74, floorY, 238}},
    {Item::Nails, {54, floorY, 238}},
    {Item::Shells, {86, floorY, 262}},
    {Item::Shells, {38, floorY, 274}},
    {Item::Nails, {118, floorY, 262}},
    // Tomb of kings
    {Item::Health, {118, floorY, 280}},
    {Item::Shells, {118, floorY, 288}},
    {Item::Nails, {121.5f, floorY, 273.8f}},
    {Item::Rockets, {121.5f, floorY, 298.2f}},
    {Item::Cells, {138, floorY, 285}},
    {Item::Keycard, {142.6f, floorY + .4f, 286}}, // on the dais of the king
    // Catacombs
    {Item::Shells, {10, floorY, 278}},
    {Item::Health, {46, floorY, 278}},
    {Item::Nails, {46, floorY, 288}},
    {Item::Rockets, {10, floorY, 290}},
    {Item::Health, {10, floorY, 302}},
    {Item::Cells, {46, floorY, 302}},
    {Item::Armour, {30, floorY, 290}},
    // Library
    {Item::Shells, {10, floorY, 306}},
    {Item::Nails, {28, floorY, 321}},
    {Item::Health, {10, floorY, 330}},
    {Item::Health, {46, floorY, 330}},
    {Item::Rockets, {24, floorY, 330}},
    {Item::Cells, {46, floorY, 316}},
    {Item::Armour, {28, floorY, 306}},
    {Item::Shells, {44, floorY, 306}},
    {Item::Keycard, {27.15f, floorY + .4f, -33.4f}}, // on the dais of the command deck
}};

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
inline constexpr float kRocketSpeed = 26, kRocketRadius = 4.5f;                     // m/s, metres
inline constexpr float kBarrelHealth = 50, kBarrelRadius = 4.f, kBarrelDamage = 90; // a barrel takes two shells
inline constexpr float kGrenadeRadius = 3.f;

// Every level has a key, and doors that stay locked until it is found.
struct Lock {
    unsigned doors;                  // one bit per door
    std::string_view found, missing; // what the player is told with the key, and at a locked door
};
inline constexpr std::array<Lock, 3> kLocks{{
    // Both ways into the hangar, and the gateway.
    {1u << 5 | 1u << 8 | 1u << 12, "KEYCARD - THE HANGAR AND THE GATEWAY ARE UNLOCKED", "KEYCARD REQUIRED"},
    // The short cut from the mine to the boiler house, and the stables on the way to the crypt.
    {1u << 25 | 1u << 26, "SILVER KEY - THE STABLES ARE UNLOCKED", "SILVER KEY REQUIRED"},
    // The fire pit, through which the way round to the sanctum leads.
    {1u << 22, "GOLD KEY - THE FIRE PIT IS UNLOCKED", "GOLD KEY REQUIRED"},
}};
// The level ends for whoever steps into the portal of the gateway.
inline constexpr Vec3 kPortal{gpu::kPortalX, floorY + .5f, gpu::kPortalZ};
inline constexpr float kPortalRadius = 2.f;
// The game has three levels: the base, the foundry and the temple. Each ends in the middle of a portal,
// which sets the player down where the next one begins; the last portal ends the game.
inline constexpr int kLevels = 3;
static_assert(kLocks.size() == kLevels);
inline constexpr std::array<Vec3, kLevels> kGoals{{
    kPortal,
    {gpu::kExitX, floorY + .5f, gpu::kExitZ},
    {gpu::kFinalX, floorY + .5f, gpu::kFinalZ},
}};
struct Arrival {
    Vec3 feet;
    float yaw;               // radians; 0 looks north
    std::string_view notice; // what the player is told on arriving
};
inline constexpr std::array<Arrival, kLevels> kArrivals{{
    {{-4.9f, floorY, 13.18f}, .18f, "FIND THE KEYCARD AND REACH THE PORTAL"},
    {{30, floorY, 112}, 1.5708f, "THE FOUNDRY - FIND THE SILVER KEY"},
    {{64, floorY, 226}, 3.14159f, "THE TEMPLE - FIND THE GOLD KEY"},
}};
inline constexpr float kLavaBurn = 12, kLavaEvery = .3f; // health lost in lava, and how often, seconds

// A fallen enemy leaves a backpack with rounds; the oldest one goes when there are too many.
inline constexpr unsigned kPacks = 12;
// With every weapon empty, a shell turns up in the player's pockets this often, seconds.
inline constexpr float kSpareShell = 2.5f;
