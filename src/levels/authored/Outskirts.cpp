// The far sectors of the base: the laboratory, the pump station and the gateway with the portal.
#include "levels/Objectives.h"
#include "levels/authored/Rooms.h"
#include "world/Builder.h"
#include "world/DetailFrame.h"
#include "game/Items.h"

#include <array>
#include <cmath>
#include <numbers>

namespace {

constexpr float F = floorY;
constexpr float kRackInset = .275f + .42f; // from a wall plane to the middle of a rack against it
constexpr Vec3 kCoolWhite{14, 17, 20}, kTeal{1.5f, 9, 8}, kPurple{7, 2.5f, 15};

// Glass cylinder with something aglow inside, on a steel base.
void specimenTank(Builder &b, Vec3 base, Finish glow, Vec3 rgb) {
    constexpr float r = .9f, top = 3.4f;
    b.tube(Gunmetal, base, base + Vec3{0, .5f, 0}, r + .12f, 20);
    b.tube(Gunmetal, base + Vec3{0, top, 0}, base + Vec3{0, top + .35f, 0}, r + .12f, 20);
    b.tube(Glass, base + Vec3{0, .5f, 0}, base + Vec3{0, top, 0}, r, 20);
    b.tube(glow, base + Vec3{0, .9f, 0}, base + Vec3{0, 2.9f, 0}, .16f, 8);
    ball(b, glow, base + Vec3{0, 1.9f, 0}, .34f);
    b.tube(Iron, base + Vec3{0, top + .35f, 0}, base + Vec3{0, 8, 0}, .12f, 8);
    b.block(base - Vec3{r, 0, r}, base + Vec3{r, top, r});
    b.light(base + Vec3{0, 1.9f, -1.6f}, rgb, .3f);
}

// Centrifugal pump with its motor, the shaft along X.
void pump(Builder &b, Vec3 base) {
    b.box(Slate, base + Vec3{0, .25f, 0}, {4.4f, .5f, 2.6f});
    b.tube(Enamel, base + Vec3{-2, 1.35f, 0}, base + Vec3{-.2f, 1.35f, 0}, .8f, 20);
    for (int k = 0; k < 5; ++k)
        b.tube(Gunmetal, base + Vec3{-1.8f + float(k) * .36f, 1.35f, 0}, base + Vec3{-1.7f + float(k) * .36f, 1.35f, 0},
               .88f, 20);
    b.tube(Iron, base + Vec3{-.2f, 1.35f, 0}, base + Vec3{.6f, 1.35f, 0}, .16f, 10);
    b.tube(Copper, base + Vec3{.6f, 1.35f, 0}, base + Vec3{1.5f, 1.35f, 0}, 1.15f, 24);
    b.tube(Iron, base + Vec3{1.5f, 1.35f, 0}, base + Vec3{1.62f, 1.35f, 0}, 1.25f, 24);
    // The delivery pipe rises to the mains under the roof.
    b.tube(Copper, base + Vec3{1.05f, 2.3f, 0}, base + Vec3{1.05f, 6.6f, 0}, .34f, 14);
    b.tube(Iron, base + Vec3{1.05f, 3.4f, 0}, base + Vec3{1.05f, 3.55f, 0}, .46f, 14);
    b.box(Jade, base + Vec3{-1.1f, .52f, 1.31f}, {1.6f, .08f, .02f});
    b.block(base - Vec3{2.2f, 0, 1.3f}, base + Vec3{2.2f, 2.5f, 1.3f});
    b.light(base + Vec3{-1.1f, .9f, 2.f}, kTeal, .25f);
}

// Storage tank standing on end.
void standingTank(Builder &b, Vec3 base, float r, float top) {
    b.tube(Gunmetal, base, base + Vec3{0, .3f, 0}, r + .15f, 28);
    b.tube(Enamel, base + Vec3{0, .3f, 0}, base + Vec3{0, top, 0}, r, 28);
    for (const float y : {1.2f, top * .5f, top - .9f})
        b.tube(Iron, base + Vec3{0, y, 0}, base + Vec3{0, y + .12f, 0}, r + .06f, 28);
    b.tube(Gunmetal, base + Vec3{0, top, 0}, base + Vec3{0, top + .25f, 0}, r * .7f, 24);
    b.box(Stripe, base + Vec3{0, 1.9f, r + .01f}, {1.2f, .5f, .02f});
    b.block(base - Vec3{r, 0, r}, base + Vec3{r, top, r});
}

} // namespace

