#pragma once
// The enemies of the base. They stand guard or walk a beat until they notice the player, then hunt him across
// the sectors and attack each in its own way.

#include "Level.h"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "../shaders/shared.h"

struct Scene;

struct Clip {
    unsigned first, count; // key frames of the model
};

// What an enemy can be seen doing; every act has a clip.
enum class Act { Stand, Walk, Run, Attack, Pain, Death, Count };

// Models are drawn at 30 pictures per second: the loader blends two pictures in between every pair of the
// ten key frames per second that Quake models are animated with.
inline constexpr unsigned kSubFrames = 3;
inline constexpr float kFramesPerSecond = 10;

enum class Strike {
    Bolt,    // a straight shot
    Grenade, // lobbed, and bursts where it lands
    Bite     // at arm's length
};

// What all enemies of one kind have in common.
struct Breed {
    const char *model;                                            // file in assets/models
    std::array<Clip, static_cast<std::size_t>(Act::Count)> clips; // by Act
    float health, walkSpeed, runSpeed;                            // m/s
    float halfWidth, height, eyes;                                // collision box and eye level, metres
    Strike strike;
    float damage;
    float speed;                        // of the projectile, m/s
    std::array<unsigned, 2> release;    // steps of the attack at which it strikes; kNever for none
    std::span<const unsigned> sequence; // key frames of the attack clip in playing order; empty: as they come
    float pause;                        // seconds between attacks

    // Number of the first picture of `act`, counting the pictures of all clips in order.
    [[nodiscard]] constexpr unsigned first(Act act) const {
        unsigned sum = 0;
        for (std::size_t i = 0; i < static_cast<std::size_t>(act); ++i)
            sum += clips[i].count * kSubFrames;
        return sum;
    }
    [[nodiscard]] constexpr unsigned pictures() const { return first(Act::Count); }
    [[nodiscard]] constexpr Clip clip(Act act) const { return clips[static_cast<std::size_t>(act)]; }
};

inline constexpr unsigned kNever = 99;
// The player's own body, which only mirrors show: standing, and running. Both clips repeat.
inline constexpr std::array<Clip, 2> kBodyClips{{{12, 5}, {6, 6}}};
// A guard's burst replays part of the attack clip and releases two bolts.
inline constexpr std::array<unsigned, 14> kBurst{0, 1, 2, 3, 4, 5, 6, 7, 4, 5, 6, 7, 8, 9};

enum class Kind { Enforcer, Dog, Grunt, Knight, Ogre, Fiend, HellKnight, Shambler, Count };

// The clips follow the frame lists of the QuakeC sources: stand, walk, run, attack, pain, death.
// clang-format off
inline constexpr std::array<Breed, static_cast<std::size_t>(Kind::Count)> breeds{{
    // model, clips, health, walk, run, half width, height, eyes, strike, damage, speed, release, sequence, pause
    {"enforcer.mdl", {{{0, 7}, {7, 16}, {23, 8}, {31, 10}, {66, 4}, {41, 14}}}, 80, .8f, 3.8f, .38f, 1.75f, 1.5f, Strike::Bolt, 12, 19, {5, 9}, kBurst, 1.3f},
    {"dog.mdl", {{{69, 9}, {78, 8}, {48, 12}, {0, 8}, {26, 6}, {8, 9}}}, 25, 1.f, 6.2f, .36f, .95f, .6f, Strike::Bite, 8, 0, {3, kNever}, {}, .5f},
    {"soldier.mdl", {{{0, 8}, {90, 24}, {73, 8}, {81, 9}, {40, 6}, {8, 10}}}, 30, .9f, 3.4f, .36f, 1.75f, 1.5f, Strike::Bolt, 7, 34, {4, kNever}, {}, 1.f},
    {"knight.mdl", {{{0, 9}, {53, 14}, {9, 8}, {42, 11}, {28, 3}, {76, 10}}}, 75, 1.f, 4.6f, .4f, 1.8f, 1.5f, Strike::Bite, 14, 0, {6, kNever}, {}, .6f},
    {"ogre.mdl", {{{0, 9}, {9, 16}, {25, 8}, {61, 6}, {67, 5}, {112, 14}}}, 200, .8f, 2.6f, .5f, 2.1f, 1.8f, Strike::Grenade, 35, 14, {2, kNever}, {}, 1.6f},
    {"fiend.mdl", {{{0, 13}, {13, 8}, {21, 6}, {54, 15}, {39, 6}, {45, 9}}}, 180, 1.2f, 6.6f, .5f, 1.6f, 1.2f, Strike::Bite, 22, 0, {9, kNever}, {}, .4f},
    {"hellknight.mdl", {{{0, 9}, {9, 20}, {29, 8}, {155, 11}, {37, 5}, {42, 12}}}, 160, 1.f, 4.2f, .42f, 1.9f, 1.6f, Strike::Bolt, 10, 16, {5, 7}, {}, 1.4f},
    {"shambler.mdl", {{{0, 17}, {17, 12}, {29, 6}, {65, 12}, {77, 6}, {83, 11}}}, 450, 1.f, 3.6f, .75f, 3.3f, 2.6f, Strike::Bolt, 18, 60, {5, 8}, {}, 1.8f},
}};
// clang-format on
[[nodiscard]] constexpr const Breed &breedOf(Kind kind) { return breeds[static_cast<std::size_t>(kind)]; }

