// The sectors behind the intake hall, dressed as arenas: cover, height and long sight lines.
#include "Builder.h"

#include <algorithm>

namespace {

constexpr float F = floorY;
constexpr float kRackInset = .275f + .42f; // from a wall plane to the middle of a rack against it
constexpr Vec3 kCoolWhite{14, 17, 20}, kWarm{16, 6, 1.5f}, kTeal{1.5f, 9, 8};

void sphere(Builder &b, Finish f, Vec3 centre, float r) {
    constexpr int rings = 12, sides = 20;
    const auto at = [&](int j, int k) {
        const float p = std::numbers::pi_v<float> * (float(j) / rings - .5f), a = tau * float(k % sides) / sides;
        return centre + Vec3{r * std::cos(p) * std::cos(a), r * std::sin(p), r * std::cos(p) * std::sin(a)};
    };
    for (int j = 0; j < rings; ++j)
        for (int k = 0; k < sides; ++k) {
            const Vec3 a = at(j, k), c = at(j + 1, k + 1);
            if (j > 0)
                b.triangle(f, a, c, at(j, k + 1));
            if (j + 1 < rings)
                b.triangle(f, a, at(j + 1, k), c);
        }
}

// Flat ring in a wall of constant Z.
void ring(Builder &b, Finish f, Vec3 centre, float r, float width) {
    constexpr int n = 28;
    for (int j = 0; j < n; ++j) {
        const float a = tau * float(j) / n, e = tau * float(j + 1) / n;
        const Vec3 u{std::cos(a), std::sin(a), 0}, v{std::cos(e), std::sin(e), 0};
        b.quad(f, centre + u * (r - width), centre + u * r, centre + v * r, centre + v * (r - width));
    }
}

// Horizontal tank on two saddles; the axis runs along X.
void tank(Builder &b, Vec3 centre, float length, float r, Finish body) {
    const Vec3 half{length * .5f, 0, 0};
    b.tube(body, centre - half, centre + half, r, 28);
    for (const float t : {-.3f, .3f}) {
        const Vec3 p = centre + Vec3{length * t, 0, 0};
        b.tube(Crimson, p - Vec3{.09f, 0, 0}, p + Vec3{.09f, 0, 0}, r + .03f, 28);
        b.box(Iron, {p.x, (centre.y - r * .6f + F) * .5f, p.z}, {.5f, centre.y - r * .6f - F, r * 1.7f});
    }
    b.block(centre - Vec3{length * .5f, centre.y - F, r * .9f}, centre + Vec3{length * .5f, r, r * .9f});
}

void forklift(Builder &b, Vec3 base, Vec3 heading) {
    const Frame f = facing(base, heading); // `n` points along the forks
    b.box(Stripe, f.at(0, .55f, 0), f.size(1.2f, .7f, 1.9f), true);
    b.box(Black, f.at(0, .8f, -.78f), f.size(1.22f, .95f, .5f), true);
    b.box(Black, f.at(0, 1.02f, -.3f), f.size(.5f, .24f, .5f));
    for (const float side : {-.52f, .52f}) {
        for (const float along : {-.5f, .45f})
            b.tube(Iron, f.at(side, .9f, along), f.at(side, 2.1f, along), .035f, 6);
        for (const float along : {-.62f, .62f})
            b.tube(Black, f.at(side * 1.02f, .3f, along), f.at(side * 1.22f, .3f, along), .3f, 14);
    }
    b.box(Black, f.at(0, 2.12f, -.03f), f.size(1.2f, .06f, 1.15f));
    for (const float side : {-.34f, .34f}) {
        b.box(Iron, f.at(side, 1.5f, 1.02f), f.size(.1f, 2.8f, .12f));
        b.box(Gunmetal, f.at(side, .13f, 1.65f), f.size(.12f, .06f, 1.2f));
    }
    for (const float y : {.4f, 1.6f, 2.85f})
        b.box(Iron, f.at(0, y, 1.02f), f.size(.78f, .08f, .1f));
    crate(b, f.at(0, .16f, 1.72f), {.9f, .8f, .9f}, Olive);
}

} // namespace

