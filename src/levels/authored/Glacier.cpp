// The fourth level: an outpost on a glacier under the polar night. A field of snow between walls of ice, a
// radio hut, a cave, a crevasse with freezing water at the bottom, the hall of the drilling rig and the vault
// in the ice where the rift stands.
#include "levels/Objectives.h"
#include "world/Builder.h"
#include "levels/rooms/CampaignRooms.h"
#include "game/Items.h"

#include <cmath>

namespace {

constexpr float F = floorY;
constexpr Vec3 kWork{26, 27, 30}, kChill{3, 10, 13}, kStove{24, 9, 2};
constexpr Trim kFrozen{Ice, Ice, Ice, false};

// A work lamp on a stand, shining along `n`.
void workLamp(Builder &b, Vec3 base, Vec3 n) {
    const Frame f = facing(base, n);
    b.tube(Iron, base, base + Vec3{0, 1.9f, 0}, .04f, 6);
    b.box(Iron, base + Vec3{0, .04f, 0}, {.5f, .08f, .5f});
    b.box(Gunmetal, f.at(0, 2.f, -.05f), f.size(.56f, .32f, .1f));
    b.box(Ivory, f.at(0, 2.f, .02f), f.size(.46f, .22f, .04f));
    b.block(base - Vec3{.15f, 0, .15f}, base + Vec3{.15f, 2.1f, .15f});
    b.light(f.at(0, 2.1f, .5f), kWork, .3f);
}

// Old checkpoints address loose objects by index. Rebuild their retired floor decorations as empty slots.
void iceColumn(Builder &b, Vec3 base, float radius, float top) {
    if (currentLayout < LayoutVersion::Compact)
        b.scene.props.push_back({Prop::Kind::Crystal, base, radius * 1.35f, top - base.y});
}

// A spike of ice standing on the floor, or hanging from `y` if `down`.
void spike(Builder &b, Vec3 at, float r, float length, bool down = false) {
    if (!down) {
        if (currentLayout < LayoutVersion::Compact)
            b.scene.props.push_back({Prop::Kind::Crystal, at, r * 1.6f, length});
        return;
    }
    const Vec3 tip = at + Vec3{r * .4f, -length, r * .25f};
    for (int k = 0; k < 6; ++k) {
        const float a = tau * k / 6.f, n = tau * (k + 1) / 6.f;
        b.triangle(Ice, at + Vec3{r * std::cos(a), 0, r * std::sin(a)}, tip,
                   at + Vec3{r * std::cos(n), 0, r * std::sin(n)});
    }
}

// Preserve the index of a boulder from the original ice field.
void boulder(Builder &b, Vec3 base, Vec3 size) {
    if (currentLayout < LayoutVersion::Compact)
        b.scene.props.push_back({Prop::Kind::Crystal, base, size.x * .5f, size.y * 1.5f});
}

// A marker pole with a red light, as stands along a path in the snow.
void marker(Builder &b, Vec3 base) {
    b.tube(Stripe, base, base + Vec3{0, 2.2f, 0}, .035f, 6);
    b.box(Red, base + Vec3{0, 2.26f, 0}, {.1f, .12f, .1f});
}

// A bunk against a wall; `n` points into the room.
void bunk(Builder &b, Vec3 base, Vec3 n) {
    const Frame f = facing(base, n);
    for (const float y : {.45f, 1.5f}) {
        b.box(Iron, f.at(0, y, 0), f.size(2.f, .08f, .9f));
        b.box(y < 1 ? Olive : Slate, f.at(0, y + .1f, 0), f.size(1.9f, .12f, .8f));
    }
    for (const float end : {-.96f, .96f})
        b.box(Iron, f.at(end, .9f, 0), f.size(.06f, 1.8f, .9f));
    b.block(f.at(-1.f, 0, -.45f), f.at(1.f, 1.8f, .45f));
}

void ring(Builder &b, Vec3 feet) {
    for (int k = 0; k < 12; ++k) {
        const float a = float(k) * .5236f;
        b.box(Violet, feet + Vec3{1.5f * std::cos(a), .008f, 1.5f * std::sin(a)}, {.26f, .016f, .26f});
    }
    b.light(feet + Vec3{0, 1.4f, 0}, {5, 2, 12}, .4f);
}

void buildLanding(Builder &b) {
    constexpr int id = sector::landing;
    const Sector &s = sectors[id];
    b.group(id);
    entranceShell(b, id, Snow, false, kFrozen);
    ring(b, kArrivals[levels::Glacier].feet);
    for (const float x : {57.f, 71.f})
        for (const float z : {371.f, 379.f})
            iceColumn(b, {x, F, z}, .7f, s.roof);
    for (int k = 0; k < 9; ++k)
        spike(b, {54.f + 2.3f * float(k), s.roof, 362.f + 3.1f * float((k * 5) % 7)}, .16f, .7f + .2f * float(k % 3),
              true);
    crate(b, {54.2f, F, 362.4f}, {1.3f, 1.f, 1.3f}, Olive);
    crate(b, {55.8f, F, 362.2f}, {1.f, .8f, 1.f}, Olive);
    crate(b, {73.6f, F, 362.6f}, {1.4f, 1.2f, 1.4f});
    workLamp(b, {53.6f, F, 375.f}, {1, 0, 0});
    workLamp(b, {74.4f, F, 375.f}, {-1, 0, 0});
    b.light({64, s.roof - 1.2f, 374}, kChill, .5f);
    barrel(b, {73.6f, F, 381.6f}, Olive);
    plaque(b, "GLACIER STATION 4", wallFrame(id, Side::zHi), -7.f, 5.4f, .1f);
}

void buildIceField(Builder &b) {
    constexpr int id = sector::icefield;
    b.group(id);
    shell(b, id, Snow, false, {Ice, Ice, Iron, false});
    // The aurora lights the field from above; the station adds its own lamps.
    b.light({64, 13.4f, 404}, {8, 30, 20}, 1.6f);
    b.light({50, 12.6f, 392}, {16, 20, 30}, 1.2f);
    for (const float x : {61.f, 67.f})
        for (const float z : {389.f, 397.f, 411.f, 419.f})
            marker(b, {x, F, z});
    for (const float z : {399.f, 405.f}) {
        marker(b, {42.f, F, z + 2});
        marker(b, {86.f, F, z});
    }
    boulder(b, {47.f, F, 393.f}, {2.6f, 1.7f, 2.2f});
    boulder(b, {57.f, F, 404.f}, {3.f, 1.4f, 2.f});
    boulder(b, {73.f, F, 400.f}, {2.4f, 1.9f, 2.6f});
    boulder(b, {54.f, F, 417.f}, {2.2f, 1.5f, 2.4f});
    boulder(b, {80.f, F, 391.f}, {3.2f, 2.2f, 2.4f});
    boulder(b, {41.f, F, 412.f}, {2.4f, 2.f, 3.f});
    // The snow tractor that brought the rig, and what it carried.
    b.box(Crimson, {76.f, F + 1.1f, 414.f}, {4.4f, 1.2f, 2.2f});
    b.box(Crimson, {74.8f, F + 2.2f, 414.f}, {2.f, 1.f, 2.f});
    b.box(Glass, {75.82f, F + 2.25f, 414.f}, {.04f, .7f, 1.7f});
    for (const float z : {412.7f, 415.3f})
        b.box(Black, {76.f, F + .3f, z}, {4.8f, .6f, .6f});
    b.box(Ivory, {78.22f, F + 1.3f, 414.f}, {.04f, .2f, 1.2f});
    b.block({73.6f, F, 412.4f}, {78.4f, F + 2.7f, 415.6f});
    b.light({79.6f, F + 1.3f, 414.f}, kWork * .6f, .3f);
    container(b, {83.f, F, 420.4f}, true, Olive);
    container(b, {46.f, F, 387.f}, true, Slate);
    // The aerial mast.
    for (const float x : {86.4f, 87.6f})
        for (const float z : {409.4f, 410.6f})
            b.tube(Iron, {x, F, z}, {87.f, F + 11.f, 410.f}, .05f, 6);
    for (int k = 1; k < 5; ++k)
        b.box(Iron, {87.f, F + 2.2f * float(k), 410.f}, {1.2f - .22f * float(k), .05f, 1.2f - .22f * float(k)});
    b.box(Red, {87.f, F + 11.1f, 410.f}, {.14f, .2f, .14f});
    b.block({86.3f, F, 409.3f}, {87.7f, F + 3.f, 410.7f});
    workLamp(b, {40.f, F, 398.f}, {1, 0, 0});
    workLamp(b, {88.f, F, 397.f}, {-1, 0, 0});
    workLamp(b, {58.f, F, 421.6f}, {0, 0, -1});
    workLamp(b, {70.f, F, 386.4f}, {0, 0, 1});
    barrel(b, {70.f, F, 421.4f});
    barrel(b, {70.9f, F, 420.7f});
    barrel(b, {38.6f, F, 386.6f}, Olive);
    looseCrate(b, {66.6f, F, 408.f}, 1.f, 1.f);
    looseCrate(b, {50.6f, F, 402.f}, .9f, .9f);
}

void buildRadio(Builder &b) {
    constexpr int id = sector::radio;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Planks, false, {Panel, Planks, Timber});
    const Frame north = wallFrame(id, Side::zLo), east = wallFrame(id, Side::xHi), south = wallFrame(id, Side::zHi);
    // The sets along the north wall, the operator's desks before them.
    for (int k = -3; k <= 3; ++k)
        rack(b, {north.at(float(k) * 1.15f + 4.f, F, .5f), north.u, north.n});
    desk(b, facing({104.f, F, 393.6f}, {0, 0, 1}), Jade);
    desk(b, facing({110.f, F, 393.6f}, {0, 0, 1}), Amber);
    // A stove in the middle, bunks along the east wall, a table by the south one.
    b.tube(Rust, {106, F, 403}, {106, F + 1.1f, 403}, .55f, 14);
    b.tube(Rust, {106, F + 1.1f, 403}, {106, s.roof, 403}, .12f, 8);
    b.box(Ember, {105.44f, F + .5f, 403}, {.02f, .3f, .4f});
    b.block({105.45f, F, 402.45f}, {106.55f, F + 1.1f, 403.55f});
    b.light({105.f, F + .8f, 403}, kStove, .3f, true);
    for (const float along : {-8.f, -3.f, 3.f, 8.f})
        bunk(b, east.at(along, F, .5f), east.n);
    b.box(Planks, south.at(-4.f, F + .8f, .9f), south.size(3.f, .08f, 1.2f));
    for (const float end : {-1.3f, 1.3f})
        b.box(Timber, south.at(-4.f + end, F + .4f, .9f), south.size(.1f, .8f, 1.f));
    b.block({108.4f, F, 414.2f}, {111.6f, F + .85f, 415.5f});
    crate(b, {94.f, F, 414.4f}, {1.2f, 1.f, 1.2f}, Olive);
    crate(b, {94.f, F, 390.f}, {1.3f, 1.1f, 1.3f});
    looseCrate(b, {100.f, F, 397.f}, .9f, .9f);
    barrel(b, {115.f, F, 414.6f}, Olive);
    plaque(b, "RADIO", wallFrame(id, Side::zHi), 8.f, 4.9f, .14f);
    hangingLamp(b, {100.f, F + 3.6f, 402}, s.roof, false, Ivory, kWork * .7f);
    hangingLamp(b, {112.f, F + 3.6f, 402}, s.roof, false, Ivory, kWork * .7f);
}

