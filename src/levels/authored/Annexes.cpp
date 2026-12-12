// The outer sectors of the base: the barracks, the generator hall and the cargo depot.
#include "levels/authored/Rooms.h"
#include "world/Builder.h"

#include <string_view>
#include <utility>

namespace {
    constexpr float F = floorY;
    constexpr float kRackInset = .275f + .42f; // from a wall plane to the middle of a rack against it
    constexpr Vec3 kCoolWhite{14, 17, 20}, kWarm{16, 6, 1.5f}, kTeal{1.5f, 9, 8};

    // Two-tier bunk; its head stands against a wall and `foot` points into the room.
    void bunk(Builder &b, const Vec3& head, const Vec3& foot) {
        const Frame f = facing(head, foot);
        constexpr float length = 2.1f, width = .95f;

        for (const float side : {-1.f, 1.f})
            for (const float out : {.04f, length - .04f})
                b.tube(Iron, f.at(side * (width * .5f - .04f), 0, out), f.at(side * (width * .5f - .04f), 1.95f, out),.035f, 6);

        for (const float y : {.45f, 1.45f}) {
            b.box(Gunmetal, f.at(0, y, length * .5f), f.size(width, .08f, length));
            b.box(Olive, f.at(0, y + .1f, length * .5f + .1f), f.size(width - .1f, .12f, length - .3f));
            b.box(Pearl, f.at(0, y + .13f, .3f), f.size(width - .3f, .1f, .4f));
        }

        b.block(f.at(-width * .5f, 0, 0), f.at(width * .5f, 1.95f, length));
        crate(b, f.at(0, 0, length + .35f), f.size(.8f, .45f, .5f), Olive);
    }

    // Mess table with a bench on either side, along X.
    void messTable(Builder &b, Vec3 base) {
        constexpr float length = 5;
        b.box(Pearl, base + Vec3{0, .78f, 0}, {length, .06f, .9f});
        for (const float end : {-1.f, 1.f}) {
            b.box(Iron, base + Vec3{end * (length * .5f - .3f), .375f, 0}, {.08f, .75f, .7f});
            for (const float side : {-1.f, 1.f})
                b.box(Iron, base + Vec3{end * (length * .5f - .3f), .21f, side * .85f}, {.08f, .42f, .3f});
        }
        for (const float side : {-1.f, 1.f})
            b.box(Gunmetal, base + Vec3{0, .45f, side * .85f}, {length, .06f, .34f});
        b.block(base - Vec3{length * .5f, 0, 1.02f}, base + Vec3{length * .5f, .81f, 1.02f});
    }

    // Turbo-generator with its axis along Z, `base` under the middle of its plinth.
    void generator(Builder &b, Vec3 base, std::string_view name) {
        constexpr float length = 8, r = 1.9f;
        const Vec3 axis = base + Vec3{0, .6f + r + .15f, 0};
        b.box(Slate, base + Vec3{0, .3f, 0}, {4.8f, .6f, length + .8f}, true);
        b.tube(Gunmetal, axis - Vec3{0, 0, length * .5f}, axis + Vec3{0, 0, length * .5f}, r, 32);
        for (const float end : {-1.f, 1.f}) {
            const Vec3 cap = axis + Vec3{0, 0, end * length * .5f};
            b.tube(Copper, cap, cap + Vec3{0, 0, end * .3f}, r * .72f, 28);
            b.tube(Iron, cap + Vec3{0, 0, end * .3f}, cap + Vec3{0, 0, end * .55f}, r * .28f, 16);
            b.box(Iron, {cap.x, (cap.y + base.y) * .5f, cap.z - end * .5f}, {3.4f, cap.y - base.y, .4f});
        }
        for (int k = -3; k <= 3; ++k) {
            const Vec3 at = axis + Vec3{0, 0, float(k) * .95f};
            b.tube(k % 2 ? Copper : Iron, at - Vec3{0, 0, .09f}, at + Vec3{0, 0, .09f}, r + .07f, 32);
        }
        b.tube(Iron, axis + Vec3{0, r - .1f, 1.6f}, axis + Vec3{0, r + 1.5f, 1.6f}, .45f, 14);
        b.block(base - Vec3{r, 0, length * .5f + .55f}, axis + Vec3{r, r, length * .5f + .55f});
        for (const float side : {-1.f, 1.f}) {
            const Vec3 panel = base + Vec3{side * 2.41f, .34f, 0};
            b.box(Jade, panel + Vec3{0, 0, -2.4f}, {.02f, .1f, 1.6f});
            b.box(Amber, panel + Vec3{0, 0, 2.4f}, {.02f, .1f, 1.6f});
            label(b, name, axis + Vec3{side * (r + .03f), .1f, 0}, {side, 0, 0}, .1f);
            b.light(base + Vec3{side * 3.1f, 1.f, -2.4f}, kTeal, .25f);
        }
    }