// An enemy stands at `post`, or walks between `post` and `beat` if the two differ.
struct Spawn {
    Kind kind;
    Vec3 post, beat;
};

inline constexpr std::array<Spawn, 114> spawns{{
    {Kind::Enforcer, {21, floorY, -14.5f}, {31, floorY, -14.5f}},
    {Kind::Enforcer, {48.5f, floorY + 4.2f, 8.55f}, {73.8f, floorY + 4.2f, 8.55f}}, // along the gallery rail
    {Kind::Enforcer, {29.7f, floorY + .4f, -35.2f}, {29.7f, floorY + .4f, -35.2f}},
    {Kind::Enforcer, {55, floorY, -32.2f}, {63.8f, floorY, -32.2f}},
    {Kind::Enforcer, {88.5f, floorY, -1.5f}, {88.5f, floorY, -12}},
    {Kind::Dog, {29, floorY, 3}, {29, floorY, 3}},
    {Kind::Dog, {58.5f, floorY, -39.5f}, {58.5f, floorY, -39.5f}},
    {Kind::Dog, {95, floorY, 1.5f}, {95, floorY, 1.5f}},
    {Kind::Grunt, {38, floorY, -9}, {38, floorY, -9}},
    {Kind::Grunt, {74, floorY, -17}, {48, floorY, -21.5f}},
    // Barracks
    {Kind::Grunt, {0, floorY, -28}, {-13, floorY, -28}},
    {Kind::Grunt, {-3, floorY, -36}, {-3, floorY, -36}},
    {Kind::Grunt, {-13.5f, floorY, -44.5f}, {0, floorY, -44.5f}},
    {Kind::Knight, {-9, floorY, -36}, {-9, floorY, -36}},
    // Generator hall
    {Kind::Ogre, {96.15f, floorY, -44}, {96.15f, floorY, -44}},
    {Kind::Grunt, {84, floorY, -26}, {108, floorY, -26}},
    {Kind::Enforcer, {106, floorY, -49}, {86, floorY, -49}},
    // Cargo depot
    {Kind::Knight, {96, floorY, 22}, {96, floorY, 22}},
    {Kind::Knight, {84, floorY, 32.5f}, {108, floorY, 32.5f}},
    {Kind::Dog, {108, floorY, 14}, {108, floorY, 14}},
    {Kind::Ogre, {85, floorY, 14}, {85, floorY, 14}},
    // Laboratory
    {Kind::Fiend, {55, floorY, 29}, {55, floorY, 29}},
    {Kind::Fiend, {73.5f, floorY, 31}, {73.5f, floorY, 15}},
    {Kind::Grunt, {50, floorY, 15.5f}, {70, floorY, 15.5f}},
    {Kind::HellKnight, {61.15f, floorY, 27}, {61.15f, floorY, 27}},
    // Pump station
    {Kind::HellKnight, {86, floorY, -67}, {106, floorY, -67}},
    {Kind::Ogre, {96.15f, floorY, -74}, {96.15f, floorY, -74}},
    {Kind::Grunt, {84, floorY, -57}, {108, floorY, -57}},
    {Kind::Fiend, {109, floorY, -77}, {109, floorY, -77}},
    // Gateway
    {Kind::Shambler, {98.8f, floorY, 45}, {98.8f, floorY, 45}},
    {Kind::HellKnight, {90, floorY, 55}, {90, floorY, 55}},
    {Kind::HellKnight, {107.6f, floorY, 55}, {107.6f, floorY, 55}},
    // ---- The foundry: cellar ----
    {Kind::Knight, {38, floorY, 108}, {38, floorY, 108}},
    {Kind::Knight, {38, floorY, 116}, {38, floorY, 116}},
    {Kind::Dog, {34, floorY, 120.5f}, {34, floorY, 120.5f}},
    // Warehouse
    {Kind::Grunt, {50, floorY, 115.5f}, {74, floorY, 108.5f}},
    {Kind::Grunt, {60, floorY, 101.4f}, {74, floorY, 101.4f}},
    {Kind::Ogre, {70, floorY, 121}, {70, floorY, 121}},
    {Kind::Enforcer, {64, floorY, 119}, {64, floorY, 104}},
    // Courtyard
    {Kind::Fiend, {56, floorY, 158}, {56, floorY, 158}},
    {Kind::Fiend, {70, floorY, 135}, {70, floorY, 135}},
    {Kind::Dog, {48, floorY, 141}, {48, floorY, 141}},
    {Kind::Dog, {76, floorY, 150}, {76, floorY, 150}},
    {Kind::HellKnight, {62, floorY, 152}, {62, floorY, 152}},
    // Foundry
    {Kind::Ogre, {92, floorY, 150}, {92, floorY, 150}},
    {Kind::HellKnight, {88, floorY, 129}, {88, floorY, 129}},
    {Kind::HellKnight, {103, floorY, 139}, {103, floorY, 147}},
    {Kind::Grunt, {84, floorY, 152}, {84, floorY, 138}},
    // Workshop
    {Kind::Knight, {27, floorY, 146}, {27, floorY, 146}},
    {Kind::Grunt, {38, floorY, 140}, {38, floorY, 152}},
    {Kind::Grunt, {18, floorY, 138}, {36, floorY, 138}},
    // Boiler house
    {Kind::Enforcer, {84, floorY, 109}, {102, floorY, 109}},
    {Kind::Enforcer, {108, floorY, 121.5f}, {88, floorY, 121.5f}},
    {Kind::Fiend, {108, floorY, 99}, {108, floorY, 99}},
    // Crypt
    {Kind::Shambler, {62, floorY, 173.5f}, {62, floorY, 173.5f}},
    {Kind::HellKnight, {56.5f, floorY, 170.5f}, {56.5f, floorY, 170.5f}},
    {Kind::HellKnight, {67.5f, floorY, 170.5f}, {67.5f, floorY, 170.5f}},
    // Rail yard
    {Kind::Ogre, {136.5f, floorY, 143}, {136.5f, floorY, 143}},
    {Kind::Grunt, {124, floorY, 139}, {124, floorY, 150}},
    {Kind::Grunt, {136.5f, floorY, 131}, {136.5f, floorY, 155}},
    {Kind::Enforcer, {145, floorY, 139}, {145, floorY, 139}},
    {Kind::Fiend, {128, floorY, 128}, {128, floorY, 128}},
    {Kind::Dog, {119, floorY, 147}, {119, floorY, 147}},
    // Coal mine
    {Kind::Knight, {130, floorY, 118}, {130, floorY, 118}},
    {Kind::Knight, {134, floorY, 112}, {134, floorY, 112}},
    {Kind::Dog, {140, floorY, 110}, {140, floorY, 110}},
    {Kind::Dog, {120, floorY, 119}, {120, floorY, 119}},
    {Kind::Fiend, {135, floorY, 96.5f}, {135, floorY, 96.5f}},
    {Kind::HellKnight, {117, floorY, 100}, {117, floorY, 100}},
    {Kind::Ogre, {142, floorY, 99}, {142, floorY, 99}},
    // Stables
    {Kind::Dog, {26, floorY, 174}, {26, floorY, 174}},
    {Kind::Dog, {33, floorY, 181}, {33, floorY, 181}},
    {Kind::Dog, {44, floorY, 174}, {44, floorY, 174}},
    {Kind::Knight, {22, floorY, 186}, {46, floorY, 186}},
    {Kind::Knight, {38, floorY, 170}, {38, floorY, 170}},
    {Kind::Ogre, {30, floorY, 180}, {30, floorY, 180}},
    // ---- The temple: antechamber ----
    {Kind::Knight, {58, floorY, 236}, {58, floorY, 236}},
    {Kind::Knight, {70, floorY, 236}, {70, floorY, 236}},
    // Hall of pillars
    {Kind::HellKnight, {46, floorY, 250}, {46, floorY, 268}},
    {Kind::HellKnight, {82, floorY, 268}, {82, floorY, 250}},
    {Kind::Fiend, {64, floorY, 262}, {64, floorY, 262}},
    {Kind::Ogre, {64, floorY, 270}, {64, floorY, 270}},
    {Kind::Grunt, {58, floorY, 246}, {70, floorY, 246}},
    // Atrium
    {Kind::Fiend, {110, floorY, 249}, {110, floorY, 249}},
    {Kind::Ogre, {114, floorY, 266}, {114, floorY, 266}},
    {Kind::Dog, {95, floorY, 248}, {95, floorY, 248}},
    {Kind::Dog, {95, floorY, 268}, {95, floorY, 268}},
    // Fire pit
    {Kind::HellKnight, {12.2f, floorY + .4f, 258}, {12.2f, floorY + .4f, 258}},
    {Kind::Knight, {36, floorY, 248}, {36, floorY, 248}},
    {Kind::Knight, {36, floorY, 268}, {36, floorY, 268}},
    {Kind::Ogre, {24, floorY, 247}, {24, floorY, 247}},
    // Treasury
    {Kind::Knight, {96, floorY, 290}, {96, floorY, 290}},
    {Kind::Knight, {110, floorY, 290}, {110, floorY, 290}},
    {Kind::Fiend, {102, floorY, 283}, {102, floorY, 283}},
    // Sanctum
    {Kind::Shambler, {64, floorY, 291}, {64, floorY, 291}},
    {Kind::HellKnight, {54, floorY, 284}, {54, floorY, 284}},
    {Kind::HellKnight, {74, floorY, 284}, {74, floorY, 284}},
    {Kind::Fiend, {64, floorY, 283}, {64, floorY, 283}},
    // Tomb of kings
    {Kind::Shambler, {136.5f, floorY, 286}, {136.5f, floorY, 286}},
    {Kind::HellKnight, {127, floorY, 281.5f}, {127, floorY, 281.5f}},
    {Kind::HellKnight, {127, floorY, 290.5f}, {127, floorY, 290.5f}},
    {Kind::Knight, {133.2f, floorY, 281}, {133.2f, floorY, 291}},
    // Catacombs
    {Kind::Knight, {36, floorY, 280}, {12, floorY, 280}},
    {Kind::Knight, {44, floorY, 282.5f}, {44, floorY, 282.5f}},
    {Kind::Fiend, {40, floorY, 290}, {40, floorY, 290}},
    {Kind::HellKnight, {16, floorY, 290.5f}, {16, floorY, 290.5f}},
    {Kind::Fiend, {40, floorY, 299.8f}, {40, floorY, 299.8f}},
    {Kind::Knight, {12, floorY, 299.5f}, {12, floorY, 299.5f}},
    // Library
    {Kind::Enforcer, {44, floorY, 312.6f}, {12, floorY, 312.6f}},
    {Kind::HellKnight, {28, floorY, 318}, {28, floorY, 318}},
    {Kind::Ogre, {28, floorY, 323.6f}, {28, floorY, 323.6f}},
    {Kind::Grunt, {46.4f, floorY, 316}, {46.4f, floorY, 329}},
    {Kind::Knight, {9.6f, floorY, 320}, {9.6f, floorY, 320}},
    {Kind::Fiend, {17, floorY, 318}, {17, floorY, 318}},
}};

