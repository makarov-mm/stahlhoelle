// Builds the whole station procedurally: boxes, tubes and engraved lettering, batched by surface finish.
#include "Scene.h"

#include "../shaders/lettering.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <string_view>
#ifdef UNDERTOW_WALKTHROUGH
#include <format>
#include <stdexcept>
#endif
#include <utility>

namespace {

using namespace gpu;

constexpr float tau = 2 * std::numbers::pi_v<float>;

// Surface finishes, in the order of the `finishes` table. Runs such as GateLamp0..6 are indexed with nth().
enum Finish {
    Wall,
    Iron,
    Gunmetal,
    Walkway,
    Copper,
    Stripe,
    Water,
    Ivory,
    Jade,
    Amber,
    Red,
    Mark,
    SwitchA,
    SwitchB,
    Motor,
    Tile,
    Black,
    RotorSteel,
    RotorCopper,
    GlassA,
    GlassB,
    Silver,
    Violet,
    Beam,
    Pearl,
    GateLamp0,
    GateLamp1,
    GateLamp2,
    GateLamp3,
    GateLamp4,
    GateLamp5,
    GateLamp6,
    CoilL,
    CoilC,
    CoilR,
    Sensor,
    Stars,
    Gauge1,
    Gauge2,
    Gauge3,
    Gauge4,
    Radio1,
    Radio2,
    Radio3,
    Radio4,
    Screen,
    Coolant,
    PulseRing,
    StarPlate,
    Dawn,
    WingLamp,
    WingTrim,
    SensorPlate,
    BasinTile,
    Plaster,
    Limestone,
    Enamel,
    Linen,
    Interlock,
    Filament,
    Viewport,
    PulseLamp,
    DeckPlate,
    Spectrum,
    CircuitLamp,
    BeatLamp,
    CargoLamp,
    Count
};
constexpr Finish nth(Finish first, int offset) { return static_cast<Finish>(first + offset); }

struct FinishData {
    Vec3 color;
    float gloss;
    unsigned material, mask;
};
constexpr FinishData finishes[]{{{.245f, .229f, .19f}, .025f, kConcrete, 1},
                                {{.19f, .23f, .22f}, .16f, kSteel, 1},
                                {{.09f, .125f, .13f}, .26f, kSteel, 1},
                                {{.29f, .32f, .30f}, .15f, kDeck, 1},
                                {{.49f, .19f, .065f}, .22f, kOxide, 1},
                                {{.8f, .48f, .075f}, .12f, kHazard, 1},
                                {{.08f, .36f, .39f}, .9f, kWater, 2},
                                {{3.8f, 3.55f, 2.8f}, 0, kEmitter, 4},
                                {{.09f, 3.4f, 3.1f}, 0, kEmitter, 4},
                                {{5.0f, 1.25f, .17f}, 0, kEmitter, 4},
                                {{4.1f, .13f, .035f}, 0, kEmitter, 4},
                                {{.86f, .82f, .64f}, .04f, kPaint, 1},
                                {{1, .38f, .08f}, 0, kRelayA, 4},
                                {{1, .38f, .08f}, 0, kRelayB, 4},
                                {{1, .21f, .03f}, 0, kCore, 4},
                                {{.12f, .22f, .18f}, .11f, kCeramic, 1},
                                {{.045f, .058f, .06f}, .08f, kSteel, 1},
                                {{.13f, .145f, .14f}, .27f, kSteel, 1},
                                {{.43f, .15f, .04f}, .32f, kOxide, 1},
                                {{.52f, .88f, .93f}, 0, kGlass, 8},
                                {{.84f, .56f, .93f}, 0, kGlass, 8},
                                {{.92f, .95f, .98f}, 1, kMirror, 1},
                                {{1.55f, .33f, 3.7f}, 0, kEmitter, 4},
                                {{.25f, 3.4f, 2.25f}, 0, kEmitter, 4},
                                {{.66f, .62f, .5f}, .13f, kSteel, 1},
                                {{1, 1, 1}, 0, kGateLamp, 4},
                                {{1, 1, 1}, 0, kGateLamp + 1, 4},
                                {{1, 1, 1}, 0, kGateLamp + 2, 4},
                                {{1, 1, 1}, 0, kGateLamp + 3, 4},
                                {{1, 1, 1}, 0, kOuterGate, 4},
                                {{1, 1, 1}, 0, kOuterGate + 1, 4},
                                {{1, 1, 1}, 0, kOuterGate + 2, 4},
                                {{1, 1, 1}, 0, kCoilLamp, 4},
                                {{1, 1, 1}, 0, kCoilLamp + 1, 4},
                                {{1, 1, 1}, 0, kCoilLamp + 2, 4},
                                {{1, 1, 1}, 0, kReceiver, 4},
                                {{1, 1, 1}, 0, kSkyWindow, 4},
                                {{1, 1, 1}, 0, kPressureLamp, 4},
                                {{1, 1, 1}, 0, kPressureLamp + 1, 4},
                                {{1, 1, 1}, 0, kPressureLamp + 2, 4},
                                {{1, 1, 1}, 0, kPressureLamp + 3, 4},
                                {{1, 1, 1}, 0, kRadioLamp, 4},
                                {{1, 1, 1}, 0, kRadioLamp + 1, 4},
                                {{1, 1, 1}, 0, kRadioLamp + 2, 4},
                                {{1, 1, 1}, 0, kRadioLamp + 3, 4},
                                {{.145f, .20f, .214f}, .015f, kPaint, 1},
                                {{1, 1, 1}, 0, kCoolant, 4},
                                {{1, 1, 1}, 0, kResonator, 4},
                                {{1, 1, 1}, 0, kDockPlate, 4},
                                {{1, 1, 1}, 0, kDawn, 4},
                                {{1, 1, 1}, 0, kWingGate, 4},
                                {{1, 1, 1}, 0, kWingTrim, 4},
                                {{1, 1, 1}, 0, kWingSensor, 4},
                                {{.18f, .42f, .37f}, .10f, kBasinTile, 1},
                                {{.82f, .85f, .82f}, .035f, kLabPanel, 1},
                                {{.29f, .25f, .18f}, .015f, kConcrete, 1},
                                {{.38f, .54f, .61f}, .5f, kSteel, 1},
                                {{.67f, .22f, .12f}, .008f, kWoven, 1},
                                {{1, 1, 1}, 0, kInterlock, 4},
                                {{1, 1, 1}, 0, kFilament, 4},
                                {{1, 1, 1}, 0, kViewport, 4},
                                {{1, 1, 1}, 0, kPulseLamp, 4},
                                {{1, 1, 1}, 0, kDeckPlate, 4},
                                {{1, 1, 1}, 0, kSpectrum, 4},
                                {{1, 1, 1}, 0, kCircuitLamp, 4},
                                {{1, 1, 1}, 0, kBeatLamp, 4},
                                {{1, 1, 1}, 0, kCargoLamp, 4}};
static_assert(std::size(finishes) == Count);

// Collects geometry into one mesh per finish. group() closes the current set of meshes and starts
// the next, so that everything added between two calls shares a room range and a motion.
class Builder {
  public:
    Scene scene;
#ifdef UNDERTOW_WALKTHROUGH
    struct Inscription {
        Vec3 top, right;
        float width, height;
        std::string name;
    };
    std::vector<Inscription> inscriptions;
#endif
    std::array<Mesh, Count> batches;
    int room = 0, lastRoom = 0;
    Motion motion = Motion::Fixed;
    unsigned index = 0;
    Vec3 pivot{};

