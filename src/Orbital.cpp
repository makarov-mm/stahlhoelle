// The fifth level: a station in orbit. White panels, strips of blue light and windows on the planet and the
// stars: an airlock, the concourse, the gardens, the sleepers' bay, the observatory, the engine room and the
// jump gate where the rift stands.
#include "Builder.h"
#include "CampaignRooms.h"
#include "Items.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float F = floorY;
constexpr Vec3 kDay{22, 24, 27}, kBlue{4, 9, 20}, kGrow{14, 4, 18};
constexpr Trim kHull{Panel, Panel, Gunmetal};

// A window in a wall of `room`: `sky` behind a frame with mullions.
void window(Builder &b, int room, const Frame &face, Finish sky, float along, float y, float width, float height) {
    b.box(Black, face.at(along, y, .06f), face.size(width + .6f, height + .6f, .12f));
    b.group(room, Motion::Fixed, -1, 0, face.at(along, y, .14f));
    b.box(sky, face.at(along, y, .13f), face.size(width, height, .04f));
    b.group(room);
    const int panes = std::max(1, static_cast<int>(width / 4.5f));
    for (int i = 0; i <= panes; ++i)
        b.box(Iron, face.at(along + width * (float(i) / float(panes) - .5f), y, .2f),
              face.size(.16f, height + .3f, .2f));
}

// A strip of blue light along a wall.
void strip(Builder &b, const Frame &face, float from, float to, float y) {
    b.box(Arc, face.at((from + to) * .5f, y, .05f), face.size(to - from, .07f, .04f));
}

// A bench of white composite.
void seat(Builder &b, Vec3 base, bool alongX, float length) {
    const Vec3 size = alongX ? Vec3{length, .12f, .7f} : Vec3{.7f, .12f, length};
    b.box(Panel, base + Vec3{0, .5f, 0}, size);
    b.box(Gunmetal, base + Vec3{0, .22f, 0}, {size.x * .8f, .44f, size.z * .5f});
    b.block(base - Vec3{size.x * .5f, 0, size.z * .5f}, base + Vec3{size.x * .5f, .56f, size.z * .5f});
}

// A sleeper's pod standing against a wall; `n` points into the room.
void pod(Builder &b, Vec3 base, Vec3 n, bool lit) {
    const Frame f = facing(base, n);
    b.box(Gunmetal, f.at(0, .2f, 0), f.size(1.5f, .4f, 1.3f));
    b.box(Panel, f.at(0, 1.5f, -.45f), f.size(1.5f, 2.2f, .4f));
    b.tube(Glass, f.at(0, .4f, .05f), f.at(0, 2.5f, .05f), .58f, 14);
    b.tube(lit ? Coolant : Black, f.at(0, .5f, .05f), f.at(0, 2.3f, .05f), .2f, 8);
    b.box(Gunmetal, f.at(0, 2.6f, 0), f.size(1.5f, .2f, 1.3f));
    b.box(lit ? Jade : Red, f.at(.6f, 1.4f, .68f), f.size(.1f, .1f, .02f));
    b.block(f.at(-.75f, 0, -.65f), f.at(.75f, 2.7f, .65f));
}

// A bed of plants under a lamp that makes them grow, running along X.
void bed(Builder &b, Vec3 base, float length) {
    b.box(Gunmetal, base + Vec3{0, .4f, 0}, {length, .8f, 1.5f}, true);
    b.box(Tile, base + Vec3{0, .82f, 0}, {length - .2f, .04f, 1.3f});
    const int plants = static_cast<int>(length / .7f);
    for (int k = 0; k < plants; ++k) {
        const float x = (float(k) + .5f) * length / float(plants) - length * .5f, tall = .3f + .2f * float((k * 5) % 4);
        for (const float z : {-.35f, .35f})
            b.box(Olive, base + Vec3{x, .84f + tall * .5f, z + .08f * float(k % 2)}, {.36f, tall, .36f});
    }
    b.box(Gunmetal, base + Vec3{0, 2.9f, 0}, {length, .1f, .5f});
    b.box(Violet, base + Vec3{0, 2.83f, 0}, {length - .4f, .04f, .26f});
    for (const float end : {-.48f, .48f})
        b.tube(Iron, base + Vec3{length * end, .8f, 0}, base + Vec3{length * end, 2.9f, 0}, .04f, 6);
    b.light(base + Vec3{0, 2.3f, 0}, kGrow * .5f, .3f);
}

