#include "levels/Objectives.h"
#include "levels/authored/Rooms.h"
#include "levels/rooms/CampaignRooms.h"
#include "levels/rooms/RoomArchitecture.h"
#include "game/Items.h"
#include "levels/Population.h"
#include "world/DetailFrame.h"

#include <format>
#include <random>

namespace {
// Furniture is authored in a wall frame with its back at depth zero.
// Keep each ensemble inside a 6.4 m frontage and a 3 m deep service strip.
void upperWall(Builder &b, const Frame &wall, float length, float y, int stage) {
    // The main duct or cornice follows the room outline, including the returns into an alcove.
    const bool masonry = levels::usesMasonry(stage);
    const bool timber = stage == levels::Foundry || stage == levels::Archive;
    const Finish body = timber ? Timber : masonry ? (stage == levels::Temple ? Sandstone : Basalt) : Gunmetal;
    b.box(body, wall.at(0, y, .21f), wall.size(length, masonry ? .49f : .32f, .42f));
    b.box(timber    ? Planks
          : masonry ? (stage == levels::Temple ? Gold : Iron)
                    : Slate,
          wall.at(0, y + .17f, .25f), wall.size(length, .1f, .52f));
    int spans = std::max(1, static_cast<int>(length / 5.2f));
    for (int i = 0; i < spans; ++i) {
        float x = length * ((i + .5f) / spans - .5f);
        if (masonry || timber) {
            b.box(body, wall.at(x, y - .38f, .18f), wall.size(.52f, .6f, .36f));
            b.box(body, wall.at(x, y - .73f, .12f), wall.size(.35f, .15f, .24f));
        } else {
            b.box(Iron, wall.at(x, y, .23f), wall.size(.14f, .46f, .47f));
        }
    }
}

void serviceBench(Builder &b, const Frame &f, unsigned variant) {
    switch (variant % 4) {
    case 0:
        desk(b, facing(f.at(-.65f, 0, .56f), f.n), Jade);
        rack(b, facing(f.at(1.38f, 0, .45f), f.n));
        if (currentLayout >= LayoutVersion::CastHouse) {
            // Eye-level cleanroom mirror above the desk + upper telemetry strip.
            b.box(Iron, f.at(-.65f, 1.62f, .08f), f.size(2.46f, 1.48f, .14f));
            b.box(Silver, f.at(-.65f, 1.62f, .16f), f.size(2.26f, 1.30f, .04f));
            b.box(Panel, f.at(-.65f, 2.68f, .09f), f.size(2.46f, .44f, .16f));
            for (int i = 0; i < 5; ++i)
                b.box(i % 2 ? Gunmetal : Jade, f.at(-1.45f + i * .4f, 2.68f, .19f), f.size(.24f, .22f, .06f));
        } else {
            b.box(Panel, f.at(-.65f, 2.45f, .09f), f.size(3.55f, .86f, .16f));
            for (int i = 0; i < 6; ++i)
                b.box(i % 3 ? Gunmetal : Jade, f.at(-1.85f + i * .47f, 2.45f, .19f), f.size(.28f, .34f, .06f));
        }
        break;
    case 1:
        container(b, f.at(0, 0, 1.32f), f.u.x != 0, variant & 4 ? Slate : Olive);
        break;
    case 2:
        for (float end : {-2.15f, 2.15f}) {
            b.box(Gunmetal, f.at(end, 1.4f, .74f), f.size(.18f, 2.8f, 1.45f), true);
            b.tube(Iron, f.at(end, .2f, .1f), f.at(-end, 2.6f, .1f), .045f, 5);
        }
        for (int row = 0; row < 2; ++row) {
            float y = .37f + 1.25f * row;
            b.box(Walkway, f.at(0, y, .74f), f.size(4.5f, .14f, 1.44f), true);
            for (int i = 0; i < 3 - row; ++i) {
                float x = -1.42f + i * 1.4f;
                b.box(i == row ? Slate : Olive, f.at(x, y + .47f, .75f), f.size(1.18f, .8f, 1.08f));
                b.box(Iron, f.at(x, y + .79f, 1.3f), f.size(1.19f, .08f, .045f));
            }
        }
        break;
    default:
        pipes(b, f, -2.95f, 2.95f, 2.35f, 3);
        for (float x : {-1.65f, 1.3f}) {
            b.box(Iron, f.at(x, .18f, .95f), f.size(1.48f, .36f, 1.65f), true);
            b.tube(Olive, f.at(x, .84f, .28f), f.at(x, .84f, 1.61f), .53f, 12);
            b.tube(Copper, f.at(x, .98f, .68f), f.at(x, 2.35f, .68f), .16f);
            b.tube(Copper, f.at(x, 2.35f, .68f), f.at(x, 2.35f, .24f), .16f);
            b.block(f.at(x - .53f, .36f, .28f), f.at(x + .53f, 1.38f, 1.61f));
        }
    }
}

void archiveShelf(Builder &b, const Frame &f, unsigned variant) {
    constexpr std::array binding{Crimson, Olive, Slate, Rust, Timber};
    b.box(Timber, f.at(0, 1.9f, .09f), f.size(5.5f, 3.8f, .16f));
    for (float x : {-2.69f, 0.f, 2.69f})
        b.box(Planks, f.at(x, 1.9f, .42f), f.size(.12f, 3.8f, .8f));
    for (int row = 0; row < 5; ++row) {
        float y = .2f + row * .72f;
        b.box(Planks, f.at(0, y, .42f), f.size(5.52f, .09f, .84f));
        for (int col = 0; col < 8; ++col) {
            unsigned style = variant + row * 3 + col * 7;
            if (style % 11 == 0)
                continue;
            float x = (col - 3.5f) * .65f, h = .46f + (style % 3) * .07f;
            b.box(binding[style % binding.size()], f.at(x, y + .05f + h * .5f, .49f), f.size(.52f, h, .55f));
            b.box(Gold, f.at(x, y + .17f, .774f), f.size(.29f, .035f, .015f));
        }
    }
    b.box(Timber, f.at(0, 3.84f, .43f), f.size(5.72f, .16f, .88f));
    b.block(f.at(-2.78f, 0, .02f), f.at(2.78f, 3.92f, .86f));
}

// A service gantry with a chain hoist and a motor on its maintenance bed.
void gantry(Builder &b, const Frame &f) {
    for (float x : {-2.6f, 2.6f}) {
        b.box(Iron, f.at(x, .12f, 1.4f), f.size(.96f, .24f, 2.4f), true);
        b.box(Rust, f.at(x, 2.17f, 1.4f), f.size(.3f, 4.f, .38f), true);
        for (float reach : {-.8f, .8f})
            b.tube(Gunmetal, f.at(x, .26f, 1.4f + reach), f.at(x, 1.5f, 1.4f), .085f, 5);
    }
    b.box(Stripe, f.at(0, 4.12f, 1.4f), f.size(5.85f, .36f, .55f));
    b.box(Iron, f.at(-.6f, 3.86f, 1.4f), f.size(.75f, .36f, .68f));
    for (float x : {-.75f, -.45f})
        b.tube(Black, f.at(x, 2.f, 1.4f), f.at(x, 3.76f, 1.4f), .034f, 5);
    b.box(Iron, f.at(-.6f, 1.98f, 1.4f), f.size(.4f, .18f, .13f));
    b.box(Gunmetal, f.at(-.6f, .35f, 1.4f), f.size(2.4f, .7f, 1.25f), true);
    b.tube(Copper, f.at(-1.48f, 1.05f, 1.4f), f.at(.28f, 1.05f, 1.4f), .46f, 12);
    for (float x : {-1.43f, -.95f, -.45f, .05f})
        b.tube(Iron, f.at(x, 1.05f, 1.4f), f.at(x + .09f, 1.05f, 1.4f), .51f, 12);
    b.block(f.at(-1.55f, .7f, .91f), f.at(.35f, 1.56f, 1.89f));
}

void island(Builder &b, const Frame &f, int stage, unsigned variant) {
    switch (stage) {
    case 1:
        if (variant % 2)
            foundryFixture(b, f, 1);
        else
            gantry(b, f);
        break;
    case 2:
    case 8:
        templeMonument(b, f, variant);
        break;
    case 3:
        glacierFixture(b, f, variant % 2);
        break;
    case 5:
        infernoFixture(b, f, variant);
        break;
    case 7:
        archiveIsland(b, f.at(0, 0, 1.5f), variant);
        break;
    case 4:
        if (variant % 2)
            orbitalFixture(b, f, 0);
        else
            serviceBench(b, f, 2);
        break;
    default:
        if (variant % 2)
            gantry(b, f);
        else
            serviceBench(b, f, 2);
    }
}

void reservoirFixture(Builder &b, const Frame &f, unsigned variant) {
    if (variant % 3 == 0) {
        serviceBench(b, f, 3);
        return;
    }
    if (variant % 3 == 1) {
        serviceBench(b, f, 0);
        return;
    }
    // A sight glass and two shut-off valves on a pressure manifold.
    for (float end : {-1.85f, 1.85f}) {
        b.tube(Copper, f.at(end, .05f, .52f), f.at(end, 3.8f, .52f), .23f);
        b.tube(Iron, f.at(end, 1.24f, .52f), f.at(end, 1.24f, 1.02f), .12f);
        b.tube(Rust, f.at(end, 1.24f, 1.02f), f.at(end, 1.24f, 1.12f), .36f, 10);
        b.block(f.at(end - .25f, 0, .26f), f.at(end + .25f, 3.8f, 1.14f));
    }
    b.tube(Copper, f.at(-1.85f, 3.65f, .52f), f.at(1.85f, 3.65f, .52f), .19f);
    b.box(Gunmetal, f.at(0, 1.85f, .25f), f.size(.9f, 3.3f, .48f), true);
    b.box(Glass, f.at(0, 1.85f, .52f), f.size(.56f, 3.f, .09f));
    b.box(Coolant, f.at(0, 1.3f, .58f), f.size(.32f, 1.75f, .035f));
}

void citadelFixture(Builder &b, const Frame &f, unsigned variant) {
    if (variant % 3 == 0) {
        templeMonument(b, f, variant);
        return;
    }
    for (float x : {-2.15f, 2.15f}) {
        b.box(Basalt, f.at(x, 2.6f, .52f), f.size(.88f, 5.2f, .98f), true);
        b.box(Iron, f.at(x, 3.82f, .54f), f.size(1.1f, .36f, 1.04f));
        b.box(Violet, f.at(x, 2.55f, 1.02f), f.size(.08f, 2.2f, .04f));
    }
    b.box(Iron, f.at(0, 4.85f, .5f), f.size(4.5f, .55f, .9f));
    if (variant % 3 == 1) {
        if (currentLayout >= LayoutVersion::CastHouse) {
            b.box(Crimson, f.at(0, 1.72f, .42f), f.size(2.28f, 2.94f, .08f));
            b.box(Iron, f.at(0, 1.66f, .47f), f.size(2.12f, 2.76f, .10f));
            b.box(Silver, f.at(0, 1.66f, .53f), f.size(1.92f, 2.56f, .04f));
        } else {
            b.box(Crimson, f.at(0, 3.02f, .45f), f.size(1.4f, 3.12f, .08f));
        }
    } else
        for (int i = -3; i <= 3; ++i)
            b.tube(Iron, f.at(i * .49f, .17f, .4f), f.at(i * .49f, 4.62f, .4f), .07f, 6);
}

void wallIncubatorBay(Builder &b, const Frame &f, int room, unsigned variant) {
    // Armoured containment cradle mounted flush against the wall + live Xenomorph incubator pod!
    b.box(Gunmetal, f.at(0, 2.05f, .14f), f.size(2.48f, 4.1f, .24f));
    for (float side : {-1.16f, 1.16f}) {
        b.box(Iron, f.at(side, 2.05f, .34f), f.size(.18f, 4.1f, .44f));
        b.box(Stripe, f.at(side, .24f, .57f), f.size(.18f, .32f, .04f));
    }
    const bool mature = ((room + variant) % 2) == 0;
    const auto code = std::format("X-{:02}", b.scene.pods.size() + 1);
    buildIncubatorPod(DetailFrame{b, facing(f.at(0, 0, 1.12f), f.n)}, mature, code, 2.18f, true);
}

using Fixture = void (*)(Builder &, const Frame &, unsigned);
constexpr std::array<Fixture, kLevels> fixtures{serviceBench,     foundryFixture, templeFixture,
                                                glacierFixture,   orbitalFixture, infernoFixture,
                                                reservoirFixture, archiveShelf,   citadelFixture};

// Each entry has a different silhouette within its level. Deal them without replacement
// so a stepped hall reads as a single installation with several different work areas.
struct HallFixture {
    Fixture build;
    unsigned variant;
};
void hoist(Builder &b, const Frame &f, unsigned) { gantry(b, f); }
void readingTable(Builder &b, const Frame &f, unsigned variant) { archiveIsland(b, f.at(0, 0, 1.5f), variant); }
using HallKit = std::array<HallFixture, 6>;
constexpr HallKit plant{{
    {hoist, 0}, {serviceBench, 1}, {serviceBench, 0}, {reservoirFixture, 2}, {serviceBench, 2}, {foundryFixture, 1}
}};
constexpr HallKit foundry{{
    {foundryFixture, 2}, {foundryFixture, 1}, {hoist, 0}, {serviceBench, 1}, {foundryFixture, 0}, {serviceBench, 2}
}};
constexpr HallKit sanctuary{{
    {templeMonument, 1}, {templeMonument, 0}, {templeFixture, 2}, {readingTable, 1}, {citadelFixture, 2}, {archiveShelf, 0}
}};
constexpr HallKit glacier{{
    {glacierFixture, 0}, {serviceBench, 1}, {hoist, 0}, {glacierFixture, 2}, {reservoirFixture, 2}, {serviceBench, 2}
}};
constexpr HallKit orbital{{
    {orbitalFixture, 0}, {serviceBench, 0}, {serviceBench, 1}, {reservoirFixture, 2}, {hoist, 0}, {serviceBench, 2}
}};
constexpr HallKit inferno{{
    {infernoFixture, 0}, {infernoFixture, 1}, {templeMonument, 1}, {citadelFixture, 2}, {templeMonument, 0}, {templeFixture, 2}
}};
constexpr HallKit archive{{
    {readingTable, 1}, {archiveShelf, 0}, {templeMonument, 1}, {templeFixture, 2}, {templeMonument, 0}, {citadelFixture, 2}
}};
constexpr std::array<HallKit, kLevels> hallKits{plant, foundry, sanctuary, glacier, orbital, inferno, plant, archive, sanctuary};

// The perimeter supports the floor installation. Full-size furnaces, pods and shrines
// belong to the floor kit, otherwise the wall directly behind one can repeat its silhouette.
void hallWallDetail(Builder &b, const Frame &f, const Palette &p, int stage, unsigned variant) {
    const bool masonry = levels::usesMasonry(stage);
    const bool library = stage == levels::Archive;
    const Finish frame = masonry ? p.trim : library ? Timber : Gunmetal;
    switch (variant % 3) {
    case 0:
        if (!masonry && !library) {
            pipes(b, f, -2.85f, 2.85f, 3.2f, 2);
            break;
        }
        // A lintel and a raised sill frame a shallow votive niche.
        for (float x : {-1.85f, 1.85f})
            b.box(frame, f.at(x, 2.35f, .22f), f.size(.22f, 1.95f, .42f));
        for (float y : {1.38f, 3.32f})
            b.box(frame, f.at(0, y, .26f), f.size(3.92f, .18f, .52f));
        b.box(p.lamp, f.at(0, 3.18f, .26f), f.size(.97f, .07f, .20f));
        break;
    case 1:
        if (currentLayout >= LayoutVersion::CastHouse) {
            // Full-body reflective wall mirror / scrying triptych centred on standing eye level (1.44 m above floor).
            b.box(frame, f.at(0, 1.44f, .11f), f.size(3.84f, 2.44f, .20f));
            b.box(Silver, f.at(0, 1.44f, .22f), f.size(3.56f, 2.18f, .045f));
            b.box(masonry || library ? p.trim : Iron, f.at(0, .26f, .24f), f.size(3.92f, .13f, .28f));
            b.box(masonry || library ? p.trim : Iron, f.at(0, 2.64f, .25f), f.size(3.92f, .14f, .30f));
            for (const float x : {-1.18f, 1.18f})
                b.box(masonry ? Gold : frame, f.at(x, 1.44f, .245f), f.size(.075f, 2.20f, .06f));
            b.box(p.lamp, f.at(0, 2.57f, .31f), f.size(2.4f, .045f, .10f));
        } else {
            b.box(frame, f.at(0, 2.55f, .12f), f.size(3.5f, 1.65f, .24f));
            for (int i = -3; i <= 3; ++i) {
                if (masonry || library)
                    b.box(p.trim, f.at(.40f * i, 2.55f, .28f), f.size(.12f, 1.27f, .12f));
                else
                    b.box(Black, f.at(0, 2.55f + .18f * i, .27f), f.size(3.16f, .09f, .10f));
            }
        }
        break;
    default:
        if (masonry || library) {
            b.box(frame, f.at(0, .34f, .65f), f.size(3.15f, .68f, 1.3f), true);
            b.box(library ? Planks : p.trim, f.at(0, .75f, .65f), f.size(3.45f, .16f, 1.45f), true);
        } else {
            b.box(Iron, f.at(0, 1.12f, .50f), f.size(2.5f, 2.24f, 1.f), true);
            for (float x : {-.61f, .61f}) {
                b.box(Slate, f.at(x, 1.13f, 1.04f), f.size(1.13f, 2.03f, .08f));
                b.box(p.lamp, f.at(x, 1.65f, 1.1f), f.size(.27f, .065f, .04f));
            }
        }
        break;
    }
}

bool available(const Builder &b, const Frame &f, std::size_t firstCollider, const std::vector<Vec3> &reserved) {
    const auto middle = f.at(0, 0, 1.52f), half = f.size(3.2f, 0, 1.49f);
    const auto lo = middle - half, hi = middle + half;
    const auto overlaps = [&](Vec3 p, float margin) {
        return p.x + margin > lo.x && p.x - margin < hi.x && p.z + margin > lo.z && p.z - margin < hi.z;
    };
    const float F = sectors[b.room].stairwell ? f.origin.y : sectors[b.room].base;
    for (const auto &box : std::span(b.scene.collision).subspan(firstCollider)) {
        if (box.lo.y < F + 2.85f && box.hi.y > F + .15f && box.hi.x > lo.x && box.lo.x < hi.x &&
            box.hi.z > lo.z && box.lo.z < hi.z)
            return false;
    }
    for (const auto &pool : b.scene.pools) {
        if (pool.room == b.room && pool.center.x + pool.w + .4f > lo.x && pool.center.x - pool.w - .4f < hi.x &&
            pool.center.z + pool.d + .4f > lo.z && pool.center.z - pool.d - .4f < hi.z)
            return false;
    }
    for (auto index : roomDoors[b.room]) {
        const auto &d = doors[index];
        // Include perpendicular doorways around corners as well as doors in this wall.
        if (overlaps({d.x, 0, d.z}, doorHalfWidth + 1.3f))
            return false;
    }
    return std::ranges::none_of(reserved, [&](Vec3 p) {
        return (currentLayout < LayoutVersion::Strongholds || p.y < F + 2.85f) && overlaps(p, 1.15f);
    });
}
// A shared service trench or stone inlay continues through the old partitions.
// Stop each strip at the junction plate so corners have no overlapping faces.
void connectHallFloor(Builder &b, const Sector &room) {
    const bool stone = levels::usesMasonry(room.level);
    const Finish edging = stone ? Copper : Iron;
    const auto plots = std::span(room.hallPlots).first(room.plots);
    for (const RoomRect &plot : plots) {
        const auto start = plot.centre() + Vec3{0, room.base, 0};
        b.box(edging, start + Vec3{0, .003f, 0}, {1.12f, .006f, 1.12f});
        b.box(stone ? Basalt : Walkway, start + Vec3{0, .008f, 0}, {.88f, .004f, .88f});
        for (const RoomRect &next : plots) {
            const bool east = next.x0 == plot.x1 && next.z0 == plot.z0;
            const bool south = next.z0 == plot.z1 && next.x0 == plot.x0;
            if (!east && !south)
                continue;
            const auto end = next.centre() + Vec3{0, room.base, 0};
            const float length = east ? end.x - start.x : end.z - start.z;
            const auto strip = facing((start + end) * .5f, east ? Vec3{0, 0, 1} : Vec3{1, 0, 0});
            b.box(edging, strip.at(0, .002f, 0), strip.size(length - 1.12f, .004f, .64f));
            b.box(stone ? Basalt : Walkway, strip.at(0, .005f, 0), strip.size(length - 1.12f, .002f, .5f));
            const int bays = static_cast<int>(length / 2.4f);
            for (int j = 1; j < bays; ++j)
                b.box(edging, strip.at(length * (float(j) / bays - .5f), .008f, 0), strip.size(.08f, .004f, .5f));
        }
    }
}

void furnishHallFloor(Builder &b, const Sector &s, const Palette &p, std::size_t firstCollider,
                      std::vector<Vec3> &reserved, std::mt19937 &random) {
    connectHallFloor(b, s);
    auto kit = hallKits[s.level];
    for (auto i = kit.size(); i > 1; --i)
        std::swap(kit[i - 1], kit[random() % i]);

    for (int i = 0; i < s.plots; ++i) {
        const auto &plot = s.hallPlots[i];
        const Vec3 centre = plot.centre() + Vec3{0, s.base, 0};
        const bool stronghold = currentLayout >= LayoutVersion::Strongholds;
        const bool stone = levels::usesMasonry(s.level);
        if (stronghold) {
            buildVault(b, plot, p, stone ? 2 : (b.room + i) % 2);
            if (hasUpperDeck(b.room, i))
                buildUpperDeck(b, upperDeck(b.room, plot, i), p, stone);
        }
        const float dx = (plot.x1 - plot.x0) * .22f, dz = (plot.z1 - plot.z0) * .24f;
        // The middle remains available for travel between doors. Face each installation
        // towards this aisle and try the other corners if a patrol or supply needs the spot.
        std::array<Vec3, 8> offsets{
            {{dx, 0, dz}, {-dx, 0, dz}, {dx, 0, -dz}, {-dx, 0, -dz}, {dx, 0, 0}, {-dx, 0, 0}, {0, 0, dz}, {0, 0, -dz}}};
        const auto start = random() % 4;
        unsigned placed = 0;
        for (unsigned j = 0; j < offsets.size(); ++j) {
            const auto offset = offsets[(start + j) % 4 + (j / 4) * 4];
            const Vec3 focal = centre + offset;
            const Vec3 normal = std::abs(offset.z) > .1f ? Vec3{0, 0, offset.z > 0 ? -1.f : 1.f}
                                                         : Vec3{offset.x > 0 ? -1.f : 1.f, 0, 0};
            const auto frame = facing(focal - normal * 1.5f, normal);
            if (!available(b, frame, firstCollider, reserved))
                continue;
            if (placed == 0) {
                kit[i].build(b, frame, kit[i].variant);
            } else if (placed == 1 && !hasUpperDeck(b.room, i)) {
                buildSpikeRotor(b, focal, stone);
            } else {
                const auto &support = kit[(s.plots + i + placed - 1) % kit.size()];
                support.build(b, frame, support.variant);
            }
            reserved.push_back(focal);
            if (placed == 0)
                hangingLamp(b, {focal.x, s.roof - 1.15f, focal.z}, s.roof, normal.z != 0, p.lamp, p.light * .68f);
            if (++placed >= (stronghold ? 3u : 1u))
                break;
        }
    }
}
} // namespace

