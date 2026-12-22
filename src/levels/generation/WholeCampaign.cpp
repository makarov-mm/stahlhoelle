#include "levels/Objectives.h"
#include "levels/generation/CampaignPlan.h"
#include "game/ai/Garrison.h"
#include "levels/rooms/RattleRooms.h"
#include "levels/rooms/RoomArchitecture.h"
#include "game/Items.h"
#include "levels/Population.h"

#include <random>
#include <stdexcept>

namespace campaign {
// The central landing on every exterior face must accommodate the door, its frame and the turn into the hall.
void shapeChamber(Sector &room, int variant, LayoutRandom &random) {
    const bool alcove = variant == 3;
    const float width = room.x1 - room.x0;
    const bool shaped = currentLayout >= LayoutVersion::Shaped;
    // At least six metres of common landing remain even where opposite cutouts meet.
    const float variation = static_cast<float>(random.draw(3));
    float depth = (alcove ? 5.f : 15.f) + variation;
    if (shaped)
        depth = std::min({width - 18.f, (width - 6.f) * .5f, width * (alcove ? .30f : .38f) + .5f * variation});
    else if (currentLayout == LayoutVersion::Compact)
        depth = std::min(width - 21.f, (alcove ? 3.5f : 6.f) + variation);
    const bool west = random.draw(2) != 0;
    const float middle = (room.z0 + room.z1) * .5f;
    const float reach = shaped ? (alcove ? 5.f : 3.25f) + .5f * random.draw(2)
                               : (variant < 2 ? 3.5f : 5.f) + random.draw(2);
    room.bay = {west ? room.x0 : room.x1 - depth, west ? room.x0 + depth : room.x1,
                variant == 0 ? room.z0 : middle - reach, variant == 1 ? room.z1 : middle + reach};
}

// The outer contour and the graph are independent. Shared grid lines keep both sides of each door flush.
static Plan planLevel(int stage, int firstExtra, LayoutRandom &random, std::size_t firstDoor, float minZ) {
    const auto [guard, exit] = encounters[stage];
    const int start = starts[stage];
    Plan plan{stage, start, -1, guard, exit};
    int originals = 0;
    for (int id = 0; id < sector::authoredCount; ++id)
        if (authoredSectors[id].level == stage) {
            ++originals;
            if (id != start && id != guard && id != exit)
                plan.interior.push_back(id);
        }
    for (int i = 0; i < originals; ++i)
        plan.interior.push_back(firstExtra + i);
    const bool compact = currentLayout >= LayoutVersion::Compact;
    const bool expanded = currentLayout >= LayoutVersion::Compound;
    if (expanded)
        for (int i = 0; i < sector::extraPerLevel; ++i)
            plan.interior.push_back(sector::previousCount + stage * sector::extraPerLevel + i);
    random.shuffle(plan.interior);
    const int foyer = plan.foyer = plan.interior.back();
    const auto &entry = sectors[start] = authoredSectors[start];
    const auto threshold =
        *std::ranges::find_if(authoredDoors, [&](const Door &d) { return d.a == start || d.b == start; });
    const bool shaped = currentLayout >= LayoutVersion::Shaped;
    const float lobbyWidth = shaped ? 32.f + random.draw(3) : (compact ? 23.f : 26.f) + random.draw(5);
    const float width = std::max(entry.x1 - entry.x0 + 4, lobbyWidth);
    const float height = shaped ? 21.f + random.draw(2) : (compact ? 23.f : 26.f) + random.draw(5);
    const float fx = threshold.x + (threshold.alongX ? 0 : width / 2);
    const float fz = threshold.z + (threshold.alongX ? height / 2 : 0);
    const auto &lobby = plan.place(foyer, fx, fz, width, height, 9, static_cast<Chamber>(random.draw(8)));
    plan.links.push_back({start, foyer, threshold.x, threshold.z, threshold.alongX, floorY});

    if (currentLayout >= LayoutVersion::Branched) {
        placeBranchRooms(plan, random, firstDoor, minZ);
        return plan;
    }
    const int gridCount = static_cast<int>(plan.interior.size()) - 1;
    constexpr int rows = 4;
    std::array<int, rows> lengths{};
    for (int i = 0; i < gridCount; ++i)
        ++lengths[i % rows];
    for (int i = 0; i < 8; ++i) {
        const int from = random.draw(rows), to = random.draw(rows);
        if (lengths[from] > 2) {
            --lengths[from];
            ++lengths[to];
        }
    }
    std::array<float, rows + 1> z{};
    for (int row = 0; row < rows; ++row)
        z[row + 1] = z[row] + (compact ? 22.f : 24.f) + random.draw(compact ? 4 : 5);
    const float shift = fz - (z[1] + z[2]) / 2;
    for (auto &v : z)
        v += shift;
    const int direction = threshold.alongX && random.draw(2) ? -1 : 1;
    float edge = direction > 0 ? lobby.x1 : lobby.x0;
    const int columns = std::ranges::max(lengths);
    std::vector<std::array<int, rows>> grid(columns);
    std::vector<std::pair<int, int>> edges;
    std::vector<int> features(gridCount);
    for (int i = 0; i < gridCount; ++i)
        features[i] = i + 1;
    random.shuffle(features);
    int index = 0;
    for (int col = 0; col < columns; ++col) {
        const float w = (compact ? 26.f : expanded ? 41.f : 24.f) + random.draw(compact ? 5 : 8);
        for (int row = 0; row < rows; ++row) {
            if (col >= lengths[row])
                continue;
            const int id = grid[col][row] = plan.interior[index++];
            auto style = static_cast<Chamber>(random.draw(8));
            // Distinct guaranteed slots, scattered by the initial shuffle and random row lengths.
            if (index == features[0]) {
                style = Chamber::Pool;
                plan.pool = id;
            }
            if (index == features[1]) {
                style = Chamber::Ferry;
                plan.ferry = id;
            }
            if (index == features[2]) {
                style = Chamber::Loft;
                plan.loft = id;
            }
            if (index == features[3])
                style = Chamber::Vault;
            plan.place(id, edge + direction * w / 2, (z[row] + z[row + 1]) / 2, w, z[row + 1] - z[row],
                       (compact ? 7.5f : 8.f) + random.draw(compact ? 3 : 5), style);
            if (expanded) {
                const auto rank = std::ranges::find(features, index) - features.begin();
                if (rank >= 4 && rank < 4 + (gridCount - 4) * 2 / 3)
                    shapeChamber(sectors[id], static_cast<int>(rank % 4), random);
            }
            if (col)
                edges.emplace_back(grid[col - 1][row], id);
            if (row && col < lengths[row - 1])
                edges.emplace_back(grid[col][row - 1], id);
        }
        edge += direction * w;
    }
    plan.link(foyer, grid[0][1], random);
    // Random spanning tree, followed by a small number of shortcuts between neighbouring rooms.
    random.shuffle(edges);
    std::array<int, sector::count> root{};
    for (int id : plan.interior)
        root[id] = id;
    const auto component = [&](int id) {
        while (root[id] != id)
            id = root[id];
        return id;
    };
    std::vector<std::pair<int, int>> shortcuts;
    for (auto [a, b] : edges) {
        int ra = component(a), rb = component(b);
        if (ra == rb)
            shortcuts.emplace_back(a, b);
        else {
            root[ra] = rb;
            plan.link(a, b, random);
        }
    }
    random.shuffle(shortcuts);
    for (int i = 0; i < (stage == levels::Base ? 2 : 1); ++i)
        plan.link(shortcuts[i].first, shortcuts[i].second, random);
    std::vector<int> ends;
    for (int row = 0; row < rows; ++row)
        if (lengths[row] == columns)
            ends.push_back(row);
    const int row = ends[random.draw(static_cast<int>(ends.size()))];
    const int last = grid.back()[row];
    const float endZ = (z[row] + z[row + 1]) / 2;
    const float guardWidth = 30.f + random.draw(5);
    plan.place(guard, edge + direction * guardWidth / 2, endZ, guardWidth, 28, 10, Chamber::Arena);
    edge += direction * guardWidth;
    plan.place(exit, edge + direction * 13, endZ, 26, 26, 10, Chamber::Portal);
    kLocks[stage].doors.reset();
    kLocks[stage].doors.set(firstDoor + plan.links.size());
    kLocks[stage].found = "KEY ACCEPTED - GUARD HALL UNLOCKED";
    plan.link(last, guard, random);
    plan.link(guard, exit, random);
    kGoals[stage] = sectors[exit].centre() + Vec3{0, floorY, 0};

    const auto fromStart = plan.distances(start), fromGate = plan.distances(guard);
    plan.key = *std::ranges::max_element(
        plan.interior, {}, [&](int id) { return std::min(fromStart[id], fromGate[id]) * 100 + fromStart[id]; });
    return plan;
}

// Use the original floor plan only to identify each authored encounter and supply roster.
template <class T, std::size_t N> consteval auto originalRooms(const std::array<T, N> &entries, Vec3 T::*position) {
    std::array<int, N> ids{};
    for (std::size_t i = 0; i < N; ++i) {
        const auto at = entries[i].*position;
        const auto found =
            std::ranges::find_if(authoredSectors, [&](const Sector &room) { return room.contains(at.x, at.z); });
        if (found == authoredSectors.end())
            throw "Original encounter outside the campaign";
        ids[i] = static_cast<int>(found - authoredSectors.begin());
    }
    return ids;
}
constexpr auto oldSpawnRooms = originalRooms(authoredSpawns, &Spawn::post);
constexpr auto oldPickupRooms = originalRooms(authoredPickups, &Pickup::at);

static void populate(const Plan &plan, int firstExtra, int extraCount, LayoutRandom &random) {
    auto rooms = plan.interior;
    random.shuffle(rooms);
    std::erase(rooms, plan.pool);
    if (currentLayout >= LayoutVersion::HallInteriors) {
        // Budget one patrol for each former room before assigning the remainder of the floor roster.
        std::vector<int> hallSlots;
        for (int id : rooms)
            if (sectors[id].plots > 1)
                hallSlots.insert(hallSlots.end(), sectors[id].plots, id);
        auto ordinary = rooms;
        std::erase_if(ordinary, [](int id) { return sectors[id].plots > 1; });
        hallSlots.append_range(ordinary);
        hallSlots.append_range(rooms);
        rooms = std::move(hallSlots);
    } else if (currentLayout >= LayoutVersion::Branched) {
        std::vector<int> halls;
        std::ranges::copy_if(rooms, std::back_inserter(halls), [](int id) { return sectors[id].plots > 1; });
        rooms.insert(rooms.begin(), halls.begin(), halls.end());
    }
    auto floor = [](int room) { return sectors[room].centre() + Vec3{0, sectors[room].base, 0}; };
    std::array<unsigned, sector::count> stationed{};
    constexpr std::array posts{Vec3{-2, 0, 1}, Vec3{3, 0, 3}, Vec3{-3, 0, -2},
                               Vec3{2, 0, -4}, Vec3{0, 0, 7}, Vec3{-8, 0, -1}};
    std::size_t next = 0;
    auto patrol = [&](Kind kind, int room, bool guard = false) {
        const unsigned n = stationed[room]++;
        const auto &s = sectors[room];
        if (currentLayout >= LayoutVersion::HallInteriors && s.plots > 1) {
            const auto &plot = s.hallPlots[n % s.plots];
            const auto centre = plot.centre() + Vec3{0, s.base, 0};
            const float hand = (room + n) % 2 ? 1.f : -1.f;
            const Vec3 flank = n < static_cast<unsigned>(s.plots) ? Vec3{-3, 0, hand * 2.5f} : Vec3{3, 0, -hand * 4.f};
            return Spawn{kind, centre + flank, centre + flank + Vec3{4, 0, hand}, guard};
        }
        const auto anchor = s.plots > 1 && n % 2 == 0 ? s.bay.centre() + Vec3{0, s.base, 0} : floor(room);
        const auto at = anchor + posts[n % posts.size()];
        return Spawn{kind, at, at + Vec3{1.5f, 0, 0}, guard};
    };
    std::vector<Kind> roster;
    for (std::size_t i = 0; i < authoredSpawns.size(); ++i) {
        const auto &old = authoredSpawns[i];
        if (authoredSectors[oldSpawnRooms[i]].level != plan.stage)
            continue;
        if (old.kind == Kind::Rotfish) {
            spawns[i] = old;
            continue;
        }
        if (old.portalGuard)
            spawns[i] = patrol(old.kind, plan.guard, true);
        else {
            spawns[i] = patrol(old.kind, rooms[next++ % rooms.size()]);
            if (old.kind != Kind::OldOne && old.kind != Kind::Chthon)
                roster.push_back(old.kind);
        }
    }
    const auto offset = authoredSpawns.size() + firstExtra - sector::authoredCount;
    for (int i = 1; i < extraCount; ++i)
        spawns[offset + i] = patrol(roster[random.draw(static_cast<int>(roster.size()))], rooms[next++ % rooms.size()]);
    const auto water = floor(plan.pool);
    spawns[offset] = {Kind::Rotfish, water + Vec3{-4, -1, -4}, water + Vec3{0, -1, -2}};
    spawns[authoredSpawns.size() + sector::authoredCount + plan.stage] = {Kind::Rotfish, water + Vec3{.5f, -1, -5},
                                                                          water + Vec3{-4.5f, -1, -1}};

    if (currentLayout >= LayoutVersion::Branched) {
        stockBranches(plan, random);
        return;
    }
    auto deposits = rooms;
    random.shuffle(deposits);
    next = 0;
    std::array<int, sector::count> occupied{};
    const auto drop = [&](int id) {
        const int n = occupied[id]++;
        return floor(id) + Vec3{float((n % 4) * 3 - 4), 0, float(5 - (n / 4 % 4) * 3)};
    };
    for (std::size_t i = 0; i < authoredPickups.size(); ++i) {
        const auto &old = authoredPickups[i];
        if (authoredSectors[oldPickupRooms[i]].level != plan.stage)
            continue;
        Vec3 at;
        if (old.item == Item::Keycard)
            at = drop(plan.key);
        else if (old.item == Item::Ward)
            at = floor(plan.ferry) + Vec3{7, 3.15f, -6};
        else if (old.item == Item::Shotgun && oldPickupRooms[i] == plan.start)
            at = old.at;
        else if (old.item == Item::Shotgun)
            at = drop(plan.foyer);
        else
            at = drop(deposits[next++ % deposits.size()]);
        pickups[i] = {old.item, at};
    }
    auto supplied = plan.interior;
    supplied.insert(supplied.end(), {plan.start, plan.guard, plan.exit});
    if (currentLayout >= LayoutVersion::Compound) {
        // Each room gets shells and one more supply. Share the rest of the level's budget across its branches.
        std::size_t slot = authoredPickups.size() + (firstExtra - sector::authoredCount) * 6;
        const auto end = slot + extraCount * 6;
        auto ammunition = [&] {
            if (plan.stage >= levels::Reservoir && random.draw(3) == 0)
                return Item::Cells;
            if (plan.stage >= levels::Glacier && random.draw(3) == 0)
                return Item::Rockets;
            return plan.stage > levels::Base ? Item::Nails : Item::Shells;
        };
        for (int room : supplied) {
            pickups[slot++] = {Item::Shells, drop(room)};
            const auto &s = sectors[room];
            const Vec3 at = s.compound() ? s.bay.centre() + Vec3{0, floorY, 0} : drop(room);
            pickups[slot++] = room == plan.loft ? Pickup{Item::Armour, floor(room) + Vec3{-5.5f, 3.15f, -6}}
                                                : Pickup{random.draw(2) ? Item::Health : ammunition(), at};
        }
        for (std::size_t i = 0; slot < end; ++i)
            pickups[slot++] = {ammunition(), drop(deposits[i % deposits.size()])};
        return;
    }
    for (int room : supplied) {
        const auto slot = authoredPickups.size() + 3 * room;
        const auto ammo = plan.stage >= levels::Reservoir && random.draw(3) == 0   ? Item::Cells
                          : plan.stage >= levels::Glacier && random.draw(3) == 0 ? Item::Rockets
                          : plan.stage >= levels::Foundry                        ? Item::Nails
                                                                   : Item::Shells;
        pickups[slot] = {Item::Shells, drop(room)};
        pickups[slot + 1] = {ammo, drop(room)};
        pickups[slot + 2] = {Item::Health, drop(room)};
        if (room == plan.loft)
            pickups[slot + 2] = {Item::Armour, floor(room) + Vec3{-5.5f, 3.15f, -6}};
    }
}
} // namespace campaign