// A column of the hull with a strip of light on each face.
void column(Builder &b, Vec3 base, float top) {
    b.box(Panel, {base.x, (base.y + top) * .5f, base.z}, {1.1f, top - base.y, 1.1f}, true);
    b.box(Gunmetal, base + Vec3{0, .25f, 0}, {1.3f, .5f, 1.3f});
    for (const Vec3 n : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
        b.box(Arc, base + n * .56f + Vec3{0, (top - base.y) * .5f, 0},
              {.02f + std::abs(n.z) * .1f, top - base.y - 1.6f, .02f + std::abs(n.x) * .1f});
    b.light(base + Vec3{0, 3.f, 1.3f}, kBlue, .3f);
}

void buildAirlock(Builder &b) {
    constexpr int id = sector::airlock;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Walkway, true, kHull);
    const Vec3 feet = kArrivals[4].feet;
    for (int k = 0; k < 12; ++k) {
        const float a = float(k) * .5236f;
        b.box(Violet, feet + Vec3{1.5f * std::cos(a), .008f, 1.5f * std::sin(a)}, {.26f, .016f, .26f});
    }
    b.light(feet + Vec3{0, 1.4f, 0}, {5, 2, 12}, .4f);
    const Frame north = wallFrame(id, Side::zLo), west = wallFrame(id, Side::xLo), east = wallFrame(id, Side::xHi);
    window(b, id, north, Starfield, 0, F + 2.5f, 9.f, 2.4f);
    // Suits in their lockers along both walls, a bench before each row.
    for (int k = -3; k <= 3; ++k) {
        rack(b, {west.at(float(k) * 1.2f, F, .5f), west.u, west.n});
        rack(b, {east.at(float(k) * 1.2f, F, .5f), east.u, east.n});
    }
    seat(b, {56.f, F, 530}, false, 6.f);
    seat(b, {72.f, F, 530}, false, 6.f);
    strip(b, west, -9.f, 9.f, F + 3.6f);
    strip(b, east, -9.f, 9.f, F + 3.6f);
    crate(b, {58.f, F, 537.6f}, {1.2f, 1.f, 1.2f}, Enamel);
    hangingLamp(b, {64, F + 4.2f, 531}, s.roof, false, Ivory, kDay);
    plaque(b, "AIRLOCK 2", wallFrame(id, Side::zHi), -7.f, 4.9f, .1f);
}

void buildConcourse(Builder &b) {
    constexpr int id = sector::concourse;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Slate, true, kHull);
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi);
    // The planet fills the windows either side of the airlock.
    b.box(Black, north.at(-19.f, F + 3.6f, .06f), north.size(13.6f, 5.2f, .12f));
    b.box(Black, north.at(19.f, F + 3.6f, .06f), north.size(13.6f, 5.2f, .12f));
    b.group(id, Motion::Fixed, -1, 0, north.at(0, F + 3.6f, .14f));
    b.box(Planet, north.at(-19.f, F + 3.6f, .13f), north.size(13.f, 4.6f, .04f));
    b.box(Planet, north.at(19.f, F + 3.6f, .13f), north.size(13.f, 4.6f, .04f));
    b.group(id);
    for (const float along : {-19.f, 19.f})
        b.light(north.at(along, F + 3.6f, 1.4f), {2, 4, 9}, .4f);
    for (const float x : {46.f, 58.f, 70.f, 82.f})
        for (const float z : {549.f, 564.f})
            column(b, {x, F, z}, s.roof);
    // The directory in the middle, seats around it, and tubs of green.
    b.tube(Gunmetal, {64, F, 556}, {64, F + .9f, 556}, 1.3f, 16);
    b.tube(Jade, {64, F + .9f, 556}, {64, F + .93f, 556}, 1.15f, 16);
    ball(b, Glass, {64, F + 1.9f, 556}, .6f);
    b.block({62.7f, F, 554.7f}, {65.3f, F + .93f, 557.3f});
    b.light({64, F + 1.2f, 556}, {1, 7, 6}, .2f);
    for (const float x : {52.f, 76.f}) {
        seat(b, {x, F, 553.f}, true, 4.f);
        seat(b, {x, F, 559.f}, true, 4.f);
        b.box(Gunmetal, {x, F + .4f, 556}, {3.f, .8f, 1.4f}, true);
        for (int k = -2; k <= 2; ++k)
            b.box(Olive, {x + float(k) * .55f, F + 1.1f + .1f * float(k % 2), 556},
                  {.4f, .7f, .5f + .2f * float(k % 2)});
    }
    strip(b, south, -27.f, -3.f, F + 4.4f);
    strip(b, south, 3.f, 27.f, F + 4.4f);
    crate(b, {39.f, F, 543.f}, {1.4f, 1.2f, 1.4f}, Enamel);
    crate(b, {40.6f, F, 542.6f}, {1.f, .8f, 1.f}, Enamel);
    crate(b, {89.f, F, 569.6f}, {1.4f, 1.2f, 1.4f}, Enamel);
    looseCrate(b, {86.f, F, 544.f}, 1.f, 1.f);
    looseCrate(b, {42.f, F, 568.f}, .9f, .9f);
    barrel(b, {88.6f, F, 543.f});
    barrel(b, {39.f, F, 569.6f}, Olive);
    plaque(b, "CONCOURSE", south, 14.f, 7.f, .16f);
    for (const float x : {52.f, 76.f})
        hangingLamp(b, {x, F + 6.f, 556}, s.roof, true, Ivory, kDay);
}