void riftGate(Builder &b, Vec3 hub) {
    constexpr int blocks = 24;
    constexpr float r = 2.75f;
    for (int i = 0; i < blocks; ++i) {
        const float a = (float(i) + .5f) * 2 * std::numbers::pi_v<float> / blocks;
        const float da = std::numbers::pi_v<float> / blocks;
        const Vec3 in0{std::cos(a - da), std::sin(a - da), 0}, in1{std::cos(a + da), std::sin(a + da), 0};
        const Finish f = i % 6 == 2 ? Copper : i % 2 ? Gunmetal : Iron;
        for (const float z : {-.35f, .35f}) {
            const Vec3 o{0, 0, z};
            b.quad(f, hub + in0 * (r - .5f) + o, hub + in1 * (r - .5f) + o, hub + in1 * (r + .25f) + o,
                   hub + in0 * (r + .25f) + o);
        }
        const Vec3 front{0, 0, -.35f}, back{0, 0, .35f};
        b.quad(f, hub + in0 * (r + .25f) + front, hub + in1 * (r + .25f) + front, hub + in1 * (r + .25f) + back,
               hub + in0 * (r + .25f) + back);
        b.quad(f, hub + in0 * (r - .5f) + front, hub + in1 * (r - .5f) + front, hub + in1 * (r - .5f) + back,
               hub + in0 * (r - .5f) + back);
        if (i % 3 == 0)
            ball(b, Violet, hub + Vec3{std::cos(a), std::sin(a), 0} * (r - .1f) + Vec3{0, 0, -.37f}, .09f);
    }
    b.tube(Rift, hub - Vec3{0, 0, .03f}, hub + Vec3{0, 0, .03f}, r - .45f, 40);
}

