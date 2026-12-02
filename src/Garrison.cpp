#include "Garrison.h"
#include "Items.h"

#include "Navigation.h"
#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace {

constexpr float kHearing = 7.f, kStorey = 2.5f; // an enemy notices somebody this close on its own level
constexpr float kSight = 24.f;                  // ... or this far away in plain view
constexpr float kTurnRate = 4.f;                // radians per second
constexpr float kPause = 3.f;                   // seconds at either end of a beat
constexpr float kPersonalSpace = .75f;          // nobody walks into the player
constexpr float kAim = .2f;                     // radians off target at which a guard opens fire
constexpr float kEngage = 16.f, kHold = 8.f;    // a guard fires within the first and stops closing in at the second
constexpr float kBiteReach = 1.35f;
constexpr float kChest = 1.1f, kPlayerEyes = 1.5f; // heights above the feet
constexpr float kPlayerRadius = .3f, kPlayerHeight = 1.65f;
constexpr float kProjectileLife = 3;           // seconds
constexpr float kGravity = 9.8f;               // on a grenade, m/s^2
constexpr float kReplan = .4f;                 // seconds between route look-ups
constexpr float kBuild = .08f;                 // no two of a kind are the same size: up to this share either way
constexpr float kStruck = .12f, kStart = .07f; // seconds a wounded body swells for, and by what share

float planar(Vec3 v) { return std::hypot(v.x, v.z); }

unsigned step(float clock) { return static_cast<unsigned>(clock * kFramesPerSecond); }

// The picture of `act` after `clock` seconds; standing, walking and running repeat, the rest stops at its end.
unsigned picture(const Breed &breed, Act act, float clock) {
    const unsigned count = breed.clip(act).count * kSubFrames;
    const auto at = static_cast<unsigned>(clock * kFramesPerSecond * kSubFrames);
    return breed.first(act) + (act <= Act::Run ? at % count : std::min(at, count - 1));
}

// Turns `yaw` towards `heading` and returns how far off it still is, in radians.
float face(float &yaw, Vec3 heading, float dt) {
    if (planar(heading) < .001f)
        return 0;
    const float error = std::remainder(std::atan2(heading.z, heading.x) - yaw, 2 * std::numbers::pi_v<float>);
    const float turn = std::clamp(error, -kTurnRate * dt, kTurnRate * dt);
    yaw += turn;
    return std::abs(error - turn);
}

} // namespace

bool Garrison::advance(std::size_t i, Vec3 goal, float speed, Vec3 player, float dt) {
    Enemy &enemy = enemies_[i];
    const Breed &breed = breedOf(spawns[i].kind);
    const Vec3 toGoal = goal - enemy.position;
    if (face(enemy.yaw, toGoal, dt) > .6f)
        return false;
    const float distance = planar(toGoal), stride = std::min(distance, speed * dt);
    Vec3 next = enemy.position + Vec3{toGoal.x, 0, toGoal.z} * (stride / std::max(distance, .0001f));
    // The height follows the floor: quickly, but without jumping from step to step.
    next.y += std::clamp(goal.y - next.y, -4.f * dt, 4.f * dt);
    if (std::abs(player.y - next.y) < breed.height && planar(player - next) < kPersonalSpace)
        return false;
    for (auto j : levelPatrols[sectors[spawnRooms[i]].level])
        if (j != i && alive(enemies_[j].mode) && std::abs(enemies_[j].position.y - next.y) < 1.5f &&
            planar(enemies_[j].position - next) < .8f &&
            planar(enemies_[j].position - next) < planar(enemies_[j].position - enemy.position))
            return false;
    enemy.position = next;
    return true;
}

// An enemy that has not noticed anybody walks its beat or stands at the end of it.
void Garrison::duty(std::size_t i, Vec3 player, float dt) {
    const Spawn &spawn = spawns[i];
    Enemy &enemy = enemies_[i];
    const Breed &breed = breedOf(spawn.kind);
    enemy.rest = std::max(0.f, enemy.rest - dt);
    bool moving = false;
    if (spawn.post != spawn.beat && enemy.rest <= 0) {
        const Vec3 goal = enemy.outbound ? spawn.beat : spawn.post;
        moving = advance(i, goal, breed.walkSpeed, player, dt);
        if (planar(goal - enemy.position) < .02f) { // arrived: stand a while, then walk back
            enemy.outbound = !enemy.outbound;
            enemy.rest = kPause;
        }
    }
    if (moving != std::exchange(enemy.moving, moving))
        enemy.clock = 0;
    enemy.picture = picture(breed, moving ? Act::Walk : Act::Stand, enemy.clock);
}

