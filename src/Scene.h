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
    BranchDoor,
    Platform,
    ReturnLevel,
    ReturnJet,
    Pontoon,
    ServiceShutter,
    InstrumentDial,
    Orbit,
    MeterColumn,
    Cloth,
    Mote,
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
    Impact,
    ShaftMirror,
    ShaftPrism,
    ShaftSignal,
    MirrorWater,
    MirrorFloat,
    PoolSignal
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

// A decorative water surface that answers to clicks, footsteps and falling bodies.
struct PoolSurface {
    int room;
    Vec3 center;  // on the surface
    float w, d;   // half extents along X and Z
    bool tidal{}; // the surface follows Scene::floodLevel
    bool floatBasin{};
};

struct Scene {
    // ---- State mirrored from the station every tick, for the renderer and the player ----
    std::uint64_t visited{}, solved{};                           // one bit per room
    std::uint64_t unlocked{};                                    // one bit per door, see edgeFor()
    float clock{};                                               // Decks::clock
    float rippleClock{};                                         // stands still while a path-traced image converges
    int pressedPlate = -1;                                       // Decks::plate
    std::array<float, annexCount> extraLift{}, platformHeight{}; // Decks::doors and Decks::drive
    std::array<Reading, annexCount> meters{};
    std::array<gpu::vec4, 8> ripples{}; // ring buffer of x, z, start time, strength
    unsigned rippleHead{};
    unsigned impactSerial{};                         // counts hard landings of loose bodies, for the sound
    OpticsPose shaftPose = lightWell::home;
    bool emitterOpen{};
    BeamPath shaftBeam{}, poolBeam{};
    mirrorPool::Circuit mirrorCircuit{};
    std::size_t mirrorFloatBox{}, mirrorFaceBox{};
    bool pumpOnline{};
    float dockFill{}, pontoonRise{}, shutterRise{};
    std::size_t pontoonBox{}, shutterBox{};
    [[nodiscard]] float surfaceY(const PoolSurface &p) const {
        if (p.floatBasin)
            return p.center.y + mirrorCircuit.level;
        if (p.room == transferPump::dockRoom)
            return p.center.y + dockFill;
        return p.tidal ? floodLevel : p.center.y;
    }
    unsigned actorRoomRevision{}, calibrated{};
    unsigned geometryRevision{};                     // changes when a side door, lift or instrument has moved
    bool freezeFx{};                                 // path tracing: hold cloth and ripples still
    std::array<Vec3, 24> fabric{}, previousFabric{}; // nodes of the hanging cloth, relative to its pin

    void animateFabric(float dt, int room);
    // Starts a ripple on whatever pool surface `point` lies on.
    void disturb(Vec3 point, float strength);

    // ---- Built once ----
    std::array<std::size_t, annexCount> extraDoors{}, elevators{}; // indices into `collision`
    std::vector<PoolSurface> pools;
    std::array<std::vector<std::size_t>, totalRooms> solids; // boxes that can be touched from each room
    std::vector<Vec3> ladderFeet;                            // foot of each balcony ladder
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
