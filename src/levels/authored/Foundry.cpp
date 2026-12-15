// The second level: an old foundry of brick, timber and rusty plate around a cobbled yard, with the railway
// that feeds it, the mine that the coal comes from and the stables on the way out.
#include "levels/rooms/CampaignRooms.h"
#include "game/Items.h"

#include <cmath>

namespace {
    constexpr float F = floorY;
    constexpr Vec3 kLantern{15, 8.5f, 3.2f}, kFire{26, 8, 1.5f}, kDusk{34, 38, 52};

    // A storm lantern: on a bracket if `bracket` points away from a wall, otherwise hung from above.
    void lantern(Builder &b, Vec3 p, Vec3 bracket = {}) {
        b.box(Iron, p + Vec3{0, .2f, 0}, {.2f, .04f, .2f});
        b.box(Amber, p, {.13f, .3f, .13f});
        b.box(Iron, p - Vec3{0, .19f, 0}, {.2f, .05f, .2f});
        if (bracket.x != 0 || bracket.z != 0)
            b.box(Iron, p + Vec3{0, .3f, 0} - bracket * .25f,
                  {.06f + std::abs(bracket.x) * .5f, .05f, .06f + std::abs(bracket.z) * .5f});
        else
            b.tube(Iron, p + Vec3{0, .22f, 0}, p + Vec3{0, 1.1f, 0}, .012f, 5);
        b.light(p + bracket * .2f, kLantern, .16f, true);
    }

    // Brick pier from the floor to `top`.
    void pier(Builder &b, Vec3 base, float side, float top, Finish f = Brick) {
        b.box(f, {base.x, (base.y + top) * .5f, base.z}, {side, top - base.y, side}, true);
        b.box(f, base + Vec3{0, .2f, 0}, {side + .16f, .4f, side + .16f});
        b.box(f, {base.x, top - .2f, base.z}, {side + .16f, .4f, side + .16f});
    }

    // Timber post with two braces under a beam at `top`.
    void post(Builder &b, Vec3 base, float top, bool alongX) {
        b.box(Timber, {base.x, (base.y + top) * .5f, base.z}, {.3f, top - base.y, .3f}, true);
        const Vec3 along = alongX ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
        for (const float side : {-1.f, 1.f})
            for (int k = 0; k < 4; ++k)
                b.box(Timber,
                      base + along * (side * (.25f + .25f * float(k))) + Vec3{0, top - base.y - 1.3f + .28f * float(k), 0},
                      {.16f + std::abs(along.x) * .14f, .2f, .16f + std::abs(along.z) * .14f});
    }

    // A cask lying on a cradle, its axis along `axis`.
    void cask(Builder &b, Vec3 base, Vec3 axis, float r, float length) {
        const Vec3 middle = base + Vec3{0, r + .25f, 0};
        b.tube(Planks, middle - axis * (length * .5f), middle + axis * (length * .5f), r, 18);
        for (const float t : {-.36f, -.12f, .12f, .36f})
            b.tube(Iron, middle + axis * (length * t - .03f), middle + axis * (length * t + .03f), r + .025f, 18);
        for (const float end : {-1.f, 1.f})
            b.tube(Timber, middle + axis * (end * length * .5f), middle + axis * (end * (length * .5f + .03f)), r * .92f,
                   18);
        const Vec3 across{axis.z, 0, axis.x};
        for (const float t : {-.3f, .3f})
            b.box(Timber, base + axis * (length * t) + Vec3{0, .14f, 0},
                  {.2f + std::abs(across.x) * (r * 1.7f), .28f, .2f + std::abs(across.z) * (r * 1.7f)});
        b.block(base - axis * (length * .5f) - across * r,
                base + axis * (length * .5f) + across * r + Vec3{0, 2 * r + .25f, 0});
    }

    // A stack of wooden crates, each nailed together with battens.
    void stack(Builder &b, Vec3 base, float side, int high) {
        for (int k = 0; k < high; ++k) {
            const float s = side * (1 - .12f * float(k)), h = side * .86f;
            const Vec3 foot = base + Vec3{.07f * float(k), h * float(k), -.05f * float(k)};
            b.box(Planks, foot + Vec3{0, h * .5f, 0}, {s, h, s}, true);
            for (const float y : {.12f, .88f}) {
                b.box(Timber, foot + Vec3{0, h * y, 0}, {s + .05f, .09f, s + .05f});
            }
            for (const float x : {-1.f, 1.f})
                for (const float z : {-1.f, 1.f})
                    b.box(Timber, foot + Vec3{x * s * .5f, h * .5f, z * s * .5f}, {.09f, h, .09f});
        }
    }