// What a tick or a shot did, for the sound and for the player.
struct Combat {
    struct Fall {
        Kind kind;
        Vec3 at;
    };
    unsigned lasers{}, shots{}, bites{}, pains{}, deaths{}, alerts{}, blasts{};
    float damage{};             // dealt to the player
    std::vector<Vec3> grenades; // where grenades have landed
    std::vector<Fall> falls;    // who has fallen, and where
};

class Garrison {
  public:
    // Advances every enemy and projectile by `dt`; `player` is where the player's feet are.
    void tick(Scene &scene, Vec3 player, float dt, Combat &combat);
    // Wounds the enemy that a shot from `eye` meets within `reach`; false if it meets none.
    bool shoot(Scene &scene, Vec3 eye, Vec3 direction, float reach, float damage, Combat &combat);
    // Distance at which the ray meets an enemy, or `limit`.
    [[nodiscard]] float nearest(const Scene &scene, Vec3 origin, Vec3 direction, float limit) const;
    // Wounds everybody within `radius` of an explosion, the more the nearer.
    void blast(Vec3 centre, float radius, float damage, Combat &combat);
    // True if an enemy on the hunt stands within `distance` of `door`.
    [[nodiscard]] bool hunting(const Door &door, float distance) const;
    // Adds the glow of the projectiles in flight.
    void glow(std::vector<gpu::Lamp> &lamps) const;
    [[nodiscard]] unsigned fallen() const;
    // How many of the enemies of a level have fallen, and how many it has.
    struct Tally {
        unsigned fallen, all;
    };
    [[nodiscard]] Tally tally(int level) const;
    // Where the enemies that are on their feet stand, for whatever they may push aside.
    struct Body {
        Vec3 feet;
        float radius, height;
    };
    [[nodiscard]] std::vector<Body> standing() const;

