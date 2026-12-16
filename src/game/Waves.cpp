#include "game/Station.h"
#include "game/ai/Navigation.h"
#include "world/Scene.h"

#include <algorithm>
#include <cmath>
#include <random>

// All actors in a wave must have a walkable approach to the player in the sealed entry hall.
unsigned Garrison::wave(Scene &scene, Vec3 player, int level, unsigned number, bool bossRush) {
    waves_ = true;
    boss_.reset();
    projectiles_ = {};
    std::vector<std::size_t> slots = levelPatrols[level];

    for (auto i : slots) {
        enemies_[i] = {};
        enemies_[i].mode = Mode::Dead;
        scene.place(scene.slots.enemies + static_cast<unsigned>(i), {});
        scene.collision[scene.firstMovingBox + i] = {{0, -100, 0}, {0, -100, 0}};
    }

    std::mt19937 rng(campaignSeed ^ (number * 1013u));
    std::ranges::shuffle(slots, rng);
    std::erase_if(slots, [](auto i) {
        const auto kind = spawns[i].kind;
        return kind == Kind::Rotfish || breedOf(kind).runSpeed == 0;
    });

    const bool boss = bossRush || number % 5 == 0;

    if (boss) {
        constexpr std::array champions{Kind::Ogre, Kind::Fiend, Kind::HellKnight, Kind::Shalrath, Kind::Shambler};
        const auto champion = champions[(number - 1) % champions.size()];
        std::ranges::stable_sort(slots, std::greater{}, [champion](auto i) {
            return (spawns[i].kind == champion ? 1000.f : 0.f) + breedOf(spawns[i].kind).health;
        });
    }

    const bool surge = !boss && number % 3 == 0;
    const unsigned count = bossRush ? 1 + (number - 1) / 2 : std::min(16u, 3 + number + (surge ? 2u : 0u));
    const int room = sectorAt(player);
    std::vector<Vec3> used;

    for (const std::size_t i : slots) {
        const auto &breed = breedOf(spawns[i].kind);
        if (!boss && number < 3 && breed.health > 160)
            continue;
        const float radius = std::min(.55f, breed.halfWidth);

        for (int attempt = 0; attempt < 96; ++attempt) {
            const float angle = static_cast<float>(rng() % 6283) * .001f;
            const float distance = (attempt < 72 ? 5.f : 2.8f) + float(rng() % 900) * .01f;
            Vec3 at = player + Vec3{std::cos(angle), 0, std::sin(angle)} * distance;
            at.y = scene.navigation->ground(at);

            if (sectorAt(at) != room || std::abs(at.y - player.y) > 1.f ||
                std::ranges::any_of(used, [&](Vec3 other) { return length(at - other) < 1.8f; }) ||
                !scene.navigation->walkable(at, at, radius))
                continue;

            // This is a placement, so check the footprint in place rather than sweeping from the origin.
            enemies_[i].position = at;

            if (!clearStep(scene, i, at, player))
                continue;

            const std::vector<Vec3> path = scene.navigation->route(at, player);

            if (path.empty() || std::ranges::any_of(path, [&](Vec3 p) { return sectorAt(p) != room; }))
                continue;

            Enemy &enemy = enemies_[i];
            enemy.placed = enemy.aware = true;
            enemy.mode = Mode::Hunt;
            enemy.picture = breed.first(Act::Run);
            enemy.cooldown = .85f;
            enemy.health = breed.health * (1.f + .10f * float(number - 1)) * (surge ? 1.25f : 1.f);

            if (boss && used.empty()) {
                boss_ = i;
                bossMax_ = enemy.health = std::max(enemy.health, 380.f + 125.f * number);
            }

            used.push_back(at);
            break;
        }

        if (used.size() == count)
            break;
    }

    return static_cast<unsigned>(used.size());
}

unsigned Garrison::remaining(int level) const {
    return static_cast<unsigned>(std::ranges::count_if(
        levelPatrols[level],
        [&](auto i) { return enemies_[i].placed && alive(enemies_[i].mode); }));
}

unsigned Station::startWave(Scene &scene, Vec3 player, int stage, unsigned number, bool rush) {
    waves = true;
    missiles_ = {};
    protection = 2.f;
    message.clear();
    return garrison_.wave(scene, player, stage, number, rush);
}