    // Transformer against the east wall.
    void transformer(Builder &b, Vec3 base) {
        b.box(Enamel, base + Vec3{0, 1.2f, 0}, {2.f, 2.4f, 2.6f}, true);
        for (int k = -3; k <= 3; ++k)
            b.box(Gunmetal, base + Vec3{-1.06f, 1.2f, float(k) * .36f}, {.12f, 2.f, .1f});
        for (const float z : {-.8f, 0.f, .8f}) {
            b.tube(Pearl, base + Vec3{0, 2.4f, z}, base + Vec3{0, 3.1f, z}, .11f, 10);
            for (const float y : {2.55f, 2.75f, 2.95f})
                b.tube(Pearl, base + Vec3{0, y, z}, base + Vec3{0, y + .05f, z}, .2f, 12);
            b.tube(Copper, base + Vec3{0, 3.1f, z}, base + Vec3{1.4f, 3.1f, z}, .04f, 6);
        }
        b.box(Stripe, base + Vec3{-1.02f, .3f, 0}, {.02f, .3f, 2.6f});
    }

    // Pallet shelving against a wall of constant Z; `n` points into the room.
    void shelving(Builder &b, Vec3 base, Vec3 n, float length) {
        const Frame f = facing(base, n);
        constexpr float depth = 1.2f, height = 4.2f;
        const int bays = static_cast<int>(length / 2.6f);
        for (int i = 0; i <= bays; ++i)
            for (const float out : {-depth * .5f + .05f, depth * .5f - .05f}) {
                const float along = (float(i) / float(bays) - .5f) * length;
                b.tube(Stripe, f.at(along, 0, out), f.at(along, height, out), .05f, 6);
            }
        for (const float y : {.1f, 1.6f, 3.1f}) {
            b.box(Gunmetal, f.at(0, y, 0), f.size(length, .08f, depth));
            for (int i = 0; i < bays; ++i) {
                const float along = (float(i) + .5f) / float(bays) * length - length * .5f;
                const bool tall = (i + static_cast<int>(y * 2)) % 3 == 0;
                if ((i + static_cast<int>(y)) % 4 != 3)
                    crate(b, f.at(along + (tall ? .3f : -.2f), y + .04f, 0), {tall ? 1.f : 1.5f, tall ? 1.1f : .8f, .9f},
                          (i + static_cast<int>(y)) % 2 ? Olive : Copper);
            }
        }
        b.block(f.at(-length * .5f, 0, -depth * .5f), f.at(length * .5f, height, depth * .5f));
    }
}

