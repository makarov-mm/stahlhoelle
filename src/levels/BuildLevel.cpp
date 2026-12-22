#include "levels/BuildLevel.h"
#include "assets/Actors.h"
#include "assets/AssetCache.h"
#include "assets/SceneryModels.h"
#include "assets/WallPanels.h"
#include "game/Items.h"
#include "game/ai/Garrison.h"
#include "game/ai/Navigation.h"
#include "levels/Objectives.h"
#include "levels/rooms/CampaignRooms.h"
#include "world/Builder.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <string>

void buildServiceRigs(Builder &);
namespace {
constexpr int kPlacementSpokes = 16;

void selectReservoirArena(SectorSet &rooms) {
    constexpr std::size_t kArenaRoomLimit = 8;
    rooms.reset();
    std::vector<int> queue{sector::spillway};
    rooms.set(queue.front());
    for (std::size_t i = 0; i < queue.size() && queue.size() < kArenaRoomLimit; ++i)
        for (auto link : roomDoors[queue[i]]) {
            const auto &door = doors[link];
            const int next = door.a == queue[i] ? door.b : door.a;
            if (!rooms[next] && queue.size() < kArenaRoomLimit) {
                rooms.set(next);
                queue.push_back(next);
            }
        }
}

void buildOriginalWings(Builder &base) {
    buildIntake(base);
    buildLoadingBay(base);
    buildReactor(base);
    buildCommandDeck(base);
    buildArmory(base);
    buildHangar(base);
    buildBarracks(base);
    buildGenerator(base);
    buildDepot(base);
    buildLaboratory(base);
    buildPumps(base);
    buildGateway(base);
    buildFoundry(base);
    buildTemple(base);
    buildGlacier(base);
    buildOrbital(base);
    buildInferno(base);
    buildBaseWing(base);
    buildFoundryWing(base);
    buildTempleWing(base);
    buildGlacierWing(base);
    buildOrbitalWing(base);
    buildInfernoWing(base);
    buildReservoirWing(base);
    buildArchiveWing(base);
    buildCitadelWing(base);
    buildGeneratedRooms(base);
}

// Fit each land patrol to its finished room, including stairs, upper floors, loose props and other defenders.
void fitPatrols(const Scene &scene) {
    constexpr int kPatrolSearchRadius = 18;
    std::array<std::vector<std::size_t>, sector::count> stationed;
    for (std::size_t i = 0; i < spawns.size(); ++i) {
        auto &s = spawns[i];
        if (s.kind == Kind::Rotfish)
            continue;
        const int room = spawnRooms[i];
        const auto &breed = patrolBreed(s);
        const float radius = breed.halfWidth + .08f;
        const auto clear = [&](Vec3 at) {
            if (!sectors[room].contains(at.x, at.z, -radius))
                return false;
            bool floor = false;
            for (auto id : scene.solids[room]) {
                const auto &box = scene.collision[id];
                if (at.x + radius <= box.lo.x || at.x - radius >= box.hi.x || at.z + radius <= box.lo.z ||
                    at.z - radius >= box.hi.z)
                    continue;
                if (box.lo.y < at.y + breed.height && box.hi.y > at.y + .035f)
                    return false;
                floor |= std::abs(box.hi.y - at.y) < .035f && at.x >= box.lo.x && at.x <= box.hi.x &&
                         at.z >= box.lo.z && at.z <= box.hi.z;
            }
            if (!floor)
                return false;
            for (auto prior : stationed[room]) {
                const auto delta = at - spawns[prior].post;
                if (std::abs(delta.y) < 1.9f &&
                    std::hypot(delta.x, delta.z) < radius + patrolBreed(spawns[prior]).halfWidth + .28f)
                    return false;
            }
            for (const auto &prop : scene.props)
                if (std::abs(at.y - prop.base.y) < 1.6f && std::abs(at.x - prop.base.x) < radius + prop.half &&
                    std::abs(at.z - prop.base.z) < radius + prop.half)
                    return false;
            for (const auto &m : scene.machines)
                if (m.kind == Scene::Machine::Kind::SpikeRotor && m.room == room && std::abs(m.hub.y - at.y) < 1.7f &&
                    std::hypot(m.hub.x - at.x, m.hub.z - at.z) < 2.8f + radius)
                    return false;
            return true;
        };
        bool fits = clear(s.post);
        const Vec3 patrol = s.beat - s.post;
        for (const float height : {s.post.y, sectors[room].base}) {
            if (fits)
                break;
            for (int ring = 0; ring <= kPatrolSearchRadius && !fits; ++ring)
                for (int spoke = 0; spoke < kPlacementSpokes && !fits; ++spoke) {
                    const float angle = (spoke + (i % 7) * .13f) * tau / kPlacementSpokes;
                    const Vec3 candidate{s.post.x + ring * std::cos(angle), height, s.post.z + ring * std::sin(angle)};
                    if (clear(candidate)) {
                        s.post = candidate;
                        fits = true;
                    }
                }
        }
        if (!fits)
            throw std::logic_error("No clear patrol position in " + std::string(sectors[room].name));
        s.beat = s.post + patrol;
        if (!clear(s.beat) || !clear((s.post + s.beat) * .5f))
            s.beat = s.post;
        stationed[room].push_back(i);
    }
}

void fitProps(Scene &scene) {
    constexpr float kDoorClearance = 3.2f;
    constexpr float kPropSearchRadius = 16.f;
    // Reserve room on both sides of each panel for a player approaching the door sensor.
    for (auto &prop : scene.props) {
        const int room = sectorAt(prop.base);
        const auto obstructsDoor = [&](Vec3 p) {
            return std::ranges::any_of(doors, [&](const Door &d) {
                return (d.a == room || d.b == room) && d.distance(p) < kDoorClearance + prop.half;
            });
        };
        const bool blocks = obstructsDoor(prop.base);
        const auto clear = [&](Vec3 p) {
            if (!sectors[room].contains(p.x, p.z, -(prop.half + .5f)) || obstructsDoor(p))
                return false;
            for (const auto &box : scene.collision)
                if (box.hi.y > p.y + .15f && box.lo.y < p.y + prop.height && p.x + prop.half > box.lo.x &&
                    p.x - prop.half < box.hi.x && p.z + prop.half > box.lo.z && p.z - prop.half < box.hi.z)
                    return false;
            return true;
        };
        if (!blocks) {
            if (room < sector::authoredCount && prop.kind <= Prop::Kind::Crate) {
                const unsigned index = static_cast<unsigned>(&prop - scene.props.data());
                // Only rearrange floor props that have a clear, supported footprint at the new location.
                const float a = tau * float((campaignSeed ^ (index * 2654435761u)) % 97) / 97.f;
                const auto p = prop.base + Vec3{1.7f * std::cos(a), 0, 1.7f * std::sin(a)};
                const bool supported = std::ranges::any_of(scene.solids[room], [&](std::size_t id) {
                    const auto &floor = scene.collision[id];
                    return std::abs(floor.hi.y - p.y) < .06f && p.x - prop.half >= floor.lo.x &&
                           p.x + prop.half <= floor.hi.x && p.z - prop.half >= floor.lo.z &&
                           p.z + prop.half <= floor.hi.z;
                });
                if (supported && clear(p) && std::ranges::none_of(scene.props, [&](const Prop &other) {
                        return &other != &prop && length(p - other.base) < prop.half + other.half + .25f;
                    }))
                    prop.base = p;
            }
            continue;
        }
        bool moved = false;
        for (float radius = 1; radius <= kPropSearchRadius && !moved; radius += 1)
            for (int i = 0; i < kPlacementSpokes && !moved; ++i) {
                const auto p = prop.base + Vec3{radius * std::cos(i * tau / kPlacementSpokes), 0,
                                                radius * std::sin(i * tau / kPlacementSpokes)};
                if (clear(p)) {
                    prop.base = p;
                    moved = true;
                }
            }
    }
}

void fitPickups(const Scene &scene) {
    constexpr float kPickupHalfWidth = .42f;
    constexpr float kMinPickupSpacing = 3.f;
    constexpr float kPickupSearchRadius = 33.f;
    // Fit supply drops to solid ground and keep them clear of furniture, door sensors and pits.
    for (std::size_t i = currentLayout != LayoutVersion::Wings ? 0 : authoredPickups.size(); i < pickups.size(); ++i) {
        auto &p = pickups[i].at;
        const int room = pickupRooms[i];
        if (std::abs(p.y - sectors[room].base) > .1f)
            continue;
        const auto clear = [&](Vec3 at) {
            if (!sectors[room].contains(at.x, at.z, -1.2f))
                return false;
            for (const auto &door : doors)
                if ((door.a == room || door.b == room) && door.distance(at) < 2.5f)
                    return false;
            if (currentLayout >= LayoutVersion::Branched) {
                for (std::size_t j = 0; j < i; ++j)
                    if (pickupRooms[j] == room && length(pickups[j].at - at) < kMinPickupSpacing)
                        return false;
            }
            bool floor = false;
            for (auto id : scene.solids[room]) {
                const auto &b = scene.collision[id];
                if (at.x + kPickupHalfWidth <= b.lo.x || at.x - kPickupHalfWidth >= b.hi.x ||
                    at.z + kPickupHalfWidth <= b.lo.z || at.z - kPickupHalfWidth >= b.hi.z)
                    continue;
                if (b.lo.y < at.y + 1.6f && b.hi.y > at.y + .16f)
                    return false;
                floor |= std::abs(b.hi.y - at.y) < .12f && at.x >= b.lo.x && at.x <= b.hi.x && at.z >= b.lo.z &&
                         at.z <= b.hi.z;
            }
            return floor && std::ranges::none_of(scene.props, [&](const Prop &prop) {
                       return length(prop.base - at) < prop.half + .7f;
                   });
        };
        bool fits = clear(p);
        for (float radius = 1; radius <= kPickupSearchRadius && !fits; radius += 1.f)
            for (int j = 0; j < kPlacementSpokes && !fits; ++j) {
                auto at = p + Vec3{radius * std::cos(j * tau / kPlacementSpokes), 0,
                                   radius * std::sin(j * tau / kPlacementSpokes)};
                if (clear(at)) {
                    p = at;
                    fits = true;
                }
            }
    }
}

void stockLevel(const Scene &scene) {
    const int arenaLevel = scene.arenaLevel;
    if (arenaLevel >= 0) {
        std::vector<std::size_t> spots;
        for (std::size_t i = 0; i < pickups.size(); ++i)
            if (scene.arenaRooms[pickupRooms[i]] && sectors[pickupRooms[i]].level == arenaLevel)
                spots.push_back(i);
        std::mt19937 rng(campaignSeed);
        std::shuffle(spots.begin(), spots.end(), rng);
        constexpr std::array stock{Item::SuperShotgun,    Item::Health, Item::Nailgun,      Item::Armour,
                                   Item::RocketLauncher,  Item::Shells, Item::SuperNailgun, Item::Health,
                                   Item::GrenadeLauncher, Item::Nails,  Item::Thunderbolt,  Item::Rockets,
                                   Item::Health,          Item::Cells,  Item::Shotgun,      Item::Shells};
        for (std::size_t i = 0; i < spots.size(); ++i)
            pickups[spots[i]].item = stock[i % stock.size()];
    }
    if (scene.pump.room >= 0) {
        // Reuse supply slots so saves and item counters keep their indexing.
        const auto place = [&](std::size_t i, Vec3 point) {
            pickups[i].at = point;
            pickupRooms[i] = sectorAt(point);
        };
        bool cache = false, annex = false, bridge = false;
        for (std::size_t i = 0; i < pickups.size(); ++i) {
            if (sectors[pickupRooms[i]].level != levels::Reservoir || !scene.arenaRooms[pickupRooms[i]])
                continue;
            const auto item = pickups[i].item;
            if (!cache && item == (arenaLevel == levels::Reservoir ? Item::RocketLauncher : Item::Shells)) {
                place(i, scene.pump.lowerCache);
                cache = true;
            } else if (arenaLevel == levels::Reservoir && !bridge && item == Item::Nails) {
                place(i, scene.pump.overlook);
                bridge = true;
            } else if (!annex && item == Item::Health) {
                place(i, arenaLevel == levels::Reservoir ? kArrivals[levels::Reservoir].feet + Vec3{0, 0, -3}
                                                         : scene.pump.lowerCache + Vec3{0, 0, 1.2f});
                annex = true;
            }
        }
    }
}

Scene assemble(const std::filesystem::path &assets, const std::function<void(float)> &progress, int arenaLevel,
               bool smoothCharacters, LevelView view, const Scene *live) {
    AssetCache local;
    auto &cache = view.cache ? *view.cache : local;
    cache.prepare(assets, smoothCharacters);
    if (view.level < -1 || view.level >= kLevels)
        throw std::invalid_argument("Invalid level view");
    const auto report = [&](float done) {
        if (progress)
            progress(done);
    };
    report(0);
    if (!live && currentLayout >= LayoutVersion::Strongholds)
        spawns = plannedPatrols;
    Builder base;
    base.scene.arenaLevel = arenaLevel;
    base.scene.loadedLevel = view.level;
    base.group(0);
    if (arenaLevel == levels::Reservoir)
        selectReservoirArena(base.scene.arenaRooms);
    if (currentLayout == LayoutVersion::Wings)
        buildOriginalWings(base);
    else
        buildWholeCampaign(base);
    buildServiceRigs(base);

    for (int i = 0; i < static_cast<int>(doors.size()); ++i) {
        portal(base, i);
        const auto &d = doors[i];
        if (base.scene.arenaRooms[d.a] != base.scene.arenaRooms[d.b]) {
            const Vec3 at{d.x, d.base, d.z};
            const Vec3 half = d.alongX ? Vec3{3, 0, .24f} : Vec3{.24f, 0, 3};
            base.block(at - half, at + half + Vec3{0, doorHeight, 0});
        }
    }
    Scene scene = base.finish();
    if (live) {
        scene.props = live->props;
    } else {
        fitProps(scene);
        fitPickups(scene);
        stockLevel(scene);
        if (arenaLevel < 0)
            setDifficulty(difficulty, &scene);
        if (currentLayout >= LayoutVersion::Strongholds)
            fitPatrols(scene);
    }
    addWallPanels(scene, assets, cache);
    addSceneryModels(scene, assets, !smoothCharacters, cache);
    // Most of the time goes into the models: their skins are refined and their frames blended.
    addActors(scene, assets, smoothCharacters, cache, [&](float done) { report(.06f + .84f * done); });
    report(.9f);
    scene.navigation = std::make_shared<const Navigation>(scene);
    scene.navigation->prepare();
    report(1);
    return scene;
}
} // namespace

Scene buildBase(const std::filesystem::path &assets, const std::function<void(float)> &progress, int arenaLevel,
                bool smoothCharacters, LevelView view) {
    return assemble(assets, progress, arenaLevel, smoothCharacters, view, nullptr);
}

void loadLevelView(Scene &scene, const std::filesystem::path &assets, const std::function<void(float)> &progress,
                   bool smoothCharacters, LevelView view) {
    if (scene.loadedLevel == view.level)
        return;
    auto next = assemble(assets, progress, scene.arenaLevel, smoothCharacters, view, &scene);
    if (next.placements.size() != scene.placements.size() || next.firstMovingBox != scene.firstMovingBox ||
        next.lifts.size() != scene.lifts.size() || next.decorations.size() != scene.decorations.size())
        throw std::logic_error("Level view changed the campaign layout");
    scene.loadedLevel = next.loadedLevel;
    scene.meshes = std::move(next.meshes);
    scene.instances = std::move(next.instances);
    scene.texels = std::move(next.texels);
    scene.navigation = std::move(next.navigation);
    scene.fishFrames = std::move(next.fishFrames);
}
