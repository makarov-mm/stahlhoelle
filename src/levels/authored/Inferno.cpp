// The sixth level: the inferno. Basalt with fire in its joints under a sky of smoke, a
// river of lava across a plain, pits of flesh, the forge of souls, a cathedral, an ossuary and the throne
// room with the last rift.
#include "levels/Objectives.h"
#include "levels/rooms/CampaignRooms.h"
#include "world/DetailFrame.h"
#include "game/Items.h"

#include <cmath>

namespace {

constexpr float F = floorY;
constexpr Vec3 kFlame{26, 9, 2}, kLavaGlow{22, 5, .8f}, kBlood{14, 1.5f, 1};
constexpr Trim kRock{Basalt, Basalt, Soot, false};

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
    b.light(base + Vec3{0, 1.9f, 0}, kFlame, .3f, true);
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

// A skull that looks along `n`.
void skull(Builder &b, Vec3 middle, Vec3 n) {
    const DetailFrame d{b, facing(middle, n)};
    d.animate([](float, Vec3, float) { return Placement{}; }, {});
    d.model("inferno_skull");
    d.still();
}

// A heap of skulls.
void skulls(Builder &b, Vec3 base, int count) {
    for (int k = 0; k < count; ++k) {
        const float a = float(k) * 2.4f, r = .24f * std::sqrt(float(k));
        skull(b, base + Vec3{r * std::cos(a), .2f + .06f * float(k % 3), r * std::sin(a)},
              k % 2 ? Vec3{k % 4 == 1 ? 1.f : -1.f, 0, 0} : Vec3{0, 0, k % 4 == 0 ? 1.f : -1.f});
    }
}

// A cage hung on a chain from `roof`.
void cage(Builder &b, Vec3 under, float roof, float y) {
    b.tube(Iron, {under.x, y + 1.8f, under.z}, {under.x, roof, under.z}, .03f, 5);
    for (const float h : {0.f, 1.8f})
        b.tube(Iron, {under.x, y + h, under.z}, {under.x, y + h + .06f, under.z}, .55f, 8);
    for (int k = 0; k < 8; ++k) {
        const float a = float(k) * .7854f;
        b.tube(Iron, {under.x + .5f * std::cos(a), y, under.z + .5f * std::sin(a)},
               {under.x + .5f * std::cos(a), y + 1.8f, under.z + .5f * std::sin(a)}, .02f, 4);
    }
}

// A pit of lava in the floor of `room`, which the caller has left open with floorAround().
void lava(Builder &b, float x0, float x1, float z0, float z1) {
    const Vec3 middle{(x0 + x1) * .5f, 0, (z0 + z1) * .5f};
    b.box(Soot, {middle.x, F - 1.3f, middle.z}, {x1 - x0, .6f, z1 - z0}, true);
    b.box(Lava, {middle.x, F - .98f, middle.z}, {x1 - x0, .04f, z1 - z0});
    b.scene.lava.push_back({{x0, F - 1.6f, z0}, {x1, F - .4f, z1}});
}

void buildThreshold(Builder &b) {
    constexpr int id = sector::threshold;
    const Sector &s = sectors[id];
    b.group(id);
    entranceShell(b, id, Basalt, false, kRock);
    const Vec3 feet = kArrivals[levels::Inferno].feet;
    for (int k = 0; k < 12; ++k) {
        const float a = float(k) * .5236f;
        b.box(Violet, feet + Vec3{1.5f * std::cos(a), .008f, 1.5f * std::sin(a)}, {.26f, .016f, .26f});
    }
    b.light(feet + Vec3{0, 1.4f, 0}, {5, 2, 12}, .4f);
    for (const float x : {56.f, 72.f})
        for (const float z : {673.f, 687.f}) {
            spire(b, {x, F, z}, .9f, s.roof);
            firePot(b, {x + (x < 64 ? 2.f : -2.f), F, z + (z < 680 ? 1.f : -1.f)});
        }
    ribs(b, {64, F, 685.f}, {1, 0, 0}, 3.4f, 5.4f);
    skulls(b, {54.f, F, 680.f}, 9);
    skulls(b, {74.f, F, 681.f}, 7);
    plaque(b, "ABANDON ALL HOPE", wallFrame(id, Side::zHi), 0, 6.6f, .11f);
}

void buildPlain(Builder &b) {
    constexpr int id = sector::plain;
    const Sector &s = sectors[id];
    b.group(id);
    enclosure(b, id, false, {Basalt, Basalt, Soot, false});
    // A river of lava from wall to wall; two slabs of basalt cross it.
    constexpr float z0 = 707, z1 = 716;
    floorAround(b, id, Basalt, s.x0 + .3f, s.x1 - .3f, z0, z1);
    lava(b, s.x0 + .3f, s.x1 - .3f, z0, z1);
    for (const float x : {48.f, 80.f}) {
        b.box(Basalt, {x, F - .3f, (z0 + z1) * .5f}, {3.6f, .6f, z1 - z0 + .6f}, true);
        for (const float z : {z0 - 1.f, z1 + 1.f})
            firePot(b, {x + 2.6f, F, z});
    }
    b.light({64, 14.f, 710}, {30, 7, 3}, 1.6f);
    for (const float x : {42.f, 64.f, 86.f})
        b.light({x, F - .1f, 711.5f}, kLavaGlow, .7f, x == 64);
    // Spires of rock, arches of bone over the way from the gate, and cages.
    spire(b, {44.f, F, 696.f}, 1.3f, 9.f);
    spire(b, {84.f, F, 698.f}, 1.5f, 11.f);
    spire(b, {58.f, F, 702.f}, 1.f, 6.f);
    spire(b, {72.f, F, 722.f}, 1.4f, 10.f);
    spire(b, {42.f, F, 724.f}, 1.2f, 8.f);
    spire(b, {88.f, F, 721.f}, 1.f, 7.f);
    for (const float z : {694.f, 699.f})
        ribs(b, {64, F, z}, {1, 0, 0}, 3.6f, 6.f);
    ribs(b, {64, F, 726.f}, {1, 0, 0}, 3.6f, 6.f);
    cage(b, {54.f, 0, 696.f}, s.roof, F + 3.2f);
    cage(b, {76.f, 0, 703.f}, s.roof, F + 3.8f);
    cage(b, {60.f, 0, 722.f}, s.roof, F + 3.4f);
    skulls(b, {70.f, F, 695.f}, 12);
    skulls(b, {40.f, F, 703.f}, 8);
    skulls(b, {86.f, F, 726.f}, 10);
    firePot(b, {38.f, F, 692.f});
    firePot(b, {90.f, F, 692.f});
    firePot(b, {38.f, F, 728.f});
    firePot(b, {90.f, F, 728.f});
    barrel(b, {52.f, F, 720.f});
    barrel(b, {52.9f, F, 720.8f});
    barrel(b, {78.f, F, 701.f});
    looseCrate(b, {68.f, F, 704.f}, 1.f, 1.f);
}

void buildFleshPits(Builder &b) {
    constexpr int id = sector::fleshpits;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Flesh, false, {Flesh, Flesh, Soot, false});
    // Sinews from floor to roof, and wells with something red at the bottom.
    for (const float x : {10.f, 20.f, 30.f})
        for (const float z : {700.f, 720.f}) {
            const float lean = (x == 20 ? .8f : -.5f);
            b.tube(Flesh, {x, F, z}, {x + lean, s.roof, z + lean * .5f}, .5f, 9);
            b.tube(Flesh, {x, F, z}, {x, F + .7f, z}, .8f, 9);
            b.block({x - .5f, F, z - .5f}, {x + .5f, s.roof, z + .5f});
        }
    for (const Vec3 well : {Vec3{14.f, F, 710.f}, Vec3{26.f, F, 708.f}, Vec3{9.f, F, 721.f}}) {
        b.tube(Flesh, well, well + Vec3{0, .5f, 0}, 1.7f, 14);
        b.tube(Red, well + Vec3{0, .5f, 0}, well + Vec3{0, .51f, 0}, 1.35f, 14);
        b.block(well - Vec3{1.5f, 0, 1.5f}, well + Vec3{1.5f, .52f, 1.5f});
        b.light(well + Vec3{0, 1.5f, 0}, kBlood, .5f);
    }
    // Eggs that glow from inside.
    for (int k = 0; k < 7; ++k) {
        const Vec3 at{5.5f + 4.4f * float(k), F, k % 2 ? 696.f : 724.4f};
        const DetailFrame d{b, facing(at, {0, 0, k % 2 ? 1.f : -1.f})};
        d.animate([](float, Vec3, float) { return Placement{}; }, {});
        d.model("inferno_egg");
        d.still();
        b.block(at - Vec3{.5f, 0, .5f}, at + Vec3{.5f, 1.1f, .5f});
    }
    ribs(b, {33.f, F, 700.f}, {0, 0, 1}, 3.f, 5.f);
    ribs(b, {20.f, F, 714.f}, {1, 0, 0}, 3.2f, 5.4f);
    skulls(b, {33.f, F, 716.f}, 10);
    firePot(b, {33.f, F, 705.6f});
    firePot(b, {7.f, F, 703.f});
    firePot(b, {25.f, F, 722.6f});
    barrel(b, {6.f, F, 714.f});
}