void buildBarracks(Builder &b) {
    constexpr int id = sector::barracks;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Tile, false);
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi), west = wallFrame(id, Side::xLo);

    // ---- Two partitions screen the dormitory from the door ----
    constexpr float screen = 3.f;
    for (const auto &[z0, z1] : {std::pair{-48.725f, -42.f}, std::pair{-30.f, -23.275f}}) {
        b.box(Wall, {screen, F + 1.6f, (z0 + z1) * .5f}, {.4f, 3.2f, z1 - z0}, true);
        b.box(Iron, {screen, F + 3.25f, (z0 + z1) * .5f}, {.5f, .1f, z1 - z0 + .1f});
    }
    label(b, "BARRACKS", {screen + .22f, F + 2.5f, -26.6f}, {1, 0, 0}, .1f);
    label(b, "B COMPANY", {screen + .22f, F + 2.5f, -45.4f}, {1, 0, 0}, .1f);
    barrier(b, {6.6f, F, -36}, false, 3.2f);

    // ---- Dormitory: bunks along both long walls, lockers on the far wall, mess tables in the middle ----
    for (int i = 0; i < 6; ++i) {
        const float x = -14.5f + float(i) * 3;
        bunk(b, {x, F, s.z0 + .3f}, {0, 0, 1});
        bunk(b, {x, F, s.z1 - .3f}, {0, 0, -1});
    }
    for (const float z : {-33.4f, -38.6f})
        messTable(b, {-6.5f, F, z});
    for (const float first : {-44.6f, -32.4f}) {
        for (int i = 0; i < 6; ++i) {
            const float z = first + float(i) * .95f;
            b.box(Enamel, {s.x0 + .575f, F + 1.05f, z}, {.6f, 2.1f, .9f});
            for (const float y : {1.75f, 1.6f})
                b.box(Black, {s.x0 + .88f, F + y, z}, {.012f, .04f, .5f});
            b.box(Pearl, {s.x0 + .885f, F + 1.05f, z + .3f}, {.02f, .16f, .05f});
        }
        b.block({s.x0 + .275f, F, first - .475f}, {s.x0 + .875f, F + 2.1f, first + 5.225f});
    }
    b.box(Jade, {s.x0 + .3f, F + 2.75f, -36}, {.05f, .3f, 3.4f});
    // A mirror between the lockers.
    b.box(Gunmetal, {s.x0 + .3f, F + 1.45f, -36}, {.06f, 2.3f, 3.5f});
    b.box(Silver, {s.x0 + .34f, F + 1.45f, -36}, {.04f, 2.1f, 3.3f});
    b.light({s.x0 + 1.f, F + 2.6f, -36}, kTeal, .3f);

    // ---- Guard room by the door: the duty desk on one side, stores on the other ----
    desk(b, facing({7.6f, F, -45.2f}, {0, 0, 1}), Jade);
    for (int i = 0; i < 3; ++i)
        rack(b, facing({5.f + float(i) * 1.15f, F, s.z0 + kRackInset}, {0, 0, 1}));
    crate(b, {4.6f, F, -25.2f}, {1.6f, 1.2f, 1.6f}, Olive);
    crate(b, {4.6f, F + 1.2f, -25.2f}, {1.f, .8f, 1.f});
    crate(b, {6.5f, F, -24.6f}, {1.2f, 1.f, 1.2f});
    barrel(b, {8.4f, F, -24.6f});
    barrel(b, {9.3f, F, -24.9f});
    barrel(b, {8.8f, F, -25.6f});
    barrel(b, {-16.2f, F, -37.6f}, Olive);
    barrel(b, {1.4f, F, -47.6f});
    barrel(b, {1.6f, F, -46.6f});

    pipes(b, north, -12.f, 12.f, 5.2f, 2);
    plaque(b, "QUARTERS", south, 4.f, 5.2f, .14f);
    wallLamp(b, west, 0, 4.4f, Amber, kWarm);
    for (const float x : {-11.f, -2.f, 7.2f})
        for (const float z : {-42.5f, -29.5f})
            hangingLamp(b, {x, 5.4f, z}, s.roof, true, Ivory, x > 3 ? Vec3{13, 15, 17} : Vec3{15, 12, 8},
                        x < -10 && z < -40);
}