    // Workbench against a wall; `n` points into the room.
    void bench(Builder &b, Vec3 base, Vec3 n, float length) {
        const Frame f = facing(base, n);
        b.box(Planks, f.at(0, .92f, 0), f.size(length, .1f, .85f));
        for (const float end : {-1.f, 1.f})
            for (const float out : {-.32f, .32f})
                b.box(Timber, f.at(end * (length * .5f - .12f), .44f, out), f.size(.12f, .88f, .12f));
        b.box(Timber, f.at(0, .3f, 0), f.size(length - .3f, .06f, .7f));
        b.box(Rust, f.at(length * .28f, 1.12f, 0), f.size(.5f, .3f, .3f)); // a vice
        b.box(Iron, f.at(-length * .2f, 1.f, .1f), f.size(.6f, .06f, .1f));
        b.block(f.at(-length * .5f, 0, -.43f), f.at(length * .5f, .97f, .43f));
    }

    // A furnace of sooty brick with a glowing mouth towards `n`, and its flue up to `roof`.
    void furnace(Builder &b, Vec3 base, Vec3 n, float roof) {
        const Frame f = facing(base, n);
        b.box(Soot, f.at(0, 2.2f, 0), f.size(5, 4.4f, 4), true);
        b.box(Soot, f.at(0, 4.7f, 0), f.size(5.4f, .6f, 4.4f));
        b.box(Rust, f.at(0, 1.5f, 2.02f), f.size(2.6f, 2.2f, .12f));
        b.box(Ember, f.at(0, 1.35f, 2.09f), f.size(1.7f, 1.3f, .04f));
        for (int k = -2; k <= 2; ++k)
            b.box(Iron, f.at(float(k) * .36f, 1.35f, 2.13f), f.size(.06f, 1.4f, .05f));
        b.box(Soot, {base.x, (base.y + 4.7f + roof) * .5f, base.z}, {1.8f, roof - base.y - 4.7f, 1.8f});
        b.light(f.at(0, 1.5f, 3.2f), kFire, .5f, true);
    }

    // A boiler lying along X on brick saddles, with its fire door at the west end.
    void boiler(Builder &b, Vec3 base, float roof) {
        constexpr float r = 1.9f, length = 9;
        const Vec3 axis = base + Vec3{0, r + .9f, 0};
        for (const float x : {-3.f, 0.f, 3.f})
            b.box(Brick, base + Vec3{x, .55f, 0}, {1.f, 1.1f, 3.4f});
        b.tube(Rust, axis - Vec3{length * .5f, 0, 0}, axis + Vec3{length * .5f, 0, 0}, r, 28);
        for (const float x : {-4.4f, -2.2f, 0.f, 2.2f, 4.4f})
            b.tube(Iron, axis + Vec3{x - .06f, 0, 0}, axis + Vec3{x + .06f, 0, 0}, r + .05f, 28);
        b.tube(Iron, axis - Vec3{length * .5f + .12f, 0, 0}, axis - Vec3{length * .5f, 0, 0}, r * .96f, 28);
        b.box(Ember, axis + Vec3{-length * .5f - .13f, -.9f, 0}, {.03f, .7f, 1.f});
        b.tube(Copper, axis + Vec3{2.6f, r - .1f, 0}, {axis.x + 2.6f, roof, axis.z}, .22f, 12);
        b.tube(Iron, axis + Vec3{-1.5f, r - .1f, 0}, axis + Vec3{-1.5f, r + .7f, 0}, .3f, 12);
        b.block(base - Vec3{length * .5f + .1f, 0, r}, axis + Vec3{length * .5f, r, r});
        b.light(axis + Vec3{-length * .5f - 1.8f, -1.2f, 0}, kFire * .3f, .35f, true);
    }

    // A farm cart with its shafts along X.
    void cart(Builder &b, Vec3 base) {
        b.box(Planks, base + Vec3{0, .95f, 0}, {3.2f, .12f, 1.7f});
        for (const float side : {-1.f, 1.f}) {
            b.box(Planks, base + Vec3{0, 1.3f, side * .8f}, {3.2f, .6f, .08f});
            for (const float x : {-.9f, .9f})
                b.tube(Timber, base + Vec3{x, .55f, side * .84f}, base + Vec3{x, .55f, side * .92f}, .55f, 14);
        }
        b.block(base - Vec3{1.6f, 0, 1.f}, base + Vec3{1.6f, 1.6f, 1.f});
    }

    // A railway track along Z.
    void track(Builder &b, float x, float z0, float z1) {
        for (const float side : {-.7f, .7f})
            b.box(Iron, {x + side, F + .09f, (z0 + z1) * .5f}, {.09f, .1f, z1 - z0});
        const int sleepers = static_cast<int>((z1 - z0) / 1.1f);
        for (int k = 0; k < sleepers; ++k)
            b.box(Timber, {x, F + .025f, z0 + .5f + 1.1f * float(k)}, {2.f, .05f, .24f});
    }