using namespace campaign;

void generateWholeCampaign(unsigned seed, Difficulty skill, std::span<const unsigned> savedRolls) {
    LayoutRandom random(seed, savedRolls);
    campaignSeed = seed;
    int firstExtra = sector::authoredCount;
    std::size_t firstDoor = 0;
    float minZ = std::numeric_limits<float>::lowest();
    for (int stage = 0; stage < kLevels; ++stage) {
        const auto plan = planLevel(stage, firstExtra, random, firstDoor, minZ);
        if (currentLayout >= LayoutVersion::Branched) {
            for (int id : plan.interior)
                minZ = std::max(minZ, sectors[id].z1 + 3.f);
            if (currentLayout >= LayoutVersion::Storeys)
                for (int s = 0; s < sector::stairsPerLevel; ++s)
                    minZ = std::max(minZ, sectors[sector::groundCount + stage * sector::stairsPerLevel + s].z1 + 3.f);
            minZ = std::max({minZ, sectors[plan.guard].z1 + 3.f, sectors[plan.exit].z1 + 3.f});
        }
        const int count = static_cast<int>(std::ranges::count(authoredSectors, stage, &Sector::level));
        std::ranges::copy(plan.links, doors.begin() + firstDoor);
        populate(plan, firstExtra, count, random);
        firstExtra += count;
        firstDoor += plan.links.size();
    }
    if (firstDoor != doors.size())
        throw std::logic_error("Campaign door count mismatch");
    if (currentLayout >= LayoutVersion::Strongholds) {
        // Keep the stage's bestiary and its gate roster. Fish and bosses contribute
        // ordinary reinforcements elsewhere on the same floor.
        std::array<std::vector<std::size_t>, kLevels> patrols, shooters;
        for (std::size_t i = 0; i < originalRosterSize; ++i) {
            const auto &s = spawns[i];
            if (!s.portalGuard && s.kind != Kind::Rotfish && s.kind != Kind::Chthon && s.kind != Kind::OldOne) {
                const int stage = sectors[sectorAt(s.post)].level;
                patrols[stage].push_back(i);
                if (breedOf(s.kind).strike != Strike::Bite)
                    shooters[stage].push_back(i);
            }
        }
        spawns.reserve(2 * originalRosterSize);
        std::array<int, kLevels> stairPosts{};
        for (std::size_t i = 0; i < originalRosterSize; ++i) {
            auto source = spawns[i];
            int id = sectorAt(source.post);
            const auto &pool = patrols[sectors[id].level];
            if (source.portalGuard || source.kind == Kind::Rotfish || source.kind == Kind::Chthon ||
                source.kind == Kind::OldOne) {
                source = spawns[pool[(i + seed) % pool.size()]];
                id = sectorAt(source.post);
            }
            const auto &room = sectors[id];
            // Reuse ordinary reinforcements without moving guards or changing the saved roster.
            auto &post = stairPosts[room.level];
            if (currentLayout >= LayoutVersion::StairPatrols && post < 2 * sector::stairsPerLevel) {
                const int stair = sector::groundCount + room.level * sector::stairsPerLevel + post / 2;
                const auto &hall = sectors[stair];
                const bool upper = post % 2 != 0;
                const unsigned pattern = seed + unsigned(stair);
                const bool crawler = upper == bool(pattern & 1u);
                const float side = upper == bool(pattern & 2u) ? 7.5f : -7.5f;
                const Vec3 at = hall.centre() + Vec3{side, hall.base + (upper ? storeyPitch : 0.f), -3.f};
                const auto &ranged = shooters[room.level];
                const auto &roster = ranged.empty() ? pool : ranged;
                const auto kind = crawler ? Kind::Dog : spawns[roster[pattern % roster.size()]].kind;
                spawns.push_back({kind, at, at + Vec3{0, 0, 6}, false, crawler});
                ++post;
                continue;
            }
            Vec3 at = source.post + Vec3{2.8f, 0, -1.8f}, beat = at + Vec3{-1.6f, 0, 1.8f};
            for (int j = 0; room.plots > 1 && j < room.plots; ++j) {
                if (!room.hallPlots[j].contains(source.post.x, source.post.z) || !hasUpperDeck(id, j))
                    continue;
                const auto g = upperDeck(id, room.hallPlots[j], j);
                const float along =
                    std::lerp(UpperDeck::steps * UpperDeck::tread + 1.3f, g.length - 1.6f, .15f + .17f * float(i % 5));
                at = g.at(along, UpperDeck::steps * UpperDeck::rise);
                beat = at + Vec3{g.hand * 1.35f, 0, 0};
                break;
            }
            if (!room.contains(at.x, at.z, -1.15f) || !room.contains(beat.x, beat.z, -1.15f)) {
                at = room.centre() + Vec3{1, room.base, -1};
                beat = at + Vec3{2, 0, 0};
            }
            const auto &ranged = shooters[room.level];
            const auto &roster = at.y > room.base + 2 && !ranged.empty() ? ranged : pool;
            spawns.push_back({spawns[roster[(i * 7u + seed) % roster.size()]].kind, at, beat});
        }
    }
    plannedPatrols = spawns;
    campaignRolls = std::move(random.rolls);
    indexCampaign(skill);
}

