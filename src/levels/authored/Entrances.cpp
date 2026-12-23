// The first rooms of the second to the sixth level. They stay the same in every campaign.
#include "levels/Objectives.h"
#include "levels/authored/Rooms.h"

#include <cmath>

namespace {
constexpr float F = floorY;

// Where the portal sets the traveller down: a ring let into the floor.
void landingRing(Builder &b, int level) {
    const Vec3 feet = kArrivals[level].feet;
    for (int k = 0; k < 12; ++k) {
        const float a = float(k) * .5236f;
        b.box(Violet, feet + Vec3{1.5f * std::cos(a), .008f, 1.5f * std::sin(a)}, {.26f, .016f, .26f});
    }
    b.light(feet + Vec3{0, 1.4f, 0}, {5, 2, 12}, .4f);
}

// ---- The foundry: a cellar of brick and timber ----

// A storm lantern on a bracket that points away from a wall.
void lantern(Builder &b, Vec3 p, Vec3 bracket) {
    b.box(Iron, p + Vec3{0, .2f, 0}, {.2f, .04f, .2f});
    b.box(Amber, p, {.13f, .3f, .13f});
    b.box(Iron, p - Vec3{0, .19f, 0}, {.2f, .05f, .2f});
    b.box(Iron, p + Vec3{0, .3f, 0} - bracket * .25f,
          {.06f + std::abs(bracket.x) * .5f, .05f, .06f + std::abs(bracket.z) * .5f});
    b.light(p + bracket * .2f, {15, 8.5f, 3.2f}, .16f, true);
}

// Brick pier from the floor to `top`.
void pier(Builder &b, Vec3 base, float side, float top) {
    b.box(Brick, {base.x, (base.y + top) * .5f, base.z}, {side, top - base.y, side}, true);
    b.box(Brick, base + Vec3{0, .2f, 0}, {side + .16f, .4f, side + .16f});
    b.box(Brick, {base.x, top - .2f, base.z}, {side + .16f, .4f, side + .16f});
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
        for (const float y : {.12f, .88f})
            b.box(Timber, foot + Vec3{0, h * y, 0}, {s + .05f, .09f, s + .05f});
        for (const float x : {-1.f, 1.f})
            for (const float z : {-1.f, 1.f})
                b.box(Timber, foot + Vec3{x * s * .5f, h * .5f, z * s * .5f}, {.09f, h, .09f});
    }
}

void buildCellar(Builder &b, int room) {
    const Sector &s = sectors[room];
    entranceShell(b, room, Cobble, false, {Brick, Brick, Timber});
    landingRing(b, s.level);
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
    label(b, "CELLAR 3", wallFrame(room, Side::xLo).at(6, 3.6f, .02f), {1, 0, 0}, .09f);
}

// ---- The temple: an antechamber of marble and sandstone ----

// A bowl of fire on a stand.
void brazier(Builder &b, Vec3 base) {
    b.tube(Iron, base, base + Vec3{0, 1.05f, 0}, .09f, 8);
    b.tube(Iron, base, base + Vec3{0, .08f, 0}, .34f, 12);
    b.tube(Gold, base + Vec3{0, 1.05f, 0}, base + Vec3{0, 1.3f, 0}, .42f, 14);
    b.tube(Ember, base + Vec3{0, 1.3f, 0}, base + Vec3{0, 1.33f, 0}, .36f, 14);
    b.block(base - Vec3{.3f, 0, .3f}, base + Vec3{.3f, 1.3f, .3f});
    b.scene.hearths.push_back({b.room, base + Vec3{0, 1.33f, 0}});
    b.light(base + Vec3{0, 1.75f, 0}, {24, 10, 2.5f}, .3f, true);
}

// A seated guardian of stone with a gilded head, looking along `n`.
void guardian(Builder &b, Vec3 base, Vec3 n) {
    const Frame f = facing(base, n);
    b.box(Sandstone, f.at(0, .5f, 0), f.size(2.4f, 1.f, 2.8f), true);
    DetailFrame{b, f}.statue("temple_guardian");
}

void urn(Builder &b, Vec3 base, Finish f) {
    b.tube(f, base, base + Vec3{0, .25f, 0}, .2f, 12);
    b.tube(f, base + Vec3{0, .25f, 0}, base + Vec3{0, .95f, 0}, .36f, 14);
    b.tube(f, base + Vec3{0, .95f, 0}, base + Vec3{0, 1.2f, 0}, .2f, 12);
    b.tube(Gold, base + Vec3{0, 1.2f, 0}, base + Vec3{0, 1.26f, 0}, .26f, 12);
    b.block(base - Vec3{.3f, 0, .3f}, base + Vec3{.3f, 1.2f, .3f});
}