void buildGenerator(Builder &b) {
    constexpr int id = sector::generator;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Gunmetal);
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi), east = wallFrame(id, Side::xHi);

    // ---- Two turbo-generators with an aisle between them ----
    generator(b, {89.4f, F, -41}, "GEN 1");
    generator(b, {102.9f, F, -41}, "GEN 2");
    for (const float x : {89.4f, 102.9f}) {
        b.tube(Iron, {x, F + 6.05f, -39.4f}, {x, s.roof, -39.4f}, .45f, 14);
        b.box(Stripe, {x, F + .005f, -35.9f}, {5.2f, .01f, .25f});
        b.box(Stripe, {x, F + .005f, -46.1f}, {5.2f, .01f, .25f});
    }
    // Bus bars from the generators over to the transformers.
    for (const float z : {-45.f, -41.f, -37.f})
        transformer(b, {s.x1 - 1.6f, F, z});
    for (const float z : {-41.8f, -41.f, -40.2f})
        b.tube(Copper, {89.4f, 8.2f, z}, {s.x1 - .4f, 8.2f, z}, .07f, 6);
    for (const float x : {89.4f, 96.15f, 102.9f, 109.f})
        b.box(Iron, {x, 8.5f, -41}, {.2f, .5f, 2.4f});

    // ---- Switchgear along the far wall, a control desk in the aisle ----
    for (int i = 0; i < 14; ++i)
        if (i % 5 != 4)
            rack(b, facing({88.2f + float(i) * 1.15f, F, s.z1 - kRackInset}, {0, 0, -1}));
    desk(b, facing({96.15f, F, -33.6f}, {0, 0, 1}), Amber);
    barrier(b, {96.15f, F, -31.8f}, true, 4.2f);
    barrier(b, {84.4f, F, -31.4f}, false, 3.f);

    // ---- Fuel and spares ----
    barrel(b, {93.f, F, -36.4f});
    barrel(b, {93.9f, F, -35.9f});
    barrel(b, {99.4f, F, -36.2f});
    barrel(b, {81.2f, F, -33.4f});
    barrel(b, {81.9f, F, -34.2f});
    barrel(b, {108.4f, F, -51.2f});
    barrel(b, {109.3f, F, -50.8f});
    barrel(b, {96.9f, F, -51.6f});
    barrel(b, {80.4f, F, -51.8f}, Olive);
    crate(b, {81.4f, F, -45.4f}, {2.f, 1.4f, 1.8f}, Olive);
    crate(b, {81.2f, F + 1.4f, -45.5f}, {1.2f, 1.f, 1.2f});
    crate(b, {82.f, F, -47.6f}, {1.4f, 1.f, 1.4f});
    crate(b, {110.6f, F, -29.4f}, {1.8f, 1.4f, 1.8f}, Olive);
    crate(b, {108.6f, F, -29.9f}, {1.2f, 1.f, 1.2f});

    pipes(b, north, -15.f, 15.f, 5.4f, 3);
    plaque(b, "GENERATOR HALL", north, 0, 8.8f, .2f);
    plaque(b, "DANGER 11 KV", east, 0, 6.2f, .14f);
    wallLamp(b, south, -15.3f, 4.6f, Amber, kWarm);
    wallLamp(b, south, 15.3f, 4.6f, Amber, kWarm);
    for (const float x : {84.f, 96.15f, 108.f})
        for (const float z : {-47.5f, -28.f})
            hangingLamp(b, {x, 8.6f, z}, s.roof, true, Ivory, kCoolWhite, x > 100 && z < -40);
    b.light({96.15f, 7.4f, -41}, {5, 9, 14}, .4f);
}

