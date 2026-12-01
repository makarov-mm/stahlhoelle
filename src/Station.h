#pragma once
// The state of the game apart from the player's body: doors, enemies, items, weapons and the mission.

#include "Camera.h"
#include "Garrison.h"
#include "Items.h"
#include "Level.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

struct Scene;

struct Loadout {
    float health = kMaxHealth, armour = 0;
    std::array<int, static_cast<std::size_t>(Ammo::Count)> ammo{25, 0, 0}; // by Ammo
    std::array<bool, static_cast<std::size_t>(Weapon::Count)> owned{true}; // by Weapon
    bool keycard{};
    Weapon weapon = Weapon::Shotgun;

    [[nodiscard]] int &rounds(Ammo kind) { return ammo[static_cast<std::size_t>(kind)]; }
    [[nodiscard]] int ammunition() const { return ammo[static_cast<std::size_t>(gunOf(weapon).ammo)]; }
};

class Station {
  public:
    std::array<float, doors.size()> lift{}; // how far each door has risen
    unsigned visited = 1;                   // one bit per sector
    Loadout loadout;
    Combat combat;       // what has happened since the caller last cleared it
    unsigned pickedUp{}; // items taken since the caller last cleared it
    float recoil{};      // radians of kick since the caller last cleared it
    std::string message; // the latest notice for the player; empty when it has faded
    bool complete{};     // the dropship has been reached
    float elapsed{};     // seconds of play

    // One bit per door that is not shut, and per door that is locked.
    [[nodiscard]] unsigned openDoors() const;
    [[nodiscard]] unsigned lockedDoors() const { return loadout.keycard ? 0u : 1u << kHangarDoor; }
    [[nodiscard]] unsigned fallen() const { return garrison_.fallen(); }
    // Advances doors, enemies, items and effects by `dt` for a player standing at `feet`.
    void tick(Scene &scene, Vec3 feet, float dt);
    // Pulls the trigger; true if a shot went off.
    bool fire(Scene &scene, const CameraView &view);
    // Changes to `weapon` if the player has it.
    void select(Weapon weapon);
    // Puts the weapon into the picture: at the right hip of the camera.
    void hold(Scene &scene, const CameraView &view);

  private:
    friend class Checkpoint;
    struct Flash {
        Vec3 at, rgb;
        float life{}, span = 1; // seconds left; seconds it lasts
    };
    struct Keg { // a fuel barrel
        float health = kBarrelHealth;
        float fuse = -1; // seconds until it blows up; negative while it is intact
        bool gone{};
    };
    struct Rocket {
        Vec3 position, velocity;
        float life{}; // seconds left; not flying at zero
    };
    struct Blast {
        Vec3 at;
        float age = 1, radius{}; // seconds
    };
    void notify(std::string_view text);
    void collect(Scene &scene, Vec3 feet);
    void flash(Vec3 at, Vec3 rgb, float span);
    void hurt(float damage);
    // One shot along `direction`: it wounds an enemy, sets off a barrel or leaves a mark.
    void shot(Scene &scene, Vec3 eye, Vec3 direction, float damage);
    // `share` is the part of the damage that reaches the player.
    void explode(const Scene &scene, Vec3 centre, float radius, float damage, float share = 1);
    void fly(Scene &scene, float dt);
    void burn(Scene &scene, float dt);
    [[nodiscard]] std::vector<Keg> &kegs(const Scene &scene);

    std::array<bool, doors.size()> opening_{};
    std::array<float, doors.size()> phase_{}; // 0 shut .. 1 open
    Garrison garrison_;
    std::array<bool, pickups.size()> taken_{};
    std::array<Flash, 6> flashes_{};
    std::array<Rocket, 4> rockets_{};
    std::array<Blast, 6> blasts_{};
    std::vector<Keg> kegs_; // one per Scene::barrels
    Vec3 feet_{};
    unsigned marks_{}, shots_{}, flashHead_{}, blastHead_{};
    float sinceShot_ = 10, messageLife_{}, spin_{}; // seconds; seconds; radians
    bool briefed_{};
};