void buildHydroponics(Builder &b) {
    constexpr int id = sector::hydroponics;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Walkway, false, kHull);
    // Four rows of beds, parted for the aisles to both doors.
    for (const float z : {544.6f, 549.4f, 562.6f, 567.4f})
        for (const float x : {100.f, 116.f})
            bed(b, {x, F, z}, 8.f);
    // Tanks of feed against the east wall.
    for (const float z : {553.6f, 558.4f}) {
        b.tube(Gunmetal, {121.6f, F, z}, {121.6f, F + .5f, z}, 1.1f, 16);
        b.tube(Glass, {121.6f, F + .5f, z}, {121.6f, F + 3.4f, z}, 1.f, 16);
        b.tube(Coolant, {121.6f, F + .6f, z}, {121.6f, F + 2.6f, z}, .8f, 12);
        b.tube(Gunmetal, {121.6f, F + 3.4f, z}, {121.6f, s.roof, z}, .3f, 8);
        b.block({120.5f, F, z - 1.1f}, {122.7f, F + 3.4f, z + 1.1f});
    }
    b.light({119.6f, F + 2.f, 556}, {2, 9, 12}, .5f);
    pipes(b, wallFrame(id, Side::zLo), -14.f, 14.f, F + 5.f, 2);
    crate(b, {94.f, F, 570.f}, {1.2f, 1.f, 1.2f}, Enamel);
    looseCrate(b, {108.f, F, 552.f}, .9f, .9f);
    barrel(b, {94.f, F, 542.f}, Olive);
    plaque(b, "GARDENS", wallFrame(id, Side::xHi), 0, 6.2f, .16f);
    hangingLamp(b, {108, F + 5.f, 556}, s.roof, true, Ivory, kDay);
}

void buildCryoBay(Builder &b) {
    constexpr int id = sector::cryobay;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Slate, false, kHull);
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi), west = wallFrame(id, Side::xLo);
    // Sleepers along three walls; some of the pods have failed.
    for (int k = -6; k <= 6; ++k) {
        pod(b, north.at(float(k) * 2.2f, F, .7f), north.n, k % 4 != 1);
        pod(b, south.at(float(k) * 2.2f, F, .7f), south.n, k % 5 != 2);
    }
    for (int k = -4; k <= 4; ++k)
        pod(b, west.at(float(k) * 2.2f, F, .7f), west.n, k != 0);
    // The monitors of the watch in the middle of the floor.
    for (const float x : {14.f, 20.f, 26.f}) {
        desk(b, facing({x, F, 554.6f}, {0, 0, -1}), x == 20 ? Amber : Jade);
        desk(b, facing({x, F, 557.4f}, {0, 0, 1}), Jade);
    }
    b.light({12, F + 2.2f, 556}, {2, 9, 12}, .5f);
    b.light({28, F + 2.2f, 548}, {2, 9, 12}, .4f);
    strip(b, north, -15.f, 15.f, F + 4.6f);
    strip(b, south, -15.f, 15.f, F + 4.6f);
    looseCrate(b, {31.f, F, 550.f}, .9f, .9f);
    barrel(b, {32.f, F, 562.f}, Olive);
    plaque(b, "CRYO BAY", wallFrame(id, Side::xHi), -9.f, 5.4f, .14f);
    hangingLamp(b, {20, F + 4.6f, 548}, s.roof, true, Ivory, kDay * .6f);
    hangingLamp(b, {20, F + 4.6f, 564}, s.roof, true, Ivory, kDay * .6f);
}

