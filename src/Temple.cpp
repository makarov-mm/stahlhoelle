// The third level: a temple of sandstone and marble, with a hall of pillars, an atrium open to the sky, a
// treasury and the tomb behind it, a pit of lava, and beyond that the catacombs and the library through
// which the sanctum with the temple portal is reached.
#include "CampaignRooms.h"
#include "Items.h"

#include <array>
#include <cmath>

namespace {

constexpr float F = floorY;
constexpr Vec3 kFlame{24, 10, 2.5f}, kGlow{3, 11, 9};
constexpr Trim kStone{Sandstone, Sandstone, Sandstone};

// A round column on a square base with a square capital.
void column(Builder &b, Vec3 base, float r, float top, Finish shaft = Marble) {
    b.box(Sandstone, base + Vec3{0, .25f, 0}, {r * 2.7f, .5f, r * 2.7f});
    b.tube(shaft, base + Vec3{0, .5f, 0}, {base.x, top - .6f, base.z}, r, 20);
    for (const float y : {.5f, top - base.y - .78f})
        b.tube(Gold, base + Vec3{0, y, 0}, base + Vec3{0, y + .18f, 0}, r + .07f, 20);
    b.box(Sandstone, {base.x, top - .3f, base.z}, {r * 2.9f, .6f, r * 2.9f});
    b.block(base - Vec3{r, 0, r}, {base.x + r, top, base.z + r});
}

// A bowl of fire on a stand.
void brazier(Builder &b, Vec3 base) {
    b.tube(Iron, base, base + Vec3{0, 1.05f, 0}, .09f, 8);
    b.tube(Iron, base, base + Vec3{0, .08f, 0}, .34f, 12);
    b.tube(Gold, base + Vec3{0, 1.05f, 0}, base + Vec3{0, 1.3f, 0}, .42f, 14);
    b.tube(Ember, base + Vec3{0, 1.3f, 0}, base + Vec3{0, 1.33f, 0}, .36f, 14);
    b.block(base - Vec3{.3f, 0, .3f}, base + Vec3{.3f, 1.3f, .3f});
    b.light(base + Vec3{0, 1.75f, 0}, kFlame, .3f, true);
}

// A seated guardian of stone with a gilded head, looking along `n`.
void guardian(Builder &b, Vec3 base, Vec3 n) {
    const Frame f = facing(base, n);
    b.box(Sandstone, f.at(0, .5f, 0), f.size(2.4f, 1.f, 2.8f), true);
    b.box(Sandstone, f.at(0, 1.5f, -.5f), f.size(1.7f, 1.f, 1.5f));
    b.box(Sandstone, f.at(0, 1.25f, .55f), f.size(1.7f, .5f, 1.f)); // the knees
    b.box(Sandstone, f.at(0, 2.7f, -.6f), f.size(1.5f, 1.5f, 1.f));
    for (const float side : {-1.f, 1.f})
        b.box(Sandstone, f.at(side * .95f, 2.2f, -.1f), f.size(.4f, 1.3f, .5f));
    b.box(Gold, f.at(0, 3.85f, -.55f), f.size(.85f, .9f, .8f));
    b.box(Gold, f.at(0, 4.5f, -.6f), f.size(1.15f, .4f, 1.f));
    b.box(Jade, f.at(-.2f, 3.95f, -.14f), f.size(.12f, .08f, .02f));
    b.box(Jade, f.at(.2f, 3.95f, -.14f), f.size(.12f, .08f, .02f));
}

void urn(Builder &b, Vec3 base, Finish f = Sandstone) {
    b.tube(f, base, base + Vec3{0, .25f, 0}, .2f, 12);
    b.tube(f, base + Vec3{0, .25f, 0}, base + Vec3{0, .95f, 0}, .36f, 14);
    b.tube(f, base + Vec3{0, .95f, 0}, base + Vec3{0, 1.2f, 0}, .2f, 12);
    b.tube(Gold, base + Vec3{0, 1.2f, 0}, base + Vec3{0, 1.26f, 0}, .26f, 12);
    b.block(base - Vec3{.3f, 0, .3f}, base + Vec3{.3f, 1.2f, .3f});
}

// A chest bound in gold.
void chest(Builder &b, Vec3 base, bool alongX) {
    const Vec3 size = alongX ? Vec3{1.3f, .7f, .8f} : Vec3{.8f, .7f, 1.3f};
    b.box(Planks, base + Vec3{0, .35f, 0}, size, true);
    b.box(Timber, base + Vec3{0, .76f, 0}, {size.x * 1.02f, .14f, size.z * 1.02f});
    for (const float t : {-.33f, .33f})
        b.box(Gold, base + Vec3{alongX ? size.x * t : 0, .42f, alongX ? 0 : size.z * t},
              alongX ? Vec3{.09f, .86f, size.z + .04f} : Vec3{size.x + .04f, .86f, .09f});
}

// A coffin of marble with a gilded lid on a plinth, lying along X or Z.
void sarcophagus(Builder &b, Vec3 base, bool alongX, float length = 2.6f) {
    const auto size = [&](float along, float height, float across) {
        return alongX ? Vec3{along, height, across} : Vec3{across, height, along};
    };
    b.box(Sandstone, base + Vec3{0, .15f, 0}, size(length + .5f, .3f, 1.7f), true);
    b.box(Marble, base + Vec3{0, .75f, 0}, size(length, .9f, 1.2f), true);
    b.box(Gold, base + Vec3{0, 1.26f, 0}, size(length + .1f, .12f, 1.3f));
    b.box(Gold, base + Vec3{0, 1.36f, 0}, size(length * .5f, .08f, .5f));
}

// A bookcase along X with books on both faces.
void bookcase(Builder &b, Vec3 base, float length) {
    constexpr float height = 3.2f, depth = .8f;
    constexpr std::array<Finish, 5> bindings{Crimson, Slate, Olive, Copper, Mark};
    b.box(Timber, base + Vec3{0, height * .5f, 0}, {length, height, depth}, true);
    const int columns = static_cast<int>(length / .9f);
    for (int row = 0; row < 4; ++row)
        for (int k = 0; k < columns; ++k) {
            const float x = (float(k) + .5f) * length / float(columns) - length * .5f;
            const Finish binding = bindings[static_cast<std::size_t>((k * 3 + row * 2) % 5)];
            for (const float side : {-1.f, 1.f})
                b.box(binding, base + Vec3{x, .5f + .72f * float(row), side * (depth * .5f + .01f)}, {.76f, .5f, .02f});
        }
}

// A reading table with an open book and a candle.
void table(Builder &b, Vec3 base) {
    b.box(Planks, base + Vec3{0, .8f, 0}, {2.6f, .1f, 1.2f});
    for (const float x : {-1.15f, 1.15f})
        for (const float z : {-.45f, .45f})
            b.box(Timber, base + Vec3{x, .375f, z}, {.12f, .75f, .12f});
    b.box(Mark, base + Vec3{-.3f, .87f, 0}, {.6f, .04f, .42f});
    b.box(Crimson, base + Vec3{-.3f, .86f, 0}, {.66f, .02f, .46f});
    b.tube(Gold, base + Vec3{.8f, .85f, .2f}, base + Vec3{.8f, 1.f, .2f}, .05f, 8);
    b.box(Amber, base + Vec3{.8f, 1.06f, .2f}, {.04f, .1f, .04f});
    b.block(base - Vec3{1.3f, 0, .6f}, base + Vec3{1.3f, .85f, .6f});
    b.light(base + Vec3{.8f, 1.5f, .2f}, kFlame * .25f, .2f, true);
}

// A lamp of gold hung from a roof at `roof`.
void chandelier(Builder &b, Vec3 under, float roof, Vec3 rgb) {
    b.box(Gold, {under.x, roof - 1.6f, under.z}, {1.1f, .5f, 1.1f});
    b.box(Amber, {under.x, roof - 1.95f, under.z}, {.8f, .2f, .8f});
    b.tube(Iron, {under.x, roof - 1.35f, under.z}, {under.x, roof, under.z}, .03f, 6);
    b.light({under.x, roof - 2.4f, under.z}, rgb, .6f);
}

void buildAntechamber(Builder &b) {
    constexpr int id = sector::antechamber;
    b.group(id);
    shell(b, id, Marble, false, kStone);
    const Arrival &arrival = kArrivals[2];
    for (int k = 0; k < 12; ++k) {
        const float a = float(k) * .5236f;
        b.box(Violet, arrival.feet + Vec3{1.5f * std::cos(a), .008f, 1.5f * std::sin(a)}, {.26f, .016f, .26f});
    }
    b.light(arrival.feet + Vec3{0, 1.4f, 0}, {5, 2, 12}, .4f);
    guardian(b, {55.4f, F, 231}, {1, 0, 0});
    guardian(b, {72.6f, F, 231}, {-1, 0, 0});
    for (const float x : {54.f, 74.f})
        for (const float z : {223.5f, 237.5f})
            brazier(b, {x, F, z});
    urn(b, {53.2f, F, 226.6f});
    urn(b, {74.8f, F, 226.2f}, Mossy);
    plaque(b, "ENTER AND BE JUDGED", wallFrame(id, Side::zHi), 0, 5.6f, .11f);
    // A mirror of polished silver in a frame of gold: whoever arrives turns round and sees himself.
    const Frame back = wallFrame(id, Side::zLo);
    b.box(Gold, back.at(0, F + 2.f, .03f), back.size(4.6f, 3.2f, .06f));
    b.box(Silver, back.at(0, F + 2.f, .07f), back.size(4.2f, 2.8f, .04f));
}

void buildPillars(Builder &b) {
    constexpr int id = sector::pillars;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Marble, false, kStone);
    for (const float x : {52.f, 76.f})
        for (int i = 0; i < 5; ++i) {
            const float z = 246 + float(i) * 6;
            column(b, {x, F, z}, .85f, s.roof);
            if (i % 2 == 1)
                brazier(b, {x + (x < 64 ? 2.2f : -2.2f), F, z + 3});
        }
    // A runner of red cloth from door to door, and light from the lanterns of the roof.
    b.box(Crimson, {64, F + .006f, 258}, {3.f, .012f, 34.4f});
    for (const float x : {62.4f, 65.6f})
        b.box(Gold, {x, F + .008f, 258}, {.12f, .012f, 34.4f});
    for (const float z : {249.f, 267.f})
        chandelier(b, {64, 0, z}, s.roof, {34, 24, 12});
    // The great door of the sanctum has been walled up and sealed with gold: the way there leads round
    // through the fire.
    const Frame south = wallFrame(id, Side::zHi);
    b.box(Gold, south.at(0, F + 2.3f, .03f), south.size(5.f, 4.6f, .06f));
    b.box(Sandstone, south.at(0, F + 2.1f, .08f), south.size(4.2f, 4.2f, .06f));
    b.box(Gold, south.at(0, F + 2.1f, .12f), south.size(.16f, 4.2f, .04f));
    b.box(Gold, south.at(0, F + 2.4f, .13f), south.size(1.3f, 1.3f, .04f));
    label(b, "SEALED", south.at(0, F + 4.9f, .08f), south.n, .09f);
    guardian(b, {43.f, F, 246.5f}, {1, 0, 0});
    guardian(b, {85.f, F, 269.5f}, {-1, 0, 0});
    for (const float x : {42.f, 86.f})
        for (const float z : {252.f, 264.f})
            urn(b, {x, F, z}, x < 64 ? Sandstone : Mossy);
    looseCrate(b, {58.f, F, 253.f}, 1.f, 1.f);
    looseCrate(b, {70.f, F, 264.f}, 1.f, 1.f);
    barrel(b, {44.f, F, 270.f});
    barrel(b, {84.f, F, 245.4f});
    plaque(b, "HALL OF PILLARS", wallFrame(id, Side::zLo), -14.f, 8.6f, .16f);
}