void buildSoulForge(Builder &b) {
    constexpr int id = sector::soulforge;
    const Sector &s = sectors[id];
    b.group(id);
    enclosure(b, id, false, kRock);
    // The crucible fills the middle of the floor; a causeway crosses it to the door of the cathedral.
    constexpr float x0 = 10, x1 = 30, z0 = 737, z1 = 753;
    floorAround(b, id, Basalt, x0, x1, z0, z1);
    lava(b, x0, x1, z0, z1);
    b.box(Basalt, {(x0 + x1) * .5f, F - .3f, 746}, {x1 - x0 + .6f, .6f, 3.4f}, true);
    for (const float x : {14.f, 20.f, 26.f})
        b.light({x, F - .1f, 741}, kLavaGlow, .6f, x == 20);
    b.light({20, F - .1f, 750}, kLavaGlow, .6f);
    // The anvil on the causeway, the hammer hung over it, and furnaces along the far wall.
    b.box(Soot, {20, F + .4f, 746}, {2.f, .8f, 1.2f}, true);
    b.box(Iron, {20, F + 1.f, 746}, {2.6f, .4f, .9f});
    b.tube(Iron, {20, F + 3.6f, 746}, {20, s.roof, 746}, .06f, 6);
    b.box(Iron, {20, F + 3.2f, 746}, {1.4f, .9f, .9f});
    for (const float x : {9.f, 20.f, 31.f}) {
        b.box(Soot, {x, F + 2.f, s.z1 - 1.6f}, {4.4f, 4.f, 2.6f}, true);
        b.box(Ember, {x, F + 1.3f, s.z1 - 2.92f}, {1.6f, 1.2f, .04f});
        for (int k = -2; k <= 2; ++k)
            b.box(Iron, {x + float(k) * .34f, F + 1.3f, s.z1 - 2.96f}, {.06f, 1.3f, .05f});
        b.box(Soot, {x, (F + 4.f + s.roof) * .5f, s.z1 - 1.2f}, {1.4f, s.roof - F - 4.f, 1.4f});
        b.light({x, F + 1.5f, s.z1 - 4.2f}, kFlame, .5f, true);
    }
    cage(b, {6.6f, 0, 745.f}, s.roof, F + 3.4f);
    cage(b, {33.4f, 0, 736.f}, s.roof, F + 3.f);
    spire(b, {7.f, F, 730.f}, 1.f, s.roof);
    spire(b, {33.f, F, 730.f}, 1.f, s.roof);
    skulls(b, {6.f, F, 752.f}, 10);
    firePot(b, {13.f, F, 729.f});
    firePot(b, {27.f, F, 729.f});
    barrel(b, {33.6f, F, 754.f});
    barrel(b, {6.4f, F, 735.f});
    plaque(b, "FORGE OF SOULS", wallFrame(id, Side::xLo), 0, 8.6f, .14f);
}