void buildIceCave(Builder &b) {
    constexpr int id = sector::icecave;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Ice, false, kFrozen);
    for (const float x : {11.f, 20.f, 29.f})
        for (const float z : {394.f, 404.f, 414.f})
            if (!(x == 20 && z == 404) && !(x == 29 && z == 404))
                iceColumn(b, {x + (z == 404 ? 2.f : 0.f), F, z}, .8f + .2f * float(int(x + z) % 3), s.roof);
    // A pool that has frozen over and glows from below, and what has grown from the roof and the floor.
    b.box(Coolant, {20, F + .004f, 404}, {6.f, .008f, 5.f});
    b.box(Ice, {20, F + .012f, 404}, {6.4f, .008f, 5.4f});
    b.light({20, F + 1.2f, 404}, kChill, .8f);
    b.light({9, F + 2.f, 417}, kChill * .6f, .4f);
    b.light({30, F + 2.f, 391}, kChill * .6f, .4f);
    for (int k = 0; k < 14; ++k) {
        const float x = 6.f + 2.1f * float(k), z = 390.f + 2.9f * float((k * 7) % 10);
        spike(b, {x, s.roof, z}, .2f, 1.f + .3f * float(k % 3), true);
        if (k % 3 == 0)
            spike(b, {x + 1.2f, F, z + 1.4f}, .3f, 1.2f);
    }
    boulder(b, {7.f, F, 392.f}, {2.4f, 1.6f, 2.4f});
    boulder(b, {32.f, F, 416.f}, {2.6f, 1.8f, 2.2f});
    workLamp(b, {33.6f, F, 408.6f}, {-1, 0, 0});
    looseCrate(b, {14.f, F, 409.f}, .9f, .9f);
    barrel(b, {26.f, F, 391.f});
}

