#pragma once
// Procedural level construction: geometry batched by surface finish, and the kit of parts the sectors share.

#include "Scene.h"

#include <algorithm>
#include <array>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

inline constexpr float wallThickness = .275f; // Thickness built on each side of a sector boundary.
inline constexpr float tau = 2 * std::numbers::pi_v<float>;

// Surface finishes, in the order of Builder::finishes.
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
    Violet,
    Mark,
    Tile,
    Black,
    RotorSteel,
    RotorCopper,
    Glass,
    Silver,
    Pearl,
    Slate,
    Olive,
    Crimson,
    Enamel,
    Panel,
    BasinTile,
    Coolant,
    Interlock,
    Planet,
    Dawn,
    Starfield,
    Rift,
    Blaze,
    Arc,
    Brick,
    Soot,
    Planks,
    Timber,
    Rust,
    Cobble,
    Plaster,
    Sky,
    Ember,
    Sandstone,
    Marble,
    Mossy,
    Gold,
    Lava,
    Snow,
    Ice,
    Basalt,
    Flesh,
    Blood,
    Terminal,
    Count
};

// Collects geometry into one mesh per finish. group() closes the current set of meshes and starts
// the next, so that everything added between two calls shares a sector range and a motion.
class Builder {
  public:
    Scene scene;
    int room = 0;

    // `other` is the far sector of geometry that two sectors share; `slot` and `centre` feed the motion.
    void group(int next, Motion movement = Motion::Fixed, int other = -1, unsigned slot = 0, Vec3 centre = {});
    // Flat-shaded or smooth per-vertex-normal triangle; the normal follows the winding unless given.
    void triangle(Finish f, Vec3 a, Vec3 b, Vec3 c, Vec3 n);
    void triangle(Finish f, Vec3 a, Vec3 b, Vec3 c, Vec3 na, Vec3 nb, Vec3 nc);
    void triangle(Finish f, Vec3 a, Vec3 b, Vec3 c) { triangle(f, a, b, c, normalize(cross(b - a, c - a))); }
    void quad(Finish f, Vec3 a, Vec3 b, Vec3 c, Vec3 d);
    // Axis-aligned box; `solid` also makes it an obstacle.
    void box(Finish f, Vec3 center, Vec3 size, bool solid = false);
    // An obstacle without geometry of its own, between two opposite corners whichever way round they are given.
    void block(Vec3 p, Vec3 q) {
        scene.collision.push_back({{std::min(p.x, q.x), std::min(p.y, q.y), std::min(p.z, q.z)},
                                   {std::max(p.x, q.x), std::max(p.y, q.y), std::max(p.z, q.z)}});
    }
    // Closed cylinder between two end points with smooth radial wall normals; also used for truss members.
    // Fewer than 10 `sides` are raised to 10.
    void tube(Finish f, Vec3 a, Vec3 b, float radius, int sides = 16);
    // Engraves `text` in the 5 x 7 font shared with the HUD shader; `pixel` is the size of one dot.
    void sign(Finish f, std::string_view text, Vec3 topLeft, float pixel, Vec3 right = {1, 0, 0});
    // Spherical lamp of the current sector; `rgb` is its linear intensity. A flickering lamp has a failing ballast.
    void light(Vec3 p, Vec3 rgb, float radius, bool flicker = false);
    [[nodiscard]] Scene finish();

  private:
    struct Placed {
        int room;
        gpu::Lamp lamp;
    };
    void flush();

    std::array<Mesh, Count> batches_;
    std::vector<Placed> lamps_;
    int lastRoom_ = 0;
    Motion motion_ = Motion::Fixed;
    unsigned index_ = 0;
    Vec3 pivot_{};
};

// A local frame on a wall or in front of a prop: `u` runs to the right of somebody facing it, `n` points at them.
struct Frame {
    Vec3 origin, u, n;

    [[nodiscard]] Vec3 at(float along, float y, float out) const {
        return origin + u * along + n * out + Vec3{0, y, 0};
    }
    // Extents of an axis-aligned box that is `along` wide, `height` tall and `depth` deep in this frame.
    [[nodiscard]] Vec3 size(float along, float height, float depth) const {
        return {std::abs(u.x) * along + std::abs(n.x) * depth, height, std::abs(u.z) * along + std::abs(n.z) * depth};
    }
};
// Frame of something at `origin` that faces along the axis `n`.
[[nodiscard]] constexpr Frame facing(Vec3 origin, Vec3 n) { return {origin, {n.z, 0, -n.x}, n}; }

enum class Side { xLo, xHi, zLo, zHi };
// Frame at the middle of the inner face of a wall of sector `room`, at height zero.
[[nodiscard]] Frame wallFrame(int room, Side side);