void furnishStairwell(Builder &b, int room, const Palette &p, std::size_t firstCollider) {
    const auto &s = sectors[room];
    // Only the two outer wall strips. Leave the entire stair core and both approaches clear.
    unsigned variant = campaignSeed + unsigned(room);
    for (float y : {s.base, s.base + storeyPitch}) {
        for (Side side : {Side::xLo, Side::xHi}) {
            const auto wall = wallFrame(room, side);
            if (std::abs(wall.origin.x - s.centre().x) < 12.f)
                continue;
            const float offset = (variant & 1u) ? 6.7f : -6.7f;
            for (float z : {offset, -offset}) {
                const Frame f = facing(wall.at(z, y, 0), wall.n);
                if (!available(b, f, firstCollider, {}))
                    continue;
                serviceBench(b, f, variant);
                b.box(p.trim, f.at(0, 3.35f, .32f), f.size(3.3f, .16f, .64f));
                b.box(p.lamp, f.at(0, 3.26f, .41f), f.size(2.85f, .04f, .24f));
                b.light(f.at(0, 3.05f, 1.08f), p.light * .56f, .48f);
                break;
            }
            ++variant;
        }
    }
}

void furnishChamber(Builder &b, int room, Chamber type, const Palette &p, std::size_t firstCollider) {
    b.group(room);
    const auto &s = sectors[room];
    // Independent of the layout decision stream used by checkpoints.
    std::mt19937 random(campaignSeed ^ (0x9e3779b9u * (room + 1u)));
    std::vector<Vec3> reserved;
    if (s.compound()) {
        const auto join = s.join();
        for (float offset : {-1.f, 1.f}) {
            const auto crossing = join.centre() + join.normal() * offset + Vec3{0, s.base, 0};
            reserved.push_back(crossing);
            if (s.mainSection.x1 > s.mainSection.x0) {
                const Vec3 tangent = join.alongX ? Vec3{5, 0, 0} : Vec3{0, 0, 5};
                reserved.push_back(crossing + tangent);
                reserved.push_back(crossing - tangent);
            }
        }
    }
    reserved.append_range(plannedPickupSites[room]);
    for (std::size_t i = 0; i < plannedPatrols.size(); ++i)
        if (spawnRooms[i] == room) {
            reserved.push_back(plannedPatrols[i].post);
            reserved.push_back(plannedPatrols[i].beat);
        }
    for (const auto &prop : b.scene.props)
        if (s.contains(prop.base.x, prop.base.z) && std::abs(prop.base.y - s.base) < 3.5f)
            reserved.push_back(prop.base);
    if (type == Chamber::Ferry || type == Chamber::Loft) {
        const auto c = s.centre();
        for (float dx : {-8.f, -4.f, 0.f, 4.f, 8.f})
            reserved.push_back(c + Vec3{dx, s.base, -6.f});
    }

    const bool mergedHall = currentLayout >= LayoutVersion::HallInteriors && s.plots > 1;
    if (mergedHall) {
        // Reserve the entire short patrol, including the space between the two endpoints.
        for (std::size_t i = 0; i < plannedPatrols.size(); ++i)
            if (spawnRooms[i] == room)
                reserved.push_back((plannedPatrols[i].post + plannedPatrols[i].beat) * .5f);
        furnishHallFloor(b, s, p, firstCollider, reserved, random);
    }
    if (currentLayout >= LayoutVersion::Strongholds && !mergedHall && type != Chamber::Portal) {
        const auto plot = s.hall();
        if (plot.x1-plot.x0 >= 21.f && plot.z1-plot.z0 >= 15.f) {
            const bool stone = levels::usesMasonry(s.level);
            buildVault(b, plot, p, stone ? 2 : room % 2);
            if (currentLayout < LayoutVersion::Storeys && type == Chamber::Gallery && !s.compound())
                buildUpperDeck(b, upperDeck(room, plot, 0), p, stone);
        }
    }
    std::vector<Frame> candidates;
    s.perimeter([&](bool alongX, float plane, float from, float to, float inward) {
        float inner = plane + wallThickness * inward;
        float mid = (from + to) * .5f;
        const auto wall =
            alongX ? facing({mid, s.base, inner}, {0, 0, inward}) : facing({inner, s.base, mid}, {inward, 0, 0});
        if (currentLayout >= LayoutVersion::Strongholds)
            slopeWall(b, wall, to - from, s.roof, p, (room + s.level) % 2);
        if (to - from > 1.f)
            upperWall(b, wall, to - from - .55f, s.roof - s.base - .86f, s.level);
        // Split the actual wall at its doors before choosing any furniture centres.
        std::vector<float> openings;
        for (auto index : roomDoors[room]) {
            const auto &d = doors[index];
            float coordinate = alongX ? d.x : d.z;
            if (d.alongX == alongX && std::abs((alongX ? d.z : d.x) - plane) < .02f && coordinate >= from &&
                coordinate <= to)
                openings.push_back(coordinate);
        }
        std::ranges::sort(openings);
        const auto fit = [&](float a, float z) {
            float span = z - a;
            if (span < 6.8f)
                return;
            int count = 1 + static_cast<int>((span - 6.8f) / 10.f);
            float step = span / count;
            for (int i = 0; i < count; ++i) {
                float jitter = (static_cast<float>(random() % 101) / 100.f - .5f) * std::min(2.5f, step - 6.8f);
                const float along = a + (i + .5f) * step + jitter;
                candidates.push_back(alongX ? facing({along, s.base, inner}, wall.n)
                                            : facing({inner, s.base, along}, wall.n));
            }
        };
        float a = from + .6f;
        for (float door : openings) {
            fit(a, door - doorHalfWidth - 1.45f);
            a = door + doorHalfWidth + 1.45f;
        }
        fit(a, to - .6f);
    });
    // Shuffle before limiting density so small side bays get the same opportunity as long walls.
    for (auto i = candidates.size(); i > 1; --i)
        std::swap(candidates[i - 1], candidates[random() % i]);
    const unsigned limit = (s.compound() ? 9 : 7) + 4 * (s.plots - 1) + random() % 3;
    unsigned placed = 0;
    const auto firstWallProp = b.scene.props.size();
    const auto sequence = static_cast<unsigned>(random() % 12) + static_cast<unsigned>(type);
    // Give usable walls in the side bay first choice before spending the room's furniture budget.
    if (s.compound()) {
        const auto hall = s.hall();
        std::stable_partition(candidates.begin(), candidates.end(), [&](const Frame &f) {
            const auto inside = f.at(0, 0, 1.5f);
            return !hall.contains(inside.x, inside.z);
        });
    }
    std::array<int, 5> wallGroups{};
    for (const Frame &f : candidates) {
        if (!available(b, f, firstCollider, reserved))
            continue;
        if (mergedHall) {
            const auto inside = f.at(0, 0, 1.5f);
            const auto plots = std::span(s.hallPlots).first(s.plots);
            const auto plot =
                std::ranges::find_if(plots, [&](const RoomRect &r) { return r.contains(inside.x, inside.z); });
            if (plot == plots.end() ||
                wallGroups[plot - plots.begin()] >= (currentLayout >= LayoutVersion::Strongholds ? 4 : 2))
                continue;
            ++wallGroups[plot - plots.begin()];
        }
        // A store room favours shelving, a workshop favours a bench, and a machine
        // room favours plant; the remaining wall runs still vary between visits to different rooms.
        unsigned variant = sequence + placed;
        if (!mergedHall && placed % 3 == 0) {
            switch (type) {
            case Chamber::Workshop:
                variant = 0;
                break;
            case Chamber::Stacks:
                variant = 2;
                break;
            case Chamber::Machinery:
            case Chamber::Tanks:
                variant = 3;
                break;
            default:
                break;
            }
        }
        const Vec3 podLanding = f.at(0, 0, 3.35f);
        const bool placeWallPod = currentLayout >= LayoutVersion::CastHouse && type != Chamber::Portal &&
                                  b.scene.pods.size() < Scene::kMaxPods && s.roof - s.base >= 4.2f &&
                                  placed == 1 && ((room + s.level) % 2 == 0) &&
                                  s.contains(podLanding.x, podLanding.z, -.85f);
        if (placeWallPod)
            wallIncubatorBay(b, f, room, variant);
        else if (mergedHall)
            if (currentLayout >= LayoutVersion::Strongholds && placed % 3 == 1)
                fixtures[s.level](b, f, variant % 2);
            else
                hallWallDetail(b, f, p, s.level, variant);
        else if (s.level == levels::Archive && variant % 4 == 3)
            templeFixture(b, f, 2);
        else
            fixtures[s.level](b, f, variant);
        if (placed % 3 == 0) {
            const float y = std::min(4.6f, s.roof - s.base - .55f);
            b.box(p.trim, f.at(0, y, .32f), f.size(3.3f, .16f, .64f));
            b.box(p.lamp, f.at(0, y - .09f, .41f), f.size(2.85f, .04f, .24f));
            b.light(f.at(0, y - .3f, 1.08f), p.light * .56f, .48f);
        }
        if (++placed >= limit)
            break;
    }

    // Break up wide spans with freestanding work areas. Keep the centre line for combat
    // and leave all four sides of each work area accessible.
    if (type == Chamber::Portal || mergedHall)
        return;
    for (const auto &prop : std::span(b.scene.props).subspan(firstWallProp))
        reserved.push_back(prop.base);
    reserved.push_back(kArrivals[s.level].feet);
    const auto core = s.hall();
    const float w = core.x1 - core.x0, d = core.z1 - core.z0;
    std::array<Vec3, 8> stations{};
    for (unsigned i = 0; i < stations.size(); ++i)
        stations[i] = {core.x0 + w * (.18f + .21f * (i % 4)), s.base, core.z0 + d * (i < 4 ? .33f : .69f)};
    for (auto i = stations.size(); i > 1; --i)
        std::swap(stations[i - 1], stations[random() % i]);
    unsigned islands = 0;
    for (Vec3 centre : stations) {
        const Vec3 normal = random() % 2 ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
        const Frame f = facing(centre - normal * 1.5f, normal);
        if (!core.contains(centre.x, centre.z, -4.f) || !available(b, f, firstCollider, reserved))
            continue;
        unsigned variant = sequence + islands;
        if (islands == 0 && (s.level == levels::Base || s.level == levels::Foundry || s.level == levels::Reservoir)) {
            if (type == Chamber::Workshop)
                variant = s.level == levels::Foundry ? 0u : 1u;
            if (type == Chamber::Stacks)
                variant = s.level == levels::Foundry ? 1u : 0u;
        }
        if (currentLayout >= LayoutVersion::Strongholds && type == Chamber::Machinery && islands == 1)
            buildSpikeRotor(b, centre, levels::usesMasonry(s.level));
        else
            island(b, f, s.level, variant);
        reserved.push_back(centre);
        if (++islands == (w * d > 850.f ? 2u : 1u) + (currentLayout >= LayoutVersion::Strongholds ? 2u : 0u))
            break;
    }
}
