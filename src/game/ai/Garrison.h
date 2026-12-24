#pragma once
// The enemies of the base. They stand guard or walk a beat until they notice the player, then hunt him across
// the sectors and attack each in its own way.

#include "game/Wound.h"
#include "levels/Population.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "shaders/shared.h"

struct Scene;
struct Placement;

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

// The clips by key frame: stand, walk, run, attack, pain, death. tools/forge poses the models to match.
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
    {"shalrath.mdl", {{{35, 12}, {23, 12}, {47, 8}, {0, 11}, {11, 5}, {16, 7}}}, 360, .8f, 2.8f, .65f, 1.9f, 1.5f, Strike::Bolt, 26, 13, {7, kNever}, {}, 1.5f},
    {"wizard.mdl", {{{0,15},{15,14},{15,14},{29,13},{42,4},{46,8}}}, 95,.9f,3.8f,.42f,2.f,1.6f,Strike::Bolt,12,17,{5,9},{},1.7f},
    {"zombie.mdl", {{{0,15},{15,19},{34,18},{52,13},{91,12},{162,10}}}, 115,.65f,2.1f,.42f,1.6f,1.25f,Strike::Bolt,13,12,{10,kNever},{},1.4f},
    {"tarbaby.mdl", {{{71,12},{0,12},{25,12},{50,6},{56,4},{61,10}}}, 85,1.2f,5.5f,.38f,1.f,.7f,Strike::Bite,12,0,{3,kNever},{},.65f},
    {"fish.mdl", {{{39,18},{39,18},{39,18},{0,18},{57,9},{18,21}}}, 24,.8f,2.1f,.31f,.65f,.4f,Strike::Bite,5,0,{5,12},{},.9f},
    {"boss.mdl", {{{17,12},{17,12},{17,12},{57,23},{80,10},{48,9}}}, 820,0,0,2.2f,5.6f,4.4f,Strike::Bolt,28,13,{7,17},{},1.6f},
    {"oldone.mdl", {{{0,24},{0,24},{0,24},{67,15},{82,8},{54,13}}}, 720,0,0,1.9f,4.6f,3.8f,Strike::Bolt,23,17,{5,11},{},1.4f},
}};
// clang-format on
[[nodiscard]] constexpr const Breed &breedOf(Kind kind) { return breeds[static_cast<std::size_t>(kind)]; }

// Animated bio-engineered incubator mutants (A-07 brute, A-08 feral ghoul & A-09 chimera hound) that leap from shattered capsules.
inline constexpr Clip kSpecimenLeapClip{50, 6};
inline constexpr std::array<Clip, 7> kSpecimenClips{{
    {0, 8}, {8, 10}, {18, 8}, {26, 10}, {36, 5}, {41, 9}, kSpecimenLeapClip,
}};
// clang-format off
inline constexpr unsigned kCrawler = 3; // one-based specimen ID in the save file
inline constexpr std::array<Breed, 3> kSpecimenBreeds{{
    {"specimen_a07_combat.mdl", {{{0, 8}, {8, 10}, {18, 8}, {26, 10}, {36, 5}, {41, 9}}}, 285, 1.4f, 5.8f, .40f, 1.82f, 1.52f, Strike::Bite, 16, 0, {4, kNever}, {}, .52f},
    {"specimen_a08_combat.mdl", {{{0, 8}, {8, 10}, {18, 8}, {26, 10}, {36, 5}, {41, 9}}}, 165, 1.6f, 6.5f, .35f, 1.05f, .75f, Strike::Bite, 10, 0, {4, kNever}, {}, .44f},
    {"specimen_a09_combat.mdl", {{{0, 8}, {8, 10}, {18, 8}, {26, 10}, {36, 5}, {41, 9}}}, 195, 1.7f, 6.1f, .43f, .84f, .54f, Strike::Bite, 8, 0, {4, kNever}, {}, .75f},
}};
// clang-format on
inline constexpr auto &kCrawlerBreed = kSpecimenBreeds[kCrawler - 1];
[[nodiscard]] constexpr const Breed &patrolBreed(const Spawn &spawn) {
    return spawn.crawler ? kCrawlerBreed : breedOf(spawn.kind);
}
inline constexpr unsigned kSpecimenPictures = kSpecimenBreeds[0].pictures() + kSpecimenLeapClip.count * kSubFrames;
[[nodiscard]] constexpr unsigned specimenPictureBase(Kind original, unsigned pod) {
    return breedOf(original).pictures() + pod * kSpecimenPictures;
}