    // An ore wagon on a track along Z, filled with `load`.
    void wagon(Builder &b, Vec3 base, Finish load) {
        b.box(Iron, base + Vec3{0, .42f, 0}, {1.3f, .16f, 3.f});
        b.box(Rust, base + Vec3{0, 1.f, 0}, {1.7f, 1.f, 2.8f});
        b.box(load, base + Vec3{0, 1.54f, 0}, {1.4f, .12f, 2.5f});
        for (const float z : {-.9f, .9f})
            for (const float x : {-.72f, .72f})
                b.tube(Iron, base + Vec3{x - .05f, .32f, z}, base + Vec3{x + .05f, .32f, z}, .32f, 12);
        b.block(base - Vec3{.85f, 0, 1.5f}, base + Vec3{.85f, 1.6f, 1.5f});
    }

    // A heap of coal against a wall, `size` across at the floor.
    void coal(Builder &b, Vec3 base, Vec3 size) {
        for (int k = 0; k < 3; ++k)
            b.box(Black, base + Vec3{0, size.y * (float(k) + .5f) / 3, 0},
                  {size.x * (1 - .28f * float(k)), size.y / 3, size.z * (1 - .28f * float(k))});
        b.block(base - Vec3{size.x * .5f, 0, size.z * .5f}, base + Vec3{size.x * .5f, size.y * .67f, size.z * .5f});
    }

    void buildCellar(Builder &b) {
        constexpr int id = sector::cellar;
        const Sector &s = sectors[id];
        b.group(id);
        entranceShell(b, id, Cobble, false, {Brick, Brick, Timber});
        // Where the portal sets the traveller down: a ring let into the floor.
        for (int k = 0; k < 12; ++k) {
            const float a = float(k) * .5236f;
            b.box(Violet, {30 + 1.5f * std::cos(a), F + .008f, 112 + 1.5f * std::sin(a)}, {.26f, .016f, .26f});
        }
        b.light({30, F + 1.4f, 112}, {5, 2, 12}, .4f);
        for (const float x : {27.f, 37.f})
            for (const float z : {105.5f, 118.5f}) {
                pier(b, {x, F, z}, .9f, s.roof);
                lantern(b, {x, F + 2.6f, z + (z < 112 ? .62f : -.62f)}, {0, 0, z < 112 ? 1.f : -1.f});
            }
        for (int i = 0; i < 5; ++i) {
            cask(b, {22.6f + float(i) * 2.3f, F, s.z0 + 1.5f}, {0, 0, 1}, .8f, 2.2f);
            if (i != 2)
                cask(b, {32.f + float(i) * 2.3f, F, s.z1 - 1.5f}, {0, 0, 1}, .8f, 2.2f);
        }
        stack(b, {22.f, F, 121.6f}, 1.2f, 2);
        stack(b, {23.6f, F, 122.f}, 1.f, 1);
        looseCrate(b, {40.f, F, 104.4f}, .9f, .9f);
        looseCrate(b, {41.f, F, 105.2f}, .7f, .7f);
        barrel(b, {41.6f, F, 119.6f}, Olive);
        barrel(b, {40.8f, F, 120.4f}, Olive);
        label(b, "CELLAR 3", wallFrame(id, Side::xLo).at(6, 3.6f, .02f), {1, 0, 0}, .09f);
    }

    void buildWarehouse(Builder &b) {
        constexpr int id = sector::warehouse;
        const Sector &s = sectors[id];
        b.group(id);
        shell(b, id, Planks, false, {Brick, Planks, Timber});
        for (const float x : {53.f, 62.f, 71.f})
            for (const float z : {104.f, 120.f}) {
                post(b, {x, F, z}, s.roof - .36f, true);
                lantern(b, {x, F + 3.f, z + .3f});
            }
        for (const float z : {104.f, 120.f})
            b.box(Timber, {62, s.roof - .5f, z}, {s.x1 - s.x0 - .6f, .32f, .3f});
        // Goods in rows, with aisles between them.
        for (int i = 0; i < 4; ++i) {
            stack(b, {48.f + float(i) * 1.7f, F, 99.f}, 1.5f, 1 + i % 3);
            stack(b, {66.f + float(i) * 1.7f, F, 99.2f}, 1.4f, 1 + (i + 1) % 3);
            stack(b, {48.4f + float(i) * 1.7f, F, 125.f}, 1.5f, 1 + (i + 2) % 3);
        }
        for (int i = 0; i < 3; ++i) {
            stack(b, {56.5f + float(i) * 1.7f, F, 111.f}, 1.5f, 2 + i % 2);
            stack(b, {56.9f + float(i) * 1.7f, F, 113.f}, 1.4f, 1 + i % 2);
            cask(b, {70.f + float(i) * 2.f, F, 125.4f}, {0, 0, 1}, .7f, 1.9f);
        }
        stack(b, {67.f, F, 116.4f}, 1.6f, 2);
        stack(b, {75.5f, F, 104.6f}, 1.6f, 3);
        looseCrate(b, {52.f, F, 108.f}, 1.f, 1.f);
        looseCrate(b, {53.2f, F, 108.7f}, .8f, .8f);
        looseCrate(b, {72.f, F, 116.f}, 1.f, 1.f);
        looseCrate(b, {64.f, F, 122.6f}, .9f, .9f);
        barrel(b, {76.4f, F, 114.8f});
        barrel(b, {77.2f, F, 115.5f});
        barrel(b, {47.f, F, 118.f}, Olive);
        plaque(b, "WAREHOUSE", wallFrame(id, Side::zLo), 0, 6.6f, .16f);
    }

