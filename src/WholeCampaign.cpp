#include "CampaignRooms.h"
#include "Items.h"
#include "Population.h"

#include <random>
#include <stdexcept>

namespace {
constexpr std::array starts{sector::intake,    sector::cellar,   sector::antechamber, sector::landing, sector::airlock,
                            sector::threshold, sector::spillway, sector::receiving,   sector::breach};
constexpr std::array names{"WORKSHOP", "CROSS GALLERY", "FREIGHT LOFT", "VENTILATION",     "STRONGROOM",   "CISTERN",
                           "STACKS",   "WATCH HALL",    "PORTAL",       "WATER TREATMENT", "TRANSFER DOCK"};
std::array<Chamber, sector::count> styles;

class LayoutRandom {
    std::mt19937 engine_;
    std::span<const unsigned> saved_;

  public:
    std::vector<unsigned> rolls;
    LayoutRandom(unsigned seed, std::span<const unsigned> saved) : engine_(seed), saved_(saved) {}
    int draw(int count) {
        const auto generated = engine_();
        const unsigned value = rolls.size() < saved_.size() ? saved_[rolls.size()] : generated;
        rolls.push_back(value);
        return static_cast<int>(value % count);
    }
    template <class Range> void shuffle(Range &range) {
        for (int end = static_cast<int>(range.size()); end > 1; --end)
            std::swap(range[end - 1], range[draw(end)]);
    }
};

struct Plan {
    int stage, start, foyer, guard, exit, key{}, pool{}, ferry{}, loft{};
    std::vector<int> interior;
    std::vector<Door> links;
    const Sector &place(int id, float x, float z, float w, float h, float roof, Chamber style) {
        styles[id] = style;
        const auto label = (id == exit || id == guard) ? authoredSectors[id].name : names[static_cast<int>(style)];
        return sectors[id] = {label, x - w / 2, x + w / 2, z - h / 2, z + h / 2, roof, stage};
    }
    void link(int a, int b, LayoutRandom &random) {
        const auto &s = sectors[a], &t = sectors[b];
        const float offset = float(random.draw(7) - 3);
        const auto centreOfOpening = [&](float lo, float hi) {
            // Reserve both jambs on the common face, even when two offset arms meet.
            constexpr float jamb = doorHalfWidth + .8f;
            if (hi - lo < 2 * jamb)
                throw std::logic_error("No shared wall wide enough for a door");
            return std::clamp((lo + hi) * .5f + offset, lo + jamb, hi - jamb);
        };
        if (std::abs(s.x1 - t.x0) < .01f || std::abs(t.x1 - s.x0) < .01f) {
            const float plane = std::min(s.x1, t.x1);
            const auto face = [&](const Sector &room) {
                if (room.compound() && (std::abs(room.bay.x0 - plane) < .01f || std::abs(room.bay.x1 - plane) < .01f))
                    return room.bay;
                return room.hall();
            };
            const auto left = face(s), right = face(t);
            const float z = centreOfOpening(std::max(left.z0, right.z0), std::min(left.z1, right.z1));
            links.push_back({a, b, plane, z, false});
        } else {
            const auto first = s.hall(), second = t.hall();
            const float x = centreOfOpening(std::max(first.x0, second.x0), std::min(first.x1, second.x1));
            links.push_back({a, b, x, std::min(s.z1, t.z1), true});
        }
    }
    auto distances(int from) const {
        std::array<int, sector::count> distance;
        distance.fill(-1);
        std::vector queue{from};
        distance[from] = 0;
        for (std::size_t i = 0; i < queue.size(); ++i)
            for (const auto &d : links) {
                const int next = d.a == queue[i] ? d.b : d.b == queue[i] ? d.a : -1;
                if (next >= 0 && distance[next] < 0) {
                    distance[next] = distance[queue[i]] + 1;
                    queue.push_back(next);
                }
            }
        return distance;
    }
};

// The central landing on every exterior face must accommodate the door, its frame and the turn into the hall.
void shapeChamber(Sector &room, int variant, LayoutRandom &random) {
    const bool alcove = variant == 3;
    const float depth = (alcove ? 5.f : 15.f) + random.draw(3);
    const bool west = random.draw(2) != 0;
    const float middle = (room.z0 + room.z1) * .5f;
    const float reach = (variant < 2 ? 3.5f : 5.f) + random.draw(2);
    room.bay = {west ? room.x0 : room.x1 - depth, west ? room.x0 + depth : room.x1,
                variant == 0 ? room.z0 : middle - reach, variant == 1 ? room.z1 : middle + reach};
}

// The outer contour and the graph are independent. Shared grid lines keep both sides of each door flush.
Plan planLevel(int stage, int firstExtra, LayoutRandom &random, std::size_t firstDoor) {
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
    const bool expanded = currentLayout == LayoutVersion::Compound;
    if (expanded)
        for (int i = 0; i < sector::extraPerLevel; ++i)
            plan.interior.push_back(sector::previousCount + stage * sector::extraPerLevel + i);
    random.shuffle(plan.interior);
    const int foyer = plan.foyer = plan.interior.back();
    const auto &entry = sectors[start] = authoredSectors[start];
    const auto threshold =
        *std::ranges::find_if(authoredDoors, [&](const Door &d) { return d.a == start || d.b == start; });
    const float width = std::max(entry.x1 - entry.x0 + 4, 26.f + random.draw(5));
    const float height = 26.f + random.draw(5);
    const float fx = threshold.x + (threshold.alongX ? 0 : width / 2);
    const float fz = threshold.z + (threshold.alongX ? height / 2 : 0);
    const auto &lobby = plan.place(foyer, fx, fz, width, height, 9, static_cast<Chamber>(random.draw(8)));
    plan.links.push_back({start, foyer, threshold.x, threshold.z, threshold.alongX});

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
        z[row + 1] = z[row] + 24.f + random.draw(5);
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
        const float w = (expanded ? 41.f : 24.f) + random.draw(8);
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
                       8.f + random.draw(5), style);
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
    for (int i = 0; i < (stage == 0 ? 2 : 1); ++i)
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

void populate(const Plan &plan, int firstExtra, int extraCount, LayoutRandom &random) {
    auto rooms = plan.interior;
    random.shuffle(rooms);
    std::erase(rooms, plan.pool);
    auto floor = [](int room) { return sectors[room].centre() + Vec3{0, floorY, 0}; };
    std::array<unsigned, sector::count> stationed{};
    constexpr std::array posts{Vec3{-2, 0, 1}, Vec3{3, 0, 3}, Vec3{-3, 0, -2},
                               Vec3{2, 0, -4}, Vec3{0, 0, 7}, Vec3{-8, 0, -1}};
    std::size_t next = 0;
    auto patrol = [&](Kind kind, int room, bool guard = false) {
        const auto at = floor(room) + posts[stationed[room]++ % posts.size()];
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
    if (currentLayout == LayoutVersion::Compound) {
        // Each room gets shells and one more supply. Share the rest of the level's budget across its branches.
        std::size_t slot = authoredPickups.size() + (firstExtra - sector::authoredCount) * 6;
        const auto end = slot + extraCount * 6;
        auto ammunition = [&] {
            if (plan.stage >= 6 && random.draw(3) == 0)
                return Item::Cells;
            if (plan.stage >= 3 && random.draw(3) == 0)
                return Item::Rockets;
            return plan.stage > 0 ? Item::Nails : Item::Shells;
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
        const auto ammo = plan.stage >= 6 && random.draw(3) == 0   ? Item::Cells
                          : plan.stage >= 3 && random.draw(3) == 0 ? Item::Rockets
                          : plan.stage >= 1                        ? Item::Nails
                                                                   : Item::Shells;
        pickups[slot] = {Item::Shells, drop(room)};
        pickups[slot + 1] = {ammo, drop(room)};
        pickups[slot + 2] = {Item::Health, drop(room)};
        if (room == plan.loft)
            pickups[slot + 2] = {Item::Armour, floor(room) + Vec3{-5.5f, 3.15f, -6}};
    }
}
} // namespace

void generateWholeCampaign(unsigned seed, Difficulty skill, std::span<const unsigned> savedRolls) {
    LayoutRandom random(seed, savedRolls);
    campaignSeed = seed;
    int firstExtra = sector::authoredCount;
    std::size_t firstDoor = 0;
    for (int stage = 0; stage < kLevels; ++stage) {
        const auto plan = planLevel(stage, firstExtra, random, firstDoor);
        const int count = static_cast<int>(std::ranges::count(authoredSectors, stage, &Sector::level));
        std::ranges::copy(plan.links, doors.begin() + firstDoor);
        populate(plan, firstExtra, count, random);
        firstExtra += count;
        firstDoor += plan.links.size();
    }
    if (firstDoor != doors.size())
        throw std::logic_error("Campaign door count mismatch");
    campaignRolls = std::move(random.rolls);
    indexCampaign(skill);
}

void buildWholeCampaign(Builder &b) {
    buildIntake(b);
    buildFoundryEntrance(b);
    buildTempleEntrance(b);
    buildGlacierEntrance(b);
    buildOrbitalEntrance(b);
    buildInfernoEntrance(b);
    styles[starts[6]] = Chamber::Gallery;
    styles[starts[7]] = Chamber::Workshop;
    styles[starts[8]] = Chamber::Arena;
    for (int id = 0; id < std::ssize(sectors); ++id) {
        const auto stage = sectors[id].level;
        if (stage < 6 && id == starts[stage])
            continue;
        const auto style = styles[id];
        buildChamber(b, id, style, levelPalette(stage));
        using DressRoom = void (*)(Builder &, int);
        constexpr std::array<DressRoom, kLevels> dressing{
            nullptr,          dressFoundryRoom,   dressTempleRoom,  dressGlacierRoom, dressOrbitalRoom,
            dressInfernoRoom, dressReservoirRoom, dressArchiveRoom, dressCitadelRoom};
        if (dressing[stage] && id != starts[stage] &&
            (style == Chamber::Arena || style == Chamber::Portal || style == Chamber::Machinery)) {
            b.group(id);
            dressing[stage](b, id);
        }
    }
}