void buildAtrium(Builder &b) {
    constexpr int id = sector::atrium;
    b.group(id);
    shell(b, id, Sandstone, false, {Mossy, Sandstone, Sandstone, false});
    b.light({104, 12.6f, 258}, {38, 40, 50}, 1.6f);
    b.light({96, 11.6f, 250}, {24, 17, 10}, 1.2f);
    // The pool in the middle glows from below.
    b.box(Sandstone, {104, F + .2f, 258}, {13.f, .4f, 10.f}, true);
    b.box(Coolant, {104, F + .41f, 258}, {11.6f, .02f, 8.6f});
    b.light({104, F + 1.4f, 258}, kGlow, .8f);
    for (const float x : {96.f, 112.f})
        for (const float z : {251.f, 265.f})
            column(b, {x, F, z}, .7f, 7.5f, Mossy);
    for (const float z : {251.f, 265.f})
        b.box(Mossy, {104, 7.8f, z}, {18.f, .6f, 1.6f});
    for (const float x : {96.f, 112.f})
        b.box(Mossy, {x, 7.8f, 258}, {1.6f, .6f, 12.4f});
    guardian(b, {117.4f, F, 258}, {-1, 0, 0});
    for (const float z : {246.f, 270.f}) {
        brazier(b, {92.f, F, z});
        brazier(b, {116.f, F, z + (z < 258 ? 2.5f : -2.5f)});
    }
    urn(b, {90.f, F, 263.f}, Mossy);
    urn(b, {90.8f, F, 264.f});
    barrel(b, {118.f, F, 252.f}, Olive);
    looseCrate(b, {100.f, F, 269.6f}, .9f, .9f);
}

