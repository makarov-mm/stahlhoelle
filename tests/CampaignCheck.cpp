#include "CampaignCheck.h"
#include "../src/Checkpoint.h"
#include "../src/Navigation.h"
#include "../src/Player.h"
#include "../src/Scene.h"
#include "../src/Station.h"
#include <chrono>
#include <fstream>

#include "../src/Hud.h"
#include <algorithm>
#include <format>
#include <print>
#include <ranges>
#include <stdexcept>
#include <tuple>

namespace {
void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}
struct TestSlot {
    std::filesystem::path dir =
        std::filesystem::temp_directory_path() /
        std::format("Verhaengnis-check-{}", std::chrono::steady_clock::now().time_since_epoch().count());
    TestSlot() { require(std::filesystem::create_directory(dir), "Cannot create isolated test slot"); }
    ~TestSlot() {
        std::error_code ec;
        for (const auto file : {"base.sav", "base.sav.bak", "base.sav.tmp", "base.lock"})
            std::filesystem::remove(dir / file, ec);
        std::filesystem::remove(dir, ec);
    }
};
// Count reachable rooms on the generated graph, including all optional branches.
SectorSet explore(int from, const DoorSet &closed) {
    SectorSet seen;
    seen.set(from);
    std::vector queue{from};
    for (std::size_t n = 0; n < queue.size(); ++n) {
        const int room = queue[n];
        for (auto index : roomDoors[room]) {
            if (closed[index])
                continue;
            const auto &d = doors[index];
            const int next = d.a == room ? d.b : d.a;
            if (!seen[next]) {
                seen.set(next);
                queue.push_back(next);
            }
        }
    }
    return seen;
}