void buildLaboratory(Builder &b) {
    constexpr int id = sector::laboratory;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Tile, false);
    const Frame south = wallFrame(id, Side::zHi), west = wallFrame(id, Side::xLo), east = wallFrame(id, Side::xHi);

    // Specimen tanks along the far wall — full interactive Xenomorph bio-containment capsules!
    constexpr std::array kLabCodes{"B-01", "B-02", "B-03", "B-04", "B-05", "B-06"};
    for (int i = 0; i < 6; ++i) {
        const float x = (i < 3 ? 48.f : 64.3f) + static_cast<float>(i % 3) * 5;
        if (currentLayout >= kLatestLayout)
            buildIncubatorPod(DetailFrame{b, facing({x, F, 35.3f}, {0, 0, -1})}, i % 2 == 0, kLabCodes[i], 2.25f, true);
        else
            specimenTank(b, {x, F, 35.3f}, i % 2 ? Jade : Violet, i % 2 ? kTeal : kPurple);
    }

    // Containment cell in the middle: glass on three sides, an operating slab inside
    constexpr float x0 = 57.4f, x1 = 64.9f, z0 = 20.6f, z1 = 24.6f, top = 3.6f;
    for (const float x : {x0, x1})
        for (const float z : {z0, z1})
            b.box(Gunmetal, {x, F + top * .5f, z}, {.3f, top, .3f}, true);
    b.box(Glass, {(x0 + x1) * .5f, F + top * .5f, z0}, {x1 - x0 - .3f, top - .4f, .08f});
    b.block({x0, F, z0 - .06f}, {x1, F + top, z0 + .06f});
    for (const float x : {x0, x1}) {
        b.box(Glass, {x, F + top * .5f, (z0 + z1) * .5f}, {.08f, top - .4f, z1 - z0 - .3f});
        b.block({x - .06f, F, z0}, {x + .06f, F + top, z1});
    }
    b.box(Gunmetal, {(x0 + x1) * .5f, F + top + .1f, (z0 + z1) * .5f}, {x1 - x0 + .4f, .2f, z1 - z0 + .4f});
    b.box(Pearl, {61.15f, F + .45f, 22.6f}, {2.4f, .9f, 1.1f}, true);
    b.box(Violet, {61.15f, F + top - .02f, 22.6f}, {2.6f, .04f, .5f});
    b.light({61.15f, F + 2.6f, 22.6f}, kPurple, .4f);

    // Benches along the near wall, cabinets by the door to the depot
    for (const float z : {15.f, 18.4f, 28.f, 31.4f})
        desk(b, facing({s.x0 + 2.2f, F, z}, {-1, 0, 0}), z < 20 ? Violet : Jade);
    for (int i = 0; i < 8; ++i)
        rack(b, facing({s.x1 - kRackInset, F, 25.4f + float(i) * 1.15f}, {-1, 0, 0}));

    looseCrate(b, {48.4f, F, 25.8f}, .9f, .9f);
    looseCrate(b, {49.5f, F, 26.6f}, .7f, .6f);
    looseCrate(b, {66.2f, F, 17.6f}, 1.f, 1.f);
    looseCrate(b, {67.4f, F, 18.3f}, .7f, .7f);
    looseCrate(b, {54.f, F, 13.f}, .8f, .8f);
    barrel(b, {68.f, F, 29.6f});
    barrel(b, {68.9f, F, 30.2f});
    barrel(b, {47.2f, F, 22.f});
    barrel(b, {76.6f, F, 13.2f}, Olive);
    barrel(b, {56.f, F, 18.2f});

    pipes(b, east, -11.f, 2.f, 5.6f, 2);
    plaque(b, "LABORATORY", south, 0, 6.2f, .18f);
    plaque(b, "BIOHAZARD", west, 0, 5.4f, .12f);
    // A mirror over the wash basin of the laboratory, centred on standing eye height (F + 1.50 m).
    b.box(Gunmetal, west.at(0, F + 1.48f, .03f), west.size(3.4f, 2.12f, .06f));
    b.box(Silver, west.at(0, F + 1.48f, .07f), west.size(3.2f, 1.92f, .04f));
    b.box(Pearl, west.at(0, F + .85f, .3f), west.size(1.2f, .14f, .5f));

    for (const float x : {50.f, 61.15f, 72.3f})
        for (const float z : {16.5f, 29.5f})
            hangingLamp(b, {.x = x, .y = 6.6f, .z = z}, s.roof, true, Ivory, {.x = 13, .y = 14, .z = 19}, x > 70 && z > 20);
}