// An enemy on the hunt closes in along the shortest way and attacks when it can.
void Garrison::hunt(const Scene &scene, std::size_t i, Vec3 player, bool sees, float dt) {
    Enemy &enemy = enemies_[i];
    const Breed &breed = breedOf(spawns[i].kind);
    const Vec3 toPlayer = player - enemy.position;
    const float range = planar(toPlayer);
    enemy.cooldown = std::max(0.f, enemy.cooldown - dt);
    const bool ranged = breed.strike != Strike::Bite;
    const bool inReach = ranged ? sees && range < kEngage : range < kBiteReach && std::abs(toPlayer.y) < 1.2f;
    if (inReach && enemy.cooldown <= 0 && face(enemy.yaw, toPlayer, dt) < kAim) {
        enemy.mode = Mode::Attack;
        enemy.clock = 0;
        enemy.strikes = 0;
        return;
    }

    bool moving = false;
    const Kind kind = spawns[i].kind;
    if (kind == Kind::Rotfish) {
        // Patrol the flooded channel. A fish never pursues someone onto the deck.
        PoolSurface water{sector::intake, {0, gpu::kWaterY, 0}, gpu::kPoolHalfX, gpu::kPoolHalfZ};
        if (auto it = std::ranges::find(scene.pools, spawnRooms[i], &PoolSurface::room); it != scene.pools.end())
            water = *it;
        const bool inWater =
            std::abs(player.x - water.center.x) < water.w && std::abs(player.z - water.center.z) < water.d;
        Vec3 goal = inWater ? player : (enemy.outbound ? spawns[i].beat : spawns[i].post);
        if (!inWater && planar(enemy.position - goal) < .2f)
            enemy.outbound = !enemy.outbound;
        goal = {std::clamp(goal.x, water.center.x - water.w + .45f, water.center.x + water.w - .45f), spawns[i].post.y,
                std::clamp(goal.z, water.center.z - water.d + .45f, water.center.z + water.d - .45f)};
        moving = advance(i, goal, breed.runSpeed, player, dt);
        enemy.picture = picture(breed, moving ? Act::Run : Act::Stand, enemy.clock);
        return;
    }
    const bool closeEnough = breed.runSpeed == 0 || (ranged ? sees && range < kHold : inReach);
    if (closeEnough)
        face(enemy.yaw, toPlayer, dt);
    else {
        // With the player in plain view and nothing to walk round, straight at him. Otherwise the route is
        // looked up again when the player has left its end; the enemies take turns.
        enemy.replan -= dt;
        if (sees && scene.navigation->walkable(enemy.position, player))
            enemy.way.assign(1, player);
        else if (enemy.replan <= 0 && (enemy.way.empty() || planar(enemy.way.back() - player) > 1.f)) {
            enemy.way = scene.navigation->route(enemy.position, player);
            // If there is no way to him, there is no hurry to look for one again.
            enemy.replan = (enemy.way.empty() ? 2.5f : kReplan) + .07f * float(i % 8);
        }
        // Head for the farthest of the next way points that can be reached in a straight line.
        while (enemy.way.size() > 1 && planar(enemy.way.front() - enemy.position) < .3f)
            enemy.way.erase(enemy.way.begin());
        if (!enemy.way.empty()) {
            std::size_t ahead = 0;
            for (std::size_t k = 1; k < std::min<std::size_t>(enemy.way.size(), 8); ++k)
                if (scene.navigation->walkable(enemy.position, enemy.way[k]))
                    ahead = k;
            enemy.way.erase(enemy.way.begin(), enemy.way.begin() + static_cast<std::ptrdiff_t>(ahead));
            Vec3 goal = enemy.way.front();
            goal.y = scene.navigation->ground(enemy.position);
            moving = advance(i, goal, breed.runSpeed, player, dt);
        } else
            face(enemy.yaw, toPlayer, dt);
    }
    if (moving != std::exchange(enemy.moving, moving))
        enemy.clock = 0;
    enemy.picture = picture(breed, moving ? Act::Run : Act::Stand, enemy.clock);
}