void buildLoadingBay(Builder &b) {
    constexpr int id = sector::loadingBay;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Walkway);
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi), west = wallFrame(id, Side::xLo);

    // ---- Dock along the south wall, with two freight shutters ----
    constexpr float dockTop = F + 1.f, dockEdge = 5.f;
    b.box(Wall, {27.15f, F + .5f, (dockEdge + south.origin.z) * .5f}, {24, 1.f, south.origin.z - dockEdge}, true);
    b.box(Stripe, {27.15f, dockTop + .006f, dockEdge + .16f}, {24, .012f, .3f});
    for (float x = 17.15f; x < 38.f; x += 4.f)
        b.box(Black, {x, F + .55f, dockEdge - .06f}, {.5f, .5f, .12f});
    steps(b, {15.15f - 1.6f, F, 7.8f}, {1, 0, 0}, 5, 3.4f, Wall);
    steps(b, {39.15f + 1.6f, F, 7.8f}, {-1, 0, 0}, 5, 3.4f, Wall);
    for (int bay = 0; bay < 2; ++bay) {
        const float along = bay ? 6.f : -6.f;
        b.box(Iron, south.at(along, dockTop + 1.8f, .04f), south.size(5.f, 3.9f, .08f));
        b.box(Gunmetal, south.at(along, dockTop + 1.75f, .09f), south.size(4.4f, 3.5f, .06f));
        for (int i = 0; i < 9; ++i)
            b.box(Black, south.at(along, dockTop + .45f + float(i) * .36f, .125f), south.size(4.4f, .05f, .02f));
        b.box(Stripe, south.at(along, dockTop + .14f, .13f), south.size(4.4f, .28f, .02f));
        label(b, bay ? "BAY 2" : "BAY 1", south.at(along, dockTop + 4.2f, .02f), south.n, .11f);
        b.box(Amber, south.at(along, dockTop + 4.75f, .1f), south.size(1.6f, .12f, .1f));
        b.light(south.at(along, dockTop + 4.6f, .7f), kWarm, .35f);
    }
    crate(b, {18.2f, dockTop, 8.6f}, {1.8f, 1.2f, 1.4f});
    crate(b, {18.f, dockTop + 1.2f, 8.7f}, {1.2f, 1.f, 1.2f}, Olive);
    crate(b, {24.6f, dockTop, 9.3f}, {1.2f, 1.2f, 1.2f}, Olive);
    crate(b, {31.f, dockTop, 7.2f}, {1.4f, 1.f, 2.f});
    crate(b, {36.2f, dockTop, 9.f}, {2.f, 1.4f, 1.4f}, Olive);
    barrel(b, {33.f, dockTop, 9.6f});
    barrel(b, {33.95f, dockTop, 9.4f}, Olive);
    blower(b, {27.15f, 7.3f, south.origin.z - .3f}, 1.f);

    // ---- Piers ----
    for (const float x : {19.15f, 35.15f}) {
        pillar(b, {x, F, -12}, 1.4f, s.roof, {0, 0, 1}, Amber, kWarm);
        pillar(b, {x, F, 1}, 1.4f, s.roof, {0, 0, -1}, Amber, kWarm);
    }

    // ---- Mezzanine in the north-east corner, reached by a ladder ----
    constexpr float loft = F + 3.15f, loftEdge = -14.f;
    deck(b, 33, 42.875f, -22.725f, loftEdge, loft, F);
    constexpr Vec3 foot{38.5f, F, loftEdge + .48f};
    ladder(b, foot);
    railing(b, {33.05f, loft, loftEdge - .05f}, {foot.x - .9f, loft, loftEdge - .05f});
    railing(b, {foot.x + .9f, loft, loftEdge - .05f}, {42.8f, loft, loftEdge - .05f});
    railing(b, {33.05f, loft, -22.6f}, {33.05f, loft, loftEdge - .05f});
    crate(b, {41.4f, loft, -20.6f}, {1.6f, 1.2f, 1.6f}, Olive);
    crate(b, {39.6f, loft, -21.4f}, {1.2f, 1.f, 1.2f});
    crate(b, {35.2f, loft, -21.2f}, {1.4f, 1.2f, 2.f}, Olive);
    barrel(b, {41.8f, loft, -17.4f});
    b.box(Jade, {38.f, loft - .34f, -18.5f}, {2.2f, .06f, .2f});
    b.light({38.f, loft - .75f, -18.5f}, kTeal, .3f);
    for (const float z : {-21.3f, -20.1f, -18.9f})
        rack(b, facing({42.875f - .42f, F, z}, {-1, 0, 0}));
    barrel(b, {40.6f, F, -21.6f});
    barrel(b, {39.6f, F, -21.4f});
    barrel(b, {40.1f, F, -20.5f}, Olive);

    // ---- Crate stacks: cover on the way from door to door ----
    crate(b, {16.5f, F, -3.2f}, {1.6f, 1.2f, 1.6f});
    crate(b, {16.5f, F + 1.2f, -3.2f}, {1.f, 1.f, 1.f}, Olive);
    crate(b, {18.3f, F, -2.5f}, {1.2f, 1.2f, 1.2f}, Olive);
    crate(b, {25.5f, F, -8.6f}, {2.f, 1.4f, 1.4f});
    crate(b, {27.3f, F, -8.2f}, {1.2f, 1.2f, 1.2f}, Olive);
    crate(b, {25.6f, F + 1.4f, -8.6f}, {1.f, 1.f, 1.f});
    crate(b, {31.5f, F, -2.5f}, {1.6f, 1.6f, 1.6f}, Olive);
    crate(b, {33.2f, F, -3.2f}, {1.2f, 1.2f, 1.2f});
    barrel(b, {30.3f, F, -1.5f});
    crate(b, {15.2f, F, -17}, {2.4f, 1.2f, 1.6f});
    crate(b, {15.2f, F + 1.2f, -17}, {1.6f, 1.2f, 1.4f}, Olive);
    crate(b, {17.6f, F, -18.6f}, {1.2f, 1.2f, 1.2f});
    crate(b, {14.4f, F, -19.6f}, {1.4f, 1.f, 1.4f}, Olive);
    barrel(b, {18.f, F, -16.3f});
    barrel(b, {18.95f, F, -16.6f});
    crate(b, {23.f, F, -18}, {1.6f, 1.2f, 1.2f}, Olive);
    crate(b, {30.8f, F, -19}, {1.2f, 1.2f, 1.2f});
    forklift(b, {22.4f, F, -.8f}, {1, 0, 0});

    // ---- Gantry crane with a load on the hook ----
    for (const float z : {-11.f, -1.f}) {
        b.box(Iron, {27.15f, 7.6f, z}, {31.4f, .4f, .3f});
        for (float x = 13.15f; x < 43.f; x += 7.f)
            b.tube(Iron, {x, 7.8f, z}, {x, s.roof, z}, .06f, 6);
    }
    b.box(Stripe, {24, 7.25f, -6}, {.6f, .5f, 10.6f});
    b.box(Black, {24, 6.88f, -7}, {.9f, .3f, .9f});
    b.tube(Iron, {24, 6.75f, -7}, {24, 5.75f, -7}, .035f, 6);
    crate(b, {24, 3.8f, -7}, {1.4f, 1.2f, 1.4f}, Olive);
    for (const float dx : {-.62f, .62f})
        for (const float dz : {-.62f, .62f})
            b.tube(Iron, {24, 5.75f, -7}, {24 + dx, 5.f, -7 + dz}, .02f, 5);

    // ---- Light, pipework and paint ----
    hangingLamp(b, {16, 6.6f, -16}, s.roof, true, Ivory, kCoolWhite, true);
    hangingLamp(b, {27.15f, 6.6f, -16}, s.roof, true, Ivory, kCoolWhite);
    hangingLamp(b, {38.5f, 7.f, -18.5f}, s.roof, true, Ivory, kCoolWhite);
    hangingLamp(b, {16, 6.6f, -5}, s.roof, true, Ivory, kCoolWhite);
    hangingLamp(b, {29.5f, 6.6f, -5}, s.roof, true, Ivory, kCoolWhite);
    hangingLamp(b, {39, 6.6f, -4}, s.roof, true, Ivory, kCoolWhite);
    pipes(b, north, -15.5f, -3.f, 6.2f, 3);
    pipes(b, west, 4.f, 16.5f, 5.4f, 2);
    plaque(b, "LOADING BAY", north, -9.2f, 4.9f, .14f);
    for (const float z : {-9.9f, -4.1f})
        b.box(Stripe, {27.15f, F + .005f, z}, {28, .01f, .18f});
}