void buildAntechamber(Builder &b, int room) {
    entranceShell(b, room, Marble, false, {Sandstone, Sandstone, Sandstone});
    landingRing(b, sectors[room].level);
    guardian(b, {55.4f, F, 231}, {1, 0, 0});
    guardian(b, {72.6f, F, 231}, {-1, 0, 0});
    for (const float x : {54.f, 74.f})
        for (const float z : {223.5f, 237.5f})
            brazier(b, {x, F, z});
    urn(b, {53.2f, F, 226.6f}, Sandstone);
    urn(b, {74.8f, F, 226.2f}, Mossy);
    plaque(b, "ENTER AND BE JUDGED", wallFrame(room, Side::zHi), 0, 5.6f, .11f);
}

// ---- The glacier: a landing between walls of ice ----

// A work lamp on a stand, shining along `n`.
void workLamp(Builder &b, Vec3 base, Vec3 n) {
    const Frame f = facing(base, n);
    b.tube(Iron, base, base + Vec3{0, 1.9f, 0}, .04f, 6);
    b.box(Iron, base + Vec3{0, .04f, 0}, {.5f, .08f, .5f});
    b.box(Gunmetal, f.at(0, 2.f, -.05f), f.size(.56f, .32f, .1f));
    b.box(Ivory, f.at(0, 2.f, .02f), f.size(.46f, .22f, .04f));
    b.block(base - Vec3{.15f, 0, .15f}, base + Vec3{.15f, 2.1f, .15f});
    b.light(f.at(0, 2.1f, .5f), {26, 27, 30}, .3f);
}

void icicle(Builder &b, Vec3 at, float r, float length) {
    const Vec3 tip = at + Vec3{r * .4f, -length, r * .25f};
    for (int k = 0; k < 6; ++k) {
        const float a = tau * k / 6.f, n = tau * (k + 1) / 6.f;
        b.triangle(Ice, at + Vec3{r * std::cos(a), 0, r * std::sin(a)}, tip,
                   at + Vec3{r * std::cos(n), 0, r * std::sin(n)});
    }
}

void buildLanding(Builder &b, int room) {
    const Sector &s = sectors[room];
    entranceShell(b, room, Snow, false, {Ice, Ice, Ice, false});
    landingRing(b, s.level);
    for (int k = 0; k < 9; ++k)
        icicle(b, {54.f + 2.3f * float(k), s.roof, 362.f + 3.1f * float((k * 5) % 7)}, .16f, .7f + .2f * float(k % 3));
    crate(b, {54.2f, F, 362.4f}, {1.3f, 1.f, 1.3f}, Olive);
    crate(b, {55.8f, F, 362.2f}, {1.f, .8f, 1.f}, Olive);
    crate(b, {73.6f, F, 362.6f}, {1.4f, 1.2f, 1.4f}, Copper);
    workLamp(b, {53.6f, F, 375.f}, {1, 0, 0});
    workLamp(b, {74.4f, F, 375.f}, {-1, 0, 0});
    b.light({64, s.roof - 1.2f, 374}, {3, 10, 13}, .5f);
    barrel(b, {73.6f, F, 381.6f}, Olive);
    plaque(b, "GLACIER STATION 4", wallFrame(room, Side::zHi), -7.f, 5.4f, .1f);
}

// ---- The orbital: an airlock with the crew's suits ----

// A strip of blue light along a wall.
void strip(Builder &b, const Frame &face, float from, float to, float y) {
    b.box(Arc, face.at((from + to) * .5f, y, .05f), face.size(to - from, .07f, .04f));
}

// A bench of white composite along Z.
void bench(Builder &b, Vec3 base, float length) {
    const Vec3 size{.7f, .12f, length};
    b.box(Panel, base + Vec3{0, .5f, 0}, size);
    b.box(Gunmetal, base + Vec3{0, .22f, 0}, {size.x * .8f, .44f, size.z * .5f});
    b.block(base - Vec3{size.x * .5f, 0, size.z * .5f}, base + Vec3{size.x * .5f, .56f, size.z * .5f});
}

