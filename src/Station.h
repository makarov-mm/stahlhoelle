#pragma once
// Puzzle state of the station: gates, consoles, the optical bench and the star chart.

#include "Decks.h"
#include "Workshop.h"

#include <array>
#include <string_view>

struct Scene;
class Player;
struct Movement;

// A field of `width` bits at `shift` in a packed state word.
struct BitField {
    unsigned shift, width;

    [[nodiscard]] constexpr unsigned mask() const { return ((1u << width) - 1u) << shift; }
    [[nodiscard]] constexpr unsigned get(unsigned word) const { return (word & mask()) >> shift; }
    // Stores `value` modulo the range of the field.
    [[nodiscard]] constexpr unsigned set(unsigned word, unsigned value) const {
        return (word & ~mask()) | ((value << shift) & mask());
    }
};

// Layout of Station::state. The shaders read the same word (FrameConstants::state.y).
namespace stationBits {
inline constexpr unsigned relayA = 1u << 0, relayB = 1u << 1, relays = relayA | relayB;
inline constexpr BitField pressure{3, 4};
inline constexpr BitField mirrors{8, 2}; // one bit per mirror: turned to +45 degrees
inline constexpr BitField coils{11, 3}, channel{15, 2}, detent{18, 3};
// Bit 21 is gpu::kReceiverLit.
inline constexpr BitField tankA{22, 3}, tankB{25, 2}, latches{28, 2};
inline constexpr unsigned flightPathAccepted = 1u << 31;
} // namespace stationBits

// A sliding gate in a bulkhead. Gates 0..7 open on a bit of Station::state, the rest on a cleared wing cell.
struct Gate {
    float x, z;
    unsigned unlock;
};
inline constexpr std::array<Gate, 17> gates{{{11.15f, -7, 1u << 2},
                                             {18.6f, -7, 1u << 7},
                                             {35.8f, .4f, 1u << 10},
                                             {52.8f, -11.6f, 1u << 14},
                                             {69.f, .4f, 1u << 17},
                                             {85.6f, -10.f, 1u << 27},
                                             {102.4f, .4f, 1u << 30},
                                             {wingStart + 0 * cellWidth, 1.f, stationBits::flightPathAccepted},
                                             {wingStart + 1 * cellWidth, -10.f, 0u},
                                             {wingStart + 2 * cellWidth, 1.f, 0u},
                                             {wingStart + 3 * cellWidth, -10.f, 0u},
                                             {wingStart + 4 * cellWidth, 1.f, 0u},
                                             {wingStart + 5 * cellWidth, -10.f, 0u},
                                             {wingStart + 6 * cellWidth, 1.f, 0u},
                                             {wingStart + 7 * cellWidth, -10.f, 0u},
                                             {wingStart + 8 * cellWidth, 1.f, 0u},
                                             {wingStart + 9 * cellWidth, -10.f, 0u}}};
inline constexpr int roomCount = totalRooms;
inline constexpr float floorY = 1.2f, gateHeight = 3.5f, gateHalfWidth = 1.9f, gateTravel = 3.82f;