    void buildYard(Builder &b) {
        constexpr int id = sector::yard;
        const Sector &s = sectors[id];
        b.group(id);
        shell(b, id, Cobble, false, {Brick, Iron, Timber, false});
        // Evening light from above, and lamp posts in the corners of the square.
        b.light({62, 13.4f, 146}, kDusk, 1.6f);
        b.light({52, 12.6f, 136}, {22, 15, 10}, 1.2f);
        for (const float x : {50.f, 74.f})
            for (const float z : {134.f, 158.f}) {
                b.tube(Iron, {x, F, z}, {x, F + 3.6f, z}, .07f, 8);
                b.box(Iron, {x, F + .15f, z}, {.3f, .3f, .3f}, true);
                lantern(b, {x, F + 3.85f, z});
            }
        // The well in the middle.
        b.tube(Brick, {62, F, 146}, {62, F + .95f, 146}, 1.5f, 20);
        b.tube(Black, {62, F + .95f, 146}, {62, F + .96f, 146}, 1.2f, 20);
        for (const float side : {-1.f, 1.f})
            b.box(Timber, {62 + side * 1.35f, F + 1.6f, 146}, {.2f, 3.2f, .2f});
        b.box(Timber, {62, F + 3.2f, 146}, {3.2f, .2f, .24f});
        b.tube(Timber, {60.9f, F + 2.6f, 146}, {63.1f, F + 2.6f, 146}, .13f, 10);
        b.block({60.5f, F, 144.5f}, {63.5f, F + .96f, 147.5f});
        // A cart, timber and what the foundry has thrown out.
        cart(b, {52.f, F, 152.f});
        for (int k = 0; k < 6; ++k)
            b.tube(Timber, {68.f, F + .22f + .4f * float(k / 3), 153.6f + .45f * float(k % 3) + .22f * float(k / 3)},
                   {74.f, F + .22f + .4f * float(k / 3), 153.6f + .45f * float(k % 3) + .22f * float(k / 3)}, .21f, 10);
        b.block({68.f, F, 153.3f}, {74.f, F + .85f, 154.9f});
        pier(b, {46.6f, F, 130.6f}, 2.2f, s.roof - 1.5f, Soot); // a chimney
        stack(b, {76.6f, F, 132.f}, 1.5f, 2);
        stack(b, {74.8f, F, 131.6f}, 1.3f, 1);
        barrier(b, {62, F, 137.f}, true, 4.f);
        looseCrate(b, {56.f, F, 141.f}, 1.f, 1.f);
        looseCrate(b, {68.6f, F, 140.f}, .9f, .9f);
        barrel(b, {47.f, F, 160.6f});
        barrel(b, {47.9f, F, 161.3f});
        barrel(b, {77.f, F, 160.f}, Olive);
    }

    void buildSmelter(Builder &b) {
        constexpr int id = sector::foundry;
        const Sector &s = sectors[id];
        b.group(id);
        shell(b, id, Rust, false, {Soot, Rust, Rust});
        furnace(b, {s.x1 - 2.6f, F, 134}, {-1, 0, 0}, s.roof);
        furnace(b, {s.x1 - 2.6f, F, 152}, {-1, 0, 0}, s.roof);
        // Molten iron runs in a channel from the furnaces to the casting floor.
        for (const float z : {134.f, 152.f}) {
            b.box(Ember, {104.f, F + .012f, z}, {9.f, .024f, .34f});
            b.box(Soot, {104.f, F + .05f, z - .27f}, {9.f, .1f, .2f});
            b.box(Soot, {104.f, F + .05f, z + .27f}, {9.f, .1f, .2f});
        }
        b.box(Ember, {99.5f, F + .012f, 143}, {.34f, .024f, 18.34f});
        b.box(Ember, {97.f, F + .02f, 143}, {3.4f, .04f, 2.4f});
        b.box(Soot, {97.f, F + .09f, 143}, {4.f, .18f, 3.f});
        b.light({97, F + 1.2f, 143}, kFire, .6f, true);
        b.light({104, F + .8f, 143}, kFire * .5f, .4f);
        // The ladle on its crane.
        b.box(Rust, {97, s.roof - 1.1f, 143}, {.5f, .5f, s.z1 - s.z0 - .7f});
        b.tube(Iron, {97, s.roof - 1.3f, 143}, {97, F + 4.6f, 143}, .05f, 6);
        b.tube(Rust, {97, F + 3.2f, 143}, {97, F + 4.6f, 143}, .9f, 16);
        b.tube(Ember, {97, F + 4.6f, 143}, {97, F + 4.62f, 143}, .78f, 16);
        for (int i = 0; i < 3; ++i) {
            b.box(Silver, {84.f + float(i) * 1.5f, F + .3f, 157.6f}, {1.2f, .6f, 1.6f}, true);
            b.box(Iron, {85.f + float(i) * 2.4f, F + .45f, 127.f}, {.9f, .9f, .5f}, true); // anvils
        }
        b.tube(Rust, {84.f, F, 133.f}, {84.f, F + 4.2f, 133.f}, 1.4f, 22);
        b.block({82.6f, F, 131.6f}, {85.4f, F + 4.2f, 134.4f});
        barrel(b, {90.f, F, 156.6f});
        barrel(b, {90.9f, F, 157.3f});
        barrel(b, {91.4f, F, 156.2f});
        barrel(b, {88.f, F, 139.f});
        barrel(b, {104.f, F, 126.6f}, Olive);
        looseCrate(b, {92.f, F, 133.f}, 1.f, 1.f);
        barrier(b, {90.f, F, 146}, false, 3.6f);
        plaque(b, "FOUNDRY", wallFrame(id, Side::xLo), -9.f, 7.4f, .2f);
        for (const float z : {130.f, 156.f})
            lantern(b, {s.x0 + .7f, F + 3.2f, z}, {1, 0, 0});
    }