void buildFirePit(Builder &b) {
    constexpr int id = sector::firepit;
    const Sector &s = sectors[id];
    b.group(id);
    enclosure(b, id, false, {Sandstone, Sandstone, Sandstone});
    // The floor stops at the edge of the pit; a bridge of stone crosses the lava to the altar.
    constexpr float x0 = 15, x1 = 33, z0 = 249.5f, z1 = 266.5f;
    floorAround(b, id, Sandstone, x0, x1, z0, z1);
    b.box(Soot, {(x0 + x1) * .5f, F - 1.3f, (z0 + z1) * .5f}, {x1 - x0, .6f, z1 - z0}, true);
    b.box(Lava, {(x0 + x1) * .5f, F - .98f, (z0 + z1) * .5f}, {x1 - x0, .04f, z1 - z0});
    b.scene.lava.push_back({{x0, F - 1.6f, z0}, {x1, F - .4f, z1}});
    b.box(Sandstone, {(x0 + x1) * .5f, F - .25f, 258}, {x1 - x0 + .4f, .5f, 3.2f}, true);
    for (const float z : {256.3f, 259.7f})
        b.box(Gold, {(x0 + x1) * .5f, F + .04f, z}, {x1 - x0, .08f, .14f});
    for (const float x : {19.f, 24.f, 29.f})
        b.light({x, F - .2f, 253}, {22, 5, .8f}, .6f, x == 24);
    b.light({24, F - .2f, 263}, {22, 5, .8f}, .6f);
    // The altar, and the idol that the fire is fed for.
    b.box(Sandstone, {11.f, F + .2f, 258}, {4.4f, .4f, 7.f}, true);
    b.box(Marble, {10.2f, F + .8f, 258}, {1.6f, .8f, 3.f}, true);
    b.box(Gold, {9.3f, F + 2.4f, 258}, {1.1f, 2.4f, 1.4f});
    b.box(Gold, {9.3f, F + 4.f, 258}, {1.5f, .8f, 1.8f});
    b.box(Ember, {10.06f, F + 4.05f, 257.6f}, {.02f, .16f, .22f});
    b.box(Ember, {10.06f, F + 4.05f, 258.4f}, {.02f, .16f, .22f});
    for (const float z : {246.f, 270.f}) {
        brazier(b, {37.f, F, z});
        column(b, {12.f, F, z + (z < 258 ? 1.5f : -1.5f)}, .7f, s.roof, Sandstone);
    }
    urn(b, {38.4f, F, 253.f});
    barrel(b, {37.f, F, 263.f});
    barrel(b, {37.8f, F, 263.8f});
    plaque(b, "FIRE PIT", wallFrame(id, Side::xLo), 0, 8.2f, .18f);
}

