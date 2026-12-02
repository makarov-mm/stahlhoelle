#pragma once
// The state of the game apart from the player's body: doors, enemies, items, weapons, loose props,
// explosions and the mission.

#include "Camera.h"
#include "Effects.h"
#include "Garrison.h"
#include "Items.h"
#include "Level.h"
#include "Props.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct Scene;

struct Loadout {
    float health = kMaxHealth, armour = 0;
    std::array<int, static_cast<std::size_t>(Ammo::Count)> ammo{};            // by Ammo
    std::array<bool, static_cast<std::size_t>(Weapon::Count)> owned{true};    // by Weapon
    unsigned keys{}; // one bit per level whose key has been found
    Weapon weapon = Weapon::Axe;

    [[nodiscard]] int &rounds(Ammo kind) { return ammo[static_cast<std::size_t>(kind)]; }
    [[nodiscard]] bool usesAmmo(std::size_t kind) const {
        for (std::size_t i = 0; i < guns.size(); ++i)
            if (owned[i] && guns[i].perShot > 0 && static_cast<std::size_t>(guns[i].ammo) == kind)
                return true;
        return false;
    }
    [[nodiscard]] int ammunition() const { return ammo[static_cast<std::size_t>(gunOf(weapon).ammo)]; }
    // True if the player has `gun` and the rounds for a shot from it.
    [[nodiscard]] bool ready(Weapon gun) const {
        return owned[static_cast<std::size_t>(gun)] &&
               ammo[static_cast<std::size_t>(gunOf(gun).ammo)] >= gunOf(gun).perShot;
    }
};

[[nodiscard]] bool portalOpen(int stage, unsigned keys, const Garrison &garrison);

class Station {
  public:
    std::array<float, doorCapacity> lift{}; // how far each door has risen
    SectorSet visited = 1;                  // one bit per sector
    Loadout loadout;
    Combat combat;           // what has happened since the caller last cleared it
    std::vector<Take> taken; // what has been picked up since the caller last cleared it
    int refused = -1;        // a door that stayed locked before the player since the caller last cleared it
    float recoil{};          // radians of kick since the caller last cleared it
    std::string message;     // the latest notice for the player; empty when it has faded
    bool complete{};         // a portal has been entered
    bool dead{};             // the player has been killed
    float fade{};            // 0 .. 1: how far the picture has gone dark after either
    float elapsed{};         // seconds of play

    // One bit per door that is not shut, and per door that is locked.
    [[nodiscard]] DoorSet openDoors() const;
    [[nodiscard]] DoorSet lockedDoors() const;
    [[nodiscard]] unsigned fallen() const { return garrison_.fallen(); }
    // What the whole game has come to so far.
    struct Score {
        unsigned shots{}, items{};
        float wounds{}; // health and armour lost
    };
    Score score;
    // The level the player is in, counted from 0.
    [[nodiscard]] int level() const { return sectors[static_cast<std::size_t>(sectorAt(feet_))].level; }
    // After a portal that is not the last: play goes on in the next level, and the caller sets the player
    // down where it begins.
    void advance();
    [[nodiscard]] bool portalReady() const;
    [[nodiscard]] unsigned guardsLeft() const { return garrison_.guardsLeft(level()); }
    float protection{}; // seconds of invulnerability left
    // Advances doors, enemies, items, props and effects by `dt` for a player standing at `feet`.
    void tick(Scene &scene, Vec3 feet, float dt);
    // Pulls the trigger; true if a shot went off.
    bool fire(Scene &scene, const CameraView &view);
    // Changes to `weapon` if the player has it and rounds for it.
    void select(Weapon weapon);
    // Puts the weapon into the picture: at the right hip of the camera.
    void hold(Scene &scene, const CameraView &view);

  private:
    friend class Checkpoint;
    struct Flash {
        Vec3 at, rgb;
        float life{}, span = 1; // seconds left; seconds it lasts
    };
    struct Missile { // a rocket or a grenade of the player
        Vec3 position, velocity;
        float life{};  // seconds left; not flying at zero
        float trail{}; // seconds until the next wisp of smoke
        bool grenade{};
    };
    struct Pack { // what a fallen enemy has left
        Vec3 at;
        Kind kind{};
        bool lies{};
    };
    void notify(std::string_view text);
    void collect(Scene &scene, Vec3 feet);
    // Leaves a backpack where each of `falls` fell, and empties the list.
    void drop(std::vector<Combat::Fall> &falls);
    void flash(Vec3 at, Vec3 rgb, float span);
    void hurt(float damage);
    // One shot along `direction` as far as `reach`: it wounds an enemy, knocks a prop or leaves a mark.
    // Returns how far it went.
    float shot(Scene &scene, Vec3 eye, Vec3 direction, float damage, float reach);
    // `share` is the part of the damage that reaches the player.
    void explode(Scene &scene, Vec3 centre, float radius, float damage, float share = 1);
    void fly(Scene &scene, float dt);

    std::array<bool, doorCapacity> opening_{};
    std::array<float, doorCapacity> phase_{}; // 0 shut .. 1 open
    Garrison garrison_;
    Props props_;
    Effects effects_;
    std::array<bool, pickupCapacity> taken_{};
    std::array<int, pickupCapacity> remaining_{}; // rounds left in a partly collected ammunition box
    std::array<Flash, 6> flashes_{};
    std::array<Missile, kRockets> missiles_{};
    std::array<Pack, kPacks> packs_{};
    std::vector<Vec3> detonations_;
    std::vector<Vec3> trodden_; // where the enemies stood a tick ago
    Vec3 feet_{}, beamFrom_{}, beamEnd_{};
    unsigned marks_{}, shots_{}, flashHead_{}, packHead_{};
    float sinceShot_ = 10, messageLife_{}, spin_{}; // seconds; seconds; radians
    float speed_{};                                 // of the player over the ground, m/s
    float scald_{};                                 // seconds until lava burns again
    float spare_{};                                 // seconds without a round for any weapon
    bool briefed_{}, placed_{};
};