namespace {
// Most rooms follow their style. The others have a mechanism or an exhibit of their own.
enum class Author { Style, Entrance, CastingFloor, SidePump, PumpHall };

Author authorOf(int id, int arenaLevel) {
    const Sector &s = sectors[id];
    constexpr int reservoirStart = starts[levels::Reservoir];
    if (s.stairwell)
        return Author::Style;
    if (s.level < levels::Reservoir && id == starts[s.level])
        return Author::Entrance;
    if (id == encounters[levels::Foundry].chamber && currentLayout >= LayoutVersion::CastHouse && arenaLevel < 0)
        return Author::CastingFloor;
    if (currentLayout < LayoutVersion::Pumpworks || s.level != levels::Reservoir)
        return Author::Style;
    if (id == reservoirStart)
        return arenaLevel == levels::Reservoir ? Author::SidePump : Author::Style;
    return neighbours[reservoirStart].test(id) ? Author::PumpHall : Author::Style;
}

void buildSidePump(Builder &b, int id) {
    b.group(id);
    entranceShell(b, id, BasinTile, false, {Panel, Gunmetal, Copper});
    dressReservoirRoom(b, id);
    plaque(b, "SIDE PUMP", wallFrame(id, Side::zHi), 0, sectors[id].roof - 1, .10f);
}

void buildStyledRoom(Builder &b, int id) {
    const auto stage = sectors[id].level;
    const auto firstCollider = b.scene.collision.size();
    if (sectors[id].stairwell) {
        buildStairwell(b, id, levelPalette(stage));
        if (currentLayout >= LayoutVersion::StairPatrols)
            furnishStairwell(b, id, levelPalette(stage), firstCollider);
        return;
    }
    const auto style = styles[id];
    buildChamber(b, id, style, levelPalette(stage));
    using DressRoom = void (*)(Builder &, int);
    constexpr std::array<DressRoom, kLevels> dressing{
        nullptr,          dressFoundryRoom,   dressTempleRoom,  dressGlacierRoom, dressOrbitalRoom,
        dressInfernoRoom, dressReservoirRoom, dressArchiveRoom, dressCitadelRoom};
    if (dressing[stage] && id != starts[stage] &&
        (currentLayout < LayoutVersion::HallInteriors || sectors[id].plots == 1) &&
        (style == Chamber::Arena || style == Chamber::Portal || style == Chamber::Machinery)) {
        b.group(id);
        dressing[stage](b, id);
    }
    if (currentLayout >= LayoutVersion::Furnished)
        furnishChamber(b, id, style, levelPalette(stage), firstCollider);
}
} // namespace