void Garrison::attack(std::size_t i, Vec3 player, float dt, Combat &combat) {
    Enemy &enemy = enemies_[i];
    const Breed &breed = breedOf(spawns[i].kind);
    const Vec3 toPlayer = player - enemy.position;
    face(enemy.yaw, toPlayer, dt);
    const unsigned at = step(enemy.clock);
    const auto steps =
        static_cast<unsigned>(breed.sequence.empty() ? breed.clip(Act::Attack).count : breed.sequence.size());
    if (at >= steps) {
        enemy.mode = Mode::Hunt;
        enemy.cooldown = breed.pause;
        enemy.clock = 0;
        return;
    }
    if (enemy.strikes < breed.release.size() && at >= breed.release[enemy.strikes]) {
        ++enemy.strikes;
        if (breed.strike == Strike::Bite) {
            combat.heard.push_back({Noise::Attack, enemy.position, spawns[i].kind});
            if (planar(toPlayer) < kBiteReach + .25f && std::abs(toPlayer.y) < 1.2f)
                combat.damage += breed.damage;
        } else if (const auto free =
                       std::ranges::find_if(projectiles_, [](const Projectile &p) { return p.life <= 0; });
                   free != projectiles_.end()) {
            const float lift = breed.height * .66f;
            const Vec3 muzzle = enemy.position + Vec3{std::cos(enemy.yaw) * .6f, lift, std::sin(enemy.yaw) * .6f};
            const Vec3 aim = player + Vec3{0, kChest, 0} - muzzle;
            Vec3 velocity = normalize(aim) * breed.speed;
            const bool grenade = breed.strike == Strike::Grenade;
            if (grenade) {
                // Lobbed so that it comes down at the player's feet.
                const Vec3 drop = player - muzzle;
                const float time = std::max(.3f, planar(drop) / breed.speed);
                velocity = {drop.x / time, drop.y / time + .5f * kGravity * time, drop.z / time};
            }
            *free = {muzzle, velocity, kProjectileLife, breed.damage, grenade, spawns[i].kind};
            combat.heard.push_back({Noise::Attack, muzzle, spawns[i].kind});
        }
    }
    // Between two key frames of the attack the blended pictures run on towards the next key frame.
    const unsigned key = breed.sequence.empty() ? at : breed.sequence[at];
    const auto sub = static_cast<unsigned>(enemy.clock * kFramesPerSecond * kSubFrames) % kSubFrames;
    enemy.picture = breed.first(Act::Attack) + key * kSubFrames + sub;
}

void Garrison::wound(std::size_t i, float damage, Combat &combat) {
    Enemy &enemy = enemies_[i];
    enemy.health -= damage;
    enemy.struck = kStruck;
    if (!std::exchange(enemy.aware, true))
        combat.heard.push_back({Noise::Alert, enemy.position, spawns[i].kind});
    enemy.clock = 0;
    if (enemy.health <= 0) {
        enemy.mode = Mode::Dying;
        combat.heard.push_back({Noise::Death, enemy.position, spawns[i].kind});
        combat.falls.push_back({spawns[i].kind, enemy.position});
    } else {
        enemy.mode = Mode::Pain;
        combat.heard.push_back({Noise::Pain, enemy.position, spawns[i].kind});
    }
}