void buildReactor(Builder &b) {
    constexpr int id = sector::reactor;
    const Sector &s = sectors[id];
    constexpr Vec3 c{61.15f, F, -7};
    constexpr float moat = 8.6f, pitFloor = F - 1.f;
    b.group(id);
    floorAround(b, id, Tile, c.x - moat, c.x + moat, c.z - moat, c.z + moat);
    enclosure(b, id);
    const Frame south = wallFrame(id, Side::zHi);

    // ---- Coolant moat, the island and four bridges ----
    basin(b, c.x - moat, c.x + moat, c.z - moat, c.z + moat, pitFloor, F - .35f);
    b.box(Walkway, {c.x, (pitFloor + F + .2f) * .5f, c.z}, {12, F + .2f - pitFloor, 12}, true);
    b.box(Walkway, c + Vec3{0, .3f, 0}, {11.2f, .2f, 11.2f}, true);
    b.box(Gunmetal, c + Vec3{0, .5f, 0}, {10.4f, .2f, 10.4f}, true);
    for (const float side : {-1.f, 1.f}) {
        b.box(Walkway, c + Vec3{side * 7.3f, -.15f, 0}, {2.6f, .3f, 3.2f}, true);
        b.box(Walkway, c + Vec3{0, -.15f, side * 7.3f}, {3.2f, .3f, 2.6f}, true);
        for (const float edge : {-1.45f, 1.45f}) {
            b.box(Stripe, c + Vec3{side * 7.3f, .005f, edge}, {2.6f, .01f, .22f});
            b.box(Stripe, c + Vec3{edge, .005f, side * 7.3f}, {.22f, .01f, 2.6f});
        }
    }

    // ---- Reactor vessel ----
    const Vec3 seat = c + Vec3{0, .6f, 0};
    const auto up = [&](float y) { return seat + Vec3{0, y, 0}; };
    b.tube(Gunmetal, seat, up(1.f), 3.f, 32);
    b.tube(Coolant, up(1.f), up(6.f), 1.9f, 32);
    for (int i = 0; i < 8; ++i) {
        const float a = tau * (float(i) + .5f) / 8;
        const Vec3 r{2.5f * std::cos(a), 0, 2.5f * std::sin(a)};
        b.tube(Iron, up(1.f) + r, up(6.f) + r, .14f, 8);
    }
    for (const float y : {2.2f, 3.5f, 4.8f})
        b.tube(Copper, up(y), up(y + .18f), 2.66f, 32);
    b.tube(Gunmetal, up(6.f), up(7.4f), 3.f, 32);
    b.tube(Amber, up(7.4f), up(7.46f), 2.2f, 32);
    b.tube(Iron, up(7.4f), {c.x, s.roof, c.z}, 1.1f, 20);
    b.block(seat - Vec3{3, 0, 1.25f}, {c.x + 3, s.roof, c.z + 1.25f});
    b.block(seat - Vec3{1.25f, 0, 3}, {c.x + 1.25f, s.roof, c.z + 3});
    b.block(seat - Vec3{2.15f, 0, 2.15f}, {c.x + 2.15f, s.roof, c.z + 2.15f});
    for (const Vec3 d : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
        b.light(up(3.5f) + d * 3.9f, {2.4f, 12, 18}, .4f);
    for (const float sx : {-1.f, 1.f})
        for (const float sz : {-1.f, 1.f}) {
            // A monitoring pedestal on each corner of the island and a pier beyond the moat.
            const Vec3 corner = seat + Vec3{sx * 4.4f, 0, sz * 4.4f};
            b.box(Black, corner + Vec3{0, .55f, 0}, {.7f, 1.1f, .7f}, true);
            b.box(Jade, corner + Vec3{0, 1.11f, 0}, {.5f, .03f, .5f});
            const Vec3 pier = c + Vec3{sx * 11.5f, 0, sz * 11.5f};
            pillar(b, pier, 1.8f, s.roof, {-sx, 0, 0}, Jade, kTeal);
            b.tube(Copper, up(6.8f) + Vec3{sx * 2.1f, 0, sz * 2.1f}, {pier.x, seat.y + 6.8f, pier.z}, .32f, 12);
        }

    // ---- Gallery along the south wall, with a stair at either end ----
    constexpr float gallery = F + 4.2f, edge = 8.f;
    deck(b, 43.425f, 78.875f, edge, 10.725f, gallery, F);
    for (const float x : {45.2f, 77.1f})
        steps(b, {x, F, edge - 21 * .32f}, {0, 0, 1}, 21, 2.4f);
    railing(b, {46.6f, gallery, edge + .05f}, {75.7f, gallery, edge + .05f});
    for (float x = 51.f; x < 72.f; x += 1.12f)
        if (std::abs(x - c.x) > 2.4f)
            rack(b, facing({x, gallery, 10.725f - .42f}, {0, 0, -1}));
    plaque(b, "REACTOR CORE", south, 0, 10.4f, .22f);
    for (const float x : {53.f, 69.3f}) {
        b.box(Amber, {x, gallery - .34f, edge + .5f}, {2.2f, .06f, .2f});
        b.light({x, gallery - .8f, edge - .4f}, kWarm, .3f);
        hangingLamp(b, {x + 1.6f, gallery + 3.f, 9.3f}, s.roof, true, Ivory, {12, 14, 16});
    }

    // ---- Circulation pumps beside the north door, cover on the outer ring ----
    for (const float x : {52.f, 70.3f}) {
        tank(b, {x, F + 1.5f, -22.9f}, 4.4f, 1.1f, Gunmetal);
        b.tube(Copper, {x, F + 2.5f, -22.9f}, {x, 7.2f, -22.9f}, .26f, 12);
        b.tube(Copper, {x, 7.2f, -22.9f}, {x, 7.2f, -24.7f}, .26f, 12);
    }
    crate(b, {47.5f, F, -11.5f}, {1.6f, 1.2f, 1.6f});
    barrel(b, {48.9f, F, -12.4f});
    crate(b, {47.2f, F, -.2f}, {1.4f, 1.4f, 1.4f}, Olive);
    crate(b, {56.f, F, -19.5f}, {2.f, 1.2f, 1.2f}, Olive);
    crate(b, {66.5f, F, -20}, {1.2f, 1.2f, 1.2f});
    barrel(b, {67.7f, F, -19.4f});
    crate(b, {74.6f, F, -12.2f}, {1.4f, 1.2f, 1.4f});
    crate(b, {74.9f, F, -1.4f}, {1.6f, 1.6f, 1.6f}, Olive);
    for (const float x : {51.9f, 70.4f})
        for (const float z : {-11.6f, -2.4f})
            barrier(b, {x, F, z}, false, 3.f);
    // The floodlights hang over the bridges, clear of the header pipes.
    for (const Vec3 d : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
        hangingLamp(b, c + d * 8.5f + Vec3{0, 8.6f, 0}, s.roof, d.x == 0, Ivory, {18, 21, 26});
}

void buildCommandDeck(Builder &b) {
    constexpr int id = sector::command;
    const Sector &s = sectors[id];
    constexpr Vec3 c{27.15f, F, -36};
    b.group(id);
    shell(b, id, Gunmetal, false);
    const Frame north = wallFrame(id, Side::zLo), east = wallFrame(id, Side::xHi);

    // ---- Observation window over the planet ----
    b.box(Black, north.at(0, 4.3f, .06f), north.size(20.6f, 4.6f, .12f));
    b.group(id, Motion::Fixed, -1, 0, north.at(0, 4.3f, .14f));
    b.box(Planet, north.at(0, 4.3f, .13f), north.size(20, 4.f, .04f));
    b.group(id);
    for (int i = -2; i <= 2; ++i)
        b.box(Iron, north.at(float(i) * 5, 4.3f, .2f), north.size(.17f, 4.3f, .2f));
    label(b, "COMMAND DECK", north.at(0, 6.95f, .02f), north.n, .11f);
    for (const float along : {-7.f, 7.f})
        b.light(north.at(along, 4.3f, 1.3f), {2, 4, 9}, .4f);

    // ---- Command dais with the chart table ----
    b.box(Walkway, c + Vec3{0, .1f, 0}, {11, .2f, 7.6f}, true);
    b.box(Slate, c + Vec3{0, .3f, 0}, {10.2f, .2f, 6.8f}, true);
    const Vec3 top = c + Vec3{0, .4f, 0};
    b.tube(Black, top, top + Vec3{0, .9f, 0}, 1.5f, 8);
    b.tube(Jade, top + Vec3{0, .9f, 0}, top + Vec3{0, .93f, 0}, 1.32f, 8);
    b.block(top - Vec3{1.35f, 0, 1.35f}, top + Vec3{1.35f, .93f, 1.35f});
    sphere(b, Glass, top + Vec3{0, 1.95f, 0}, .62f);
    b.tube(Iron, top + Vec3{0, 2.57f, 0}, {c.x, s.roof, c.z}, .04f, 6);
    b.light(top + Vec3{0, 1.13f, 0}, {1, 7, 6}, .15f);
    for (const float sx : {-4.6f, 4.6f})
        for (const float sz : {-3.f, 3.f}) {
            const Vec3 p = top + Vec3{sx, 0, sz};
            b.tube(Iron, p, {p.x, s.roof, p.z}, .16f, 10);
            b.block(p - Vec3{.14f, 0, .14f}, {p.x + .14f, s.roof, p.z + .14f});
        }

    // ---- Operator stations facing the window ----
    constexpr Finish displays[]{Jade, Amber, Violet};
    for (int i = 0; i < 6; ++i) {
        const float x = (i < 3 ? 16.5f : 31.8f) + float(i % 3) * 3.f;
        const Frame station = facing({x, F, -43.5f}, {0, 0, 1});
        desk(b, station, displays[i % 3]);
        b.box(Black, station.at(0, .28f, 1.15f), station.size(.5f, .56f, .5f), true);
        b.box(Black, station.at(0, .85f, 1.36f), station.size(.5f, .6f, .08f));
    }

    // ---- Equipment racks and the situation board ----
    for (int k = 0; k < 18; ++k)
        if (k % 6 != 5)
            rack(b, facing({s.x0 + kRackInset, F, -47.4f + float(k) * 1.15f}, {1, 0, 0}));
    for (int k = 0; k < 6; ++k)
        rack(b, facing({s.x1 - kRackInset, F, -47.6f + float(k) * 1.15f}, {-1, 0, 0}));
    constexpr float board = 6.5f, scale = .034f; // metres of wall per metre of base
    b.box(Black, east.at(board, 3.3f, .05f), east.size(7, 3.4f, .1f));
    b.box(Slate, east.at(board, 3.3f, .11f), east.size(6.6f, 3.f, .02f));
    label(b, "SECTOR MAP", east.at(board, 5.3f, .02f), east.n, .07f);
    for (int i = 0; i < sector::count; ++i) {
        // The plan of the base, north up: one outlined rectangle per sector.
        const Sector &room = sectors[i];
        const float left = board + (room.x0 - 51.f) * scale, right = board + (room.x1 - 51.f) * scale;
        const float low = 3.3f - (room.z1 + 17.f) * scale, high = 3.3f - (room.z0 + 17.f) * scale;
        const Finish ink = i == id ? Amber : Jade;
        for (const float y : {low, high})
            b.box(ink, east.at((left + right) * .5f, y, .13f), east.size(right - left, .025f, .012f));
        for (const float along : {left, right})
            b.box(ink, east.at(along, (low + high) * .5f, .13f), east.size(.025f, high - low, .012f));
    }
    b.light(east.at(board, 3.3f, 1.4f), kTeal, .35f);

    // ---- Armoured glass between the door and the dais ----
    for (const float x : {20.25f, 34.05f}) {
        b.box(Glass, {x, F + 1.25f, -29}, {6.5f, 2.3f, .08f}, true);
        b.box(Iron, {x, F + .1f, -29}, {6.7f, .2f, .22f});
        b.box(Iron, {x, F + 2.44f, -29}, {6.7f, .1f, .16f});
        for (const float end : {-3.3f, 3.3f})
            b.box(Iron, {x + end, F + 1.25f, -29}, {.12f, 2.5f, .18f});
    }
    crate(b, {14.2f, F, -25.4f}, {1.6f, 1.2f, 1.4f}, Olive);
    crate(b, {15.9f, F, -24.9f}, {1.f, 1.f, 1.f});
    crate(b, {40.2f, F, -25.6f}, {1.4f, 1.4f, 1.4f});
    for (const float x : {17.5f, 27.15f, 36.8f})
        for (const float z : {-30.5f, -41.f})
            hangingLamp(b, {x, 6.7f, z}, s.roof, true, Ivory, {12, 14, 16});
}

void buildArmory(Builder &b) {
    constexpr int id = sector::armory;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Wall, false);
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi), west = wallFrame(id, Side::xLo);

    // ---- Firing range behind a partition: three lanes ----
    constexpr float partition = 65.5f, line = -31.f, butts = -51.6f;
    b.box(Wall, {partition, F + 1.6f, -43.2f}, {.4f, 3.2f, 19.f}, true);
    b.box(Iron, {partition, F + 3.25f, -43.2f}, {.5f, .1f, 19.1f});
    label(b, "ARMORY", {partition - .22f, F + 2.5f, -43.2f}, {-1, 0, 0}, .12f);
    label(b, "FIRING RANGE", south.at(s.centre().x - 72.2f, 5.6f, .02f), south.n, .12f);
    b.box(Gunmetal, {72.2f, F + .5f, line}, {12.6f, 1.f, .6f}, true);
    b.box(Stripe, {72.2f, F + .005f, line - .7f}, {12.6f, .01f, .25f});
    b.box(Black, {72.2f, F + 2.2f, -52.45f}, {13, 4.4f, .3f});
    for (int lane = 0; lane < 3; ++lane) {
        const float x = 68.2f + float(lane) * 4;
        if (lane)
            b.box(Slate, {x - 2, F + 1.1f, line + .5f}, {.12f, 2.2f, 1.8f}, true);
        const Vec3 bull{x, F + 1.7f, butts};
        b.box(Pearl, bull - Vec3{0, 0, .05f}, {1.3f, 1.7f, .06f});
        b.tube(Iron, {x, F, butts - .1f}, {x, F + .9f, butts - .1f}, .05f, 6);
        ring(b, Crimson, bull, .55f, .1f);
        ring(b, Crimson, bull, .32f, .1f);
        b.tube(Amber, bull, bull + Vec3{0, 0, .012f}, .09f, 12);
        label(b, std::string_view{"123"}.substr(static_cast<std::size_t>(lane), 1), {x, F + 3.6f, -52.28f}, {0, 0, 1},
              .09f);
        b.box(Amber, {x, 6.9f, butts + 2.2f}, {1.2f, .08f, .2f});
        b.light({x, 6.5f, butts + 2.2f}, {14, 7, 2}, .3f);
    }
    for (const float x : {68.2f, 76.2f})
        hangingLamp(b, {x, 6.8f, line + 1.6f}, s.roof, true, Ivory, {11, 13, 15});

    // ---- Weapon racks on the north wall ----
    for (int bay = 0; bay < 3; ++bay) {
        const float along = -13.5f + float(bay) * 6;
        b.box(Gunmetal, north.at(along, F + 1.9f, .06f), north.size(5, 2.2f, .12f));
        b.box(Iron, north.at(along, F + .95f, .28f), north.size(5, .08f, .44f));
        for (int i = 0; i < 6; ++i) {
            const float slot = along - 2 + float(i) * .8f;
            b.box(Black, north.at(slot, F + 1.9f, .2f), north.size(.1f, 1.5f, .1f));
            b.box(Olive, north.at(slot, F + 1.35f, .22f), north.size(.16f, .5f, .14f));
            b.box(Iron, north.at(slot, F + 2.3f, .16f), north.size(.26f, .06f, .14f));
        }
        crate(b, north.at(along - 1.3f, F, .6f), {1.f, .6f, .8f}, Olive);
        crate(b, north.at(along + 1.1f, F, .65f), {1.2f, .7f, .9f}, Olive);
        if (bay != 1) {
            b.box(Jade, north.at(along, F + 3.25f, .1f), north.size(3, .08f, .1f));
            b.light(north.at(along, F + 3.1f, .8f), kTeal, .3f);
        }
    }

    // ---- Lockers north of the west door, a storage platform south of it ----
    for (int i = 0; i < 11; ++i) {
        const float along = 2.6f + float(i) * .95f;
        b.box(Enamel, west.at(along, F + 1.05f, .3f), west.size(.9f, 2.1f, .6f));
        for (const float y : {1.75f, 1.6f})
            b.box(Black, west.at(along, F + y, .605f), west.size(.5f, .04f, .012f));
        b.box(Pearl, west.at(along + .3f, F + 1.05f, .61f), west.size(.05f, .16f, .02f));
    }
    b.block(west.at(12.6f, F, 0), west.at(2.1f, F + 2.1f, .6f));
    constexpr float stage = F + 1.2f;
    b.box(Wall, {47.7f, F + .6f, -29.4f}, {8.55f, 1.2f, 8.25f}, true);
    b.box(Stripe, {51.85f, stage + .005f, -29.4f}, {.25f, .01f, 8.25f});
    steps(b, {51.975f + 6 * .32f, F, -29.4f}, {-1, 0, 0}, 6, 3.f, Wall);
    crate(b, {45.f, stage, -26.6f}, {2.f, 1.4f, 1.6f}, Olive);
    crate(b, {45.f, stage + 1.4f, -26.6f}, {1.2f, 1.f, 1.2f});
    crate(b, {47.4f, stage, -26.3f}, {1.2f, 1.2f, 1.2f});
    crate(b, {44.6f, stage, -31.8f}, {1.4f, 1.f, 2.2f}, Olive);
    barrel(b, {46.3f, stage, -32.6f});

    // ---- Cage with the heavy ordnance ----
    constexpr Vec3 cage{57, F, -44};
    constexpr float half = 2.5f, bars = 2.6f, gate = .7f;
    const auto fence = [&](Vec3 from, Vec3 to) {
        const int count = static_cast<int>(length(to - from) / .3f);
        for (int i = 0; i <= count; ++i) {
            const Vec3 p = from + (to - from) * (float(i) / float(count));
            b.tube(Iron, p, p + Vec3{0, bars, 0}, .03f, 5);
        }
        for (const float y : {.05f, bars})
            b.tube(Iron, from + Vec3{0, y, 0}, to + Vec3{0, y, 0}, .05f, 6);
        b.block({std::min(from.x, to.x) - .05f, F, std::min(from.z, to.z) - .05f},
                {std::max(from.x, to.x) + .05f, F + bars, std::max(from.z, to.z) + .05f});
    };
    fence(cage + Vec3{-half, 0, -half}, cage + Vec3{half, 0, -half});
    fence(cage + Vec3{-half, 0, -half}, cage + Vec3{-half, 0, half});
    fence(cage + Vec3{half, 0, -half}, cage + Vec3{half, 0, half});
    fence(cage + Vec3{-half, 0, half}, cage + Vec3{-gate, 0, half});
    fence(cage + Vec3{gate, 0, half}, cage + Vec3{half, 0, half});
    b.box(Black, cage + Vec3{0, .45f, 0}, {1.4f, .9f, 1.2f}, true);
    crate(b, cage + Vec3{0, .9f, 0}, {1.f, .34f, .5f}, Olive);
    b.box(Violet, cage + Vec3{0, 1.28f, 0}, {.7f, .03f, .08f});
    b.light(cage + Vec3{0, 2.1f, 0}, {4, 1, 9}, .25f);
    crate(b, cage + Vec3{-1.6f, 0, -1.6f}, {1.2f, .8f, 1.2f}, Olive);
    barrel(b, cage + Vec3{1.7f, 0, -1.7f});

    // ---- Workbench, pallets and a barrier covering the south door ----
    b.box(Gunmetal, {49.5f, F + .45f, -46.5f}, {3.2f, .9f, 1.2f}, true);
    b.box(Black, {48.6f, F + 1.05f, -46.7f}, {.5f, .3f, .4f});
    b.box(Pearl, {50.3f, F + .93f, -46.4f}, {1.f, .06f, .5f});
    crate(b, {60.6f, F, -34.2f}, {1.6f, 1.f, 1.2f}, Olive);
    crate(b, {62.2f, F, -34.9f}, {1.f, 1.f, 1.f});
    crate(b, {55.f, F, -36.8f}, {1.4f, 1.2f, 1.4f});
    barrel(b, {52.6f, F, -38.2f});
    barrel(b, {53.5f, F, -38.6f});
    crate(b, {63.f, F, -49.6f}, {2.f, 1.2f, 1.2f}, Olive);
    crate(b, {62.8f, F + 1.2f, -49.6f}, {1.f, .8f, 1.f});
    barrier(b, {61.15f, F, -30.4f}, true, 3.4f);
    hangingLamp(b, {50, 6.8f, -30.5f}, s.roof, true, Ivory, {13, 15, 17});
    hangingLamp(b, {50, 6.8f, -43}, s.roof, true, Ivory, {13, 15, 17});
    hangingLamp(b, {60.5f, 6.8f, -37.5f}, s.roof, false, Ivory, {13, 15, 17}, true);
    hangingLamp(b, {62.2f, 6.8f, -48}, s.roof, true, Ivory, {13, 15, 17});
}