    // `other` is the far room of geometry that two rooms share; `slot` and `centre` feed the motion.
    void group(int next, Motion movement = Motion::Fixed, int other = -1, unsigned slot = 0, Vec3 centre = {}) {
        flush();
        room = next;
        lastRoom = other < 0 ? next : other;
        motion = movement;
        index = slot;
        pivot = centre;
    }
    // Flat-shaded triangle with the given normal.
    void triangle(Finish f, Vec3 a, Vec3 b, Vec3 c, Vec3 n) {
        Mesh &mesh = batches[f];
        const auto start = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.insert(mesh.vertices.end(), {{a, n}, {b, n}, {c, n}});
        mesh.indices.insert(mesh.indices.end(), {start, start + 1, start + 2});
    }
    void triangle(Finish f, Vec3 a, Vec3 b, Vec3 c) { triangle(f, a, b, c, normalize(cross(b - a, c - a))); }
    void quad(Finish f, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
        Mesh &mesh = batches[f];
        const auto start = static_cast<std::uint32_t>(mesh.vertices.size());
        const Vec3 n = normalize(cross(b - a, c - a));
        for (Vec3 v : {a, b, c, d})
            mesh.vertices.push_back({v, n});
        mesh.indices.insert(mesh.indices.end(), {start, start + 1, start + 2, start, start + 2, start + 3});
    }
    // Axis-aligned box; `solid` also makes it an obstacle.
    void box(Finish f, Vec3 center, Vec3 size, bool solid = false) {
        const Vec3 l = center - size * .5f, h = center + size * .5f;
        if (solid)
            scene.collision.push_back({l, h});
        quad(f, {l.x, h.y, l.z}, {l.x, h.y, h.z}, {h.x, h.y, h.z}, {h.x, h.y, l.z});
        quad(f, {l.x, l.y, l.z}, {h.x, l.y, l.z}, {h.x, l.y, h.z}, {l.x, l.y, h.z});
        quad(f, {l.x, l.y, h.z}, {h.x, l.y, h.z}, {h.x, h.y, h.z}, {l.x, h.y, h.z});
        quad(f, {h.x, l.y, l.z}, {l.x, l.y, l.z}, {l.x, h.y, l.z}, {h.x, h.y, l.z});
        quad(f, {l.x, l.y, l.z}, {l.x, l.y, h.z}, {l.x, h.y, h.z}, {l.x, h.y, l.z});
        quad(f, {h.x, l.y, h.z}, {h.x, l.y, l.z}, {h.x, h.y, l.z}, {h.x, h.y, h.z});
    }
    // Closed cylinder along any pair of end points; also used for truss members.
    void tube(Finish f, Vec3 a, Vec3 b, float radius, int sides = 12) {
        const Vec3 axis = normalize(b - a);
        const Vec3 u = normalize(cross(axis, std::abs(axis.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0})) * radius;
        const Vec3 v = cross(axis, u);
        const auto rim = [&](int i) {
            const float t = tau * i / sides;
            return u * std::cos(t) + v * std::sin(t);
        };
        for (int i = 0; i < sides; ++i) {
            const Vec3 p = rim(i), q = rim(i + 1);
            quad(f, a + p, a + q, b + q, b + p);
            // Cap triangles use a single vertex at the centre.
            triangle(f, a, a + q, a + p, -axis);
            triangle(f, b, b + p, b + q, axis);
        }
    }
    // Engraves `text` in the 5 x 7 font shared with the HUD shader; `pixel` is the size of one dot.
    void sign(Finish f, std::string_view text, Vec3 topLeft, float pixel, Vec3 right = {1, 0, 0}) {
#ifdef UNDERTOW_WALKTHROUGH
        const float width = pixel * float(text.size() * 6 - 1), height = pixel * 7;
        for (const auto &old : inscriptions) {
            Vec3 delta = topLeft - old.top, normal = {-right.z, 0, right.x};
            if (dot(right, old.right) < .999f || std::abs(dot(delta, normal)) > .025f)
                continue;
            float x = dot(delta, right);
            if (x < old.width - .012f && x + width > .012f && delta.y - height < -.012f &&
                delta.y > -old.height + .012f)
                throw std::runtime_error(
                    std::format("Overlapping inscriptions in room {}: {} and {}", room, old.name, text));
        }
        inscriptions.push_back({topLeft, right, width, height, std::string(text)});
#endif
        const Vec3 down{0, -pixel, 0}, step = right * pixel;
        for (char c : text) {
            // The font starts at the space character; anything outside it is left blank.
            const auto glyph = static_cast<std::size_t>(static_cast<unsigned char>(c)) - ' ';
            const lettering::Pair bits =
                glyph < std::size(lettering::glyphs) ? lettering::glyphs[glyph] : lettering::Pair{};
            for (int y = 0; y < 7; ++y) {
                const unsigned row = ((y < 4 ? bits.x : bits.y) >> (5 * (y % 4))) & 31u;
                // Each run of lit dots becomes one quad.
                for (int x = 0; x < 5;) {
                    if (!(row & (16u >> x))) {
                        ++x;
                        continue;
                    }
                    int end = x + 1;
                    while (end < 5 && (row & (16u >> end)))
                        ++end;
                    const Vec3 a = topLeft + step * float(x) + down * float(y), b = a + step * float(end - x);
                    quad(f, a, a + down, b + down, b);
                    x = end;
                }
            }
            topLeft = topLeft + step * 6.f;
        }
    }
    // Spherical lamp of the current room; `rgb` is its linear intensity.
    void light(Vec3 p, Vec3 rgb, float radius) {
        ++scene.lightCounts[room];
        scene.lamps.push_back({{p.x, p.y, p.z, radius}, {rgb.x, rgb.y, rgb.z, 0}});
    }
    // Turns every non-empty batch into a mesh with one instance.
    void flush() {
        for (int i = 0; i < Count; ++i) {
            if (batches[i].indices.empty())
                continue;
            const auto [color, gloss, material, mask] = finishes[i];
            scene.instances.push_back({static_cast<std::uint32_t>(scene.meshes.size()), color, gloss, material, mask,
                                       i == RotorSteel || i == RotorCopper ? Motion::Rotor : motion, room, lastRoom,
                                       index, pivot});
            scene.meshes.push_back(std::exchange(batches[i], {}));
        }
    }
    [[nodiscard]] Scene finish() {
        flush();
        scene.firstActorBox = scene.collision.size();
        for (const ActorSpec &s : actorSpecs()) {
            scene.actorPoses.push_back({s.origin, 0, 0, s.room});
            scene.collision.push_back({s.origin - s.half, s.origin + s.half});
        }
        // Per-room lists of the boxes a player in that room can touch: its own actors and
        // every static box within a metre of its floor plan.
        for (int r = 0; r < totalRooms; r++) {
            const Vec3 c = room_center(r);
            float x0, x1, z0, z1;
            if (r < mainRooms) {
                x0 = r ? gates[r - 1].x : -12;
                x1 = r < mainRooms - 1 ? gates[r].x : wingEnd;
                z0 = r ? -16.f : -20.f;
                z1 = r ? 10.f : 20.f;
            } else {
                x0 = c.x - 7;
                x1 = c.x + (r == lightWell::room ? lightWell::east : r == mirrorPool::room ? mirrorPool::east : 7.f);
                z0 = c.z - (r == transferPump::dock_room ? transferPump::gallery_end : 9.f);
                z1 = c.z + 9;
            }
            constexpr float margin = 1;
            for (std::size_t i = 0; i < scene.collision.size(); ++i) {
                const Box &b = scene.collision[i];
                const bool touches = i >= scene.firstActorBox ? actorSpecs()[i - scene.firstActorBox].room == r
                                                              : b.hi.x >= x0 - margin && b.lo.x <= x1 + margin &&
                                                                    b.hi.z >= z0 - margin && b.lo.z <= z1 + margin;
                if (touches)
                    scene.solids[r].push_back(i);
            }
        }
        return std::move(scene);
    }
};

void turbine(Builder &b) {
    constexpr Vec3 hub = kTurbineHub;
    b.scene.collision.push_back({{-4.55f, .32f, -18.40f}, {4.55f, 9.65f, -16.19f}});
    auto polar = [&](float angle, float radius, float z) {
        return hub + Vec3{std::cos(angle) * radius, std::sin(angle) * radius, z};
    };
    auto ring = [&](Finish f, float outer, float inner, float z, float depth, int count) {
        for (int i = 0; i < count; ++i) {
            float a = tau * i / count, c = tau * (i + 1) / count;
            Vec3 p = polar(a, outer, z), q = polar(c, outer, z), r = polar(c, inner, z), s = polar(a, inner, z);
            Vec3 back{0, 0, -depth};
            b.quad(f, p, q, r, s);
            b.quad(f, p, p + back, q + back, q);
            b.quad(f, r, r + back, s + back, s);
        }
    };
    b.tube(Black, hub + Vec3{0, 0, -.94f}, hub + Vec3{0, 0, -.68f}, 4.35f, 80);
    ring(Iron, 4.7f, 4.23f, .05f, .85f, 80);
    ring(Copper, 4.43f, 4.19f, .16f, .12f, 80);
    ring(Amber, 4.20f, 4.12f, .11f, .08f, 96);
    ring(Gunmetal, 4.10f, 3.68f, .07f, .78f, 80);
    ring(Jade, 3.71f, 3.59f, -.38f, .1f, 80);
    ring(Iron, 1.15f, .82f, .50f, .56f, 48);
    for (int i = 0; i < 24; ++i) {
        float a = tau * i / 24.f;
        b.tube(Gunmetal, polar(a, 4.52f, .06f), polar(a, 4.52f, .23f), .105f, 6);
        if (i % 3 == 0)
            b.tube(Amber, polar(a, 4.51f, .232f), polar(a, 4.51f, .245f), .047f, 8);
    }
    for (int i = 0; i < 15; ++i) {
        float a = tau * i / 15.f;
        b.quad(i % 3 == 0 ? RotorCopper : RotorSteel, polar(a, .88f, .22f), polar(a + .28f, 3.54f, -.34f),
               polar(a + .52f, 3.58f, -.56f), polar(a + .48f, 1.04f, -.12f));
        b.tube(RotorSteel, polar(a, .94f, .23f), polar(a + .28f, 3.54f, -.32f), .055f, 6);
    }
    b.tube(Copper, hub + Vec3{0, 0, .12f}, hub + Vec3{0, 0, .68f}, .85f, 32);
    b.tube(Motor, hub + Vec3{0, 0, .69f}, hub + Vec3{0, 0, .73f}, .61f, 32);
    b.tube(Black, hub + Vec3{0, 0, .74f}, hub + Vec3{0, 0, .76f}, .40f, 32);
    b.sign(Mark, "07", hub + Vec3{-.31f, .20f, .77f}, .053f);
    b.light({0, 6.9f, -13.3f}, {41, 12, 2}, .65f);
    b.light({-2.8f, 2.4f, -14.2f}, {3, 19, 18}, .45f);
}
void galleries(Builder &b) {
    b.box(Tile, {0, -1.22f, 0}, {23, .5f, 38}, true);
    b.box(Wall, {0, 5.5f, 18.65f}, {22.4f, 14, .65f}, true);
    b.box(Wall, {0, 5.5f, -18.65f}, {22.4f, 14, .65f}, true);
    b.box(Wall, {-11.15f, 5.5f, 0}, {.65f, 14, 37.4f}, true);
    // The east service doorway leads into the compressor room.

    b.box(Gunmetal, {0, 11.75f, 0}, {22.5f, .45f, 38});
    for (float side : {-1.f, 1.f}) {
        float x = 8.55f * side;
        b.box(Walkway, {x, .55f, 0}, {5.1f, 1.3f, 37.4f}, true);
        b.box(Stripe, {6.12f * side, 1.206f, 0}, {.23f, .012f, 36.4f});
        b.box(Gunmetal, {side * 6.01f, .63f, 0}, {.12f, .21f, 36.5f});
        for (int j = 0; j < 6; j++) {
            float z = -15.f + 6.f * j;
            // Broken parapets leave frequent openings down to the water.
            b.box(Iron, {side * 6.12f, 1.56f, z}, {.14f, .72f, .14f}, true);
            b.box(Iron, {side * 6.12f, 1.56f, z + 2.35f}, {.14f, .72f, .14f}, true);
            b.tube(Copper, {side * 6.12f, 1.94f, z - .07f}, {side * 6.12f, 1.94f, z + 2.42f}, .062f);
            b.scene.collision.push_back(
                {{side * 6.12f - .065f, 1.88f, z - .07f}, {side * 6.12f + .065f, 2.f, z + 2.42f}});
            if (side > 0 && z > -10.f && z < -3.f)
                continue;
            float cx = side * 10.04f;
            b.box(Wall, {cx, 4.75f, z}, {1.42f, 11.7f, 1.0f}, true);
            b.box(Iron, {cx, 2.35f, z}, {1.58f, .25f, 1.15f});
            b.box(Iron, {cx, 7.7f, z}, {1.68f, .40f, 1.18f});
            b.tube(Iron, {cx, 7.8f, z}, {side * 6.1f, 11.25f, z}, .34f, 4);
            b.tube(Copper, {cx - side * .52f, 7.95f, z + .46f}, {side * 6.05f, 11.2f, z + .46f}, .08f, 8);
            b.box(Gunmetal, {cx - side * .76f, 4.6f, z}, {.2f, 2.2f, .53f});
            Finish strip = (j % 3 != 1) ? Amber : Jade;
            b.box(strip, {cx - side * .87f, 4.6f, z}, {.06f, 1.82f, .23f});
            b.light({cx - side * 1.35f, 4.55f, z}, strip == Amber ? Vec3{21, 5.6f, 1.2f} : Vec3{1.3f, 12, 10}, .35f);
        }
        for (int k = 0; k < 3; k++) {
            float y = 6.05f + k * .48f;
            b.tube(k == 0 ? Copper : Gunmetal, {side * 10.68f, y, -18.3f}, {side * 10.68f, y, 18.3f}, .18f + k * .025f);
            for (float z = -16; z < 18; z += 3)
                b.tube(Iron, {side * 10.68f, y, z}, {side * 10.68f, y, z + .12f}, .24f + k * .025f);
        }
    }
    for (float z : {-15.5f, 12.8f, -4.0f}) {
        float width = z == -4.f ? 1.65f : 2.9f;
        b.box(Walkway, {0, .98f, z}, {12, .44f, width}, true);
        for (float edge : {-1.f, 1.f}) {
            b.box(Stripe, {0, 1.205f, z + edge * (width * .5f - .13f)}, {11.96f, .01f, .22f});
            b.box(Iron, {0, .76f, z + edge * width * .48f}, {12, .28f, .11f});
        }
        for (float x = -5.5f; x < 6.f; x += 2.2f)
            b.box(Jade, {x, .74f, z + width * .5f}, {1.25f, .095f, .05f});
    }
    // Stairs connect both ends of the submerged channel to the decks.
    for (int i = 0; i < 10; i++) {
        float top = 1.2f - .215f * float(i + 1);
        for (float side : {-1.f, 1.f}) {
            float z = side > 0 ? 11.35f - .32f * (i + .5f) : -14.05f + .32f * (i + .5f);
            b.box(Tile, {side * 3.85f, (top - 1.01f) * .5f, z}, {2.45f, top + 1.01f, .322f}, true);
        }
    }
    b.quad(Water, {-kPoolHalfX, kWaterY, -kPoolHalfZ}, {-kPoolHalfX, kWaterY, kPoolHalfZ},
           {kPoolHalfX, kWaterY, kPoolHalfZ}, {kPoolHalfX, kWaterY, -kPoolHalfZ});
    for (float z = -15.f; z < 18.f; z += 6.f) {
        b.box(Gunmetal, {0, 10.84f, z}, {21, .58f, .48f});
        b.box(Iron, {0, 10.5f, z}, {18.7f, .12f, .78f});
        for (float x : {-5.f, 5.f}) {
            b.box(Black, {x, 10.33f, z}, {2.35f, .26f, .84f});
            bool warm = (x > 0) == (int(z + 15) % 12 == 0);
            b.box(warm ? Amber : Ivory, {x, 10.16f, z}, {2.02f, .08f, .26f});
            b.light({x, 9.97f, z}, warm ? Vec3{10.8f, 4.4f, 1.3f} : Vec3{4.4f, 7.8f, 8.5f}, .46f);
        }
        for (float x = -8.f; x <= 8.f; x += 2.f)
            b.tube(Iron, {x, 10.7f, z}, {x + 1.8f, 11.5f, z + 1.4f}, .075f, 6);
    }
    for (float x : {-3.0f, 3.0f}) {
        b.tube(Copper, {x, -.55f, -17.4f}, {x, -.55f, 17.4f}, .22f);
        for (float z = -16.f; z < 17; z += 2.8f)
            b.tube(Iron, {x, -.55f, z}, {x, -.55f, z + .17f}, .28f);
    }
    for (float z : {-10.f, 1.f, 8.f}) {
        b.box(Jade, {5.97f, -.17f, z}, {.11f, .12f, 2.8f});
        b.box(Jade, {-5.97f, -.17f, z}, {.11f, .12f, 2.8f});
        b.light({-4.9f, .58f, z}, {.35f, 3.4f, 2.8f}, .27f);
    }
    // High contrast painted wayfinding on the turbine bulkhead and gallery wall.
    b.sign(Mark, "INTAKE", {-3.3f, 10.73f, -18.30f}, .19f);
    b.sign(Mark, "07", {-9.85f, 9.83f, -18.30f}, .26f);
    b.sign(Mark, "B2", {6.70f, 9.83f, -18.30f}, .26f);
    b.sign(Mark, "HYDRAULICS", {-10.81f, 5.55f, 2.65f}, .102f, {0, 0, -1});
    b.sign(Mark, "RELAY A", {-10.81f, 3.5f, 8.65f}, .115f, {0, 0, -1});
}
void mechanicalDetails(Builder &b) {
    for (float side : {-1.f, 1.f}) {
        // Recessed ventilation banks fill the bays between the load-bearing piers.
        for (float z = -12.f; z < 17.f; z += 6.f) {
            if (side > 0 && z == -6.f)
                continue;
            float x = side * 10.78f;
            b.box(Black, {x, 3.92f, z}, {.20f, 1.96f, 2.68f});
            for (int i = 0; i < 9; i++)
                b.box(Gunmetal, {x - side * .14f, 3.12f + i * .195f, z}, {.125f, .09f, 2.40f});
            for (float edge : {-1.f, 1.f}) {
                b.box(Iron, {x - side * .14f, 3.92f, z + edge * 1.32f}, {.16f, 2.02f, .095f});
                b.box(Iron, {x - side * .14f, 3.92f + edge * .96f, z}, {.16f, .095f, 2.67f});
            }
            b.box(Copper, {x - side * .14f, 2.49f, z}, {.12f, .045f, 2.7f});
        }
        // Header tanks and flange bolts on either side of the intake.
        Vec3 foot{side * 5.48f, 1.22f, -17.22f};
        b.scene.collision.push_back({foot - Vec3{.56f, 0, .56f}, foot + Vec3{.56f, 6.4f, .56f}});
        b.tube(Gunmetal, foot, foot + Vec3{0, 6.4f, 0}, .67f, 28);
        for (float y : {.32f, 1.7f, 4.95f, 6.15f})
            b.tube(Copper, foot + Vec3{0, y, 0}, foot + Vec3{0, y + .19f, 0}, .75f, 24);
        b.tube(Iron, foot + Vec3{0, 5.42f, 0}, foot + Vec3{side * 2.47f, 5.42f, 0}, .38f, 16);
        b.tube(Iron, foot + Vec3{side * 2.47f, 5.42f, 0}, foot + Vec3{side * 2.47f, 8.52f, 0}, .38f, 16);
        // Three hanging cable bundles with an asymmetric catenary.
        for (int j = 0; j < 3; ++j) {
            Vec3 last{};
            for (int i = 0; i <= 16; i++) {
                float u = float(i) / 16.f;
                Vec3 q{side * (7.8f - 4.2f * u) + j * .11f, 10.65f - 2.13f * std::sin(u * std::numbers::pi_v<float>),
                       6.1f - 12.3f * u};
                if (i)
                    b.tube(Black, last, q, .038f, 6);
                last = q;
            }
        }
    }
    for (float x : {-7.85f, -7.2f})
        b.tube(Copper, {x, 1.2f, -18.02f}, {x, 10.90f, -18.02f}, .067f);
    for (float y = 1.52f; y < 10.9f; y += .37f)
        b.tube(Iron, {-7.85f, y, -18.0f}, {-7.2f, y, -18.0f}, .043f);
}
void annex(Builder &b) {
    b.box(Walkway, {14.85f, .54f, -3}, {7.7f, 1.32f, 26.f}, true);

    for (float z : {-16.f, 10.f})
        b.box(Wall, {14.85f, 3.6f, z}, {7.6f, 6.5f, .45f}, true);
    b.box(Gunmetal, {14.9f, 6.86f, -3}, {7.7f, .35f, 26.f}, true);
    for (float z : {-9.55f, -4.45f}) {
        b.box(Copper, {11.12f, 3.02f, z}, {.85f, 3.64f, .35f}, true);
        b.box(Amber, {10.67f, 3.63f, z}, {.06f, 1.8f, .18f});
    }
    b.box(Stripe, {11.08f, 4.99f, -7}, {.88f, .42f, 5.5f}, true);
    b.sign(Mark, "CONTROL", {10.81f, 6.25f, -9.25f}, .106f, {0, 0, 1});
    for (float z : {-13.7f, 5.8f}) {
        b.scene.collision.push_back({{14.06f, 1.2f, z - .74f}, {15.54f, 5.53f, z + .74f}});
        b.tube(Copper, {14.8f, 1.2f, z}, {14.8f, 5.53f, z}, .86f, 24);
        b.box(Jade, {15, 6.56f, z}, {3.6f, .12f, .28f});
        // Keep the entire sampled emitter between the tank lid and the ceiling fixture.
        b.light({15, 6.23f, z}, {2.8f, 13.3f, 12.6f}, .24f);
    }
    b.sign(Mark, "PRESSURE TRIM", {18.20f, 5.68f, -14.96f}, .072f, {0, 0, 1});
    b.sign(Mark, "TRIM TO 4", {18.20f, 4.94f, -14.96f}, .072f, {0, 0, 1});
    for (int i = 0; i < 4; ++i)
        b.box(nth(Gauge1, i), {18.16f, 4.13f, -14.60f + i * .47f}, {.09f, .17f, .34f});
}
void consoles(Builder &b, int room) {
    for (int i = 0; i < int(terminals.size()); i++) {
        if (terminals[i].room != room)
            continue;
        const Vec3 a = terminals[i].position;
        b.box(Gunmetal, a + Vec3{0, .69f, 0}, {1.27f, 1.38f, .78f}, true);
        b.box(Stripe, a + Vec3{0, .22f, .405f}, {1.21f, .19f, .035f});
        b.box(Black, a + Vec3{0, 1.38f, 0}, {1.52f, .65f, .85f}, true);
        // The display strip shows live state where the shader knows the console.
        const Finish display = i == terminal::relayA                                                        ? SwitchA
                               : i == terminal::relayB                                                      ? SwitchB
                               : i == terminal::pump                                                        ? Motor
                               : i == terminal::mirror1 || i == terminal::mirror2 || i == terminal::crystal ? Violet
                               : i >= terminal::coilLeft && i <= terminal::coilRight
                                   ? nth(CoilL, i - terminal::coilLeft)
                                   : Jade;
        b.box(display, a + Vec3{-.20f, 1.39f, .435f}, {.78f, .28f, .032f});
        for (int j = 0; j < 3; j++)
            b.box(Ivory, a + Vec3{.38f, 1.27f + j * .12f, .435f}, {.20f, .042f, .04f});
        const std::string_view name = i == terminal::relayA   ? "IGNITION"
                                      : i == terminal::relayB ? "PRIMER"
                                                              : terminals[i].name;
        const float pixel = std::min(.069f, .202f / float(name.size()));
        b.sign(Mark, name, a + Vec3{-float(name.size()) * 3.f * pixel, .99f, .398f}, pixel);
    }
}
// Shells share the bulkhead between adjoining cells, so the end of a visible room is always closed.
constexpr std::string_view wingNames[wingRooms]{"LOAD CELL",   "SHOT SILO",  "ARC COURT",    "WIND TUNNEL",
                                                "WEIGH HOUSE", "TIDAL WELL", "BELL FOUNDRY", "SPRING SPAN",
                                                "IMPACT LINE", "POLAR CRANE"};
void bulkhead(Builder &b, int id, float zMin, float zMax, float roof) {
    const Gate &gate = gates[id];
    const float x = gate.x, z = gate.z, top = floorY + gateHeight;
    b.group(id, Motion::Fixed, id + 1);
    b.box(Walkway, {x, floorY - .09f, z}, {1.15f, .18f, gateHalfWidth * 2}, true);
    auto wall = [&](float from, float to) {
        b.box(Wall, {x, (roof - 1.f) * .5f, (from + to) * .5f}, {.55f, roof + 1.f, to - from}, true);
    };
    wall(zMin, z - gateHalfWidth);
    wall(z + gateHalfWidth, zMax);
    b.box(Gunmetal, {x, (top + roof) * .5f, z}, {.82f, roof - top, gateHalfWidth * 2}, true);
    for (float side : {-1.f, 1.f}) {
        float face = x + side * .36f;
        for (float edge : {-1.f, 1.f}) {
            b.box(Iron, {face, 2.97f, z + edge * (gateHalfWidth + .13f)}, {.25f, 3.56f, .23f}, true);
            b.box(Copper, {face + side * .13f, 2.96f, z + edge * (gateHalfWidth + .13f)}, {.055f, 3.35f, .067f});
        }
        b.box(Iron, {face, 4.88f, z}, {.42f, .35f, 4.42f});
        b.box(Black, {face, 3.05f, z - 2.45f}, {.20f, 1.16f, .42f});
        b.box(id < 7 ? nth(GateLamp0, id) : WingLamp, {face + side * .13f, 3.05f, z - 2.45f}, {.075f, .78f, .22f});
        Vec3 right{0, 0, -side};
        constexpr std::string_view labels[]{"01 / TRIM", "02 / OPTICS", "03 / GRID", "04 / COMMS",
                                            "05 / CRYO", "06 / PHASE",  "07 / DOCK"};
        b.sign(Mark, id < 7 ? labels[id] : wingNames[id - 7], {face + side * .22f, 5.52f, z + side * 1.42f}, .045f,
               right);
    }
    if (int branch = branch_index(id); branch >= 0) {
        Vec3 panel{x - .55f, 3.20f, z + 3.62f};
        b.box(Black, panel, {.13f, 1.48f, 2.68f});
        for (int row = 0; row < 2; ++row) {
            const float y = panel.y + .32f - row * .64f;
            b.sign(Mark, row ? "LOWER" : "UPPER", {panel.x - .080f, y + .11f, panel.z - 1.14f}, .03f, {0, 0, 1});
            for (int j = 0; j < rooms_per_branch; ++j) {
                b.group(id, Motion::Fixed, id + 1, branch * rooms_per_junction + row * rooms_per_branch + j);
                b.box(CircuitLamp, {panel.x - .099f, y, panel.z + .07f + j * .34f}, {.05f, .23f, .23f});
            }
            b.group(id, Motion::Fixed, id + 1);
        }
    }
    b.group(id, Motion::Door, id + 1, id);
    b.scene.doorColliders[id] = b.scene.collision.size();
    b.box(Gunmetal, {x, floorY + gateHeight * .5f, z}, {.42f, gateHeight, gateHalfWidth * 2}, true);
    for (float side : {-1.f, 1.f}) {
        float face = x + side * .224f;
        for (float e : {-1.f, 1.f}) {
            b.box(Iron, {face, 3.08f, z + e * .91f}, {.075f, 2.95f, 1.63f});
            b.tube(Copper, {face + side * .055f, 3.99f, z + e * 1.66f}, {face + side * .055f, 3.30f, z + e * .36f},
                   .052f, 6);
            for (int j = 0; j < 3; ++j)
                b.box(Black, {face + side * .064f, 2.24f + j * .16f, z + e * .96f}, {.026f, .047f, 1.13f});
        }
        b.box(Stripe, {face + side * .04f, 1.36f, z}, {.05f, .23f, 3.72f});
    }
}
void shell(Builder &b, float x0, float x1, float roof, Finish floor) {
    float mid = (x0 + x1) * .5f, width = x1 - x0;
    b.box(floor, {mid, .86f, -3}, {width, .68f, 26.0f}, true);
    b.box(Gunmetal, {mid, roof + .22f, -3}, {width, .44f, 26.6f}, true);
    for (float z : {-16.f, 10.f}) {
        if (branch_index(b.room) < 0) {
            b.box(Wall, {mid, (roof + floorY) * .5f, z}, {width, roof - floorY, .46f}, true);
            continue;
        }
        float x = x0 + 2.14f;
        for (auto [lo, hi] : {std::pair{x0, x - 1.42f}, std::pair{x + 1.42f, x1}})
            b.box(Wall, {(lo + hi) * .5f, (roof + floorY) * .5f, z}, {hi - lo, roof - floorY, .46f}, true);
        b.box(Wall, {x, (roof + floorY + 3.8f) * .5f, z}, {2.84f, roof - floorY - 3.8f, .46f}, true);
    }
    for (float x = x0 + 1.4f; x < x1; x += 3.5f) {
        b.box(Iron, {x, roof - .16f, -3}, {.32f, .32f, 25.6f});
        for (float z : {-15.65f, 9.65f})
            if (branch_index(b.room) < 0 || std::abs(x - x0 - 2.14f) > 1.63f)
                b.box(Iron, {x, (roof + floorY) * .5f, z}, {.34f, roof - floorY, .32f});
    }
}
void band(Builder &b, Finish f, Vec3 c, float r, float thickness, int segments = 40) {
    for (int i = 0; i < segments; ++i) {
        float a = tau * i / segments, k = tau * (i + 1) / segments;
        Vec3 u{std::cos(a), 0, std::sin(a)}, v{std::cos(k), 0, std::sin(k)};
        b.quad(f, c + u * r, c + v * r, c + v * (r - thickness), c + u * (r - thickness));
        Vec3 down{0, -.09f, 0};
        b.quad(f, c + u * r, c + u * r + down, c + v * r + down, c + v * r);
    }
}
void optics(Builder &b) {
    shell(b, 18.6f, 35.8f, 7.8f, Tile);
    b.sign(Mark, "OPTICAL TRANSFER", {20.0f, 6.85f, -15.74f}, .125f);
    b.sign(Mark, "M1 / M2 / CRYSTAL / RX", {23.8f, 4.52f, -15.74f}, .079f);
    for (float x : {21.f, 26.6f, 32.2f}) {
        b.box(Black, {x, 7.45f, -6.4f}, {.78f, .32f, 10.1f});
        b.box(Ivory, {x, 7.24f, -6.4f}, {.29f, .075f, 9.6f});
        b.light({x, 6.92f, -6.4f}, {8, 11, 14}, .28f);
    }
    // Faceted optical blanks in individual metal seats, backlit through their solid volumes.
    for (int i = 0; i < 5; i++) {
        float x = 20.9f + i * 2.9f, z = 1.83f;
        Vec3 p{x, 1.2f, z};
        float r = .68f + (i % 2) * .13f, h = 2.f + (i % 3) * .58f;
        b.tube(Gunmetal, p, p + Vec3{0, .38f, 0}, r + .20f, 20);
        b.scene.collision.push_back({p - Vec3{r, 0, r}, p + Vec3{r, h + .4f, r}});
        b.tube(i % 2 ? GlassB : GlassA, p + Vec3{0, .39f, 0}, p + Vec3{0, h + .40f, 0}, r, 3 + i % 3);
        band(b, i % 2 ? Violet : Jade, p + Vec3{0, .37f, 0}, r + .19f, .11f);
        b.box(Gunmetal, {x, 3.25f, 3.90f}, {.45f, 4.10f, .25f}, true);
        b.box(i % 2 ? Violet : Jade, {x, 3.55f, 3.72f}, {.13f, 3.4f, .08f});
        b.light({x, 3.7f, 3.25f}, i % 2 ? Vec3{6, 1, 10} : Vec3{1, 7, 7}, .25f);
    }
    // The glass mesh and the optical solver share the very same cut facets.
    Vec3 jewel = crystalPivot;
    b.tube(Black, jewel + Vec3{0, 1.2f, 0}, jewel + Vec3{0, 1.58f, 0}, 1.42f, 48);
    band(b, Copper, jewel + Vec3{0, 1.65f, 0}, 1.27f, .08f);
    for (int i = 0; i < 8; ++i) {
        float a = tau * i / 8.f;
        Vec3 r{std::cos(a), 0, std::sin(a)};
        b.tube(Ivory, jewel + Vec3{0, 1.65f, 0} + r * 1.30f, jewel + Vec3{0, 1.65f, 0} + r * 1.40f, .026f, 8);
    }
    b.tube(Iron, jewel + Vec3{0, 4.84f, 0}, jewel + Vec3{0, 7.46f, 0}, .11f);
    band(b, Copper, jewel + Vec3{0, 4.88f, 0}, .89f, .17f);
    b.scene.collision.push_back({jewel + Vec3{-1.35f, 1.2f, -1.35f}, jewel + Vec3{1.35f, 4.65f, 1.35f}});
    b.group(2, Motion::Crystal);
    for (const CrystalFacet &f : crystalFacets())
        b.triangle(GlassB, f.a, f.b, f.c);
    b.tube(Violet, {.86f, 1.71f, 0}, {1.27f, 1.71f, 0}, .060f, 8);
    b.group(2);
    b.box(Black, beamSource - Vec3{.19f, 0, 0}, {.40f, .64f, .64f});
    b.box(Black, {26.f, 3.12f, -5.16f}, {.65f, .67f, .18f});
    b.tube(Iron, {26.f, 1.2f, -5.16f}, {26.f, 3.0f, -5.16f}, .10f);
    b.box(Black, {20.01f, 3.12f, -13.f}, {.18f, .67f, .65f});
    b.tube(Iron, {20.01f, 1.2f, -13.f}, {20.01f, 3.0f, -13.f}, .10f);
    b.tube(Iron, {beamSource.x, 1.2f, beamSource.z}, beamSource, .22f);
    // A matte witness screen makes a missed beam visible next to the live detector.
    b.box(Screen, {receiver.x + .09f, 4.f, -11.6f}, {.18f, 4.70f, 6.8f}, true);
    for (float z : {-14.75f, -8.45f})
        b.tube(Iron, {receiver.x + .09f, floorY, z}, {receiver.x + .09f, 2.0f, z}, .14f);
    for (int i = 0; i < 13; ++i)
        b.box(Pearl, {receiver.x - .012f, 1.78f, -14.6f + .5f * i}, {.02f, i % 2 == 0 ? .18f : .08f, .022f});
    for (int i = 0; i < 9; ++i)
        b.box(Pearl, {receiver.x - .012f, 2.f + .5f * i, -14.82f}, {.02f, .022f, i % 2 == 0 ? .18f : .08f});
    b.tube(Copper, receiver + Vec3{-.006f, 0, 0}, receiver + Vec3{.019f, 0, 0}, receiverRadius + .12f, 32);
    b.tube(Black, receiver + Vec3{-.010f, 0, 0}, receiver, receiverRadius + .065f, 32);
    b.tube(Sensor, receiver + Vec3{-.014f, 0, 0}, receiver, receiverRadius, 32);
    for (float side : {-1.f, 1.f}) {
        b.box(Pearl, receiver + Vec3{-.012f, 0, side * .49f}, {.018f, .023f, .19f});
        b.box(Pearl, receiver + Vec3{-.012f, side * .47f, 0}, {.018f, .15f, .023f});
    }
    b.sign(Mark, "RX", receiver + Vec3{-.02f, .74f, -.23f}, .052f, {0, 0, 1});
    for (unsigned m = 0; m < 2; m++) {
        Vec3 c = mirrorCenters[m], p{c.x, 1.2f, c.z};
        b.tube(Gunmetal, p, p + Vec3{0, .48f, 0}, .91f, 24);
        b.tube(Copper, p + Vec3{0, .48f, 0}, c, .16f, 16);
        b.scene.collision.push_back({p - Vec3{.81f, 0, .81f}, c + Vec3{.81f, 1.f, .81f}});
        b.group(2, Motion(int(Motion::Mirror0) + int(m)));
        // Local front is +X. The renderer rotates the entire framed panel about the pedestal.
        b.quad(Silver, {0, -.84f, -1.02f}, {0, .84f, -1.02f}, {0, .84f, 1.02f}, {0, -.84f, 1.02f});
        for (float k : {-1.f, 1.f}) {
            b.box(Pearl, {0, k * .89f, 0}, {.15f, .11f, 2.26f});
            b.box(Copper, {0, 0, k * 1.08f}, {.15f, 1.68f, .12f});
        }
        b.group(2);
    }
    b.group(2, Motion::Impact);
    b.tube(Beam, {0, 0, 0}, {.009f, 0, 0}, .082f, 16);
    // One unit tube serves every leg of the beam; the renderer stretches an instance along each segment.
    b.group(2, Motion::Beam);
    b.tube(Beam, {0, 0, 0}, {1, 0, 0}, .029f, 10);
    b.group(2);
    Instance segment = b.scene.instances.back();
    for (unsigned i = 1; i < maxBeamSegments; ++i) {
        segment.motionIndex = i;
        b.scene.instances.push_back(segment);
    }
}
void induction(Builder &b) {
    shell(b, 35.8f, 52.8f, 9.8f, Walkway);
    b.box(Black, {44.35f, 7.73f, -10.64f}, {9.62f, 1.41f, .16f});
    for (float x : {39.92f, 48.78f})
        b.tube(Iron, {x, 8.35f, -10.64f}, {x, 9.8f, -10.64f}, .043f);
    b.sign(Mark, "INDUCTION GRID", {40.1f, 8.22f, -10.543f}, .095f);
    b.sign(Mark, "LINKED CIRCUITS", {40.1f, 7.44f, -10.543f}, .045f);
    for (int j = 0; j < 3; j++) {
        float x = terminals[7 + j].position.x;
        Vec3 p{x, 1.2f, -12.55f};
        b.tube(Iron, p, p + Vec3{0, .64f, 0}, 1.38f, 28);
        b.tube(Black, p, p + Vec3{0, 5.75f, 0}, .71f, 28);
        for (int k = 0; k < 12; k++) {
            float y = .83f + .37f * k;
            band(b, Copper, p + Vec3{0, y, 0}, 1.09f, .29f, 32);
            if (k % 3 == 1)
                b.tube(nth(CoilL, j), p + Vec3{0, y + .12f, 0}, p + Vec3{0, y + .26f, 0}, .83f, 28);
        }
        b.scene.collision.push_back({p - Vec3{1.24f, 0, 1.24f}, p + Vec3{1.24f, 5.8f, 1.24f}});
        b.tube(Iron, p + Vec3{0, 5.7f, 0}, p + Vec3{0, 8.2f, 0}, .29f);
        b.box(Amber, {x, 8.83f, -7.2f}, {.43f, .16f, 5.4f});
        b.light({x, 8.43f, -7.2f}, {20, 7, 1.6f}, .34f);
        b.light({x, 4.0f, -14.8f}, {2, 3.5f, 11}, .30f);
        b.box(Stripe, {x, 1.209f, -7.1f}, {2.23f, .014f, .18f});
    }
    for (int i = 0; i < 4; i++) {
        float y = 2.25f + i * .62f;
        b.tube(i % 2 ? Copper : Iron, {39.65f, y, 9.39f}, {52.35f, y, 9.39f}, .18f);
    }
}
void observatory(Builder &b) {
    shell(b, 52.8f, 69.f, 8.45f, Gunmetal);
    b.box(Black, {61, 5.f, -15.6f}, {13.75f, 5.35f, .24f});
    b.box(Stars, {61, 5.f, -15.44f}, {13.2f, 4.94f, .04f});
    for (float x : {54.3f, 58.7f, 63.28f, 67.7f})
        b.box(Iron, {x, 5.f, -15.29f}, {.17f, 5.21f, .21f});
    for (float x : {55.0f, 61.f, 67.f}) {
        b.box(Jade, {x, 7.85f, -6}, {.18f, .12f, 5.3f});
        b.light({x, 7.42f, -6}, {3.5f, 8.f, 10.f}, .3f);
        b.light({x, 5.5f, -14.8f}, {2, 4, 8.8f}, .31f);
    }
    b.box(Iron, {61, 2.17f, -11.84f}, {6.9f, 1.94f, 1.03f}, true);
    for (int i = 0; i < 4; i++) {
        b.box(nth(Radio1, i), {58.75f + 1.45f * i, 2.56f, -11.30f}, {1.17f, .38f, .045f});
        b.sign(Mark, std::string_view{"1234"}.substr(i, 1), {58.64f + 1.45f * i, 2.26f, -11.29f}, .051f);
    }
    b.sign(Mark, "BEACON 03", {58.2f, 3.75f, -11.90f}, .073f);
    b.box(Gunmetal, {60.4f, 3.44f, -12.06f}, {5.54f, .91f, .25f});
    for (float x : {54.1f, 67.5f}) {
        for (int i = 0; i < 6; i++) {
            b.box(Black, {x, 2.1f + .56f * i, -13.65f}, {1.03f, .46f, .83f}, true);
            b.box(i % 3 == 1 ? Amber : Jade, {x - .25f, 2.12f + .56f * i, -13.21f}, {.20f, .05f, .025f});
        }
    }
    b.sign(Mark, "DEEP RANGE", {55.8f, 8.42f, -15.72f}, .077f);
}
void cryogenics(Builder &b) {
    shell(b, 69.f, 85.6f, 8.35f, Tile);
    b.box(Gunmetal, {77.1f, 6.89f, -9.69f}, {10.24f, 1.44f, .20f});
    for (float x : {72.25f, 81.95f})
        b.tube(Iron, {x, 7.48f, -9.69f}, {x, 8.35f, -9.69f}, .045f);
    b.sign(Mark, "CRYOGENIC EXCHANGE", {72.34f, 7.46f, -9.578f}, .086f);
    for (int i = 0; i < 2; i++) {
        float x = i ? 79.6f : 74.9f, cap = i ? 3.f : 5.f, top = 1.75f + cap * .72f;
        Vec3 p{x, 0, -12.f};
        b.tube(Gunmetal, p + Vec3{0, floorY, 0}, p + Vec3{0, 1.76f, 0}, 1.60f, 36);
        b.tube(GlassA, p + Vec3{0, 1.76f, 0}, p + Vec3{0, top + .32f, 0}, 1.32f, 40);
        b.tube(Iron, p + Vec3{0, top + .32f, 0}, p + Vec3{0, top + .58f, 0}, 1.52f, 36);
        b.tube(Copper, p + Vec3{0, top + .58f, 0}, p + Vec3{0, 7.59f, 0}, .29f, 16);
        b.scene.collision.push_back({p + Vec3{-1.5f, floorY, -1.5f}, p + Vec3{1.5f, top + .58f, 1.5f}});
        for (int side : {-1, 1})
            b.tube(Pearl, p + Vec3{side * 1.4f, 1.6f, 0}, p + Vec3{side * 1.4f, top + .45f, 0}, .075f);
        for (int j = 0; j <= int(cap); ++j) {
            float y = 1.75f + j * .72f;
            b.box(!i && j == 4 ? Amber : Pearl, {x - 1.54f, y, -11.7f}, {.35f, .065f, .14f});
            b.sign(Mark, std::string_view{"012345"}.substr(j, 1), {x - 1.94f, y + .13f, -11.59f}, .040f);
        }
        band(b, Jade, p + Vec3{0, 1.67f, 0}, 1.54f, .08f);
        b.group(5, i ? Motion::TankB : Motion::TankA);
        b.tube(Coolant, {0, 0, 0}, {0, 1, 0}, 1.27f, 40);
        b.group(5);
        b.light({x, 5.2f, -9.95f}, i ? Vec3{2, 10, 15} : Vec3{3, 15, 13}, .32f);
    }
    b.tube(Copper, {74.9f, 7.59f, -12}, {79.6f, 7.59f, -12}, .30f, 16);
    for (int i = 0; i < 4; ++i) {
        float x = 70.8f + i * 4.25f;
        b.box(Iron, {x, 7.91f, -5.5f}, {.7f, .37f, 8.f});
        b.box(Ivory, {x, 7.68f, -5.5f}, {.18f, .075f, 7.4f});
        b.light({x, 7.28f, -6.7f}, {6.5f, 8.f, 10.f}, .28f);
    }
    b.sign(Mark, "A  5L", {72.37f, 6.67f, -9.578f}, .049f);
    b.sign(Mark, "B  3L", {75.46f, 6.67f, -9.578f}, .049f);
    b.sign(Mark, "TARGET A 4L", {78.12f, 6.67f, -9.578f}, .049f);
}
void resonance(Builder &b) {
    shell(b, 85.6f, 102.4f, 9.45f, Gunmetal);
    b.sign(Mark, "RESONANCE ENGINE", {88.f, 8.60f, -15.74f}, .125f);
    for (int i = 0; i < 3; ++i) {
        Vec3 c{89.45f + i * 4.55f, 4.76f, -12.5f};
        b.tube(Gunmetal, {c.x, floorY, c.z}, {c.x, 2.94f, c.z}, .50f, 16);
        b.box(Iron, {c.x, 2.f, c.z}, {2.65f, 1.6f, 1.04f}, true);
        b.box(Black, {c.x, 4.85f, -13.25f}, {4.26f, 4.75f, .46f});
        for (int j = 0; j < 48; ++j) {
            float a = tau * j / 48.f, z = tau * (j + 1) / 48.f;
            Vec3 v{std::cos(a), std::sin(a), 0}, w{std::cos(z), std::sin(z), 0};
            b.tube(j % 6 == 0 ? Pearl : Copper, c + v * 2.02f, c + w * 2.02f, .095f, 8);
            b.tube(PulseRing, c + v * 1.75f, c + w * 1.75f, .115f, 8);
            if (j % 4 == 0)
                b.tube(Iron, c + v * 1.42f, c + v * 1.58f, .035f, 6);
        }
        b.box(Amber, c + Vec3{0, 2.19f, .02f}, {.13f, .41f, .15f});
        b.tube(GlassB, c + Vec3{0, 0, -.48f}, c + Vec3{0, 0, .35f}, .51f, 8);
        b.sign(Mark, std::string_view{"III"}.substr(0, i + 1), c + Vec3{-.25f, -2.12f, .38f}, .065f);
        b.light(c + Vec3{0, .72f, 1.36f}, {9, 3, 15}, .3f);
        b.box(Amber, {c.x, 8.92f, -5}, {.31f, .12f, 4.55f});
        b.light({c.x, 8.60f, -5.4f}, {13, 6, 2}, .32f);
    }
}
void launchDock(Builder &b) {
    shell(b, 102.4f, 120.4f, 10.f, Walkway);
    b.box(Black, {111.6f, 5.35f, -15.59f}, {16.85f, 7.72f, .26f});
    b.box(Dawn, {111.6f, 5.35f, -15.42f}, {16.35f, 7.26f, .055f});
    for (float x : {103.37f, 119.83f}) {
        b.box(Pearl, {x, 5.33f, -15.28f}, {.17f, 7.57f, .31f});
        b.box(Jade, {x, 5.33f, -15.09f}, {.062f, 6.90f, .09f});
    }
    for (int i = 0; i < 9; i++) {
        Vec3 p = starPlate(i);
        b.box(Black, p + Vec3{0, .027f, 0}, {2.19f, .054f, 2.19f});
        b.box(StarPlate, p + Vec3{0, .064f, 0}, {2.06f, .02f, 2.06f});
    }
    // A physical plotting board, aligned like the floor grid as viewed from the entry gallery.
    b.box(Black, {105.f, 3.35f, -10.6f}, {2.92f, 3.80f, .35f}, true);
    auto chart = [](int i) { return Vec3{104.23f + .77f * (i % 3), 2.47f + .77f * (i / 3), -10.39f}; };
    for (int i = 0; i < 9; ++i)
        b.tube(Iron, chart(i), chart(i) + Vec3{0, 0, .08f}, .13f, 12);
    for (unsigned j = 0; j < starRoute.size(); ++j) {
        Vec3 a = chart(starRoute[j]) + Vec3{0, 0, .11f};
        if (j)
            b.tube(Jade, chart(starRoute[j - 1]) + Vec3{0, 0, .10f}, a, .034f, 8);
        b.tube(j == 0 ? Amber : Jade, a, a + Vec3{0, 0, .04f}, .092f, 12);
    }
    b.sign(Mark, "FLIGHT PATH", {103.81f, 4.91f, -10.39f}, .038f);
    b.sign(Mark, "START GOLD", {103.95f, 2.05f, -10.38f}, .036f);
    for (int j = 0; j < 4; ++j) {
        float x = 104.25f + 4.55f * j;
        b.tube(Iron, {x, 7.95f, 3.6f}, {x, 9.65f, -4.f}, .17f);
        b.box(Ivory, {x, 9.28f, -5.0f}, {.22f, .12f, 5.3f});
        b.light({x, 8.93f, -5.5f}, {8.0f, 9.5f, 13.f}, .34f);
    }
    b.sign(Mark, "DEPARTURES", {106.0f, 9.48f, -15.71f}, .109f);
}
#include "WorkshopScene.inl"

// Deck exhibits use the workshop geometry helpers.
#include "DeckScene.inl"
} // namespace
Scene buildPumpingStation() {
    Builder station;
    galleries(station);
    turbine(station);
    mechanicalDetails(station);
    consoles(station, rooms::intake);
    station.sign(Mark, "PRIME BEFORE IGNITION", {-4.8f, 2.67f, -18.29f}, .065f);

    using Hall = void (*)(Builder &);
    constexpr Hall halls[]{annex, optics, induction, observatory, cryogenics, resonance, launchDock};
    for (int r = rooms::pressure_trim; r < wingFirst; ++r) {
        station.group(r);
        halls[r - rooms::pressure_trim](station);
        consoles(station, r);
        serviceGallery(station, r);
    }
    for (int r = wingFirst; r < mainRooms; ++r) {
        station.group(r);
        physicalHall(station, r);
        consoles(station, r);
        serviceGallery(station, r);
    }
    for (std::size_t i = 0; i < actorSpecs().size(); ++i)
        actorGeometry(station, i);
    for (int i = 0; i < int(gates.size()); i++) {
        // The first bulkhead spans the tall intake hall; the old station has lower ceilings than the wing.
        const bool intake = i == 0;
        const float roof = intake || i >= 7 ? 12.f : i == 1 ? 8.15f : 10.15f;
        bulkhead(station, i, intake ? -18.9f : -16.25f, intake ? 18.9f : 10.25f, roof);
    }
    for (int r = mainRooms; r < totalRooms; r++)
        buildDeck(station, r);
    return station.finish();
}