void buildCrevasse(Builder &b) {
    constexpr int id = sector::crevasse;
    const Sector &s = sectors[id];
    b.group(id);
    enclosure(b, id, false, kFrozen);
    // The ice has split from wall to wall; meltwater far colder than ice lies at the bottom. A bridge of
    // planks crosses it, and a ledge is left along the east wall.
    constexpr float x0 = 9.0f, x1 = 30.5f, z0 = 432, z1 = 444;
    floorAround(b, id, Snow, x0, x1, z0, z1);
    b.box(Ice, {(x0 + x1) * .5f, F - 2.1f, (z0 + z1) * .5f}, {x1 - x0, .6f, z1 - z0}, true);
    b.box(Coolant, {(x0 + x1) * .5f, F - 1.78f, (z0 + z1) * .5f}, {x1 - x0, .04f, z1 - z0});
    b.scene.lava.push_back({{x0, F - 2.4f, z0}, {x1, F - .5f, z1}});
    for (const float z : {z0 - .15f, z1 + .15f})
        b.box(Ice, {(x0 + x1) * .5f, F - .9f, z}, {x1 - x0, 1.8f, .3f});
    b.box(Ice, {x1 + .15f, F - .9f, (z0 + z1) * .5f}, {.3f, 1.8f, z1 - z0});
    b.box(Planks, {15, F - .06f, (z0 + z1) * .5f}, {2.6f, .12f, z1 - z0 + 1.f}, true);
    for (const float x : {13.8f, 16.2f}) {
        b.tube(Timber, {x, F + .9f, z0 - .4f}, {x, F + .9f, z1 + .4f}, .04f, 6);
        for (const float z : {z0 - .4f, 438.f, z1 + .4f})
            b.tube(Timber, {x, F, z}, {x, F + .9f, z}, .05f, 6);
    }
    b.light({10, F - .6f, 438}, kChill, .7f);
    b.light({24, F - .6f, 438}, kChill, .7f);
    for (const float x : {8.f, 22.f, 33.f}) {
        iceColumn(b, {x, F, 424.f + (x == 22 ? 2.f : 0.f)}, .7f, s.roof);
        iceColumn(b, {x - 1, F, 452.f}, .8f, s.roof);
    }
    for (int k = 0; k < 10; ++k)
        spike(b, {6.f + 2.9f * float(k), s.roof, 423.f + 3.3f * float((k * 3) % 10)}, .22f, 1.4f + .4f * float(k % 3),
              true);
    boulder(b, {27.f, F, 450.f}, {2.6f, 1.6f, 2.2f});
    boulder(b, {12.f, F, 427.6f}, {2.2f, 1.4f, 2.f});
    workLamp(b, {26.f, F, 429.6f}, {0, 0, 1});
    workLamp(b, {19.f, F, 446.6f}, {0, 0, 1});
    crate(b, {5.6f, F, 454.4f}, {1.2f, 1.f, 1.2f}, Olive);
    barrel(b, {33.6f, F, 453.6f});
}