// Ceiling with beams and the four walls with their door openings; the beams may rest on pilasters.
// What a room is made of.
struct Trim {
    Finish wall = Wall, ceiling = Gunmetal, beam = Iron;
    bool beams = true;
};
void enclosure(Builder &, int room, bool pilasters = true, const Trim &trim = {});
// The enclosure on a plain floor slab.
void shell(Builder &, int room, Finish floor, bool pilasters = true, const Trim &trim = {});
// Floor slab of `room` around a rectangular pit.
void floorAround(Builder &, int room, Finish floor, float x0, float x1, float z0, float z1);
// The inner half of one wall of `room` from `base` up to the ceiling, with door openings.
void wall(Builder &, int room, Side side, float base, Finish finish = Wall);
// Frame, status lamps, labels and the sliding panel of door `id`.
void portal(Builder &, int id);

// Text centred on `centre`, facing `n`.
void label(Builder &, std::string_view text, Vec3 centre, Vec3 n, float pixel, Finish f = Mark);
// The same on a black board that stands clear of the pilasters of a wall.
void plaque(Builder &, std::string_view text, const Frame &face, float along, float y, float pixel);

// `base` is the centre of the underside of a prop.
void crate(Builder &, Vec3 base, Vec3 size, Finish body = Copper);
// A loose barrel; a crimson one holds fuel and blows up when shot.
void barrel(Builder &, Vec3 base, Finish body = Crimson);
// A loose crate that can be pushed about.
void looseCrate(Builder &, Vec3 base, float side, float height);
// Only the geometry of a barrel.
void barrelParts(Builder &, Vec3 base, Finish body);
inline constexpr float kBarrelHeight = 1.15f;
void ball(Builder &, Finish f, Vec3 centre, float radius);
void pillar(Builder &, Vec3 base, float width, float top, Vec3 face, Finish strip, Vec3 glow);
// Concrete barrier one metre high with a hazard band.
void barrier(Builder &, Vec3 base, bool alongX, float length);
// Solid steps climbing along the axis `dir` from `foot`, the middle of the lowest edge.
void steps(Builder &, Vec3 foot, Vec3 dir, int count, float width, Finish f = Walkway);
// Handrail between two points of a deck, along X or Z.
void railing(Builder &, Vec3 a, Vec3 b);
// Raised deck with its top at `top`, on posts down to `ground`.
void deck(Builder &, float x0, float x1, float z0, float z1, float top, float ground);
// Climbs towards -Z onto a deck 3.15 m above `foot`; the edge of that deck lies 0.48 m behind the foot.
void ladder(Builder &, Vec3 foot);
// Strip light hung at `p` from a ceiling at `roof`.
void hangingLamp(Builder &, Vec3 p, float roof, bool alongX, Finish tube, Vec3 rgb, bool flicker = false);
// Vertical strip light on the surface that `face` lies on.
void wallLamp(Builder &, const Frame &face, float along, float y, Finish tube, Vec3 rgb);
// Equipment cabinet 1 m wide and 2.3 m tall with indicator strips; the frame stands at the middle of its footprint.
void rack(Builder &, const Frame &front);
// Desk 2.2 m wide with a display; the operator stands in front of it.
void desk(Builder &, const Frame &front, Finish display);
// Pipes along a wall between two positions.
void pipes(Builder &, const Frame &wall, float from, float to, float y, int count);
// Wall fan facing -Z.
void blower(Builder &, Vec3 hub, float radius);
// Freight container 6.1 m long.
void container(Builder &, Vec3 base, bool alongX, Finish body);
// Tiled lining of a pit in the deck, `bottom` being its floor, with water up to `surface`.
void basin(Builder &, float x0, float x1, float z0, float z1, float bottom, float surface);

void buildIntake(Builder &);
void buildLoadingBay(Builder &);
void buildReactor(Builder &);
void buildCommandDeck(Builder &);
void buildArmory(Builder &);
void buildHangar(Builder &);
void buildBarracks(Builder &);
void buildGenerator(Builder &);
void buildDepot(Builder &);
void buildLaboratory(Builder &);
void buildPumps(Builder &);
void buildGateway(Builder &);
void buildFoundry(Builder &); // the ten sectors of the second level
void buildTemple(Builder &);  // the nine sectors of the third level
void buildGlacier(Builder &); // the fourth level, a polar outpost
void buildOrbital(Builder &); // the fifth, a station in orbit
void buildInferno(Builder &); // the sixth level
// The ring of iron blocks around a rift whose middle is `hub`; it stands across Z.
void riftGate(Builder &, Vec3 hub);