    void buildWorkshop(Builder &b) {
        constexpr int id = sector::workshop;
        const Sector &s = sectors[id];
        b.group(id);
        shell(b, id, Planks, false, {Plaster, Planks, Timber});
        // Benches along both walls, a board of tools above each; the far wall leaves room for the door.
        const auto place = [&](float x, float z, float out) {
            bench(b, {x, F, z + out * .75f}, {0, 0, out}, 4.4f);
            b.box(Timber, {x, F + 2.3f, z + out * .3f}, {3.4f, 1.3f, .06f});
            for (int k = -3; k <= 3; ++k)
                b.box(Iron, {x + float(k) * .45f, F + 2.3f + .12f * float(k % 2), z + out * .35f},
                      {.07f, .5f + .1f * float((k + 3) % 3), .03f});
        };
        for (const float x : {19.f, 26.f, 33.f})
            place(x, s.z0, 1);
        for (const float x : {18.f, 23.4f, 35.6f})
            place(x, s.z1, -1);
        // Two lathes and a saw bench in the middle of the floor.
        for (const float x : {22.f, 32.f}) {
            b.box(Rust, {x, F + .5f, 146}, {3.f, 1.f, .9f}, true);
            b.tube(Iron, {x - 1.3f, F + 1.3f, 146}, {x + 1.3f, F + 1.3f, 146}, .12f, 10);
            b.box(Rust, {x - 1.2f, F + 1.3f, 146}, {.5f, .7f, .7f});
            b.tube(Iron, {x + .6f, F + 1.3f, 146.6f}, {x + .6f, F + 1.3f, 146.7f}, .4f, 14);
        }
        post(b, {27, F, 141}, s.roof - .36f, true);
        post(b, {27, F, 151}, s.roof - .36f, true);
        for (int k = 0; k < 5; ++k)
            b.box(Planks, {15.6f, F + .06f + .12f * float(k), 146}, {1.6f, .1f, 5.f - .3f * float(k)});
        b.block({14.8f, F, 143.5f}, {16.4f, F + .62f, 148.5f});
        for (const float x : {20.f, 27.f, 34.f})
            for (const float z : {140.f, 152.f})
                lantern(b, {x, F + 3.6f, z});
        looseCrate(b, {38.f, F, 137.f}, .9f, .9f);
        looseCrate(b, {39.f, F, 156.f}, 1.f, 1.f);
        barrel(b, {40.6f, F, 136.f}, Olive);
        plaque(b, "WORKSHOP", wallFrame(id, Side::xLo), 0, 5.2f, .14f);
    }