void buildTreasury(Builder &b) {
    constexpr int id = sector::treasury;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Marble, false, kStone);
    // Heaps of gold along the far wall, chests and urns before them.
    for (int i = 0; i < 6; ++i) {
        const float x = 91.5f + float(i) * 4.2f;
        for (int k = 0; k < 3; ++k)
            b.box(Gold, {x + .2f * float(k), F + .22f + .4f * float(k), s.z1 - 1.5f},
                  {3.2f - 1.f * float(k), .44f, 2.f - .55f * float(k)});
        b.block({x - 1.6f, F, s.z1 - 2.5f}, {x + 1.6f, F + 1.2f, s.z1 - .5f});
    }
    for (int i = 0; i < 4; ++i) {
        chest(b, {s.x0 + 1.f, F, 276.f + float(i) * 3.4f}, false);
        if (i == 0 || i == 3) // the door of the tomb is between them
            chest(b, {s.x1 - 1.f, F, 278.f + float(i) * 3.4f}, false);
    }
    column(b, {96.f, F, 282.f}, .6f, s.roof, Sandstone);
    column(b, {110.f, F, 282.f}, .6f, s.roof, Sandstone);
    for (const float x : {93.f, 99.f, 107.f, 113.f})
        urn(b, {x, F, 287.6f}, Sandstone);
    brazier(b, {102.f, F, 290.f});
    brazier(b, {90.f, F, 274.f});
    brazier(b, {112.f, F, 276.4f});
    b.light({102, F + 3.6f, 284}, {20, 14, 6}, .5f);
    plaque(b, "TREASURY", wallFrame(id, Side::zHi), 0, 5.4f, .14f);
}