// A console the player operates with E. `name` is engraved on its front.
struct Terminal {
    Vec3 position;
    int room;
    std::string_view name;
};
// Indices into `terminals`.
namespace terminal {
enum : int {
    relayA,
    relayB,
    pump,
    pressureUp,
    pressureDown,
    mirror1,
    mirror2,
    coilLeft,
    coilCentre,
    coilRight,
    tune,
    send,
    crystal,
    fillA,
    pourAToB,
    drainB,
    latch,
    outlet,
    blower,
    vane,
    flood,
    swing,
    lift,
    travel,
    count
};
} // namespace terminal
inline constexpr std::array<Terminal, terminal::count> terminals{{
    {{-8.65f, 1.2f, 4.6f}, rooms::intake, "A"},
    {{8.55f, 1.2f, -13.8f}, rooms::intake, "B"},
    {{8.3f, 1.2f, -6.6f}, rooms::intake, "PUMP"},
    {{14.8f, 1.2f, -10.4f}, rooms::pressure_trim, "+3"},
    {{14.8f, 1.2f, -.2f}, rooms::pressure_trim, "-2"},
    {{23.2f, 1.2f, -6.1f}, rooms::optics, "M1"},
    {{26.4f, 1.2f, -10.75f}, rooms::optics, "M2"},
    {{39.05f, 1.2f, -8.7f}, rooms::induction_grid, "L"},
    {{44.2f, 1.2f, -8.7f}, rooms::induction_grid, "C"},
    {{49.35f, 1.2f, -8.7f}, rooms::induction_grid, "R"},
    {{57.7f, 1.2f, -6.5f}, rooms::observatory, "TUNE"},
    {{64.3f, 1.2f, -6.5f}, rooms::observatory, "SEND"},
    {{30.2f, 1.2f, -7.1f}, rooms::optics, "CRYSTAL"},
    {{72.03f, 1.2f, -7.2f}, rooms::cryogenics, "FILL A"},
    {{77.2f, 1.2f, -7.2f}, rooms::cryogenics, "A TO B"},
    {{82.37f, 1.2f, -7.2f}, rooms::cryogenics, "DRAIN B"},
    {{94.f, 1.2f, -7.3f}, rooms::resonance, "LATCH"},
    {{cellX(rooms::shot_silo) - 6.f, 1.2f, 0.f}, rooms::shot_silo, "OUTLET"},
    {{cellX(rooms::wind_tunnel) - 5.f, 1.2f, 0.f}, rooms::wind_tunnel, "BLOWER"},
    {{cellX(rooms::wind_tunnel) + 3.f, 1.2f, 0.f}, rooms::wind_tunnel, "VANE"},
    {{cellX(rooms::tidal_well) - 5.f, 1.2f, 0.f}, rooms::tidal_well, "FLOOD"},
    {{cellX(rooms::bell_foundry) - 5.f, 1.2f, 0.f}, rooms::bell_foundry, "SWING"},
    {{cellX(rooms::polar_crane) - 5.f, 1.2f, 0.f}, rooms::polar_crane, "LIFT"},
    {{cellX(rooms::polar_crane) + 3.f, 1.2f, 0.f}, rooms::polar_crane, "TRAVEL"},
}};
inline constexpr int crystalControl = terminal::crystal;
// Ids continue past the consoles: four devices for every annex room, then the crane's track console.
// The HUD shader decodes the same numbers.
inline constexpr int firstDeckDevice = terminal::count, trackConsole = 192, pumpSocketConsole = 193,
                     bypassConsole = 194, freightLowerCall = 195, freightUpperCall = 196;
constexpr int deckDevice(int room, int key) { return firstDeckDevice + (room - mainRooms) * devicesPerRoom + key; }
static_assert(deckDevice(totalRooms - 1, liftKey) < trackConsole);

// ---- Optical bench -------------------------------------------------------------

inline constexpr Vec3 beamSource{20.5f, 3.12f, -8.5f}, receiver{33.55f, 4.23f, -9.52f};
inline constexpr std::array<Vec3, 2> mirrorCenters{{{26.f, 3.12f, -8.5f}, {26.f, 3.12f, -13.f}}};
inline constexpr Vec3 crystalPivot{29.65f, 0, -12.34f};
inline constexpr int crystalSides = 7, maxBeamSegments = 12;
inline constexpr float receiverRadius = .22f;

struct CrystalFacet {
    Vec3 a, b, c;
};
// Triangles of the crystal about its pivot; shared by the glass mesh and the beam tracer.
[[nodiscard]] const std::array<CrystalFacet, crystalSides * 10> &crystalFacets();

// Yaw of the two mirrors and of the crystal, radians.
using OpticsPose = std::array<float, 3>;
inline constexpr float eighthTurn = .7853981633974483f;
inline constexpr OpticsPose homePose{-eighthTurn, -eighthTurn, 0};
[[nodiscard]] Vec3 mirrorNormal(const OpticsPose &pose, int mirror);

struct BeamSegment {
    Vec3 a, b;
    bool inGlass{};
};
struct BeamPath {
    std::array<BeamSegment, maxBeamSegments> segments{};
    int count{};
    Vec3 impactNormal{}; // zero if the path was cut short
    bool received{};
};
// Follows the beam from its source through mirrors and crystal until something absorbs it.
[[nodiscard]] BeamPath traceBench(const OpticsPose &pose);

// The two-storey optical bay shares a single world-space light path.
namespace lightWell {
inline constexpr int room = mainRooms + sideRoom::airManifold, firstConsole = 197;
inline constexpr float west = 6.9f, east = 14.5f, endZ = 8.86f, lower = -5.4f, ceiling = 4.35f, slab = .25f;
inline constexpr Vec3 source{9.25f, 1.52f, 6.7f}, mirrorA{9.25f, 1.52f, 2.20f}, mirrorB{12.05f, 1.52f, 2.20f};
inline constexpr Vec3 prism{mirrorB.x, lower + 1.55f, mirrorB.z}, detector{prism.x, prism.y, -5.85f};
inline constexpr float holeX = 1.16f, holeZ = 1.27f, mirrorWidth = .73f, mirrorHeight = .60f, rxRadius = .28f;
inline constexpr std::array<Vec3, 3> consoles{{{8.65f, 0, 4.04f}, {10.03f, 0, .15f}, {10.12f, lower, 1.92f}}};
inline constexpr std::array<unsigned, 3> stopCounts{3, 3, 8};
inline constexpr OpticsPose home{eighthTurn - .24f, eighthTurn - .46f, 0};
[[nodiscard]] inline Vec3 world(Vec3 p) { return deck_room(room).center + p; }
[[nodiscard]] Vec3 normal(const OpticsPose &, int i);
[[nodiscard]] const std::array<CrystalFacet, 8> &facets();
[[nodiscard]] BeamPath trace(const OpticsPose &);
struct Optics {
    bool powered{};
    std::array<unsigned, 3> stops{};
    OpticsPose pose = home;
    [[nodiscard]] float target(int axis) const;
    void advance(float dt);
    [[nodiscard]] bool settled() const;
};
} // namespace lightWell