    void buildBoilers(Builder &b) {
        constexpr int id = sector::boilers;
        const Sector &s = sectors[id];
        b.group(id);
        shell(b, id, Rust, false, {Brick, Rust, Rust});
        for (const float z : {101.f, 116.5f})
            boiler(b, {98.f, F, z}, s.roof);
        b.tube(Copper, {85.f, F + 7.8f, 109}, {s.x1 - .4f, F + 7.8f, 109}, .3f, 12);
        for (const float z : {101.f, 116.5f})
            b.tube(Copper, {100.6f, F + 7.8f, z}, {100.6f, F + 7.8f, 109}, .22f, 12);
        // Coal for the fires, and the gauges on the wall.
        for (int k = 0; k < 4; ++k)
            b.box(Black, {107.f + .35f * float(k), F + .25f + .3f * float(k), 109},
                  {4.4f - .7f * float(k), .5f, 4.6f - .9f * float(k)});
        b.block({104.8f, F, 106.7f}, {110.6f, F + 1.f, 111.3f});
        const Frame east = wallFrame(id, Side::xHi);
        for (int k = -2; k <= 2; ++k) {
            b.tube(Copper, east.at(float(k) * 1.1f, F + 2.f, .02f), east.at(float(k) * 1.1f, F + 2.f, .1f), .28f, 16);
            b.tube(Pearl, east.at(float(k) * 1.1f, F + 2.f, .1f), east.at(float(k) * 1.1f, F + 2.f, .11f), .23f, 16);
        }
        barrel(b, {84.f, F, 99.f});
        barrel(b, {84.9f, F, 99.7f});
        barrel(b, {86.f, F, 121.6f});
        looseCrate(b, {88.f, F, 106.f}, 1.f, 1.f);
        plaque(b, "BOILER HOUSE", wallFrame(id, Side::zLo), -6.f, 7.6f, .16f);
        for (const float z : {104.f, 120.f})
            lantern(b, {s.x0 + .7f, F + 3.f, z}, {1, 0, 0});
        lantern(b, {96.f, F + 3.4f, 109});
    }

    void buildCrypt(Builder &b) {
        constexpr int id = sector::crypt;
        const Sector &s = sectors[id];
        b.group(id);
        shell(b, id, Cobble, false, {Soot, Brick, Timber});
        const float cx = gpu::kExitX, cz = gpu::kExitZ;
        b.box(Brick, {cx, F + .125f, cz}, {10, .25f, 9.6f}, true);
        b.box(Soot, {cx, F + .375f, cz}, {7.2f, .25f, 6.4f}, true);
        const Vec3 hub{cx, gpu::kPortalY, cz};
        riftGate(b, hub);
        b.light(hub - Vec3{0, 0, 2.2f}, {9, 3.5f, 20}, .7f);
        for (const float x : {s.x0 + 4.f, s.x1 - 4.f})
            for (const float z : {168.5f, 177.f, 185.f}) {
                pier(b, {x, F, z}, 1.1f, s.roof, Soot);
                lantern(b, {x + (x < cx ? .72f : -.72f), F + 2.8f, z}, {x < cx ? 1.f : -1.f, 0, 0});
            }
        // Stone coffins along the walls.
        for (const float x : {s.x0 + 1.3f, s.x1 - 1.3f})
            for (const float z : {172.6f, 181.f}) {
                b.box(Plaster, {x, F + .45f, z}, {1.1f, .9f, 2.4f}, true);
                b.box(Soot, {x, F + .95f, z}, {1.25f, .12f, 2.6f});
            }
        barrel(b, {53.f, F, 166.f});
        barrel(b, {71.f, F, 166.2f});
        plaque(b, "CRYPT", wallFrame(id, Side::zHi), 0, 7.2f, .2f);
    }

void buildRailYard(Builder &b) {
    constexpr int id = sector::railyard;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Cobble, false, {Brick, Rust, Rust});
    b.light({132, s.roof - 1.5f, 142}, {22, 16, 9}, .9f);
    // The main line runs north into the mine; the siding holds what has come out of it.
    track(b, 132, s.z0 + .4f, 157.f);
    track(b, 141, 131.f, 157.f);
    for (const float x : {132.f, 141.f}) {
        b.box(Timber, {x, F + .6f, 157.6f}, {2.2f, 1.2f, .5f}, true); // buffer stops
        b.box(Crimson, {x, F + .9f, 157.3f}, {1.8f, .3f, .06f});
    }
    wagon(b, {132, F, 151}, Black);
    wagon(b, {141, F, 137}, Black);
    wagon(b, {141, F, 141.2f}, Black);
    wagon(b, {141, F, 150}, Rust);
    // The water tower for the engines, on its timber legs.
    for (const float x : {120.2f, 123.8f})
        for (const float z : {152.2f, 155.8f})
            b.box(Timber, {x, F + 1.8f, z}, {.34f, 3.6f, .34f}, true);
    b.tube(Rust, {122, F + 3.6f, 154}, {122, F + 7.f, 154}, 2.6f, 22);
    for (const float y : {4.f, 5.3f, 6.6f})
        b.tube(Iron, {122, F + y, 154}, {122, F + y + .1f, 154}, 2.66f, 22);
    b.tube(Copper, {124.4f, F + 3.9f, 154}, {127.f, F + 3.9f, 154}, .16f, 10);
    // Coal for the furnaces along the east wall, and goods waiting for a train.
    coal(b, {s.x1 - 2.2f, F, 129.5f}, {3.8f, 2.4f, 9.f});
    coal(b, {s.x1 - 1.8f, F, 147.f}, {3.f, 1.8f, 6.f});
    for (int i = 0; i < 3; ++i) {
        stack(b, {119.f + float(i) * 1.8f, F, 127.f}, 1.5f, 1 + (i + 1) % 3);
        cask(b, {119.f, F, 131.6f + float(i) * 2.2f}, {1, 0, 0}, .7f, 1.9f);
    }
    stack(b, {127.4f, F, 158.f}, 1.5f, 2);
    barrier(b, {126.f, F, 143}, false, 4.f);
    looseCrate(b, {136.f, F, 140.f}, 1.f, 1.f);
    looseCrate(b, {136.8f, F, 146.6f}, .9f, .9f);
    barrel(b, {127.f, F, 147.6f});
    barrel(b, {127.9f, F, 148.3f});
    barrel(b, {136.5f, F, 128.f});
    barrel(b, {145.f, F, 155.f}, Olive);
    plaque(b, "RAIL YARD", wallFrame(id, Side::zHi), -6.f, 8.4f, .2f);
    for (const float z : {131.f, 155.f}) {
        lantern(b, {s.x0 + .7f, F + 3.2f, z + (z < 142 ? 4.f : -3.f)}, {1, 0, 0});
        lantern(b, {s.x1 - .7f, F + 3.6f, z + (z < 142 ? 8.f : 0.f)}, {-1, 0, 0});
    }
    lantern(b, {136.5f, F + 3.4f, 134.f});
    lantern(b, {136.5f, F + 3.4f, 153.f});
}