using Connections = std::vector<std::pair<int, int>>;
auto checkPlan() {
    std::array<Connections, kLevels> connections;
    // Number rooms by physical location so a mere reshuffle of IDs cannot pass the diversity test.
    std::array<int, sector::count> order{}, rank{};
    for (int id = 0; id < sector::count; ++id)
        order[id] = id;
    std::ranges::sort(order, {}, [](int id) {
        const auto &s = sectors[id];
        return std::tuple{s.level, s.x0, s.z0};
    });
    for (int i = 0; i < sector::count; ++i)
        rank[order[i]] = i;
    for (const auto &d : doors) {
        const auto &a = sectors[d.a], &b = sectors[d.b];
        const Vec3 at{d.x, 0, d.z};
        const Vec3 normal = d.alongX ? Vec3{0, 0, .1f} : Vec3{.1f, 0, 0};
        const auto left = sectorAt(at - normal), right = sectorAt(at + normal);
        require(a.level == b.level && ((left == d.a && right == d.b) || (left == d.b && right == d.a)),
                "Door does not join the two rooms on its faces");
        const Vec3 jamb = d.alongX ? Vec3{doorHalfWidth, 0, 0} : Vec3{0, 0, doorHalfWidth};
        for (float sign : {-1.f, 1.f}) {
            const auto corner = at + jamb * sign;
            require(a.contains(corner.x, corner.z, .01f) && b.contains(corner.x, corner.z, .01f),
                    "Door frame extends into a missing room corner");
        }
        connections[a.level].emplace_back(std::min(rank[d.a], rank[d.b]), std::max(rank[d.a], rank[d.b]));
    }
    for (std::size_t i = 0; i < sectors.size(); ++i)
        for (const auto &b : std::span(sectors).subspan(i + 1)) {
            const auto &a = sectors[i];
            require(std::min(a.x1, b.x1) - std::max(a.x0, b.x0) < .01f ||
                        std::min(a.z1, b.z1) - std::max(a.z0, b.z0) < .01f,
                    "Overlapping campaign rooms");
        }
    for (int stage = 0; stage < kLevels; ++stage) {
        auto &edges = connections[stage];
        std::ranges::sort(edges);
        require(std::ranges::adjacent_find(edges) == edges.end(), "Repeated doorway");
        const int start = sectorAt(kArrivals[stage].feet);
        const auto [guard, exit] = encounters[stage];
        const auto all = explore(start, {}), beforeKey = explore(start, kLocks[stage].doors);
        require(all.count() == static_cast<std::size_t>(std::ranges::count(sectors, stage, &Sector::level)) &&
                    all.count() == beforeKey.count() + 2 && !beforeKey[guard] && !beforeKey[exit] &&
                    sectorAt(kGoals[stage]) == exit && neighbours[exit].count() == 1 && neighbours[exit][guard],
                "Disconnected rooms or a route around the portal guard");
        int keys = 0;
        for (std::size_t i = 0; i < pickups.size(); ++i)
            if (pickups[i].item == Item::Keycard && sectors[pickupRooms[i]].level == stage) {
                require(beforeKey[pickupRooms[i]] && pickupRooms[i] != start, "Key behind its own lock");
                ++keys;
            }
        require(keys == 1, "Expected one reachable key per level");
    }
    return connections;
}
void checkCompoundRooms(const Scene &scene) {
    std::array<int, kLevels> tested{};
    for (int id = 0; id < std::ssize(sectors); ++id) {
        const auto &s = sectors[id];
        if (!s.compound())
            continue;
        ++tested[s.level];
        const auto hall = s.hall();
        const auto middle = s.bay.centre() + Vec3{0, floorY, 0};
        const auto seam = Vec3{s.bay.x0 == s.x0 ? hall.x0 : hall.x1, floorY, middle.z};
        require(sectorAt(middle) == id && sectorAt(s.centre()) == id && s.contains(seam.x, seam.z, -.4f),
                "A bay changed the logical room at its join");
        const float gapZ = s.bay.z0 > s.z0 ? (s.z0 + s.bay.z0) * .5f : (s.z1 + s.bay.z1) * .5f;
        require(!s.contains(middle.x, gapZ), "Missing room corner still counted inside");
        require(scene.navigation->walkable(seam - Vec3{1, 0, 0}, seam + Vec3{1, 0, 0}),
                "Solid wall or missing floor at the join");
        FrameState state{};
        state.room = id;
        const auto packet = hudPacket({}, state, scene);
        int selected = 0;
        for (unsigned j = 0; j < packet.counts.x; ++j) {
            if (packet.visits[j].x != 2)
                continue;
            ++selected;
            require(packet.visits[j].z == 1 && packet.nodes[j].x == hall.x0 && packet.nodes[j].z == hall.x1 &&
                        packet.bays[j].x == s.bay.x0 && packet.bays[j].w == s.bay.z1,
                    "Wrong compound outline on HUD");
        }
        require(selected == 1 && packet.counts.x == std::ranges::count(sectors, s.level, &Sector::level),
                "Map counted one room twice or truncated this level");
    }
    require(std::ranges::all_of(tested, [](int n) { return n >= 12; }), "Missing compound rooms");
    std::println("Open floor joins and single-room HUD outlines: PASS");
}
void checkPhysicsAndEffects(Scene &scene) {
    constexpr float step = 1.f / 120;
    const auto &platform = *std::ranges::find_if(scene.lifts, [](const auto &l) { return l.slide == 0; });
    Station station;
    Player rider;
    const auto &box = scene.collision[platform.collider];
    const Vec3 at{(box.lo.x + box.hi.x) * .5f, box.hi.y, (box.lo.z + box.hi.z) * .5f};
    rider.arrive(at, 0);
    for (int tick = 0; tick < 200; ++tick) {
        station.tick(scene, rider.position(), step);
        rider.move(scene, {}, step);
    }
    require(rider.position().y > at.y + .8f && std::abs(rider.position().y - box.hi.y) < .03f,
            "Lift did not carry rider");

    station.elapsed = 3.1f;
    station.tick(scene, rider.position(), 0);
    const auto &top = scene.collision[platform.collider];
    rider.arrive({(top.lo.x + top.hi.x) * .5f, top.hi.y, (top.lo.z + top.hi.z) * .5f}, 0);
    station.elapsed = 5.7f;
    station.tick(scene, rider.position(), 0);
    require(std::abs(platform.offset - 2.95f) < .005f && platform.delta == 0,
            "Lift failed to dwell at the upper landing");
    for (int tick = 0; tick < 75; ++tick)
        rider.move(scene, {.strafe = -1}, step);
    require(rider.position().x < top.lo.x - .3f && std::abs(rider.position().y - top.hi.y) < .04f,
            "Cannot walk off raised lift");
    const auto &ferry = *std::ranges::find_if(scene.lifts, [](auto &l) { return l.slide > 0; });
    station.elapsed = 10;
    station.tick(scene, rider.position(), 0);
    station.tick(scene, rider.position(), 0);
    const auto &raft = scene.collision[ferry.collider];
    const auto c = sectors[sectorAt({ferry.startX, floorY, raft.lo.z})].centre();
    rider.arrive(c + Vec3{-7, floorY, -3.3f}, 0);
    for (int tick = 0; tick < 180; ++tick)
        rider.move(scene, {.advance = 1}, step);
    require(rider.position().y > floorY + 3.f, "Transfer dock ladder failed");
    for (int tick = 0; tick < 92; ++tick)
        rider.move(scene, {.strafe = 1}, step);
    if (rider.position().x <= raft.lo.x || rider.position().x >= raft.hi.x)
        throw std::runtime_error(std::format(
            "Cannot board horizontal platform at ({:.1f},{:.1f},{:.1f}), deck x {:.1f}..{:.1f}, z {:.1f}..{:.1f}",
            rider.position().x, rider.position().y, rider.position().z, raft.lo.x, raft.hi.x, raft.lo.z, raft.hi.z));
    // Run the actual carrier and walker through a trip, then step onto the reward deck.
    station.protection = 30;
    for (int tick = 0; tick < 630; ++tick) {
        station.tick(scene, rider.position(), step);
        rider.move(scene, {}, step);
    }
    for (int tick = 0; tick < 90; ++tick)
        rider.move(scene, {.strafe = 1}, step);
    require(rider.position().x > c.x + 6 && rider.position().y > floorY + 3, "Cannot reach reward deck on ferry");

    Effects effects;
    const Vec3 floor = sectors[sector::outfall].centre() + Vec3{4, floorY, 4};
    const auto visible = [&](unsigned slot, unsigned count) {
        return std::ranges::count_if(std::span(scene.placements).subspan(slot, count), &Placement::shown);
    };
    for (int shot = 0; shot < 16; ++shot) {
        effects.bleed(floor + Vec3{0, .23f, 0}, {0, -1, 0});
        for (int tick = 0; tick < 65; ++tick)
            effects.tick(scene, step);
    }
    require(visible(scene.slots.stains, kStains) == kStains, "Blood decal pool did not saturate");
    const auto previous = scene.placements[scene.slots.stains];
    for (int shot = 0; shot < 16; ++shot) {
        effects.bleed(floor + Vec3{2, .23f, 0}, {0, -1, 0});
        for (int tick = 0; tick < 65; ++tick)
            effects.tick(scene, step);
    }
    require(scene.placements[scene.slots.stains] != previous && visible(scene.slots.stains, kStains) == kStains,
            "Oldest stains not replaced");
    const Vec3 sole = scene.placements[scene.slots.stains].origin;
    for (int tick = 0; tick < 25; ++tick)
        effects.track(scene, sole, {4, 0, 0}, step);
    const auto stains = std::span(scene.placements).subspan(scene.slots.stains, kStains);
    const auto boot = std::ranges::find_if(stains, [](const Placement &p) { return length(p.z) < .6f * length(p.y); });
    require(boot != stains.end(), "Blood was not transferred to a footprint");

    constexpr float radius = 3.6f;
    Effects blast;
    blast.burst(floor + Vec3{0, 1, 0}, radius);
    float peak = 0;
    for (int tick = 0; tick < 55; ++tick) {
        blast.tick(scene, step);
        const auto &core = scene.placements[scene.slots.puffs];
        if (core.shown)
            peak = std::max(peak, length(core.x) * .5f);
    }
    require(peak <= radius + .001f && peak > radius * .98f, "Fireball scale disagrees with physical radius");
    std::println("Moving platform, bounded blood decals, footprints and explosion radius: PASS");
}
void checkInventory(Scene &scene, const std::filesystem::path &assets) {
    constexpr std::array firstStage{0, 0, 1, 2, 3, 5, 6};
    constexpr std::array weapons{Item::Shotgun,         Item::SuperShotgun,   Item::Nailgun,    Item::SuperNailgun,
                                 Item::GrenadeLauncher, Item::RocketLauncher, Item::Thunderbolt};
    for (std::size_t i = 0; i < weapons.size(); ++i)
        for (int stage = 0; stage < kLevels; ++stage) {
            const auto count = std::ranges::count_if(pickups, [&](const Pickup &p) {
                return p.item == weapons[i] && sectors[sectorAt(p.at)].level == stage;
            });
            require(stage < firstStage[i] ? count == 0 : count >= 1, "Weapon introduction or repeat cache is missing");
        }
    for (std::size_t i = 0; i < pickups.size(); ++i) {
        const int stage = sectors[pickupRooms[i]].level;
        const auto type = pickups[i].item;
        require(!(type == Item::Nails && stage < 1) && !(type == Item::Rockets && stage < 3) &&
                    !(type == Item::Cells && stage < 6),
                "Ammunition appears before its weapon");
    }
    Station game;
    Player player;
    require(game.loadout.weapon == Weapon::Axe && !game.loadout.owned[1], "Initial loadout");
    const auto ward = std::ranges::find(pickups, Item::Ward, &Pickup::item);
    const auto gun = std::ranges::find(pickups, Item::Shotgun, &Pickup::item);
    game.tick(scene, gun->at, 0);
    require(game.loadout.weapon == Weapon::Shotgun && game.loadout.ammunition() > 0, "Shotgun pickup");
    game.tick(scene, gun->at, 0);
    for (std::size_t i = 0; i < pickups.size(); ++i)
        if (pickups[i].item == Item::Shotgun && sectors[pickupRooms[i]].level == game.level())
            require(!scene.placements[scene.slots.items + i].shown, "Owned shotgun still displayed");
    game.tick(scene, ward->at, 0);
    require(game.protection == 30, "Ward pickup");
    const auto bay = std::ranges::find_if(sectors | std::views::reverse,
                                          [](const Sector &s) { return s.level == 7 && s.compound(); });
    player.arrive(bay->bay.centre() + Vec3{0, floorY, 0}, kArrivals[7].yaw);
    const int savedRoom = sectorAt(player.position());
    game.tick(scene, player.position(), 0);
    game.loadout.keys |= 1u << 7;
    // Save mid-encounter with active AI, recoil, transient effects and a moving lift.
    for (int tick = 0; tick < 36; ++tick)
        game.tick(scene, player.position(), 1.f / 120);
    const auto camera = player.view(1);
    require(game.fire(scene, camera), "Cannot fire before snapshot");
    game.loadout.health = 73;
    TestSlot temp;
    bool rebuilt = false;
    Checkpoint slot(temp.dir,
                    [&](unsigned seed, Difficulty skill, std::span<const unsigned> rolls, LayoutVersion format) {
                        generateCampaign(seed, skill, rolls, format);
                        scene = Scene{};
                        scene = buildBase(assets);
                        rebuilt = true;
                    });
    require(slot.save(player, game), "Checkpoint save");
    game.loadout.health = 88;
    require(slot.save(player, game), "Checkpoint rotation");
    const auto originalLayout = campaignRolls;
    const auto originalSeed = campaignSeed;
    const auto originalActors = scene.placements;
    generateCampaign(originalSeed + 1, Difficulty::Hell);
    require(campaignRolls != originalLayout, "New campaigns produced identical configurations");
    Player again;
    Station restored;
    require(slot.load(again, restored, scene) == Checkpoint::Resume::loaded && restored.level() == 7 &&
                restored.loadout.health == 88 && restored.loadout.weapon == Weapon::Shotgun &&
                restored.loadout.keys == game.loadout.keys && restored.protection == game.protection &&
                restored.visited == game.visited && restored.visited[savedRoom] &&
                again.position() == player.position() && sectorAt(again.position()) == savedRoom,
            "Checkpoint round trip");
    require(rebuilt && campaignSeed == originalSeed && difficulty == Difficulty::Normal &&
                campaignRolls == originalLayout && originalActors == scene.placements,
            "Loading changed the world configuration or actor poses");
    TestSlot copy;
    Checkpoint mirror(copy.dir);
    require(mirror.save(again, restored), "Cannot re-save a restored campaign");
    const auto contents = [](const std::filesystem::path &p) {
        std::ifstream in(p, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    require(contents(temp.dir / "base.sav") == contents(copy.dir / "base.sav"),
            "Full simulation snapshot changed after cold load");
    std::ofstream(temp.dir / "base.sav", std::ios::trunc) << "damaged";
    require(slot.load(again, restored, scene) == Checkpoint::Resume::backup && restored.loadout.health == 73,
            "Backup restore");
    std::println("Weapon introductions, repeat caches, ammunition, ward and checkpoint recovery: PASS");
}
void checkOlderCheckpoint(Scene &scene, const std::filesystem::path &assets, unsigned seed, LayoutVersion layout) {
    auto rebuild = [&](unsigned worldSeed, Difficulty skill, std::span<const unsigned> decisions,
                       LayoutVersion format) {
        generateCampaign(worldSeed, skill, decisions, format);
        scene = Scene{};
        scene = buildBase(assets);
    };
    rebuild(seed, Difficulty::Hard, {}, layout);
    const auto oldGoal = kGoals[4];
    Player player;
    Station game;
    player.arrive(kArrivals[4].feet, kArrivals[4].yaw);
    game.tick(scene, player.position(), 1.f / 120);
    const auto oldActors = scene.placements;
    TestSlot temp;
    Checkpoint slot(temp.dir, rebuild);
    require(slot.save(player, game), "Cannot create wing checkpoint fixture");
    const auto path = temp.dir / "base.sav";
    // v9 has the same simulation payload. Its header and absence of a generator field distinguish it from v10.
    std::ifstream input(path, std::ios::binary);
    std::string bytes(std::istreambuf_iterator<char>(input), {});
    input.close();
    auto data = bytes.substr(bytes.find('\n') + 1);
    const auto format = data.find(' ', data.find(' ') + 1) + 1;
    if (layout == LayoutVersion::Wings) {
        require(data.substr(format, 2) == "9 ", "Unexpected legacy fixture prefix");
        data.erase(format, 2);
    }
    std::uint32_t hash = 2166136261u;
    for (unsigned char c : data)
        hash = (hash ^ c) * 16777619u;
    std::ofstream(path, std::ios::binary | std::ios::trunc)
        << std::format("VERHAENGNIS {} {}\n{}", static_cast<unsigned>(layout), hash, data);
    for (int pass : {0, 1}) {
        generateCampaign(seed, Difficulty::Hard);
        require(slot.load(player, game, scene) == Checkpoint::Resume::loaded && currentLayout == layout &&
                    sectors.size() == sector::previousCount && kGoals[4] == oldGoal && scene.placements == oldActors,
                "Old wing checkpoint changed layout or actors");
        if (pass == 0)
            require(slot.save(player, game), "Cannot upgrade old wing checkpoint");
    }
    std::println("Version {} checkpoint and upgraded re-save: PASS", static_cast<unsigned>(layout));
}
} // namespace
void checkCampaign(const std::filesystem::path &assets, unsigned seed) {
    // Exercise every difficulty on a range of layouts before building the full collision mesh.
    std::array<Connections, kLevels> previous;
    for (unsigned n = 0; n < 16; ++n)
        for (auto skill : {Difficulty::Easy, Difficulty::Normal, Difficulty::Hard, Difficulty::Hell}) {
            generateCampaign(seed + n, skill);
            if (skill == Difficulty::Easy) {
                auto current = checkPlan();
                for (int stage = 0; stage < kLevels; ++stage)
                    require(current[stage] != previous[stage], "Consecutive campaigns repeated a level graph");
                previous = std::move(current);
            }
            for (int stage = 0; stage < kLevels; ++stage) {
                require(std::ranges::count(sectors, stage, &Sector::level) ==
                            2 * std::ranges::count(authoredSectors, stage, &Sector::level) + sector::extraPerLevel,
                        "Incorrect room count");
                float demand = 0;
                int crates = 0;
                for (std::size_t i = 0; i < spawns.size(); ++i)
                    if (sectors[spawnRooms[i]].level == stage)
                        demand += std::ceil(breedOf(spawns[i].kind).health * enemyHealthScale() / 28.f);
                for (std::size_t i = 0; i < pickups.size(); ++i)
                    if (sectors[pickupRooms[i]].level == stage && pickups[i].item == Item::Shells)
                        ++crates;
                require(crates * shellBox[stage] >= 1.64f * demand, "Ammunition margin");
            }
        }
    generateCampaign(seed, Difficulty::Normal);
    auto scene = buildBase(assets);
    for (const auto &d : doors) {
        for (const auto &prop : scene.props)
            require(d.distance(prop.base) >= 3.2f + prop.half - .02f, "Prop in a door approach");
        Vec3 n = d.alongX ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
        const Vec3 at = {d.x, floorY, d.z};
        for (float t : {-2.f, -1.f, 1.f, 2.f}) {
            const auto p = at + n * t;
            bool ground = false, obstacle = false;
            for (auto id : scene.solids[sectorAt(p)]) {
                if (id >= scene.firstMovingBox)
                    continue;
                const auto &b = scene.collision[id];
                if (p.x + .24f < b.lo.x || p.x - .24f > b.hi.x || p.z + .24f < b.lo.z || p.z - .24f > b.hi.z)
                    continue;
                obstacle |= b.lo.y < floorY + 1.6f && b.hi.y > floorY + .4f;
                ground |= std::abs(b.hi.y - floorY) < .4f;
            }
            if (!ground || obstacle)
                throw std::runtime_error(std::format("Obstructed doorway {} -> {} at {:.1f}, {:.1f}", sectors[d.a].name,
                                                     sectors[d.b].name, p.x, p.z));
        }
    }
    const auto panelIds = scene.doorColliders;
    // The enemy grid normally ignores every door. Leave locked panels in the geometry for the first leg.
    for (const auto &lock : kLocks)
        for (std::size_t i = 0; i < doors.size(); ++i)
            if (lock.doors[i])
                scene.doorColliders[i] = ~std::size_t{};
    const Navigation beforeKey(scene);
    scene.doorColliders = panelIds;
    bool passed = true;
    for (int stage = 0; stage < kLevels; ++stage) {
        const auto key = std::ranges::find_if(pickups, [&](const Pickup &p) {
            return p.item == Item::Keycard && sectors[sectorAt(p.at)].level == stage;
        });
        if (key == pickups.end())
            throw std::runtime_error("Missing campaign key");
        const auto in = beforeKey.route(kArrivals[stage].feet, key->at);
        const auto out = scene.navigation->route(key->at, kGoals[stage]);
        Station game;
        game.tick(scene, kGoals[stage], 0);
        const bool blocksWithoutKey = !game.complete;
        game.loadout.keys |= 1u << stage;
        game.tick(scene, kGoals[stage], 0);
        const bool blocksWithLivingGuards = !game.complete && !game.portalReady();
        Garrison defenders;
        Combat combat;
        defenders.tick(scene, key->at, 0, combat);
        const auto approach = encounters[stage].approach;
        std::vector<std::size_t> guardIds;
        for (std::size_t i = 0; i < spawns.size(); ++i)
            if (spawns[i].portalGuard && spawnRooms[i] == approach)
                guardIds.push_back(i);
        bool heldUntilLast = guardIds.size() >= 2;
        for (const auto i : guardIds) {
            heldUntilLast &= !portalOpen(stage, 1u << stage, defenders);
            const auto &spawn = spawns[i];
            defenders.blast(spawn.post + Vec3{0, breedOf(spawn.kind).height * .5f, 0}, .2f, 10000, combat);
        }
        const bool opens =
            heldUntilLast && portalOpen(stage, 1u << stage, defenders) && !portalOpen(stage, 0, defenders);
        const bool ok = opens && !in.empty() && !out.empty() && blocksWithoutKey && blocksWithLivingGuards;
        std::println("Level {}: {} cells to key, {} to exit, {} guards, last kill {}: {}", stage + 1, in.size(),
                     out.size(), guardIds.size(), opens ? "unlocks" : "FAILED", ok ? "PASS" : "FAIL");
        passed &= ok;
    }
    {
        Station game;
        const auto fish = std::ranges::find(spawns, Kind::Rotfish, &Spawn::kind) - spawns.begin();
        game.tick(scene, spawns[fish].post, 0);
        const auto &box = scene.collision[scene.firstMovingBox + fish];
        const Vec3 target = (box.lo + box.hi) * .5f;
        game.loadout.owned[1] = true;
        game.loadout.weapon = Weapon::Shotgun;
        game.loadout.rounds(Ammo::Shells) = 20;
        CameraView view{};
        view.eye = target + Vec3{0, 3, 0};
        view.forward = {0, -1, 0};
        view.right = {1, 0, 0};
        require(game.fire(scene, view) && game.fallen() == 1, "Shot through water failed to kill intake fish");
    }
    {
        Props props;
        props.tick(scene, {}, 0);
        const auto crystal = std::ranges::find(scene.props, Prop::Kind::Crystal, &Prop::kind) - scene.props.begin();
        require(crystal < static_cast<std::ptrdiff_t>(scene.props.size()), "Missing crystal");
        const auto at = scene.props[crystal].base + Vec3{0, .4f, 0};
        props.hit(crystal, at, {1, 0, 0}, 100);
        props.tick(scene, {}, 0);
        require(!scene.placements[scene.slots.props + crystal].shown && props.shards.size() == 1,
                "Crystal did not shatter");
    }
    checkCompoundRooms(scene);
    checkInventory(scene, assets);
    checkPhysicsAndEffects(scene);
    checkOlderCheckpoint(scene, assets, seed, LayoutVersion::Wings);
    checkOlderCheckpoint(scene, assets, seed, LayoutVersion::WholeLevel);
    if (!passed)
        throw std::runtime_error("Campaign route or portal check failed");
}