void buildDrillHall(Builder &b) {
    constexpr int id = sector::drillhall;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Walkway, false, {Rust, Rust, Iron});
    // The rig: a derrick over the bore hole, the string of pipe hanging in it.
    constexpr float cx = 64, cz = 442;
    for (const float x : {-2.4f, 2.4f})
        for (const float z : {-2.4f, 2.4f}) {
            b.tube(Iron, {cx + x, F, cz + z}, {cx + x * .3f, s.roof - .4f, cz + z * .3f}, .1f, 8);
            b.block({cx + x - .2f, F, cz + z - .2f}, {cx + x + .2f, F + 2.4f, cz + z + .2f});
        }
    for (int k = 1; k < 5; ++k) {
        const float y = F + 2.2f * float(k), half = 2.4f * (1 - .7f * (y - F) / (s.roof - .4f - F));
        for (const float side : {-1.f, 1.f}) {
            b.box(Iron, {cx, y, cz + side * half}, {half * 2, .08f, .08f});
            b.box(Iron, {cx + side * half, y, cz}, {.08f, .08f, half * 2});
        }
    }
    b.box(Gunmetal, {cx, F + .2f, cz}, {3.4f, .4f, 3.4f}, true);
    b.tube(Black, {cx, F + .4f, cz}, {cx, F + .42f, cz}, .7f, 16);
    b.tube(Gunmetal, {cx, F + .4f, cz}, {cx, s.roof - 1.f, cz}, .16f, 10);
    b.box(Stripe, {cx, s.roof - 1.6f, cz}, {1.f, 1.2f, 1.f});
    b.light({cx, F + 5.f, cz - 3.f}, kWork, .5f);
    // Cores of ice on racks, the winch, the generator and the stores.
    for (const float z : {428.f, 430.f}) {
        b.box(Iron, {82.f, F + .9f, z}, {7.f, .06f, .8f});
        b.box(Iron, {82.f, F + .45f, z}, {7.f, .06f, .8f});
        for (int k = 0; k < 6; ++k)
            b.tube(Ice, {79.2f + 1.1f * float(k), F + .5f, z - .3f}, {79.2f + 1.1f * float(k), F + .5f, z + .3f}, .1f,
                   8);
        for (int k = 0; k < 5; ++k)
            b.tube(Ice, {79.6f + 1.1f * float(k), F + .96f, z - .3f}, {79.6f + 1.1f * float(k), F + .96f, z + .3f}, .1f,
                   8);
    }
    b.block({78.5f, F, 427.6f}, {85.5f, F + 1.1f, 430.4f});
    b.box(Olive, {50.f, F + .9f, 452.f}, {3.6f, 1.8f, 2.2f}, true); // the generator
    b.box(Jade, {50.f, F + 1.2f, 450.88f}, {2.4f, .16f, .02f});
    b.tube(Iron, {51.2f, F + 1.8f, 452.f}, {51.2f, s.roof, 452.f}, .14f, 8);
    b.tube(Gunmetal, {74.f, F + .9f, 450.f}, {74.f, F + .9f, 453.f}, .9f, 16); // the winch
    for (const float z : {449.8f, 453.2f})
        b.box(Iron, {74.f, F + .6f, z}, {2.2f, 1.2f, .2f});
    b.block({72.9f, F, 449.7f}, {75.1f, F + 1.8f, 453.3f});
    container(b, {44.f, F, 430.f}, false, Crimson);
    container(b, {84.f, F, 452.f}, false, Olive);
    for (int k = 0; k < 6; ++k)
        b.tube(Gunmetal, {40.f, F + .2f + .34f * float(k / 3), 455.6f + .4f * float(k % 3) + .2f * float(k / 3)},
               {48.f, F + .2f + .34f * float(k / 3), 455.6f + .4f * float(k % 3) + .2f * float(k / 3)}, .17f, 8);
    b.block({40.f, F, 455.3f}, {48.f, F + .75f, 456.9f});
    barrier(b, {64, F, 432.f}, true, 4.4f);
    barrier(b, {55.f, F, 446.f}, false, 3.6f);
    barrel(b, {56.f, F, 457.6f});
    barrel(b, {56.9f, F, 458.3f});
    barrel(b, {89.f, F, 436.f});
    barrel(b, {39.f, F, 446.6f}, Olive);
    looseCrate(b, {70.f, F, 436.f}, 1.f, 1.f);
    looseCrate(b, {60.f, F, 452.f}, .9f, .9f);
    plaque(b, "BORE HOLE 1", wallFrame(id, Side::xHi), 0, 9.f, .2f);
    for (const float x : {46.f, 64.f, 82.f})
        for (const float z : {433.f, 451.f})
            if (!(x == 64 && z == 451))
                hangingLamp(b, {x, 9.6f, z}, s.roof, true, Ivory, kWork);
}