void Garrison::tick(Scene &scene, Vec3 player, float dt, Combat &combat) {
    const int playerRoom = sectorAt(player);
    for (std::size_t i = 0; i < spawns.size(); ++i) {
        const Spawn &spawn = spawns[i];
        const Breed &breed = breedOf(spawn.kind);
        Enemy &enemy = enemies_[i];
        if (sectors[playerRoom].level != sectors[spawnRooms[i]].level)
            continue;
        if (!std::exchange(enemy.placed, true)) {
            const Vec3 along = spawn.beat - spawn.post;
            enemy.position = spawn.post;
            // A sentry without a beat looks south, towards the door of its sector.
            enemy.yaw = spawn.post == spawn.beat ? std::numbers::pi_v<float> / 2 : std::atan2(along.z, along.x);
            enemy.health = breed.health * enemyHealthScale();
            enemy.picture = enemy.mode == Mode::Dead
                                ? breed.first(Act::Death) + breed.clip(Act::Death).count * kSubFrames - 1
                                : breed.first(Act::Stand);
        }

        if (enemy.mode != Mode::Dead) {
            // The player is seen from the same or the next sector with nothing between the two pairs of eyes,
            // and heard when close by on the same level.
            const Vec3 eyes = enemy.position + Vec3{0, breed.eyes, 0}, line = player + Vec3{0, kPlayerEyes, 0} - eyes;
            const float range = length(line);
            const bool sees = adjoining(sectorAt(enemy.position), playerRoom) && (range < kSight || enemy.aware) &&
                              scene.castRay(eyes, normalize(line), range) >= range;
            const Vec3 toPlayer = player - enemy.position;
            const bool hears = planar(toPlayer) < kHearing && std::abs(toPlayer.y) < kStorey &&
                               sectorAt(enemy.position) == sectorAt(player);
            // Whoever has lost the player to the portal goes back to his post.
            if (enemy.aware && enemy.mode == Mode::Hunt &&
                sectors[static_cast<std::size_t>(sectorAt(enemy.position))].level !=
                    sectors[static_cast<std::size_t>(sectorAt(player))].level) {
                enemy.aware = false;
                enemy.mode = Mode::Duty;
                enemy.way.clear();
            }
            if (!enemy.aware && alive(enemy.mode) && (sees || hears)) {
                enemy.aware = true;
                combat.heard.push_back({Noise::Alert, enemy.position, spawns[i].kind});
                if (enemy.mode == Mode::Duty)
                    enemy.mode = Mode::Hunt;
            }

            enemy.clock += dt;
            switch (enemy.mode) {
            case Mode::Duty:
                duty(i, player, dt);
                break;
            case Mode::Hunt:
                hunt(scene, i, player, sees, dt);
                break;
            case Mode::Attack:
                attack(i, player, dt, combat);
                break;
            case Mode::Pain:
                enemy.picture = picture(breed, Act::Pain, enemy.clock);
                if (step(enemy.clock) >= breed.clip(Act::Pain).count) {
                    enemy.mode = Mode::Hunt;
                    enemy.clock = 0;
                }
                break;
            case Mode::Dying:
                enemy.picture = picture(breed, Act::Death, enemy.clock);
                if (step(enemy.clock) >= breed.clip(Act::Death).count)
                    enemy.mode = Mode::Dead;
                break;
            case Mode::Dead:
                break;
            }
        }

        // A body on the floor is no obstacle.
        const bool standing = alive(enemy.mode);
        const float top = standing ? breed.height : 0.f, sunk = standing ? 0.f : 100.f;
        Box &box = scene.collision[scene.firstMovingBox + i];
        box.lo = enemy.position - Vec3{breed.halfWidth, sunk, breed.halfWidth};
        box.hi = enemy.position + Vec3{breed.halfWidth, top - sunk, breed.halfWidth};
        const bool dissolved = enemy.mode == Mode::Dead && (spawn.kind == Kind::OldOne || spawn.kind == Kind::Tarspawn);
        Placement placement{.shown = !dissolved, .frame = enemy.picture, .room = sectorAt(enemy.position)};
        const float hover = spawn.kind == Kind::Scrag && standing ? .38f + .12f * std::sin(enemy.clock * 3.f) : 0.f;
        placement.stand(enemy.position + Vec3{0, hover, 0}, enemy.yaw);

        box.lo.y += hover;
        box.hi.y += hover;
        enemy.struck = std::max(0.f, enemy.struck - dt);
        const float modelScale = spawn.kind == Kind::Chthon    ? .67f
                                 : spawn.kind == Kind::OldOne  ? .70f
                                 : spawn.kind == Kind::Rotfish ? .58f
                                                               : 1.f;
        const float size =
            modelScale * (1 + kBuild * (float(i * 37 % 17) / 8 - 1)) * (1 + kStart * enemy.struck / kStruck);
        placement.x = placement.x * size;
        placement.y = placement.y * size;
        placement.z = placement.z * size;
        if (spawn.kind == Kind::Rotfish && standing) {
            const Box &local = scene.fishFrames.at(enemy.picture);
            const Vec3 mid = placement.origin + placement.toWorld((local.lo + local.hi) * .5f);
            const Vec3 half = (local.hi - local.lo) * .5f;
            const Vec3 extent{std::abs(placement.x.x) * half.x + std::abs(placement.z.x) * half.z, half.y * size,
                              std::abs(placement.x.z) * half.x + std::abs(placement.z.z) * half.z};
            box = {mid - extent, mid + extent};
        }
        scene.place(scene.slots.enemies + static_cast<unsigned>(i), placement);
    }

    // ---- Projectiles fly until they meet the player, a wall or the end of their life ----
    for (std::size_t k = 0; k < projectiles_.size(); ++k) {
        Projectile &shot = projectiles_[k];
        if (shot.life > 0) {
            if (shot.owner == Kind::Shalrath) {
                const float speed = length(shot.velocity);
                shot.velocity = normalize(shot.velocity + normalize(player + Vec3{0, kChest, 0} - shot.position) *
                                                              (speed * dt * 1.25f)) *
                                speed;
            }
            if (shot.grenade)
                shot.velocity.y -= kGravity * dt;
            const Vec3 direction = normalize(shot.velocity);
            const float reach = length(shot.velocity) * dt;
            const Box body{player - Vec3{kPlayerRadius, 0, kPlayerRadius},
                           player + Vec3{kPlayerRadius, kPlayerHeight, kPlayerRadius}};
            const float wall = scene.castRay(shot.position, direction, reach);
            const bool hitPlayer = body.enteredBy(shot.position, direction, wall) < wall;
            shot.life = hitPlayer || wall < reach ? 0 : std::max(0.f, shot.life - dt);
            shot.position = shot.position + direction * std::min(wall, reach);
            if (shot.life <= 0 && shot.grenade)
                combat.grenades.push_back(shot.position - direction * .05f);
            else if (hitPlayer)
                combat.damage += shot.damage;
        }
        // The placement holds two models: picture 0 is a bolt, picture 1 a grenade.
        Placement placement{.shown = shot.life > 0,
                            .frame = shot.grenade                   ? 1u
                                     : shot.owner == Kind::Shalrath ? 2u
                                     : shot.owner == Kind::Zombie   ? 3u
                                                                    : 0u};
        if (placement.shown)
            placement.aim(shot.position, shot.velocity);
        scene.place(scene.slots.bolts + static_cast<unsigned>(k), placement);
    }
}