void Scene::disturb(Vec3 point, float strength) {
    ripples[rippleHead++ % ripples.size()] = {point.x, point.z, rippleClock, strength};
}

// Verlet integration of a 6 x 4 grid of nodes hung from its top row, with structural and
// diagonal distance constraints. A draught moves the cloth; the loom's tension stiffens it.
void Scene::animateFabric(float dt, int room) {
    if (dt <= 0)
        return;
    constexpr int columns = 6, rows = 4;
    constexpr float spacingX = .62f, spacingY = .57f, diagonal = .8422f; // hypot(spacingX, spacingY)
    if (fabric[columns - 1].x == 0)                                      // not laid out yet, or just reset
        for (int j = 0; j < rows; j++)
            for (int i = 0; i < columns; i++)
                fabric[j * columns + i] = previousFabric[j * columns + i] = Vec3{i * spacingX, -j * spacingY, 0};
    const float tension =
        room == mainRooms + sideRoom::loomTension ? float(meters[sideRoom::loomTension].a) * .19f : 0.f;
    for (int j = 1; j < rows; j++)
        for (int i = 0; i < columns; i++) {
            const int k = j * columns + i;
            const Vec3 p = fabric[k];
            fabric[k] =
                p + (p - previousFabric[k]) * (.992f - .012f * tension) +
                Vec3{.6f, -8.1f, 2.9f + (4.2f - 2.1f * tension) * std::sin(clock * 1.8f + i * .47f + j * .28f)} *
                    (dt * dt);
            previousFabric[k] = p;
        }
    // The top row is pinned: only the free end of a constraint moves.
    const auto constrain = [&](int i, int j, float rest) {
        const Vec3 d = fabric[j] - fabric[i];
        const float len = length(d);
        if (len < .0001f)
            return;
        const Vec3 correction = d * ((len - rest) / len);
        const bool freeI = i >= columns, freeJ = j >= columns;
        if (freeI && freeJ) {
            fabric[i] = fabric[i] + correction * .5f;
            fabric[j] = fabric[j] - correction * .5f;
        } else if (freeI)
            fabric[i] = fabric[i] + correction;
        else if (freeJ)
            fabric[j] = fabric[j] - correction;
    };
    for (int pass = 0; pass < 5; pass++)
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < columns; x++) {
                const int k = y * columns + x;
                if (x)
                    constrain(k - 1, k, spacingX);
                if (y)
                    constrain(k - columns, k, spacingY);
                if (x && y)
                    constrain(k - columns - 1, k, diagonal);
                if (x < columns - 1 && y)
                    constrain(k - columns + 1, k, diagonal);
            }
}
