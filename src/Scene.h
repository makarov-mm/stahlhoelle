#pragma once
// The level as the renderer and the player see it: meshes grouped into instances, collision boxes and lamps.

#include "../shaders/shared.h"
#include "Level.h"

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
    Rotor, // the intake turbine
    Fan,   // spins about the Z axis through Instance::pivot
    Door   // rises by the lift of door Instance::motionIndex
};

struct Instance {
    std::uint32_t mesh;
    Vec3 albedo;
    float reflectivity;
    std::uint32_t material; // gpu::k* material id
    std::uint32_t mask;     // ray visibility mask
    Motion motion;
    int firstRoom, lastRoom; // drawn while the player is in or next to one of these sectors
    unsigned motionIndex{};  // door number
    Vec3 pivot{};            // fan hub, or the centre of a window onto the sky
};

// Axis-aligned collision box.
struct Box {
    Vec3 lo, hi;
};

// A decorative water surface that answers to clicks and footsteps.
struct PoolSurface {
    int room;
    Vec3 center; // on the surface
    float w, d;  // half extents along X and Z
};

struct Scene {
    // ---- Effects ----
    std::array<gpu::vec4, 8> ripples{}; // ring buffer of x, z, start time, strength
    unsigned rippleHead{};
    float rippleClock{}; // stands still while a path-traced image converges
    bool freezeFx{};     // path tracing: hold the ripples still

    // Starts a ripple on a decorative pool.
    void disturb(Vec3 point, float strength);

    // ---- Built once ----
    std::vector<PoolSurface> pools;
    std::array<std::vector<std::size_t>, sector::count> solids; // boxes that can be touched from each sector
    std::vector<Vec3> ladders;                                  // foot of each ladder
    std::vector<Mesh> meshes;
    std::vector<Instance> instances;
    std::vector<Box> collision;
    // Lamps are sorted by sector; lightCounts[r] of them belong to sector r.
    std::vector<gpu::Lamp> lamps;
    std::array<unsigned, sector::count> lightCounts{};
    std::array<std::size_t, doors.size()> doorColliders{}; // index of each door's box in `collision`
};

inline constexpr Vec3 kTurbineHub{0, 4.95f, -16.95f};

[[nodiscard]] Scene buildBase();