void buildSanctum(Builder &b) {
    constexpr int id = sector::sanctum;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Marble, false, kStone);
    const float cx = gpu::kFinalX, cz = gpu::kFinalZ;
    b.box(Sandstone, {cx, F + .125f, cz}, {12, .25f, 10.4f}, true);
    b.box(Marble, {cx, F + .375f, cz}, {8.f, .25f, 6.8f}, true);
    const Vec3 hub{cx, gpu::kPortalY, cz};
    riftGate(b, hub);
    b.light(hub - Vec3{0, 0, 2.4f}, {9, 3.5f, 20}, .8f);
    for (const float x : {54.f, 74.f})
        for (int i = 0; i < 4; ++i)
            column(b, {x, F, 281 + float(i) * 8}, .9f, s.roof);
    guardian(b, {56.f, F, 308.f}, {0, 0, -1});
    guardian(b, {72.f, F, 308.f}, {0, 0, -1});
    for (const float x : {58.f, 70.f})
        for (const float z : {288.f, 297.f})
            brazier(b, {x, F, z});
    b.box(Crimson, {cx, F + .006f, 287.f}, {3.f, .012f, 21.f});
    chandelier(b, {cx, 0, 290.f}, s.roof, {36, 26, 13});
    barrel(b, {50.f, F, 300.f});
    barrel(b, {78.f, F, 296.f});
    plaque(b, "SANCTUM", wallFrame(id, Side::zLo), -9.f, 9.4f, .2f);
}

