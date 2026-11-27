#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "../shaders/shared.h"
#include "Station.h"

struct Vertex {
    Vec3 position, normal;
};
static_assert(sizeof(Vertex) == gpu::kVertexStride * sizeof(float));
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};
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
    std::uint32_t material;
    std::uint32_t mask;
    Motion motion;
    int firstRoom, lastRoom;
    unsigned motionIndex{};
    Vec3 pivot{};
};
struct Box {
    Vec3 lo, hi;
};
struct Scene {
    std::vector<Mesh> meshes;
    std::vector<Instance> instances;
    std::vector<Box> collision;
    std::size_t firstActorBox{};
    std::vector<ActorPose> actorPoses;
    float floodLevel = 1.5f, windAngle{}, vaneAngle = -.46f;
    std::vector<gpu::Lamp> lamps;
    std::array<unsigned, roomCount> lightCounts{};
    std::array<std::size_t, gates.size()> doorColliders{};
};
inline constexpr Vec3 kTurbineHub{0, 4.95f, -16.95f};
Scene buildPumpingStation();