void buildObservatory(Builder &b) {
    constexpr int id = sector::observatory;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Slate, false, kHull);
    const Frame east = wallFrame(id, Side::xHi), south = wallFrame(id, Side::zHi);
    window(b, id, east, Starfield, 4.f, F + 5.2f, 17.f, 8.f);
    for (const float along : {-8.f, 8.f})
        b.light(east.at(along, F + 4.f, 1.6f), {3, 6, 12}, .5f);
    // The telescope on its platform, pointed out of the window.
    constexpr float cx = 110, cz = 590;
    b.box(Walkway, {cx, F + .2f, cz}, {9.f, .4f, 9.f}, true);
    b.tube(Gunmetal, {cx, F + .4f, cz}, {cx, F + 2.4f, cz}, .6f, 14);
    b.tube(Pearl, {cx - 3.4f, F + 1.9f, cz}, {cx + 4.2f, F + 5.2f, cz}, .75f, 18);
    b.tube(Gunmetal, {cx + 4.2f, F + 5.2f, cz}, {cx + 4.6f, F + 5.37f, cz}, .85f, 18);
    b.tube(Black, {cx - 3.9f, F + 1.69f, cz}, {cx - 3.4f, F + 1.9f, cz}, .3f, 10);
    b.block({cx - .6f, F, cz - .6f}, {cx + .6f, F + 2.4f, cz + .6f});
    desk(b, facing({cx - 2.4f, F + .4f, cz - 3.4f}, {0, 0, 1}), Violet);
    // The charts: a table that glows, and cabinets along the south wall.
    b.tube(Black, {99.f, F, 580.f}, {99.f, F + .9f, 580.f}, 1.5f, 8);
    b.tube(Jade, {99.f, F + .9f, 580.f}, {99.f, F + .93f, 580.f}, 1.32f, 8);
    b.block({97.6f, F, 578.6f}, {100.4f, F + .93f, 581.4f});
    b.light({99.f, F + 1.5f, 580.f}, {1, 7, 6}, .2f);
    for (int k = -4; k <= 4; ++k)
        if (k != 0)
            rack(b, {south.at(float(k) * 1.2f + 4.f, F, .5f), south.u, south.n});
    seat(b, {98.f, F, 598.f}, true, 4.f);
    crate(b, {94.f, F, 602.f}, {1.2f, 1.f, 1.2f}, Enamel);
    barrel(b, {121.f, F, 575.f});
    plaque(b, "OBSERVATORY", wallFrame(id, Side::zLo), -8.f, 8.4f, .16f);
    hangingLamp(b, {100, F + 7.f, 590}, s.roof, false, Ivory, kDay * .6f);
}

void buildEngine(Builder &b) {
    constexpr int id = sector::engine;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Walkway, true, {Gunmetal, Gunmetal, Iron});
    // Two drives lie either side of the gangway, each in its cradles, with rings that glow.
    for (const float x : {48.f, 80.f}) {
        constexpr float r = 3.2f, z0 = 579, z1 = 601;
        const Vec3 axis{x, F + r + .7f, 0};
        b.tube(Enamel, axis + Vec3{0, 0, z0}, axis + Vec3{0, 0, z1}, r, 28);
        for (const float z : {581.f, 586.f, 594.f, 599.f}) {
            b.tube(Arc, axis + Vec3{0, 0, z - .12f}, axis + Vec3{0, 0, z + .12f}, r + .06f, 28);
            b.box(Gunmetal, {x, F + .5f, z + 2.f}, {r * 1.9f, 1.f, .8f});
        }
        b.tube(Gunmetal, axis + Vec3{0, 0, z0 - .5f}, axis + Vec3{0, 0, z0}, r * .7f, 20);
        b.tube(Gunmetal, axis + Vec3{0, 0, z1}, axis + Vec3{0, 0, z1 + .5f}, r * .7f, 20);
        b.tube(Copper, axis + Vec3{0, r - .1f, 590}, {x, s.roof, 590}, .3f, 10);
        b.block({x - r, F, z0 - .5f}, {x + r, F + 2 * r + .7f, z1 + .5f});
        b.light({x + (x < 64 ? 4.4f : -4.4f), F + 2.4f, 584}, kBlue * 1.6f, .5f);
        b.light({x + (x < 64 ? 4.4f : -4.4f), F + 2.4f, 597}, kBlue * 1.6f, .5f);
    }
    // The engineers' island in the gangway.
    b.box(Walkway, {64, F + .2f, 590}, {7.f, .4f, 6.f}, true);
    desk(b, facing({62.2f, F + .4f, 589.4f}, {0, 0, 1}), Amber);
    desk(b, facing({65.8f, F + .4f, 589.4f}, {0, 0, 1}), Jade);
    barrier(b, {64, F, 579.f}, true, 4.4f);
    barrier(b, {64, F, 601.f}, true, 4.4f);
    crate(b, {38.4f, F, 605.6f}, {1.4f, 1.2f, 1.4f}, Enamel);
    crate(b, {89.6f, F, 574.6f}, {1.4f, 1.2f, 1.4f}, Enamel);
    looseCrate(b, {57.f, F, 583.f}, 1.f, 1.f);
    looseCrate(b, {71.f, F, 597.f}, 1.f, 1.f);
    barrel(b, {56.f, F, 604.6f});
    barrel(b, {56.9f, F, 605.4f});
    barrel(b, {72.f, F, 575.f});
    barrel(b, {89.4f, F, 604.6f}, Olive);
    plaque(b, "ENGINE ROOM", wallFrame(id, Side::zLo), -14.f, 9.f, .18f);
    for (const float z : {581.f, 599.f})
        hangingLamp(b, {64, F + 8.f, z}, s.roof, true, Ivory, kDay);
}