void buildPumps(Builder &b) {
    constexpr int id = sector::pumps;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Walkway);
    const Frame north = wallFrame(id, Side::zLo), east = wallFrame(id, Side::xHi), west = wallFrame(id, Side::xLo);

    // Two pumps either side of the way in, their mains under the roof, the tanks behind
    pump(b, {87.f, F, -62});
    pump(b, {105.3f, F, -62});
    for (const float x : {88.05f, 106.35f}) {
        b.tube(Copper, {x, F + 6.6f, -62}, {x, F + 6.6f, -77.8f}, .34f, 14);
        b.tube(Copper, {x, F + 6.6f, -77.8f}, {x, F + 5.6f, -77.8f}, .34f, 14);
    }
    standingTank(b, {88.05f, F, -77.8f}, 2.1f, 5.4f);
    standingTank(b, {106.35f, F, -77.8f}, 2.1f, 5.4f);
    b.tube(Enamel, {s.x0 + .5f, F + 7.4f, -70}, {s.x1 - .5f, F + 7.4f, -70}, .5f, 16);
    for (const float x : {84.f, 92.f, 100.3f, 108.3f})
        b.box(Iron, {x, F + 8.1f, -70}, {.18f, 1.6f, 1.3f});
    label(b, "COOLANT MAIN", {96.15f, F + 7.4f, -69.45f}, {0, 0, 1}, .09f);

    // Control desk and cover in the middle
    barrier(b, {96.15f, F, -63.6f}, true, 4.4f);
    desk(b, facing({96.15f, F, -70.6f}, {0, 0, 1}), Jade);
    for (int i = 0; i < 6; ++i)
        rack(b, facing({s.x0 + kRackInset, F, -72.f + float(i) * 1.15f}, {1, 0, 0}));

    barrel(b, {91.6f, F, -59.8f});
    barrel(b, {92.5f, F, -60.4f});
    barrel(b, {100.6f, F, -71.f});
    barrel(b, {83.f, F, -76.2f});
    barrel(b, {83.9f, F, -76.9f});
    barrel(b, {110.6f, F, -63.f}, Olive);
    barrel(b, {111.4f, F, -63.8f}, Olive);
    looseCrate(b, {99.4f, F, -56.f}, 1.f, 1.f);
    looseCrate(b, {100.6f, F, -55.4f}, .8f, .7f);
    looseCrate(b, {92.f, F, -76.f}, 1.1f, 1.1f);
    looseCrate(b, {110.8f, F, -70.f}, .9f, .9f);

    pipes(b, east, -10.f, 10.f, 4.8f, 3);
    pipes(b, west, 2.f, 12.f, 5.2f, 2);
    plaque(b, "PUMP STATION", north, 0, 8.f, .2f);
    for (const float x : {86.f, 96.15f, 106.3f})
        for (const float z : {-75.f, -59.f})
            hangingLamp(b, {x, 7.f, z}, s.roof, true, Ivory, kCoolWhite, x < 90 && z < -70);
}

void buildGateway(Builder &b) {
    constexpr int id = sector::gateway;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Gunmetal);
    const Frame south = wallFrame(id, Side::zHi);
    constexpr float cx = kPortal.x, cz = kPortal.z;

    // The dais: two low steps
    b.box(Slate, {cx, F + .125f, cz}, {10, .25f, 9.6f}, true);
    b.box(Gunmetal, {cx, F + .375f, cz}, {7.2f, .25f, 6.4f}, true);
    for (const float side : {-1.f, 1.f})
        b.box(Violet, {cx + side * 3.55f, F + .51f, cz}, {.06f, .02f, 6.f});

    const Vec3 hub{cx, gpu::kPortalY, cz};
    riftGate(b, hub);
    for (const float side : {-1.f, 1.f}) {
        b.box(Gunmetal, {cx + side * 3.1f, F + 1.5f, cz}, {.9f, 2.f, 1.1f}, true);
        b.box(Violet, {cx + side * 3.1f, F + 1.6f, cz - .56f}, {.12f, 1.4f, .02f});
    }
    b.light(hub - Vec3{0, 0, 2.2f}, {9, 3.5f, 20}, .7f);
    b.light(hub + Vec3{0, 0, 2.2f}, {6, 2.5f, 14}, .7f);

    // Pillars, and a line of lights from the door to the dais
    for (const float x : {s.x0 + 4.2f, s.x1 - 4.2f})
        for (const float z : {41.f, 58.f})
            pillar(b, {x, F, z}, 1.4f, s.roof, {x < cx ? 1.f : -1.f, 0, 0}, Violet, kPurple);

    for (int k = 0; k < 5; ++k)
        b.box(Violet, {cx, F + .006f, 38.2f + float(k) * 2}, {1.4f, .012f, .12f});

    looseCrate(b, {89.f, F, 44.f}, 1.f, 1.f);
    looseCrate(b, {108.4f, F, 45.f}, 1.f, 1.f);
    barrel(b, {88.4f, F, 49.f});
    barrel(b, {109.2f, F, 50.f});
    plaque(b, "GATEWAY", south, 0, 8.2f, .22f);

    for (const float x : {91.8f, 105.8f})
        hangingLamp(b, {x, 8.4f, 41.5f}, s.roof, false, Ivory, {9, 8, 14});
}