void buildCathedral(Builder &b) {
    constexpr int id = sector::cathedral;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Basalt, false, {Basalt, Soot, Soot});
    for (const float x : {50.f, 78.f})
        for (int i = 0; i < 6; ++i) {
            spire(b, {x, F, 735.f + 6.f * float(i)}, 1.1f, s.roof);
            if (i % 2 == 0)
                firePot(b, {x + (x < 64 ? 2.4f : -2.4f), F, 738.f + 6.f * float(i)});
        }
    // The nave: a runner the colour of blood, benches either side, and an altar where the two ways cross.
    b.box(Crimson, {64, F + .006f, 750}, {3.4f, .012f, 39.f});
    for (int i = 0; i < 4; ++i)
        for (const float x : {57.6f, 70.4f}) {
            const float z = 735.f + 3.2f * float(i);
            b.box(Timber, {x, F + .45f, z}, {5.f, .1f, .7f});
            b.box(Timber, {x, F + .8f, z - .32f}, {5.f, .8f, .08f});
            b.block({x - 2.5f, F, z - .4f}, {x + 2.5f, F + 1.2f, z + .4f});
        }
    b.box(Soot, {64, F + .2f, 758}, {7.f, .4f, 5.f}, true);
    b.box(Basalt, {64, F + 1.f, 758}, {3.f, 1.2f, 1.4f}, true);
    b.box(Gold, {64, F + 1.64f, 758}, {3.2f, .08f, 1.6f});
    skulls(b, {64, F + 1.68f, 758}, 5);
    for (const float x : {61.4f, 66.6f})
        firePot(b, {x, F + .4f, 758});
    // Windows that burn: tall slots of red glass in both side walls.
    const Frame west = wallFrame(id, Side::xLo), east = wallFrame(id, Side::xHi);
    for (const float along : {-15.f, -10.f, 10.f, 15.f}) {
        b.box(Red, west.at(along, F + 6.f, .03f), west.size(1.2f, 7.f, .04f));
        b.box(Red, east.at(along, F + 6.f, .03f), east.size(1.2f, 7.f, .04f));
        b.box(Soot, west.at(along, F + 6.f, .06f), west.size(.12f, 7.f, .06f));
        b.box(Soot, east.at(along, F + 6.f, .06f), east.size(.12f, 7.f, .06f));
    }
    b.light({40, F + 6.f, 737}, kBlood, .8f);
    b.light({88, F + 6.f, 763}, kBlood, .8f);
    for (const float z : {742.f, 762.f}) {
        b.tube(Iron, {64, s.roof - 4.f, z}, {64, s.roof, z}, .04f, 6);
        b.tube(Iron, {64, s.roof - 4.1f, z}, {64, s.roof - 4.f, z}, 1.6f, 12);
        b.tube(Ember, {64, s.roof - 4.14f, z}, {64, s.roof - 4.1f, z}, 1.4f, 12);
        b.light({64, s.roof - 4.8f, z}, {34, 14, 5}, .6f);
    }
    cage(b, {43.f, 0, 756.f}, s.roof, F + 4.f);
    cage(b, {85.f, 0, 742.f}, s.roof, F + 4.4f);
    skulls(b, {40.f, F, 766.f}, 14);
    skulls(b, {88.f, F, 734.f}, 12);
    barrel(b, {39.f, F, 733.f});
    barrel(b, {89.f, F, 767.f});
    looseCrate(b, {56.f, F, 765.f}, 1.f, 1.f);
    plaque(b, "CATHEDRAL", wallFrame(id, Side::zLo), -14.f, 10.f, .2f);
}