void buildIceVault(Builder &b) {
    constexpr int id = sector::icevault;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Ice, false, kFrozen);
    constexpr float cx = gpu::kFinalX, cz = gpu::kGlacierRiftZ;
    b.box(Snow, {cx, F + .125f, cz}, {12, .25f, 10.4f}, true);
    b.box(Ice, {cx, F + .375f, cz}, {8.f, .25f, 6.8f}, true);
    const Vec3 hub{cx, gpu::kPortalY, cz};
    riftGate(b, hub);
    b.light(hub - Vec3{0, 0, 2.4f}, {9, 3.5f, 20}, .8f);
    for (const float x : {53.f, 75.f})
        for (const float z : {465.f, 473.f, 481.f, 489.f})
            iceColumn(b, {x, F, z}, .9f, s.roof);
    for (int k = 0; k < 12; ++k)
        spike(b, {50.f + 2.5f * float(k), s.roof, 462.f + 2.7f * float((k * 5) % 11)}, .24f, 1.5f + .4f * float(k % 3),
              true);
    b.light({58, F + 2.f, 468}, kChill, .5f);
    b.light({70, F + 2.f, 468}, kChill, .5f);
    b.light({64, F + 3.f, 491}, kChill * .7f, .5f);
    boulder(b, {50.4f, F, 491.f}, {2.4f, 1.8f, 2.4f});
    boulder(b, {77.6f, F, 491.f}, {2.4f, 1.5f, 2.4f});
    barrel(b, {50.f, F, 470.f});
    barrel(b, {78.f, F, 477.f});
}

} // namespace