void buildHangar(Builder &b) {
    constexpr int id = sector::hangar;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Wall);
    const Frame north = wallFrame(id, Side::zLo), east = wallFrame(id, Side::xHi);

    // ---- Bay window onto the dawn ----
    b.box(Black, east.at(0, 5.6f, .06f), east.size(24.6f, 7.6f, .12f));
    b.group(id, Motion::Fixed, -1, 0, east.at(0, 5.6f, .14f));
    b.box(Dawn, east.at(0, 5.6f, .13f), east.size(24, 7, .04f));
    b.group(id);
    for (int i = -2; i <= 2; ++i)
        b.box(Pearl, east.at(float(i) * 6, 5.6f, .2f), east.size(.2f, 7.3f, .2f));
    b.box(Pearl, east.at(0, 6.6f, .2f), east.size(24.2f, .16f, .2f));
    for (const float along : {-7.f, 7.f})
        b.light(east.at(along, 5.f, 1.5f), {11, 5.5f, 2.2f}, .5f);

    // ---- Landing pad and the dropship, nose to the window ----
    constexpr Vec3 pad{100, F, -7};
    b.box(Slate, pad + Vec3{0, .1f, 0}, {13, .2f, 13}, true);
    for (const float side : {-1.f, 1.f}) {
        b.box(Stripe, pad + Vec3{side * 6.2f, .205f, 0}, {.4f, .01f, 12.8f});
        b.box(Stripe, pad + Vec3{0, .205f, side * 6.2f}, {12, .01f, .4f});
        b.box(Mark, pad + Vec3{side * 1.5f, .205f, 0}, {.3f, .01f, 4.f});
        for (const float corner : {-1.f, 1.f})
            b.box(Jade, pad + Vec3{side * 6.2f, .23f, corner * 6.2f}, {.3f, .06f, .3f});
    }
    b.box(Mark, pad + Vec3{0, .205f, 0}, {2.7f, .01f, .3f});
    const Frame ship = facing(pad + Vec3{0, .2f, 0}, {1, 0, 0}); // `n` points at the nose
    b.box(Olive, ship.at(0, 2.2f, -.5f), ship.size(3, 2.2f, 7), true);
    {
        const auto hull = [&](float u, float y) { return ship.at(u, y, 3.f); };
        const auto tip = [&](float u, float y) { return ship.at(u, y, 5.2f); };
        b.quad(Olive, hull(-1.5f, 1.1f), hull(1.5f, 1.1f), tip(.6f, 1.5f), tip(-.6f, 1.5f));
        b.quad(Olive, hull(1.5f, 1.1f), hull(1.5f, 3.3f), tip(.6f, 2.3f), tip(.6f, 1.5f));
        b.quad(Olive, hull(-1.5f, 3.3f), hull(-1.5f, 1.1f), tip(-.6f, 1.5f), tip(-.6f, 2.3f));
        b.quad(Glass, hull(1.5f, 3.3f), hull(-1.5f, 3.3f), tip(-.6f, 2.3f), tip(.6f, 2.3f));
        b.quad(Gunmetal, tip(-.6f, 1.5f), tip(.6f, 1.5f), tip(.6f, 2.3f), tip(-.6f, 2.3f));
        b.box(Black, ship.at(0, 2.5f, 3.02f), ship.size(2.4f, 1.2f, .04f));
        b.block(ship.at(1.f, 1.1f, 3.f), ship.at(-1.f, 3.f, 5.2f));
    }
    for (const float side : {-1.f, 1.f}) {
        b.box(Olive, ship.at(side * 3.6f, 2.9f, -1.f), ship.size(4.2f, .22f, 3.2f), true);
        b.tube(Gunmetal, ship.at(side * 5.2f, 2.6f, -2.8f), ship.at(side * 5.2f, 2.6f, .6f), .7f, 20);
        b.tube(Copper, ship.at(side * 5.2f, 2.6f, .6f), ship.at(side * 5.2f, 2.6f, .72f), .76f, 20);
        b.tube(Amber, ship.at(side * 5.2f, 2.6f, -2.86f), ship.at(side * 5.2f, 2.6f, -2.8f), .5f, 20);
        b.light(ship.at(side * 5.2f, 2.6f, -3.5f), {6, 2.5f, .6f}, .3f);
        b.box(Olive, ship.at(side * 1.8f, 3.4f, -3.9f), ship.size(1.8f, .14f, 1.f));
        label(b, "UT-07", ship.at(side * 1.52f, 2.6f, -.5f), ship.u * side, .09f);
        // Main gear under the wing roots.
        const Vec3 leg = ship.at(side * 1.1f, 0, -2.6f);
        b.tube(Iron, leg, leg + Vec3{0, 1.1f, 0}, .11f, 8);
        b.tube(Black, leg, leg + Vec3{0, .08f, 0}, .34f, 12);
        b.block(leg - Vec3{.14f, 0, .14f}, leg + Vec3{.14f, 1.1f, .14f});
    }
    b.box(Olive, ship.at(0, 4.1f, -3.4f), ship.size(.18f, 1.6f, 1.6f));
    const Vec3 noseLeg = ship.at(0, 0, 2.4f);
    b.tube(Iron, noseLeg, noseLeg + Vec3{0, 1.1f, 0}, .11f, 8);
    b.tube(Black, noseLeg, noseLeg + Vec3{0, .08f, 0}, .34f, 12);
    b.block(noseLeg - Vec3{.14f, 0, .14f}, noseLeg + Vec3{.14f, 1.1f, .14f});
    // Boarding steps up to the rear hatch.
    steps(b, ship.at(0, 0, -4.f - 5 * .32f), {1, 0, 0}, 5, 2.f);
    b.box(Black, ship.at(0, 2.05f, -4.02f), ship.size(1.8f, 1.9f, .04f));
    b.box(Amber, ship.at(0, 3.08f, -4.03f), ship.size(1.f, .06f, .04f));

    // ---- Control platform in the north-west corner, reached by a ladder ----
    constexpr float tower = F + 3.15f, towerEdge = -15.f;
    deck(b, 79.425f, 88, -21.725f, towerEdge, tower, F);
    constexpr Vec3 foot{84, F, towerEdge + .48f};
    ladder(b, foot);
    railing(b, {79.5f, tower, towerEdge - .05f}, {foot.x - .9f, tower, towerEdge - .05f});
    railing(b, {foot.x + .9f, tower, towerEdge - .05f}, {87.95f, tower, towerEdge - .05f});
    railing(b, {87.95f, tower, -21.6f}, {87.95f, tower, towerEdge - .05f});
    desk(b, facing({86.6f, tower, -18.6f}, {-1, 0, 0}), Jade);
    rack(b, facing({80.6f, tower, -21.725f + .42f}, {0, 0, 1}));
    rack(b, facing({81.75f, tower, -21.725f + .42f}, {0, 0, 1}));
    b.box(Jade, {83.5f, tower - .34f, -18.4f}, {2.2f, .06f, .2f});
    b.light({83.5f, tower - .75f, -18.4f}, kTeal, .3f);
    crate(b, {81.f, F, -19.6f}, {1.6f, 1.2f, 1.6f});
    barrel(b, {82.6f, F, -20.4f}, Olive);

    // ---- Fuel depot along the north wall ----
    for (const float x : {93.5f, 100.5f, 107.5f}) {
        tank(b, {x, F + 1.7f, -19.9f}, 5.6f, 1.3f, Enamel);
        b.box(Black, {x, F + .75f, -18.76f}, {1.7f, .5f, .06f});
        label(b, "FUEL", {x, F + .75f, -18.72f}, {0, 0, 1}, .06f);
        b.tube(Copper, {x, F + 3.f, -19.9f}, {x, 4.6f, -19.9f}, .16f, 10);
        b.tube(Copper, {x, 4.6f, -19.9f}, {x, 4.6f, -21.5f}, .16f, 10);
    }
    pipes(b, north, -6.f, 15.5f, 4.6f, 2);
    wallLamp(b, north, .85f, 6.6f, Amber, kWarm);
    wallLamp(b, north, 7.85f, 6.6f, Amber, kWarm);
    plaque(b, "HANGAR 01", north, 4.5f, 9.9f, .25f);
    barrel(b, {90.f, F, -20.6f});
    barrel(b, {90.9f, F, -20.2f});
    barrel(b, {90.3f, F, -19.6f});

    // ---- Freight along the south wall and cover by the door ----
    container(b, {85.5f, F, 5.8f}, true, Copper);
    container(b, {92.2f, F, 5.8f}, true, Enamel);
    container(b, {88.8f, F + 2.6f, 5.8f}, true, Olive);
    container(b, {109.f, F, 3.6f}, false, Copper);
    crate(b, {97.4f, F, 4.6f}, {1.6f, 1.2f, 1.6f}, Olive);
    crate(b, {99.2f, F, 5.4f}, {1.2f, 1.2f, 1.2f});
    crate(b, {97.6f, F + 1.2f, 4.7f}, {1.f, 1.f, 1.f});
    barrier(b, {84.6f, F, -3.6f}, false, 2.8f);
    barrier(b, {84.6f, F, -10.4f}, false, 2.8f);
    // A service cart with its hose reel.
    b.box(Stripe, {91.4f, F + .7f, -12.2f}, {2.f, 1.f, 1.2f}, true);
    b.tube(Black, {90.3f, F + 1.55f, -12.2f}, {90.6f, F + 1.55f, -12.2f}, .45f, 16);
    for (const float x : {90.7f, 92.1f})
        for (const float z : {-12.85f, -11.55f})
            b.tube(Black, {x, F + .26f, z - .06f}, {x, F + .26f, z + .06f}, .26f, 12);
    blower(b, {96, 8.6f, 7.425f}, 1.3f);
    blower(b, {103, 8.6f, 7.425f}, 1.3f);
    for (const float x : {88.f, 98.f, 108.f})
        for (const float z : {-14.5f, .5f})
            hangingLamp(b, {x, 9.2f, z}, s.roof, false, Ivory, {20, 23, 28});
}