void buildWholeCampaign(Builder &b) {
    buildIntake(b);
    buildFoundryEntrance(b);
    buildTempleEntrance(b);
    buildGlacierEntrance(b);
    buildOrbitalEntrance(b);
    buildInfernoEntrance(b);
    const int arenaLevel = b.scene.arenaLevel;
    styles[starts[levels::Reservoir]] = Chamber::Gallery;
    styles[starts[levels::Archive]] = Chamber::Workshop;
    styles[starts[levels::Citadel]] = Chamber::Arena;
    std::vector<int> styled, decorated;
    for (int id = 0; id < std::ssize(sectors); ++id) {
        if (authorOf(id, arenaLevel) == Author::Style)
            styled.push_back(id);
        if (!sectors[id].stairwell && id != sector::intake)
            decorated.push_back(id);
    }
    const auto furniture = rattle::RoomPlans::furniture(b, styled);
    for (int id = 0; id < std::ssize(sectors); ++id) {
        switch (authorOf(id, arenaLevel)) {
        case Author::Style:
            furniture.build(b, id, buildStyledRoom);
            break;
        case Author::Entrance:
            break; // built above
        case Author::CastingFloor:
            buildCastingFloor(b, id);
            break;
        case Author::SidePump:
            buildSidePump(b, id);
            break;
        case Author::PumpHall:
            buildPumpHall(b, id, arenaLevel == levels::Reservoir);
            break;
        }
    }
    const auto reliefs = rattle::RoomPlans::reliefs(b, decorated);
    for (const int id : decorated)
        reliefs.build(b, id, [](Builder &to, int room) {
            dressArchitecture(to, room, room == starts[sectors[room].level]);
        });
}