void glacierFixture(Builder &b, const Frame &f, unsigned variant) {
    switch (variant % 3) {
    case 0:
        for (float end : {-1.3f, 1.3f})
            bunk(b, f.at(end, 0, .53f), f.n);
        break;
    case 1:
        iceColumn(b, f.at(-.55f, 0, 1.35f), .73f, sectors[b.room].base + 3.6f);
        spike(b, f.at(.95f, 0, .83f), .42f, 1.8f);
        workLamp(b, f.at(2.15f, 0, 1.3f), f.n);
        break;
    default:
        desk(b, facing(f.at(-.8f, 0, .58f), f.n), Jade);
        rack(b, facing(f.at(1.15f, 0, .46f), f.n));
        pipes(b, f, -2.6f, 2.6f, 3.f, 2);
    }
}

void dressGlacierRoom(Builder &b, int room) {
    const float base = sectors[room].base;
    const auto c = sectors[room].centre() + Vec3{0, base, 0};
    for (float side : {-1.f, 1.f}) {
        iceColumn(b, c + Vec3{side * 8, 0, 7}, .7f, base + 3.1f);
        spike(b, c + Vec3{side * 9.4f, 0, 5.6f}, .33f, 1.3f);
        spike(b, {c.x + side * 7.3f, sectors[room].roof, c.z + 6}, .52f, 1.8f, true);
    }
}

void buildGlacierEntrance(Builder &b) { buildLanding(b); }

void buildGlacier(Builder &b) {
    buildLanding(b);
    buildIceField(b);
    buildRadio(b);
    buildIceCave(b);
    buildCrevasse(b);
    buildDrillHall(b);
    buildIceVault(b);
}