namespace mirrorPool {
inline constexpr int room = mainRooms + sideRoom::sedimentPress, startPump = 200, holdValve = 201;
inline constexpr float west = 6.9f, east = 16.f, lower = -5.4f, waterBase = -5.12f, maxLevel = 3.38f;
inline constexpr float x0 = 9.15f, x1 = 14.65f, z0 = -3.95f, z1 = 5.70f;
inline constexpr Vec3 mirror{11.85f, -4.03f, .15f}, source{mirror.x, 3.39f, mirror.z};
inline constexpr Vec3 receiver{mirror.x, -1.88f, 4.68f}, normal{0, .70710678f, .70710678f};
inline constexpr float radius = .34f, floatTop = waterBase + .18f;
inline constexpr Vec3 pump{8.42f, lower, -6.28f}, valve{8.70f, 0, 1.48f};
[[nodiscard]] inline Vec3 world(Vec3 p) { return deck_room(room).center + p; }
[[nodiscard]] BeamPath trace(float rise);
struct Circuit {
    bool primed{}, started{}, held{}, draining{};
    float level{}, rise{}, speed{}, exposure{};
    bool operator==(const Circuit &) const = default;
};
} // namespace mirrorPool

// ---- Launch dock ---------------------------------------------------------------

// Floor plates to step on, in order.
inline constexpr std::array<int, 5> starRoute{0, 3, 4, 7, 8};
constexpr Vec3 starPlate(int i) { return {107.4f + 3.25f * (i % 3), floorY, -3.0f - 3.25f * (i / 3)}; }

[[nodiscard]] int roomAt(float x);
// Index of the console within reach that the player most nearly faces, or -1.
[[nodiscard]] int nearbyTerminal(Vec3 feet, Vec3 facing = {});
[[nodiscard]] unsigned coilLights(unsigned state);

class Station {
public:
    unsigned state = stationBits::coils.set(0, 2); // centre induction coil starts energised
    std::array<float, gates.size()> lift{};        // how far each gate has risen
    OpticsPose pose = homePose;
    BeamPath beam = traceBench(homePose);
    float errorTime{}; // seconds left of the "wrong input" feedback
    float phase{};     // resonance sweep, 0..1
    unsigned stars{};  // plates of the star route visited so far
    lightWell::Optics shaft;
    mirrorPool::Circuit floatCircuit;
    Workshop wing;
    Decks decks;

    [[nodiscard]] bool finished() const {
        return (wing.cleared & (1u << (wingRooms - 1))) != 0;
    }

    // True once the puzzle of room `i` itself is solved.
    [[nodiscard]] bool localDone(int i) const {
        if (i >= mainRooms)
            return decks.complete(i);
        return i < wingFirst ? (state & gates[i].unlock) != 0 : (wing.cleared & (1u << (i - wingFirst))) != 0;
    }

    // Door `i` (see edgeFor) is unlocked. A gate of the main deck needs its room solved and, at a
    // junction, both side circuits restored; a side door needs the room in front of it solved.
    [[nodiscard]] bool gateOpen(int i) const {
        return i < static_cast<int>(gates.size()) 
            ? localDone(i) && decks.wingsDone(i)
            : localDone(parent_room(i + 1));
    }
    // Operates console `id`; ignored unless its room is reachable and still unsolved.
    void use(int id);
    void advance_optics(float dt);
    void tick(Scene &scene, Vec3 player, float dt, Vec3 drive = {}, Vec3 aim = {0, 0, -1});
    // One fixed step of the station followed by the player, who rides whatever stands under the feet.
    void step_player(Scene &, Player &, Movement, float dt, Vec3 aim);
    void reset(Scene &scene);

private:
    friend class Checkpoint;
    void turn_optic(int axis);
    void update_mirror_pool(Scene &, Vec3 feet, float dt);

    OpticsPose startPose = homePose, targetPose = homePose, turnTime{1, 1, 1};
    int lastPlate = -1;
    std::array<bool, gates.size()> approaching_{};
    std::array<float, gates.size()> motor_phase_{};
};
