#pragma once
// The level: meshes grouped into instances, collision boxes and lamps.

#include "../shaders/shared.h"
#include "Station.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

struct Vertex {
    Vec3 position, normal;
};
static_assert(sizeof(Vertex) == gpu::kVertexStride * sizeof(float));

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

// How the renderer places an instance every frame.
enum class Motion {
    Fixed,
    Rotor,
    Door,
    Fan,
    WindRotor,
    Vane,
    Actor,
    Cable,
    Spring,
    Flood,
    TankA,
    TankB,
    Mirror0,
    Mirror1,
    Crystal,
    Beam,
    Impact
};

struct Instance {
    std::uint32_t mesh;
    Vec3 albedo;
    float reflectivity;
    std::uint32_t material; // gpu::k* material id
    std::uint32_t mask;     // ray visibility mask
    Motion motion;
    int firstRoom, lastRoom; // drawn while the player is in or next to one of these rooms
    unsigned motionIndex{};  // gate, actor or beam segment, depending on `motion`
    Vec3 pivot{};
};

// Axis-aligned collision box.
struct Box {
    Vec3 lo, hi;
};

struct Scene {
    std::vector<Mesh> meshes;
    std::vector<Instance> instances;
    // Static boxes first, then one box per actor in actorSpecs() order.
    std::vector<Box> collision;
    std::size_t firstActorBox{};
    std::vector<ActorPose> actorPoses;
    float floodLevel = 1.5f, windAngle{}, vaneAngle = -.46f;
    // Lamps are sorted by room; lightCounts[r] of them belong to room r.
    std::vector<gpu::Lamp> lamps;
    std::array<unsigned, roomCount> lightCounts{};
    std::array<std::size_t, gates.size()> doorColliders{}; // index of each gate's box in `collision`
};

inline constexpr Vec3 kTurbineHub{0, 4.95f, -16.95f};

[[nodiscard]] Scene buildPumpingStation();