  private:
    enum class Mode { Duty, Hunt, Attack, Pain, Dying, Dead };
    [[nodiscard]] static bool alive(Mode mode) { return mode != Mode::Dying && mode != Mode::Dead; }
    struct Enemy {
        Mode mode = Mode::Duty;
        Vec3 position;
        float yaw{};
        unsigned picture{};
        bool placed{}, outbound = true, moving{}, aware{};
        float clock{};    // seconds into the current clip
        float rest{};     // seconds left to stand at the end of the beat
        float cooldown{}; // seconds until the next attack
        float replan{};   // seconds until the route is looked up again
        float health{};
        unsigned strikes{}; // of the current attack
        std::vector<Vec3> way;
    };
    struct Projectile {
        Vec3 position, velocity;
        float life{}; // seconds left; not flying at zero
        float damage{};
        bool grenade{};
    };
    void duty(std::size_t i, Vec3 player, float dt);
    void hunt(const Scene &, std::size_t i, Vec3 player, bool sees, float dt);
    void attack(std::size_t i, Vec3 player, float dt, Combat &);
    void wound(std::size_t i, float damage, Combat &);
    // Moves enemy `i` towards `goal` unless the player or another enemy is in the way; true if it moved.
    bool advance(std::size_t i, Vec3 goal, float speed, Vec3 player, float dt);

    std::array<Enemy, spawns.size()> enemies_{};
    std::array<Projectile, 8> projectiles_{};
};