void buildAirlock(Builder &b, int room) {
    const Sector &s = sectors[room];
    entranceShell(b, room, Walkway, true, {Panel, Panel, Gunmetal});
    landingRing(b, s.level);
    const Frame west = wallFrame(room, Side::xLo), east = wallFrame(room, Side::xHi);
    // Suits in their lockers along both walls, a bench before each row.
    for (int k = -3; k <= 3; ++k) {
        rack(b, {west.at(float(k) * 1.2f, F, .5f), west.u, west.n});
        rack(b, {east.at(float(k) * 1.2f, F, .5f), east.u, east.n});
    }
    bench(b, {56.f, F, 530}, 6.f);
    bench(b, {72.f, F, 530}, 6.f);
    strip(b, west, -9.f, 9.f, F + 3.6f);
    strip(b, east, -9.f, 9.f, F + 3.6f);
    crate(b, {58.f, F, 537.6f}, {1.2f, 1.f, 1.2f}, Enamel);
    hangingLamp(b, {64, F + 4.2f, 531}, s.roof, false, Ivory, {22, 24, 27});
    plaque(b, "AIRLOCK 2", wallFrame(room, Side::zHi), -7.f, 4.9f, .1f);
}

// ---- The inferno: a threshold of basalt and bones ----

// A column of basalt with six sides, wider at the foot.
void spire(Builder &b, Vec3 base, float r, float top) {
    b.tube(Basalt, base, base + Vec3{0, .8f, 0}, r * 1.35f, 6);
    b.tube(Basalt, base + Vec3{0, .8f, 0}, {base.x, top, base.z}, r, 6);
    b.block(base - Vec3{r, 0, r}, {base.x + r, top, base.z + r});
}

// A bowl of fire on a stem of iron.
void firePot(Builder &b, Vec3 base) {
    b.tube(Iron, base, base + Vec3{0, 1.1f, 0}, .1f, 6);
    b.tube(Soot, base + Vec3{0, 1.1f, 0}, base + Vec3{0, 1.4f, 0}, .45f, 8);
    b.tube(Ember, base + Vec3{0, 1.4f, 0}, base + Vec3{0, 1.43f, 0}, .38f, 8);
    b.block(base - Vec3{.3f, 0, .3f}, base + Vec3{.3f, 1.4f, .3f});
    b.scene.hearths.push_back({b.room, base + Vec3{0, 1.43f, 0}});
    b.light(base + Vec3{0, 1.9f, 0}, {26, 9, 2}, .3f, true);
}

// An arch of two great ribs over a path; `across` is the axis it spans.
void ribs(Builder &b, Vec3 middle, Vec3 across, float half, float height) {
    for (const float side : {-1.f, 1.f}) {
        const Vec3 foot = middle + across * (side * half);
        b.tube(Plaster, foot, middle + across * (side * half * .8f) + Vec3{0, height * .6f, 0}, .2f, 7);
        b.tube(Plaster, middle + across * (side * half * .8f) + Vec3{0, height * .6f, 0},
               middle + across * (side * .15f) + Vec3{0, height, 0}, .15f, 7);
        b.block(foot - Vec3{.25f, 0, .25f}, foot + Vec3{.25f, 2.f, .25f});
    }
}

// A heap of skulls.
void skulls(Builder &b, Vec3 base, int count) {
    for (int k = 0; k < count; ++k) {
        const float a = float(k) * 2.4f, r = .24f * std::sqrt(float(k));
        const Vec3 middle = base + Vec3{r * std::cos(a), .2f + .06f * float(k % 3), r * std::sin(a)};
        const Vec3 n = k % 2 ? Vec3{k % 4 == 1 ? 1.f : -1.f, 0, 0} : Vec3{0, 0, k % 4 == 0 ? 1.f : -1.f};
        DetailFrame{b, facing(middle, n)}.statue("inferno_skull");
    }
}

void buildThreshold(Builder &b, int room) {
    const Sector &s = sectors[room];
    entranceShell(b, room, Basalt, false, {Basalt, Basalt, Soot, false});
    landingRing(b, s.level);
    for (const float x : {56.f, 72.f})
        for (const float z : {673.f, 687.f}) {
            spire(b, {x, F, z}, .9f, s.roof);
            firePot(b, {x + (x < 64 ? 2.f : -2.f), F, z + (z < 680 ? 1.f : -1.f)});
        }
    ribs(b, {64, F, 685.f}, {1, 0, 0}, 3.4f, 5.4f);
    skulls(b, {54.f, F, 680.f}, 9);
    skulls(b, {74.f, F, 681.f}, 7);
    plaque(b, "ABANDON ALL HOPE", wallFrame(room, Side::zHi), 0, 6.6f, .11f);
}
} // namespace

void buildEntrances(Builder &b) {
    const auto build = [&](levels::Id level, void (*room)(Builder &, int)) {
        const int start = objectives[level].start;
        b.group(start);
        room(b, start);
    };
    build(levels::Foundry, buildCellar);
    build(levels::Temple, buildAntechamber);
    build(levels::Glacier, buildLanding);
    build(levels::Orbital, buildAirlock);
    build(levels::Inferno, buildThreshold);
}