void buildOssuary(Builder &b) {
    constexpr int id = sector::ossuary;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Basalt, false, {Plaster, Soot, Soot, false});
    // Shelves of skulls along three walls, and the long bones stacked like firewood.
    const Frame north = wallFrame(id, Side::zLo), south = wallFrame(id, Side::zHi), east = wallFrame(id, Side::xHi);
    for (const Frame &face : {north, south, east})
        for (const float y : {1.2f, 2.3f, 3.4f}) {
            b.box(Soot, face.at(0, F + y, .35f), face.size(26.f, .1f, .7f));
            for (int k = -12; k <= 12; ++k)
                skull(b, face.at(float(k) * 1.05f, F + y + .26f, .4f), face.n);
        }
    for (const Frame &face : {north, south, east})
        b.block(face.at(-13.f, F, 0), face.at(13.f, F + 3.6f, .7f));
    for (const float z : {742.f, 758.f}) {
        for (int k = 0; k < 12; ++k)
            b.tube(Plaster, {100.f, F + .12f + .22f * float(k / 4), z - .5f + .3f * float(k % 4)},
                   {108.f, F + .12f + .22f * float(k / 4), z - .5f + .3f * float(k % 4)}, .1f, 6);
        b.block({100.f, F, z - .7f}, {108.f, F + .7f, z + .6f});
    }
    spire(b, {112.f, F, 750.f}, 1.f, s.roof);
    b.box(Soot, {118.f, F + .5f, 750.f}, {2.4f, 1.f, 4.f}, true);
    b.box(Gold, {118.f, F + 1.04f, 750.f}, {2.6f, .08f, 4.2f});
    firePot(b, {96.f, F, 744.f});
    firePot(b, {96.f, F, 756.f});
    firePot(b, {115.f, F, 744.f});
    firePot(b, {115.f, F, 756.f});
    b.light({108, F + 4.f, 750}, kBlood * .6f, .5f);
}

