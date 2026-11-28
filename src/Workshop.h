#pragma once
// The mechanical wing: ten physical training cells and every loose or driven body of the station.

#include "ContactWorld.h"
#include "Decks.h"
#include "Vec3.h"

#include <array>
#include <vector>

struct Scene;
struct Box;

// Rooms are numbered from west to east; gate `i` separates rooms `i` and `i + 1`.
namespace rooms {
    inline constexpr int intake = 0;
    inline constexpr int pressure_trim = 1;
    inline constexpr int optics = 2;
    inline constexpr int induction_grid = 3;
    inline constexpr int observatory = 4;
    inline constexpr int cryogenics = 5;
    inline constexpr int resonance = 6;
    inline constexpr int launch_dock = 7;
    inline constexpr int load_cell = 8;
    inline constexpr int shot_silo = 9;
    inline constexpr int arc_court = 10;
    inline constexpr int wind_tunnel = 11;
    inline constexpr int weigh_house = 12;
    inline constexpr int tidal_well = 13;
    inline constexpr int bell_foundry = 14;
    inline constexpr int spring_span = 15;
    inline constexpr int impact_line = 16;
    inline constexpr int polar_crane = 17;
}

inline constexpr int wingFirst = rooms::load_cell, wingRooms = 10;
inline constexpr float wingStart = 120.4f, cellWidth = 24.f, wingEnd = wingStart + wingRooms * cellWidth;
// Centre of a wing cell along X.
constexpr float cellX(int room) { return wingStart + (room - wingFirst + .5f) * cellWidth; }

enum class Role {
    Loose,
    Freight,
    Marble,
    Hatch,
    Toss,
    Sail,
    Weight,
    Pan,
    Float,
    Bob,
    Step,
    Striker,
    Relay,
    Armature,
    Carriage,
    Filter,
    HeavyStandard,
    LightStandard,
    Sample,
    Impeller
};

struct ActorSpec {
    int room;
    Role role;
    Vec3 origin, half;
    float kg; // zero: moved by its mechanism only
    bool ball, portable;
};

struct ActorPose {
    Vec3 p;
    float yaw{}, roll{};
    int room{};
};

// Every movable body of the station, in a fixed order shared by the scene, the renderer and the physics.
[[nodiscard]] const std::vector<ActorSpec> &actorSpecs();

// Receiver centre for the optical scanner and the sample inlet.
[[nodiscard]] Vec3 cargoReceiver(int room);

struct Workshop {
    Workshop();
    bool pumpOnline{};
    float dockFill{}, pontoonRise{}, pontoonSpeed{};
    bool installImpeller();
    void updatePump(Scene &, Vec3 feet, float dt);
    void moveLiftCargo(Scene &, int room, const Box &platform, float oldTop, float newTop);
    void advanceFloat(const Scene &, int room, const Box &deck, Vec3 feet, float water, float &rise, float &speed,
                      float dt) const;
    unsigned calibrated{};          // bit by annex index, latched once its physical calibration succeeds
    std::array<int, 2> scaleLoad{}; // kilograms on each track-scale pan
    float filterExposure{};

    unsigned cleared{};  // one bit per solved wing cell
    unsigned revision{}; // changes whenever something the renderer draws has moved
    std::array<unsigned, wingRooms> switches{}, score{};
    std::array<float, wingRooms> machine{};
    float track{};
    int held = -1; // actor carried by the player
    std::vector<ActorPose> poses;

    // Puts the bodies and machines of one room back to their initial state. Progress is kept.
    void resetCell(Scene &, int room);
    void tick(Scene &, int room, Vec3 feet, Vec3 drive, Vec3 aim, float dt, bool admitted);
    // The portable actor of `room` that the ray from `eye` points at, or -1.
    [[nodiscard]] int pointed(int room, Vec3 eye, Vec3 ray) const;
    void grab(int id);
    void release(Vec3 ray, bool toss);
    // Presses a console of a wing room.
    void control(int room, int channel);

private:
    friend class Checkpoint;
    void reset_body(std::size_t i);
    void sync(Scene &, std::size_t i);
    void rebuild_walls(const Scene &, int room);

    std::vector<Promzona::Body> bodies_;
    std::vector<float> spin_;
    std::vector<char> simulating_;
    std::array<float, wingRooms> dwell_{};
    Promzona::ContactWorld contacts_;
    int previous_room_ = -1, last_step_ = -1;
    bool relay_hit_ = false;
    // Static geometry of the current room, the player and the list handed to the contact solver.
    std::vector<Promzona::Body> walls_;
    std::array<bool, totalRooms> nearby_rooms_{};
    Promzona::Body walker_;
    std::vector<Promzona::Body *> active_;
};