void buildDepot(Builder &b) {
    constexpr int id = sector::depot;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Wall);
    const Frame north = wallFrame(id, Side::zLo), east = wallFrame(id, Side::xHi), west = wallFrame(id, Side::xLo);

    // ---- Freight containers stand in rows that break up the sight lines ----
    container(b, {88, F, 18}, true, Copper);
    container(b, {88, F, 26}, true, Enamel);
    container(b, {88, F + 2.6f, 26}, true, Olive);
    container(b, {101, F, 26}, false, Olive);
    container(b, {107, F, 20}, false, Copper);
    container(b, {107, F + 2.6f, 20}, false, Enamel);
    container(b, {96.4f, F, 12.4f}, true, Enamel);

    // ---- Shelving along the far wall, a roller door for the lorries ----
    shelving(b, {87.2f, F, s.z1 - .9f}, {0, 0, -1}, 13.f);
    shelving(b, {107.4f, F, s.z1 - .9f}, {0, 0, -1}, 7.8f);
    b.box(Slate, east.at(0, F + 2.6f, .06f), east.size(8, 5.2f, .12f));
    for (int k = 0; k < 13; ++k)
        b.box(Gunmetal, east.at(0, F + .2f + float(k) * .4f, .14f), east.size(8, .08f, .06f));
    b.box(Stripe, east.at(0, F + 5.3f, .1f), east.size(8.4f, .2f, .2f));
    label(b, "DOCK 2", east.at(0, F + 6.4f, .04f), east.n, .16f);

    // ---- Gantry crane across the hall ----
    constexpr float rail = 8.3f, bridge = 22.f;
    for (const float x : {s.x0 + .6f, s.x1 - .6f})
        b.box(Iron, {x, rail, s.centre().z}, {.4f, .4f, s.z1 - s.z0 - .6f});
    b.box(Stripe, {s.centre().x, rail + .5f, bridge}, {s.x1 - s.x0 - .6f, .7f, .9f});
    b.box(Black, {94.f, rail + .05f, bridge}, {1.6f, .5f, 1.3f});
    b.tube(Iron, {94.f, rail - .2f, bridge}, {94.f, F + 3.2f, bridge}, .03f, 6);
    crate(b, {94.f, F + 1.9f, bridge}, {1.4f, 1.3f, 1.4f}, Olive);

    // ---- Loose freight and fuel ----
    crate(b, {94.4f, F, 27.6f}, {1.8f, 1.4f, 1.8f}, Olive);
    crate(b, {94.6f, F + 1.4f, 27.5f}, {1.2f, 1.f, 1.2f});
    crate(b, {96.4f, F, 28.2f}, {1.2f, 1.2f, 1.2f});
    crate(b, {81.2f, F, 26.4f}, {1.6f, 1.2f, 1.6f});
    crate(b, {111.f, F, 16.2f}, {1.6f, 1.6f, 1.6f}, Olive);
    crate(b, {104.6f, F, 31.f}, {1.4f, 1.f, 1.4f});
    barrel(b, {95.f, F, 16.6f});
    barrel(b, {95.9f, F, 17.f});
    barrel(b, {95.3f, F, 17.6f});
    barrel(b, {92.6f, F, 21.4f});
    barrel(b, {110.8f, F, 29.4f});
    barrel(b, {111.6f, F, 30.1f});
    barrel(b, {99.6f, F, 9.2f});
    barrel(b, {83.f, F, 9.4f});
    barrel(b, {83.9f, F, 9.9f});
    barrel(b, {103.6f, F, 23.6f});
    barrel(b, {81.f, F, 30.6f}, Olive);
    barrier(b, {103.5f, F, 14.2f}, true, 3.2f);

    pipes(b, west, -12.f, 12.f, 6.2f, 2);
    plaque(b, "CARGO DEPOT", north, -8.f, 7.6f, .2f);

    for (const float x : {86.f, 96.15f, 106.5f})
        for (const float z : {14.5f, 29.f})
            hangingLamp(b, {x, 7.6f, z}, s.roof, false, Ivory, {17, 19, 22}, x < 90 && z > 20);
}