void buildTomb(Builder &b) {
    constexpr int id = sector::tomb;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Marble, false, kStone);
    // The lesser kings lie in two rows; the greatest on a dais at the far end.
    for (const float x : {123.5f, 130.f, 136.5f})
        for (const float z : {277.f, 295.f})
            sarcophagus(b, {x, F, z}, false);
    b.box(Sandstone, {143.5f, F + .2f, 281}, {6.2f, .4f, 4.f}, true);
    sarcophagus(b, {143.5f, F + .4f, 281}, false, 3.4f);
    b.box(Crimson, {128.3f, F + .006f, 286}, {24.f, .012f, 2.4f});
    for (const float z : {284.9f, 287.1f})
        b.box(Gold, {128.3f, F + .008f, z}, {24.f, .012f, .1f});
    guardian(b, {144.6f, F, 277.4f}, {-1, 0, 0});
    guardian(b, {144.6f, F, 294.6f}, {-1, 0, 0});
    for (const float z : {276.f, 296.f})
        column(b, {119.6f, F, z}, .6f, s.roof);
    for (const float z : {281.6f, 290.4f})
        brazier(b, {139.f, F, z});
    brazier(b, {117.4f, F, 273.6f});
    brazier(b, {117.4f, F, 298.4f});
    chandelier(b, {130, 0, 286}, s.roof, {26, 18, 9});
    for (const float x : {127.f, 133.2f}) {
        urn(b, {x, F, 273.2f});
        urn(b, {x, F, 298.8f}, Mossy);
    }
    chest(b, {146.6f, F, 298.4f}, true);
    chest(b, {146.6f, F, 273.6f}, true);
    barrel(b, {140.f, F, 298.6f});
    plaque(b, "TOMB OF KINGS", wallFrame(id, Side::xHi), 0, 6.5f, .13f);
}

void buildCatacombs(Builder &b) {
    constexpr int id = sector::catacombs;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Sandstone, false, {Mossy, Sandstone, Sandstone, false});
    // Two walls turn the vault into one passage that doubles back twice; the dead lie along them.
    const float height = s.roof - F;
    b.box(Mossy, {22.3f, F + height * .5f, 285.3f}, {28.f, height, 1.f}, true);
    b.box(Mossy, {33.7f, F + height * .5f, 294.7f}, {28.f, height, 1.f}, true);
    column(b, {37.f, F, 285.3f}, .6f, s.roof, Mossy);
    column(b, {19.f, F, 294.7f}, .6f, s.roof, Mossy);
    for (const float x : {12.f, 18.f, 30.f})
        sarcophagus(b, {x, F, 283.95f}, true, 2.2f);
    for (const float x : {14.f, 22.f})
        sarcophagus(b, {x, F, 286.65f}, true, 2.2f);
    for (const float x : {28.f, 36.f, 44.f}) {
        sarcophagus(b, {x, F, 293.35f}, true, 2.2f);
        sarcophagus(b, {x - 2, F, 296.05f}, true, 2.2f);
    }
    for (const float x : {13.f, 16.f, 33.f, 36.f, 40.f, 43.f})
        urn(b, {x, F, 277.f}, x < 30 ? Mossy : Sandstone);
    for (const float x : {30.f, 34.f, 38.f, 42.f})
        urn(b, {x, F, 303.f}, Mossy);
    brazier(b, {10.f, F, 281.5f});
    brazier(b, {40.f, F, 280.f});
    brazier(b, {46.f, F, 291.f});
    brazier(b, {12.f, F, 293.f});
    brazier(b, {45.f, F, 299.5f});
    brazier(b, {27.f, F, 302.6f});
    b.light({28, F + 3.6f, 290}, kGlow * .5f, .3f);
    plaque(b, "CATACOMBS", wallFrame(id, Side::zLo), 12.f, 4.5f, .12f);
}

