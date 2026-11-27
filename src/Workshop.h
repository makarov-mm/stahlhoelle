#pragma once
#include "ContactWorld.h"
#include "Vec3.h"
#include <array>
#include <vector>
struct Scene;
inline constexpr int wingFirst = 8, wingRooms = 10;
inline constexpr float wingStart = 120.4f, cellWidth = 24.f;
inline constexpr float cellX(int room) { return wingStart + (room - wingFirst + .5f) * cellWidth; }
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
    Carriage
};
struct ActorSpec {
    int room;
    Role role;
    Vec3 origin, half;
    float kg;
    bool ball, portable;
};
struct ActorPose {
    Vec3 p;
    float yaw{}, roll{};
};
const std::vector<ActorSpec> &actorSpecs();
struct Workshop {
    Workshop();
    unsigned cleared{}, revision{};
    std::array<unsigned, wingRooms> switches{}, score{};
    std::array<float, wingRooms> machine{};
    int held = -1;
    void resetCell(Scene &, int room);
    void tick(Scene &, int room, Vec3 feet, Vec3 drive, Vec3 aim, float dt, bool admitted);
    int pointed(int room, Vec3 eye, Vec3 ray) const;
    void grab(int id);
    void release(Vec3 ray, bool toss);
    void control(int room, int channel);
    std::vector<ActorPose> poses;

  private:
    std::vector<Promzona::Body> bodies;
    std::vector<float> spin;
    std::array<float, wingRooms> dwell{};
    Promzona::ContactWorld contacts;
    int previousRoom = -1, lastStep = -1;
    bool relayHit = false;
    std::vector<Promzona::Body> walls;
    std::vector<Promzona::Body *> active;
    void resetBody(unsigned i);
    void sync(Scene &, unsigned i);
};