void buildThrone(Builder &b) {
    constexpr int id = sector::throne;
    const Sector &s = sectors[id];
    b.group(id);
    shell(b, id, Basalt, false, kRock);
    constexpr float cx = gpu::kFinalX, cz = gpu::kInfernoRiftZ;
    b.box(Soot, {cx, F + .125f, cz}, {12, .25f, 10.4f}, true);
    b.box(Basalt, {cx, F + .375f, cz}, {8.f, .25f, 6.8f}, true);
    const Vec3 hub{cx, gpu::kPortalY, cz};
    riftGate(b, hub);
    b.light(hub - Vec3{0, 0, 2.4f}, {9, 3.5f, 20}, .8f);
    // The throne behind the rift: bone and gold on steps of rock.
    b.box(Soot, {cx, F + .4f, 802.6f}, {7.f, .8f, 5.6f}, true);
    b.box(Plaster, {cx, F + 1.4f, 803.4f}, {2.6f, 1.2f, 2.2f}, true);
    b.box(Plaster, {cx, F + 3.8f, 804.4f}, {2.6f, 4.f, .5f});
    b.box(Gold, {cx, F + 6.f, 804.4f}, {3.2f, .5f, .6f});
    for (const float side : {-1.f, 1.f}) {
        b.box(Gold, {cx + side * 1.5f, F + 2.4f, 803.4f}, {.4f, .8f, 2.2f});
        b.tube(Plaster, {cx + side * 1.9f, F + 5.8f, 804.4f}, {cx + side * 3.2f, F + 8.4f, 804.f}, .14f, 6);
        skulls(b, {cx + side * 2.6f, F + .8f, 801.4f}, 6);
    }
    // Channels of fire run from the door to the dais.
    for (const float x : {59.f, 69.f}) {
        b.box(Ember, {x, F + .012f, 780.f}, {.5f, .024f, 17.f});
        b.light({x, F + .6f, 778.f}, kLavaGlow * .5f, .4f);
    }
    for (const float x : {53.f, 75.f})
        for (const float z : {775.f, 783.f, 791.f, 799.f})
            spire(b, {x, F, z}, 1.f, s.roof);
    for (const float x : {57.f, 71.f})
        for (const float z : {786.f, 801.f})
            firePot(b, {x, F, z});
    ribs(b, {64, F, 773.f}, {1, 0, 0}, 3.6f, 6.4f);
    cage(b, {50.4f, 0, 787.f}, s.roof, F + 4.f);
    cage(b, {77.6f, 0, 779.f}, s.roof, F + 4.4f);
    barrel(b, {50.f, F, 795.f});
    barrel(b, {78.f, F, 803.f});
    plaque(b, "THE THRONE", wallFrame(id, Side::zLo), -9.f, 9.6f, .2f);
}

} // namespace

void infernoFixture(Builder &b, const Frame &f, unsigned variant) {
    ribs(b, f.at(0, 0, .55f), f.u, 2.7f, 4.4f);
    if (variant % 3 == 0) {
        cage(b, f.at(0, 0, 1.2f), sectors[b.room].roof, sectors[b.room].base + .9f);
        skulls(b, f.at(1.65f, 0, 1.f), 4);
    } else {
        b.box(Basalt, f.at(0, .58f, .76f), f.size(3.6f, 1.16f, 1.48f), true);
        for (int i = -2; i <= 2; ++i)
            skull(b, f.at(i * .6f, 1.37f, .92f), f.n);
        if (variant % 3 == 1)
            firePot(b, f.at(-2.2f, 0, 1.55f));
    }
}

void dressInfernoRoom(Builder &b, int room) {
    const auto c = sectors[room].centre() + Vec3{0, sectors[room].base, 0};
    for (float side : {-1.f, 1.f}) {
        if (!fitsChamberFeature(room, c + Vec3{side * 8, 0, -7}, 1.f, 2.f))
            continue;
        spire(b, c + Vec3{side * 8, 0, -8}, .9f, sectors[room].roof);
        firePot(b, c + Vec3{side * 8, 0, -6});
    }
}

void buildInfernoEntrance(Builder &b) { buildThreshold(b); }

void buildInferno(Builder &b) {
    buildThreshold(b);
    buildPlain(b);
    buildFleshPits(b);
    buildSoulForge(b);
    buildCathedral(b);
    buildOssuary(b);
    buildThrone(b);
}