void buildJumpGate(Builder &b) {
    constexpr int id = sector::jumpgate;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Slate, false, kHull);
    const Frame south = wallFrame(id, Side::zHi);
    window(b, id, south, Starfield, 0, F + 5.f, 26.f, 7.f);
    constexpr float cx = gpu::kFinalX, cz = gpu::kOrbitalRiftZ;
    b.box(Gunmetal, {cx, F + .125f, cz}, {12, .25f, 10.4f}, true);
    b.box(Panel, {cx, F + .375f, cz}, {8.f, .25f, 6.8f}, true);
    for (const float side : {-1.f, 1.f})
        b.box(Violet, {cx + side * 3.95f, F + .51f, cz}, {.06f, .02f, 6.4f});
    const Vec3 hub{cx, gpu::kPortalY, cz};
    riftGate(b, hub);
    b.light(hub - Vec3{0, 0, 2.4f}, {9, 3.5f, 20}, .8f);
    for (const float x : {53.f, 75.f})
        for (const float z : {614.f, 624.f, 634.f})
            column(b, {x, F, z}, s.roof);
    for (int k = 0; k < 5; ++k)
        b.box(Violet, {cx, F + .006f, 610.4f + float(k) * 2.4f}, {1.4f, .012f, .12f});
    crate(b, {50.f, F, 610.4f}, {1.4f, 1.2f, 1.4f}, Enamel);
    barrel(b, {78.f, F, 611.f});
    barrel(b, {50.f, F, 639.f});
    plaque(b, "JUMP GATE", wallFrame(id, Side::zLo), -9.f, 8.6f, .18f);
    hangingLamp(b, {64, F + 8.f, 616}, s.roof, true, Ivory, kDay * .7f);
}

} // namespace

void orbitalFixture(Builder &b, const Frame &f, unsigned variant) {
    if (variant % 3 == 0) {
        for (int i = -1; i <= 1; ++i)
            pod(b, f.at(i * 1.8f, 0, .7f), f.n, i != 1);
    } else {
        window(b, b.room, f, Starfield, 0, 2.75f, 5.5f, 2.7f);
        if (variant % 3 == 1)
            seat(b, f.at(0, 0, .6f), f.u.x != 0, 4.6f);
        else
            desk(b, facing(f.at(0, 0, 1.f), f.n), Jade);
    }
}

void dressOrbitalRoom(Builder &b, int room) {
    const auto &s = sectors[room];
    window(b, room, wallFrame(room, Side::zLo), Starfield, 0, s.roof - 1.6f, 11, 2);
}

void buildOrbitalEntrance(Builder &b) { buildAirlock(b); }

void buildOrbital(Builder &b) {
    buildAirlock(b);
    buildConcourse(b);
    buildHydroponics(b);
    buildCryoBay(b);
    buildObservatory(b);
    buildEngine(b);
    buildJumpGate(b);
}
