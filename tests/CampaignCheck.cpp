#include "CampaignCheck.h"
#include "../src/Checkpoint.h"
#include "../src/Navigation.h"
#include "../src/Player.h"
#include "../src/Scene.h"
#include "../src/Station.h"
#include <chrono>
#include <fstream>

#include <algorithm>
#include <format>
#include <print>
#include <stdexcept>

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
void checkPhysicsAndEffects(Scene &scene) {
    constexpr float step = 1.f / 120;
    const auto &platform = scene.lifts.at(0);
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
void checkInventory(Scene &scene) {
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
    game.tick(scene, ward->at, 0);
    require(game.protection == 30, "Ward pickup");
    player.arrive(kArrivals[7].feet, kArrivals[7].yaw);
    game.tick(scene, player.position(), 0);
    game.loadout.keys |= 1u << 7;
    game.loadout.health = 73;
    TestSlot temp;
    Checkpoint slot(temp.dir);
    require(slot.save(player, game), "Checkpoint save");
    game.loadout.health = 88;
    require(slot.save(player, game), "Checkpoint rotation");
    Player again;
    Station restored;
    require(slot.load(again, restored, scene) == Checkpoint::Resume::loaded && restored.level() == 7 &&
                restored.loadout.health == 88 && restored.loadout.weapon == Weapon::Shotgun &&
                restored.loadout.keys == game.loadout.keys && restored.protection == 30 &&
                restored.visited == game.visited,
            "Checkpoint round trip");
    std::ofstream(temp.dir / "base.sav", std::ios::trunc) << "damaged";
    require(slot.load(again, restored, scene) == Checkpoint::Resume::backup && restored.loadout.health == 73,
            "Backup restore");
    std::println("Weapon introductions, repeat caches, ammunition, ward and checkpoint recovery: PASS");
}
} // namespace
void checkCampaign(const std::filesystem::path &assets) {
    auto scene = buildBase(assets);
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
    checkInventory(scene);
    checkPhysicsAndEffects(scene);
    if (!passed)
        throw std::runtime_error("Campaign route or portal check failed");
}