// Shared by the release event and the campaign supply budget.
struct SpecimenProfile {
    unsigned variant; // one-based
    float health;
};
[[nodiscard]] SpecimenProfile specimenProfile(int room, bool mature);

// Something that can be heard in a fight.
enum class Noise { Attack, Pain, Death, Alert, Blast, Bounce, Ricochet, Breach, Count };

// What a tick or a shot did, for the sound and for the player.
struct Combat {
    struct Fall {
        Kind kind;
        Vec3 at;
    };
    struct Heard {
        Noise noise;
        Vec3 at;
        Kind kind{}; // whose voice it is, if an enemy's
        int voice = -1;
    };
    struct Step {
        Vec3 at;
        bool heavy{};
    };
    struct BlastWound {
        Vec3 at;
        WoundFluid fluid;
    };
    struct Grenade {
        Vec3 at;
        float damage;
    };
    float damage{};                 // dealt to the player
    bool struck{}, felled{};        // whether the player has wounded somebody, and killed somebody
    bool scalded{};                 // some of it by hot metal
    std::optional<Vec3> damageFrom; // world-space origin of directional damage, if any
    std::vector<Heard> heard;       // what made a noise, and where
    std::vector<Step> steps;        // where enemies have set their feet
    std::vector<BlastWound> blastWounds;
    std::vector<Grenade> grenades; // where grenades have landed
    std::vector<Fall> falls;       // who has fallen, and where
};

class Garrison {
  public:
    struct SavedSpecimen {
        int slot = -1;
        unsigned variant = 1;
        float leap{};
        Vec3 leapFrom{};
    };
    // A wave reuses this level's preloaded model slots and leaves all other patrols dormant.
    bool releaseSpecimen(Scene &, int podRoom, Vec3 podCentre, Vec3 podForward, Vec3 podLanding, bool mature, Combat &);
    [[nodiscard]] std::vector<SavedSpecimen> activeSpecimens() const;
    bool restoreSpecimens(std::span<const SavedSpecimen> list);
    unsigned wave(Scene &, Vec3 player, int level, unsigned number, bool bossRush);
    [[nodiscard]] unsigned remaining(int level) const;
    [[nodiscard]] float bossHealth() const { return boss_ ? std::max(0.f, enemies_[*boss_].health / bossMax_) : 0.f; }
    float healthFactor = 1.f;
    float sightFactor = 1.f;
    float noiseTime{};
    // Advances every enemy and projectile by `dt`; `player` is where the player's feet are.
    void tick(Scene &scene, Vec3 player, float dt, Combat &combat);
    // Returns the fluid of the wounded enemy, or no value on a miss.
    std::optional<WoundFluid> shoot(Scene &scene, Vec3 eye, Vec3 direction, float reach, float damage, Combat &combat);
    // A round has already travelled this far. Nearby mobile enemies can react to its passage.
    void reactToShot(const Scene &, Vec3 origin, Vec3 direction, float distance);
    // Distance at which the ray meets an enemy, or `limit`.
    [[nodiscard]] float nearest(const Scene &scene, Vec3 origin, Vec3 direction, float limit) const;
    // Wounds everybody within `radius` of an explosion, the more the nearer.
    void blast(Vec3 centre, float radius, float damage, Combat &combat);
    // True if an enemy on the hunt stands within `distance` of `door`.
    [[nodiscard]] bool hunting(const Door &door, float distance) const;
    // Adds the glow of the projectiles in flight.
    void glow(std::vector<gpu::Lamp> &lamps) const;
    [[nodiscard]] unsigned fallen() const;
    [[nodiscard]] unsigned guardsLeft(int level) const;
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
    void appendStanding(int level, std::vector<Body> &bodies) const;

