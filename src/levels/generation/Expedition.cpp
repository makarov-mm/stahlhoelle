#include "game/Items.h"
#include "game/ai/Garrison.h"
#include "levels/Objectives.h"
#include "levels/authored/FloorPlan.h"
#include "levels/generation/RattleCampaign.h"
#include "levels/rooms/CampaignRooms.h"

#include <random>
#include <vector>

namespace {
struct Entrance {
    int room;
    Vec3 direction;
};
constexpr std::array<Entrance, kLevels> entrances{{{sector::switchyard, {0, 0, -1}},
                                                   {sector::crusherHall, {1, 0, 0}},
                                                   {sector::offeringHall, {1, 0, 0}},
                                                   {sector::meltwaterLab, {-1, 0, 0}},
                                                   {sector::commsArray, {1, 0, 0}},
                                                   {sector::chainMill, {-1, 0, 0}},
                                                   {sector::gaugeHouse, {-1, 0, 0}},
                                                   {sector::coldStacks, {-1, 0, 0}},
                                                   {sector::ironChapel, {-1, 0, 0}}}};
constexpr std::array palettes{
    Palette{Walkway, Panel, Iron, Jade, {17, 18, 19}},     Palette{Cobble, Brick, Rust, Amber, {22, 14, 8}},
    Palette{Marble, Sandstone, Gold, Amber, {22, 18, 11}}, Palette{Snow, Ice, Iron, Arc, {10, 14, 19}},
    Palette{Walkway, Panel, Iron, Ivory, {18, 19, 23}},    Palette{Basalt, Flesh, Soot, Red, {25, 11, 8}},
    Palette{Tile, Panel, Copper, Jade, {12, 21, 19}},      Palette{Planks, Brick, Timber, Amber, {23, 19, 13}},
    Palette{Cobble, Basalt, Iron, Violet, {17, 14, 23}}};
constexpr std::array names{"WORKSHOP", "CROSS GALLERY", "FREIGHT LOFT", "VENTILATION",     "STRONGROOM",
                           "CISTERN",  "STACKS",        "WATCH HALL",   "WATER TREATMENT", "TRANSFER DOCK"};
std::array<Chamber, sector::authoredCount> chambers;
constexpr std::array<std::array<Kind, 3>, kLevels> inhabitants{{{Kind::Grunt, Kind::Dog, Kind::Grunt},
                                                                {Kind::Enforcer, Kind::Knight, Kind::Dog},
                                                                {Kind::Knight, Kind::Ogre, Kind::Zombie},
                                                                {Kind::Ogre, Kind::Fiend, Kind::Scrag},
                                                                {Kind::Fiend, Kind::HellKnight, Kind::Scrag},
                                                                {Kind::Ogre, Kind::Tarspawn, Kind::HellKnight},
                                                                {Kind::Fiend, Kind::Shalrath, Kind::Scrag},
                                                                {Kind::Shambler, Kind::Fiend, Kind::HellKnight},
                                                                {Kind::Shalrath, Kind::Shambler, Kind::HellKnight}}};
Door join(int a, int b, float stagger) {
    const auto &s = sectors[a], &t = sectors[b];
    // Choose the actual shared edge; unequal widths at the entrance are common.
    if (std::abs(s.x1 - t.x0) < .01f || std::abs(t.x1 - s.x0) < .01f)
        return {a, b, std::abs(s.x1 - t.x0) < .01f ? s.x1 : t.x1,
                .5f * (std::max(s.z0, t.z0) + std::min(s.z1, t.z1)) + stagger, false};
    return {a, b, .5f * (std::max(s.x0, t.x0) + std::min(s.x1, t.x1)) + stagger,
            std::abs(s.z1 - t.z0) < .01f ? s.z1 : t.z1, true};
}
} // namespace
void generateCampaign(unsigned seed, Difficulty skill, std::span<const unsigned> savedRolls, LayoutVersion version) {
    currentLayout = version;
    spawns.resize(originalRosterSize);
    sectors.assign(version >= LayoutVersion::Storeys    ? sector::count
                   : version >= LayoutVersion::Compound ? sector::groundCount
                                                        : sector::previousCount,
                   Sector{});
    doors.resize(layoutDoorCount(version));
    pickups.resize(version >= LayoutVersion::Branched ? 0 : pickupCapacity);
    kGoals = originalGoals;
    kLocks = originalLocks;
    if (version != LayoutVersion::Wings) {
        const auto made = rattle::generateCampaign(seed, savedRolls);
        if (made && !rattle::checking()) {
            campaignSeed = seed;
            rattle::applyCampaign(*made);
            plannedPatrols = spawns;
            indexCampaign(skill);
            return;
        }
        generateWholeCampaign(seed, skill, savedRolls);
        if (made)
            rattle::compareCampaign(*made);
        return;
    }
    campaignSeed = seed;
    difficulty = skill;
    std::mt19937 rng(seed);
    std::vector<unsigned> rolls;
    auto draw = [&](unsigned limit) {
        const unsigned raw = rolls.size() < savedRolls.size() ? savedRolls[rolls.size()] : static_cast<unsigned>(rng());
        rolls.push_back(raw);
        return raw % limit;
    };
    std::ranges::copy(authoredSectors, sectors.begin());
    std::ranges::copy(authoredDoors, doors.begin());
    std::ranges::copy(authoredSpawns, spawns.begin());
    std::ranges::copy(authoredPickups, pickups.begin());
    int first = sector::authoredCount;
    for (int stage = 0; stage < kLevels; ++stage) {
        const int count = static_cast<int>(std::ranges::count(authoredSectors, stage, &Sector::level));
        const auto [anchor, forward] = entrances[stage];
        const Vec3 right = {forward.z, 0, -forward.x};
        const auto &old = sectors[anchor];
        const float span = 24.f + float(draw(5)), half = span * .5f;
        const Vec3 mouth =
            old.centre() + forward * (forward.x != 0.f ? (old.x1 - old.x0) * .5f : (old.z1 - old.z0) * .5f);
        const float hand = draw(2) ? 1.f : -1.f;
        // Three connected rows with independently varying lengths give each wing its own outline.
        std::array<int, 3> rows{count / 3, count / 3, count - 2 * (count / 3)};
        for (int pass = 0; pass < 5; ++pass) {
            const auto from = draw(3), to = draw(3);
            if (rows[from] > 2) {
                --rows[from];
                ++rows[to];
            }
        }
        std::vector<int> tiles;
        for (int col = 0; col < std::ranges::max(rows); ++col)
            for (int row = 0; row < 3; ++row)
                if (col < rows[row])
                    tiles.push_back(col * 3 + row);
        const int pool = int(draw(count - 2)) + 2;
        const int ferry = pool == count - 2 ? count - 3 : count - 2;
        for (int cell = 0; cell < count; ++cell) {
            const int id = first + cell, ordinal = id - sector::authoredCount;
            const Vec3 c = mouth + forward * (span * float(tiles[cell] / 3) + half) +
                           right * (hand * span * float(tiles[cell] % 3 - 1));
            Chamber shape = static_cast<Chamber>(draw(8));
            if (cell == pool)
                shape = Chamber::Pool;
            if (cell == ferry)
                shape = Chamber::Ferry;
            chambers[ordinal] = shape;
            const auto label = shape == Chamber::Pool ? 8 : shape == Chamber::Ferry ? 9 : int(shape);
            sectors[id] = {names[label], c.x - half, c.x + half, c.z - half, c.z + half, 8.f + float(draw(5)), stage};
            const Vec3 floor = c + Vec3{0, floorY, 0};
            const Kind k = inhabitants[stage][draw(3)];
            spawns[authoredSpawns.size() + ordinal] = {k, floor + Vec3{2, 0, 2}, floor + Vec3{-2, 0, 2}};
            if (shape == Chamber::Pool) {
                spawns[authoredSpawns.size() + ordinal] = {Kind::Rotfish, floor + Vec3{-4, -1.f, -4},
                                                           floor + Vec3{0, -1.f, -2}};
                spawns[authoredSpawns.size() + sector::authoredCount + stage] = {
                    Kind::Rotfish, floor + Vec3{.5f, -1.f, -5}, floor + Vec3{-4.5f, -1.f, -1}};
            }
            const auto slot = authoredPickups.size() + ordinal * suppliesPerRoom;
            const Item ammo = stage >= levels::Reservoir && draw(3) == 0 ? Item::Cells
                              : stage >= levels::Glacier && draw(3) == 0 ? Item::Rockets
                              : stage >= levels::Foundry                 ? Item::Nails
                                                                         : Item::Shells;
            pickups[slot] = {Item::Shells, floor + Vec3{3, 0, -2}};
            pickups[slot + 1] = {ammo, floor + Vec3{-3, 0, 4}};
            pickups[slot + 2] = {Item::Health, floor + Vec3{5, 0, 4}};
            pickups[slot + 3] = {shape == Chamber::Ferry ? Item::Ward : Item::Armour,
                                 shape == Chamber::Ferry ? floor + Vec3{7, 3.15f, -6} : floor + Vec3{-4, 0, 2}};
        }
        // Randomized depth-first spanning tree. Place the key at its deepest reachable room.
        constexpr int entry = 1;
        auto door = doors.begin() + authoredDoors.size() + (first - sector::authoredCount);
        *door++ = join(anchor, first + entry, 0);
        std::vector<int> stack{entry}, depth(count, -1);
        depth[entry] = 0;
        int deepest = entry;
        while (!stack.empty()) {
            int at = stack.back();
            std::vector<int> next;
            for (int step : {-3, 3, -1, 1}) {
                const int tile = tiles[at] + step;
                const auto found = std::ranges::find(tiles, tile);
                const int to = static_cast<int>(found - tiles.begin());
                if (found != tiles.end() && (std::abs(step) == 3 || tiles[at] / 3 == tile / 3) && depth[to] < 0)
                    next.push_back(to);
            }
            if (next.empty()) {
                stack.pop_back();
                continue;
            }
            const int to = next[draw(static_cast<unsigned>(next.size()))];
            *door++ = join(first + at, first + to, float(int(draw(5)) - 2));
            depth[to] = depth[at] + 1;
            if (depth[to] > depth[deepest])
                deepest = to;
            stack.push_back(to);
        }
        for (std::size_t i = 0; i < authoredPickups.size(); ++i)
            if (authoredPickups[i].item == Item::Keycard && sectors[sectorAt(authoredPickups[i].at)].level == stage)
                pickups[i].at = sectors[first + deepest].centre() + Vec3{2, floorY, 5};
        first += count;
    }
    // Each landmark receives two additional supply positions on top of its authored pickups.
    for (int room = 0; room < sector::authoredCount; ++room) {
        const auto &s = sectors[room];
        const auto slot = authoredPickups.size() + sector::authoredCount * suppliesPerRoom + room * 2;
        for (int j = 0; j < 2; ++j) {
            const Vec3 at = {s.x0 + 3 + (s.x1 - s.x0 - 6) * float(draw(101)) * .01f, floorY,
                             s.z0 + 3 + (s.z1 - s.z0 - 6) * float(draw(101)) * .01f};
            pickups[slot + j] = {j == 0 ? Item::Shells : Item::Health, at};
        }
    }
    // Vary patrol assignments inside each landmark while retaining the encounter's threat and guard roles.
    for (int room = 0; room < sector::authoredCount; ++room) {
        std::vector<std::size_t> patrols;
        for (std::size_t i = 0; i < authoredSpawns.size(); ++i) {
            const auto &s = authoredSpawns[i];
            if (!s.portalGuard && s.kind != Kind::Rotfish && s.kind != Kind::OldOne && s.kind != Kind::Chthon &&
                sectorAt(s.post) == room)
                patrols.push_back(i);
        }
        for (std::size_t end = patrols.size(); end > 1; --end)
            std::swap(spawns[patrols[end - 1]].kind, spawns[patrols[draw(static_cast<unsigned>(end))]].kind);
    }
    campaignRolls = std::move(rolls);
    indexCampaign(skill);
}
const Palette &levelPalette(int stage) { return palettes[stage]; }
void indexCampaign(Difficulty skill) {
    neighbours.fill({});
    for (auto &list : roomDoors)
        list.clear();
    for (std::size_t id = 0; id < doors.size(); ++id) {
        const auto &door = doors[id];
        roomDoors[door.a].push_back(id);
        roomDoors[door.b].push_back(id);
        neighbours[door.a].set(door.b);
        neighbours[door.b].set(door.a);
    }
    spawnRooms.resize(spawns.size());
    std::ranges::transform(spawns, spawnRooms.begin(), [](const Spawn &s) { return sectorAt(s.post); });
    std::ranges::transform(pickups, pickupRooms.begin(), [](const Pickup &p) { return sectorAt(p.at); });
    // Furnishing uses the unadjusted positions even if the player has since changed floors.
    for (auto &sites : plannedPickupSites)
        sites.clear();
    for (std::size_t i = 0; i < pickups.size(); ++i)
        plannedPickupSites[pickupRooms[i]].push_back(pickups[i].at);
    for (auto &level : levelPatrols)
        level.clear();
    for (std::size_t i = 0; i < spawns.size(); ++i)
        levelPatrols[sectors[spawnRooms[i]].level].push_back(i);
    setDifficulty(skill);
}
void setDifficulty(Difficulty skill, const Scene *scene) {
    constexpr float kSupplyMargin = 1.65f;
    constexpr float kShellDamage = gunOf(Weapon::Shotgun).damage;
    constexpr int kMinimumShells = supplies[static_cast<std::size_t>(Ammo::Shells)].box;
    difficulty = skill;
    for (int stage = 0; stage < kLevels; ++stage) {
        float health = 0;
        int shells = 0;
        for (const auto i : levelPatrols[stage])
            health += std::ceil(patrolBreed(spawns[i]).health * enemyHealthScale() / kShellDamage) * kShellDamage;
        for (std::size_t i = 0; i < pickups.size(); ++i)
            if (pickups[i].item == Item::Shells && sectors[pickupRooms[i]].level == stage)
                ++shells;
        // A breached pod can reuse an already fallen patrol slot. Budget every possible
        // release so neither a manual breach nor late backtracking can exhaust the reserve.
        if (scene && scene->arenaLevel < 0)
            for (const auto &pod : scene->pods)
                if (sectors[pod.room].level == stage)
                    health += std::ceil(specimenProfile(pod.room, pod.mature).health / kShellDamage) * kShellDamage;
        const float needed = kSupplyMargin * health / (kShellDamage * float(std::max(shells, 1)));
        shellBox[stage] = std::max(kMinimumShells, static_cast<int>(std::ceil(needed)));
    }
}
void buildGeneratedRooms(Builder &b) {
    for (int i = sector::authoredCount; i < std::ssize(sectors); ++i)
        buildChamber(b, i, chambers[i - sector::authoredCount], palettes[sectors[i].level]);
}