void buildMine(Builder &b) {
    constexpr int id = sector::mine;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Cobble, false, {Soot, Soot, Timber});
    // Pit props hold the roof up; the track from the yard ends at the coal face.
    for (const float x : {120.f, 128.f, 136.f, 144.f})
        for (const float z : {99.f, 107.f, 116.5f})
            if (!(x == 120 && z == 107) && !(x == 144 && z == 99))
                post(b, {x, F, z}, s.roof - .36f, false);
    track(b, 132, 95.f, s.z1 - .4f);
    wagon(b, {132, F, 97.4f}, Black);
    wagon(b, {132, F, 102.f}, Black);
    // Ribs of rock left standing: one closes off the foreman's corner, the other
    // hides the far end of the face.
    b.box(Soot, {119.4f, (F + s.roof) * .5f, 110.6f}, {14.2f, s.roof - F, 2.2f}, true);
    b.box(Cobble, {124.f, (F + s.roof) * .5f, 105.5f}, {2.2f, s.roof - F, 8.f}, true);
    b.box(Soot, {142.4f, (F + s.roof) * .5f, 103.f}, {10.6f, s.roof - F, 2.f}, true);
    coal(b, {s.x1 - 2.f, F, 96.f}, {3.4f, 2.f, 6.f});
    coal(b, {138.f, F, s.z0 + 1.6f}, {7.f, 1.8f, 2.6f});
    coal(b, {118.f, F, s.z0 + 1.4f}, {5.f, 1.5f, 2.2f});
    // Tools and timber by the way in.
    for (int k = 0; k < 5; ++k)
        b.tube(Timber, {138.f, F + .2f + .36f * float(k / 3), 120.6f + .42f * float(k % 3) + .2f * float(k / 3)},
               {144.f, F + .2f + .36f * float(k / 3), 120.6f + .42f * float(k % 3) + .2f * float(k / 3)}, .19f, 10);
    b.block({138.f, F, 120.3f}, {144.f, F + .78f, 121.9f});
    stack(b, {146.4f, F, 113.f}, 1.3f, 2);
    looseCrate(b, {136.f, F, 119.f}, .9f, .9f);
    looseCrate(b, {126.6f, F, 122.f}, 1.f, 1.f);
    barrel(b, {117.f, F, 122.4f});
    barrel(b, {117.9f, F, 121.6f});
    barrel(b, {140.f, F, 106.f});
    barrel(b, {128.6f, F, 95.f}, Olive);
    plaque(b, "PIT 2", wallFrame(id, Side::zHi), -9.f, 5.f, .14f);
    lantern(b, {s.x0 + .7f, F + 2.8f, 116.f}, {1, 0, 0});
    lantern(b, {s.x0 + .7f, F + 2.8f, 100.f}, {1, 0, 0});
    lantern(b, {s.x1 - .7f, F + 2.8f, 110.f}, {-1, 0, 0});
    lantern(b, {128.f, F + 2.6f, 116.9f}, {0, 0, 1});
    lantern(b, {136.f, F + 2.6f, 99.4f}, {0, 0, 1});
    lantern(b, {144.f, F + 2.6f, 116.9f}, {0, 0, 1});
}