float Garrison::nearest(const Scene &scene, Vec3 origin, Vec3 direction, float limit) const {
    for (std::size_t i = 0; i < enemies_.size(); ++i)
        if (enemies_[i].placed && alive(enemies_[i].mode))
            limit = scene.collision[scene.firstMovingBox + i].enteredBy(origin, direction, limit);
    return limit;
}

bool Garrison::shoot(Scene &scene, Vec3 eye, Vec3 direction, float reach, float damage, Combat &combat) {
    std::size_t hit = enemies_.size();
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        if (!enemies_[i].placed || !alive(enemies_[i].mode))
            continue;
        const float distance = scene.collision[scene.firstMovingBox + i].enteredBy(eye, direction, reach);
        if (distance < reach) {
            reach = distance;
            hit = i;
        }
    }
    if (hit == enemies_.size())
        return false;
    wound(hit, damage, combat);
    return true;
}

void Garrison::blast(Vec3 centre, float radius, float damage, Combat &combat) {
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        if (!enemies_[i].placed || !alive(enemies_[i].mode))
            continue;
        const Vec3 body = enemies_[i].position + Vec3{0, breedOf(spawns[i].kind).height * .5f, 0};
        if (const float distance = length(body - centre); distance < radius) {
            wound(i, damage * (1 - distance / radius), combat);
            combat.blastWounds.push_back(body);
        }
    }
}

bool Garrison::hunting(const Door &door, float distance) const {
    return std::ranges::any_of(enemies_, [&](const Enemy &enemy) {
        return enemy.aware && alive(enemy.mode) && std::abs(enemy.position.y - floorY) < 3 &&
               door.distance(enemy.position) < distance;
    });
}

void Garrison::glow(std::vector<gpu::Lamp> &lamps) const {
    for (const Projectile &shot : projectiles_)
        if (shot.life > 0 && lamps.size() < gpu::kFlashes)
            lamps.push_back({{shot.position.x, shot.position.y, shot.position.z, .1f}, {5, 1.5f, .3f, 0}});
}

std::vector<Garrison::Body> Garrison::standing(int level) const {
    std::vector<Body> bodies;
    for (std::size_t i = 0; i < enemies_.size(); ++i)
        if (spawns[i].kind != Kind::Rotfish && enemies_[i].placed && alive(enemies_[i].mode) &&
            sectors[spawnRooms[i]].level == level)
            bodies.push_back({enemies_[i].position, breedOf(spawns[i].kind).halfWidth, breedOf(spawns[i].kind).height});
    return bodies;
}

unsigned Garrison::guardsLeft(int stage) const {
    static const auto rosters = [] {
        std::array<std::vector<std::size_t>, kLevels> result;
        for (std::size_t i = 0; i < spawns.size(); ++i)
            if (spawns[i].portalGuard)
                result[sectors[spawnRooms[i]].level].push_back(i);
        return result;
    }();
    return static_cast<unsigned>(
        std::ranges::count_if(rosters[stage], [&](auto i) { return alive(enemies_[i].mode); }));
}

Garrison::Tally Garrison::tally(int level) const {
    Tally tally{};
    for (std::size_t i = 0; i < enemies_.size(); ++i)
        if (sectors[static_cast<std::size_t>(spawnRooms[i])].level == level) {
            ++tally.all;
            tally.fallen += !alive(enemies_[i].mode);
        }
    return tally;
}

unsigned Garrison::fallen() const {
    return static_cast<unsigned>(std::ranges::count_if(enemies_, [](const Enemy &e) { return !alive(e.mode); }));
}