  private:
    friend class Checkpoint;
    enum class Mode { Duty, Hunt, Attack, Pain, Dying, Dead, Evade, Traverse };
    [[nodiscard]] static bool alive(Mode mode) { return mode != Mode::Dying && mode != Mode::Dead; }
    struct Enemy {
        Mode mode = Mode::Duty;
        Vec3 position;
        float yaw{};
        unsigned picture{};
        bool placed{}, outbound = true, moving{}, aware{};
        float clock{};    // seconds into the current clip
        float rest{};     // rest on patrol, or recovery before another evasive step in combat
        float cooldown{}; // seconds until the next attack
        float replan{};   // seconds until the route is looked up again
        float health{};
        float struck{};     // seconds left of the start that a wound gives the body
        float shaken{};     // damage since the body last gave way to it
        float braced{};     // seconds for which only a heavy blow can stop it again
        float tread{};      // metres since its last step
        unsigned strikes{}; // of the current attack
        unsigned specimen{}; // 0: patrol breed, 1: A-07, 2: A-08, 3: A-09
        float leap{};        // seconds remaining in capsule-breach leap arc
        Vec3 leapFrom{};
        std::vector<Vec3> way;
    };

    [[nodiscard]] const Breed &activeBreed(std::size_t i) const {
        return enemies_[i].specimen ? kSpecimenBreeds[enemies_[i].specimen - 1] : breedOf(spawns[i].kind);
    }

    [[nodiscard]] unsigned pictureBase(std::size_t i) const {
        return enemies_[i].specimen ? specimenPictureBase(spawns[i].kind, enemies_[i].specimen - 1) : 0u;
    }

    [[nodiscard]] int voiceOf(std::size_t i) const {
        if (enemies_[i].specimen == kCrawler)
            return 16; // Shares the juvenile call set.
        return enemies_[i].specimen ? 14 + static_cast<int>(enemies_[i].specimen) : static_cast<int>(spawns[i].kind);
    }

    struct Projectile {
        Vec3 position, velocity;
        float life{}; // seconds left; not flying at zero
        float damage{};
        bool grenade{};
        Kind owner{};
    };

    void duty(const Scene &, std::size_t i, Vec3 player, float dt);
    void hunt(const Scene &, std::size_t i, Vec3 player, bool sees, float dt);
    void attack(std::size_t i, Vec3 player, float dt, Combat &);

    [[nodiscard]] WoundFluid fluidOf(std::size_t i) const {
        return enemies_[i].specimen ? WoundFluid::Acid : WoundFluid::Blood;
    }

    void planTraverse(const Scene &, Enemy &, Vec3 player);
    void traverse(Enemy &, float dt);
    static void orientCrawler(const Enemy &, Placement &);
    void wound(std::size_t i, float damage, Combat &);
    // Moves enemy `i` towards `goal` unless the player or another enemy is in the way; true if it moved.
    bool advance(const Scene &, std::size_t i, Vec3 goal, float speed, Vec3 player, float dt, bool keepFacing = false, bool steer = false);
    [[nodiscard]] bool clearStep(const Scene &, std::size_t i, Vec3 next, Vec3 player) const;
    bool waves_{};
    std::optional<std::size_t> boss_;
    float bossMax_ = 1;

    [[nodiscard]] bool enraged(std::size_t i) const {
        return boss_ && *boss_ == i && enemies_[i].health <= bossMax_ * .5f;
    }

    std::vector<Enemy> enemies_ = std::vector<Enemy>(spawns.size());
    std::array<Projectile, 8> projectiles_{};
};