void buildStables(Builder &b) {
    constexpr int id = sector::stables;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Cobble, false, {Plaster, Planks, Timber});
    // Stalls along the far wall, each with its manger; sacks of oats in the last of them.
    for (int i = 0; i <= 8; ++i) {
        const float x = 16.f + float(i) * 4;
        b.box(Planks, {x, F + .8f, s.z1 - 2.4f}, {.14f, 1.6f, 4.2f}, true);
        b.box(Timber, {x, F + 1.f, s.z1 - 4.5f}, {.26f, 2.f, .26f});
        if (i == 8)
            break;
        b.box(Timber, {x + 2, F + .75f, s.z1 - .8f}, {2.6f, .3f, .7f});
        b.box(Timber, {x + 2, F + .3f, s.z1 - .8f}, {.3f, .6f, .5f});
        b.block({x + .7f, F, s.z1 - 1.2f}, {x + 3.3f, F + .9f, s.z1 - .3f});
    }
    for (int k = 0; k < 5; ++k)
        b.box(Plaster, {46.8f + .5f * float(k % 2), F + .2f + .4f * float(k / 2), 189.2f + .8f * float(k % 2)},
              {.9f, .4f, .6f});
    b.block({46.3f, F, 188.8f}, {47.9f, F + 1.2f, 190.4f});
    for (const float x : {23.f, 35.f, 44.f})
        post(b, {x, F, 177.f}, s.roof - .36f, true);
    b.box(Timber, {32, s.roof - .5f, 177.f}, {s.x1 - s.x0 - .6f, .32f, .3f});
    cart(b, {20.f, F, 170.f});
    cart(b, {40.f, F, 182.6f});
    // Fodder, harness and water.
    for (int i = 0; i < 4; ++i)
        cask(b, {36.f + float(i) * 2.f, F, s.z0 + 1.4f}, {0, 0, 1}, .7f, 1.9f);
    b.box(Brick, {16.2f, F + .4f, 180.f}, {2.6f, .8f, 5.f}, true); // the trough
    b.box(Enamel, {16.2f, F + .81f, 180.f}, {2.f, .02f, 4.4f});
    const Frame west = wallFrame(id, Side::xLo);
    for (int k = -3; k <= 3; ++k) {
        b.box(Iron, west.at(float(k) * .9f - 8.f, F + 2.3f, .1f), west.size(.08f, .08f, .2f));
        b.box(Timber, west.at(float(k) * .9f - 8.f, F + 1.9f, .16f), west.size(.5f, .7f, .08f));
    }
    stack(b, {17.f, F, 166.4f}, 1.4f, 2);
    stack(b, {19.f, F, 166.2f}, 1.2f, 1);
    looseCrate(b, {30.f, F, 172.f}, 1.f, 1.f);
    looseCrate(b, {43.f, F, 171.f}, .9f, .9f);
    barrel(b, {24.6f, F, 166.f}, Olive);
    barrel(b, {46.f, F, 181.f});
    barrel(b, {46.9f, F, 181.7f});
    plaque(b, "STABLES", wallFrame(id, Side::xLo), 6.f, 5.4f, .16f);
    for (const float x : {20.f, 32.f, 44.f}) {
        lantern(b, {x, F + 3.4f, 171.f});
        lantern(b, {x - 2, F + 3.4f, 184.f});
    }
}

} // namespace

void foundryFixture(Builder &b, const Frame &f, unsigned variant) {
    switch (variant % 3) {
    case 0:
        bench(b, f.at(-.6f, 0, .48f), f.n, 4.f);
        pipes(b, f, -2.7f, 2.5f, 2.3f, 2);
        stack(b, f.at(2, 0, .8f), 1.15f, 2);
        break;
    case 1:
        cask(b, f.at(-.8f, 0, 1.05f), f.u, 1.f, 3.3f);
        stack(b, f.at(1.95f, 0, .8f), 1.3f, 2);
        break;
    default:
        b.box(Soot, f.at(0, 1.85f, .85f), f.size(5.4f, 3.7f, 1.7f), true);
        b.box(Rust, f.at(0, 1.45f, 1.73f), f.size(3.2f, 2.15f, .12f));
        b.box(Ember, f.at(0, 1.38f, 1.81f), f.size(2.55f, 1.6f, .08f));
        for (int i = -3; i <= 3; ++i)
            b.box(Iron, f.at(.36f * i, 1.38f, 1.88f), f.size(.08f, 1.7f, .08f));
        b.tube(Soot, f.at(0, 3.7f, .85f), f.at(0, sectors[b.room].roof - sectors[b.room].base, .85f), .62f);
        b.light(f.at(0, 1.7f, 2.5f), kFire, .7f);
    }
}

void dressFoundryRoom(Builder &b, int room) {
    const auto &s = sectors[room];
    const auto hall = s.hall();
    const Vec3 at{hall.x0 + 4, s.base, hall.z0 + 3};
    if (fitsChamberFeature(room, at, 2.7f, 2.2f))
        furnace(b, at, {0, 0, 1}, s.roof);
}

void buildFoundryEntrance(Builder &b) { buildCellar(b); }

void buildFoundry(Builder &b) {
    buildCellar(b);
    buildWarehouse(b);
    buildYard(b);
    buildSmelter(b);
    buildWorkshop(b);
    buildBoilers(b);
    buildCrypt(b);
    buildRailYard(b);
    buildMine(b);
    buildStables(b);
}