void buildLibrary(Builder &b) {
    constexpr int id = sector::library;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Planks, false, {Sandstone, Planks, Timber});
    // Three rows of bookcases either side of the middle aisle, and tables to read at.
    for (const float z : {315.f, 321.f, 327.f})
        for (const float x : {17.f, 39.f})
            bookcase(b, {x, F, z}, 12.f);
    table(b, {28.f, F, 315.f});
    table(b, {28.f, F, 327.f});
    table(b, {32.f, F, 310.f});
    table(b, {38.f, F, 310.f});
    chandelier(b, {28, 0, 310}, s.roof, {30, 22, 11});
    chandelier(b, {28, 0, 321}, s.roof, {30, 22, 11});
    // A globe of gold on a stand of timber against the far wall.
    b.box(Timber, {28, F + .5f, 330.6f}, {1.1f, 1.f, 1.1f}, true);
    ball(b, Gold, {28, F + 1.65f, 330.6f}, .7f);
    b.tube(Iron, {28, F + .9f, 330.6f}, {28, F + 2.5f, 330.6f}, .03f, 6);
    brazier(b, {12.6f, F, 305.2f});
    brazier(b, {9.4f, F, 331.f});
    brazier(b, {46.6f, F, 331.f});
    urn(b, {46.8f, F, 312.6f});
    urn(b, {9.2f, F, 312.6f}, Mossy);
    looseCrate(b, {24.6f, F, 309.f}, .9f, .9f);
    barrel(b, {42.f, F, 330.6f}, Olive);
    plaque(b, "LIBRARY", wallFrame(id, Side::zLo), 14.f, 7.f, .16f);
}

} // namespace

void templeMonument(Builder &b, const Frame &f, unsigned variant) {
    if (variant % 2) {
        guardian(b, f.at(0, 0, 1.45f), f.n);
        brazier(b, f.at(1.95f, 0, 1.45f));
    } else {
        sarcophagus(b, f.at(0, 0, 1.3f), f.u.x != 0, 3.65f);
        urn(b, f.at(-2.55f, 0, 1.3f), Marble);
    }
}

void archiveIsland(Builder &b, Vec3 centre, unsigned variant) {
    if (variant % 2)
        table(b, centre);
    else
        bookcase(b, centre, 2.6f);
}

void archiveReadingRoom(Builder &b, Vec3 centre) {
    for (float x : {-5.f, 5.f}) {
        const auto desk = centre + Vec3{x, 0, 3};
        const auto shelf = centre + Vec3{x, 0, -4};
        if (currentLayout < LayoutVersion::Branched || fits_chamber_feature(b.room, desk, 2.f, 1.2f))
            table(b, desk);
        if (currentLayout < LayoutVersion::Branched || fits_chamber_feature(b.room, shelf, 2.3f, .55f))
            bookcase(b, shelf, 4.5f);
    }
}

void templeFixture(Builder &b, const Frame &f, unsigned variant) {
    const bool alongX = f.u.x != 0;
    for (float end : {-2.6f, 2.6f})
        column(b, f.at(end, 0, .62f), .4f, floorY + 3.85f, Sandstone);
    b.box(Marble, f.at(0, 3.92f, .62f), f.size(6.05f, .36f, 1.18f));
    b.box(Gold, f.at(0, 3.74f, 1.23f), f.size(5.8f, .075f, .045f));
    switch (variant % 3) {
    case 0:
        sarcophagus(b, f.at(0, 0, 1.02f), alongX, 3.6f);
        break;
    case 1:
        guardian(b, f.at(0, 0, 1.48f), f.n);
        break;
    default:
        chest(b, f.at(-1.1f, 0, .95f), alongX);
        urn(b, f.at(1.25f, 0, .84f), Marble);
    }
}

void dressTempleRoom(Builder &b, int room) {
    const auto c = sectors[room].centre() + Vec3{0, floorY, 0};
    for (float side : {-1.f, 1.f}) {
        const auto foot = c + Vec3{side * 8, 0, -8};
        if (fits_chamber_feature(room, foot, 1.5f, 1.5f))
            guardian(b, foot, {0, 0, 1});
    }
}

void buildTempleEntrance(Builder &b) { buildAntechamber(b); }

void buildTemple(Builder &b) {
    buildAntechamber(b);
    buildPillars(b);
    buildAtrium(b);
    buildFirePit(b);
    buildTreasury(b);
    buildSanctum(b);
    buildTomb(b);
    buildCatacombs(b);
    buildLibrary(b);
}
