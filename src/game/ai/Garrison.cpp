#include "game/ai/Garrison.h"
#include "game/Items.h"

#include "game/ai/Navigation.h"
#include "world/Scene.h"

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
constexpr float kYield = .2f, kHeavy = .45f;   // shares of its health that stop an enemy, over time or in one blow
constexpr float kStride = .8f;                 // of an enemy, as a share of its height
constexpr float kBreachLeapSeconds = .62f;

// How long an enemy that has been stopped by a wound shrugs off the next ones, or rapid fire would pin it down for
// good. On easy it does, as every wound stops an enemy.
float braceTime() { return std::array{0.f, .7f, 1.1f, 1.5f}[static_cast<unsigned>(difficulty)]; }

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

bool Garrison::clearStep(const Scene &scene, std::size_t i, Vec3 next, Vec3 player) const {
    const Vec3 from = enemies_[i].position;
    const auto &breed = activeBreed(i);
    if (spawns[i].kind != Kind::Rotfish && !scene.navigation->walkable(from, next))
        return false;
    const float radius = breed.halfWidth;
    // The grid assumes open doors and a slim walker. Test the actual body before moving.
    for (auto id : scene.solids[sectorAt(next)]) {
        if (id >= scene.firstMovingBox)
            continue;
        const Box &b = scene.collision[id];
        if (b.hi.y > next.y + .46f && b.lo.y < next.y + breed.height &&
            next.x + radius > b.lo.x && next.x - radius < b.hi.x &&
            next.z + radius > b.lo.z && next.z - radius < b.hi.z)
            return false;
    }
    const auto closing = [&](Vec3 other, float spacing) {
        const float gap = planar(next - other);
        return gap < spacing && gap < planar(from - other);
    };
    if (std::abs(player.y - next.y) < breed.height && closing(player, std::max(kPersonalSpace, radius + .3f)))
        return false;
    for (auto j : levelPatrols[sectors[spawnRooms[i]].level]) {
        const Enemy &other = enemies_[j];
        if (j != i && other.placed && alive(other.mode) && std::abs(other.position.y - next.y) < 1.5f &&
            closing(other.position, radius + activeBreed(j).halfWidth + .08f))
            return false;
    }
    return true;
}

bool Garrison::advance(const Scene &scene, std::size_t i, Vec3 goal, float speed, Vec3 player, float dt,
                       bool keepFacing, bool steer) {
    Enemy &enemy = enemies_[i];
    const Vec3 delta = goal - enemy.position;
    const float distance = planar(delta);
    if (distance < .015f || dt <= 0 || (!keepFacing && face(enemy.yaw, delta, dt) > .6f))
        return false;
    const Vec3 forward{delta.x / distance, 0, delta.z / distance};
    const Vec3 side{-forward.z, 0, forward.x};
    const auto tryStep = [&](Vec3 dir) {
        Vec3 next = enemy.position + dir * std::min(distance, speed * dt);
        const float floor = spawns[i].kind == Kind::Rotfish ? goal.y : scene.navigation->ground(next);
        next.y += std::clamp(floor - next.y, -4.f * dt, 4.f * dt);
        if (!clearStep(scene, i, next, player))
            return false;
        enemy.position = next;
        return true;
    };
    if (tryStep(forward))
        return true;
    if (steer) {
        // Slide along the obstruction towards the waypoint before attempting a passing manoeuvre.
        if (std::abs(forward.x) > .05f && std::abs(forward.z) > .05f) {
            const Vec3 x{std::copysign(1.f, forward.x), 0, 0}, z{0, 0, std::copysign(1.f, forward.z)};
            const bool xFirst = std::abs(forward.x) >= std::abs(forward.z);
            if (tryStep(xFirst ? x : z) || tryStep(xFirst ? z : x))
                return true;
        }
        const float hand = i % 2 ? 1.f : -1.f;
        for (float lateral : {hand, -hand})
            if (tryStep(forward * .42f + side * (.9075f * lateral)) || tryStep(side * lateral))
                return true;
    }
    return false;
}

// An enemy that has not noticed anybody walks its beat or stands at the end of it.
void Garrison::duty(const Scene &scene, std::size_t i, Vec3 player, float dt) {
    const Spawn &spawn = spawns[i];
    Enemy &enemy = enemies_[i];
    const Breed &breed = activeBreed(i);
    enemy.rest = std::max(0.f, enemy.rest - dt);
    bool moving = false;
    if (spawn.post != spawn.beat && enemy.rest <= 0) {
        const Vec3 goal = enemy.outbound ? spawn.beat : spawn.post;
        moving = advance(scene, i, goal, breed.walkSpeed, player, dt);
        if (planar(goal - enemy.position) < .02f) { // arrived: stand a while, then walk back
            enemy.outbound = !enemy.outbound;
            enemy.rest = kPause;
        }
    }
    if (moving != std::exchange(enemy.moving, moving))
        enemy.clock = 0;
    enemy.picture = pictureBase(i) + picture(breed, moving ? Act::Walk : Act::Stand, enemy.clock);
}

// An enemy on the hunt closes in along the shortest way and attacks when it can.
void Garrison::hunt(const Scene &scene, std::size_t i, Vec3 player, bool sees, float dt) {
    Enemy &enemy = enemies_[i];
    const Breed &breed = activeBreed(i);
    const Vec3 toPlayer = player - enemy.position;
    const float range = planar(toPlayer);
    enemy.cooldown = std::max(0.f, enemy.cooldown - dt);
    const bool ranged = breed.strike != Strike::Bite;
    const bool inReach = sees && (ranged ? range < kEngage : range < kBiteReach && std::abs(toPlayer.y) < 1.2f);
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
        moving = advance(scene, i, goal, breed.runSpeed, player, dt);
        enemy.picture = picture(breed, moving ? Act::Run : Act::Stand, enemy.clock);
        return;
    }
    if (ranged && sees && range < kHold && breed.runSpeed > 0) {
        face(enemy.yaw, toPlayer, dt);
        // Keep aiming while yielding ground or changing the angle between volleys.
        if (range < 3.8f || enemy.cooldown > breed.pause * .35f) {
            const Vec3 radial = normalize(Vec3{toPlayer.x, 0, toPlayer.z});
            const Vec3 side{-radial.z, 0, radial.x};
            const float hand = enemy.outbound ? 1.f : -1.f;
            const Vec3 retreat = range < 3.8f ? radial * -.9f : Vec3{};
            for (float sign : {hand, -hand}) {
                const Vec3 dir = normalize(retreat + side * sign);
                if (advance(scene, i, enemy.position + dir, breed.runSpeed * .78f, player, dt, true)) {
                    enemy.outbound = sign > 0;
                    moving = true;
                    break;
                }
            }
        }
    } else if (breed.runSpeed > 0 && (ranged || !inReach)) {
        enemy.replan -= dt;
        if (enemy.replan <= 0) {
            if (sees && scene.navigation->walkable(enemy.position, player, breed.halfWidth + .08f))
                enemy.way.assign(1, player);
            else if (enemy.way.size() <= 1 || planar(enemy.way.back() - player) > .9f ||
                     std::abs(enemy.way.back().y - player.y) > .55f ||
                     !scene.navigation->walkable(enemy.position, enemy.way.front(), breed.halfWidth + .08f))
                enemy.way = scene.navigation->route(enemy.position, player, breed.halfWidth + .08f);
            enemy.replan = (enemy.way.empty() ? 2.5f : kReplan) + .07f * float(i % 8);
        }
        while (!enemy.way.empty() && planar(enemy.way.front() - enemy.position) < .22f &&
               std::abs(enemy.way.front().y - enemy.position.y) < .5f)
            enemy.way.erase(enemy.way.begin());
        if (!enemy.way.empty()) {
            std::size_t ahead = 0;
            for (std::size_t k = 1; k < std::min<std::size_t>(enemy.way.size(), 8); ++k)
                if (scene.navigation->walkable(enemy.position, enemy.way[k], breed.halfWidth + .08f))
                    ahead = k;
            enemy.way.erase(enemy.way.begin(), enemy.way.begin() + static_cast<std::ptrdiff_t>(ahead));
            moving = advance(scene, i, enemy.way.front(), breed.runSpeed * (enraged(i) ? 1.4f : 1.f), player, dt, false,
                             true);
        }
    } else
        face(enemy.yaw, toPlayer, dt);
    if (moving != std::exchange(enemy.moving, moving))
        enemy.clock = 0;
    enemy.picture = pictureBase(i) + picture(breed, moving ? Act::Run : Act::Stand, enemy.clock);
}

void Garrison::attack(std::size_t i, Vec3 player, float dt, Combat &combat) {
    Enemy &enemy = enemies_[i];
    const Breed &breed = activeBreed(i);
    const Vec3 toPlayer = player - enemy.position;
    face(enemy.yaw, toPlayer, dt);
    const unsigned at = step(enemy.clock);
    const auto steps =
        static_cast<unsigned>(breed.sequence.empty() ? breed.clip(Act::Attack).count : breed.sequence.size());
    if (at >= steps) {
        enemy.mode = Mode::Hunt;
        enemy.cooldown = breed.pause * (enraged(i) ? .45f : 1.f);
        enemy.outbound = !enemy.outbound;
        enemy.clock = 0;
        return;
    }
    if (enemy.strikes < breed.release.size() && at >= breed.release[enemy.strikes]) {
        ++enemy.strikes;
        if (breed.strike == Strike::Bite) {
            combat.heard.push_back({Noise::Attack, enemy.position, spawns[i].kind, voiceOf(i)});
            if (planar(toPlayer) < kBiteReach + .25f && std::abs(toPlayer.y) < 1.2f) {
                combat.damage += breed.damage;
                combat.damageFrom = enemy.position;
            }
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
            combat.heard.push_back({Noise::Attack, muzzle, spawns[i].kind, voiceOf(i)});
        }
    }
    // Between two key frames of the attack the blended pictures run on towards the next key frame.
    const unsigned key = breed.sequence.empty() ? at : breed.sequence[at];
    const auto sub = static_cast<unsigned>(enemy.clock * kFramesPerSecond * kSubFrames) % kSubFrames;
    enemy.picture = pictureBase(i) + breed.first(Act::Attack) + key * kSubFrames + sub;
}

void Garrison::wound(std::size_t i, float damage, Combat &combat) {
    Enemy &enemy = enemies_[i];
    const bool phaseTwo = enraged(i);
    enemy.health -= damage;
    if (!phaseTwo && enraged(i) && enemy.health > 0) {
        enemy.cooldown = 0;
        combat.heard.push_back({Noise::Alert, enemy.position, spawns[i].kind, voiceOf(i)});
    }
    enemy.struck = kStruck;
    if (!std::exchange(enemy.aware, true))
        combat.heard.push_back({Noise::Alert, enemy.position, spawns[i].kind, voiceOf(i)});
    if (enemy.health <= 0) {
        enemy.clock = 0;
        enemy.leap = 0;
        enemy.mode = Mode::Dying;
        combat.heard.push_back({Noise::Death, enemy.position, spawns[i].kind, voiceOf(i)});
        combat.falls.push_back({enemy.specimen ? Kind::Dog : spawns[i].kind, enemy.position});
        return;
    }
    if (enraged(i) || enemy.leap > 0 || enemy.mode == Mode::Traverse)
        return;
    enemy.shaken += damage;
    const float whole = activeBreed(i).health * enemyHealthScale() * healthFactor;
    if (difficulty == Difficulty::Easy || damage >= kHeavy * whole ||
        (enemy.braced <= 0 && enemy.shaken >= kYield * whole)) {
        enemy.mode = Mode::Pain;
        enemy.clock = 0;
        enemy.shaken = 0;
        enemy.braced = braceTime();
        combat.heard.push_back({Noise::Pain, enemy.position, spawns[i].kind, voiceOf(i)});
    } else if (enemy.mode == Mode::Duty) {
        enemy.mode = Mode::Hunt;
        enemy.clock = enemy.rest = 0;
    }
}

SpecimenProfile specimenProfile(int room, bool mature) {
    const bool intake = room == sector::intake;
    const unsigned variant = mature ? 1u : intake || currentLayout < LayoutVersion::Storeys ? 2u : kCrawler;
    return {variant, kSpecimenBreeds[variant - 1].health * enemyHealthScale()};
}

// Reassign an unseen or fallen patrol on the pod's level to the breached specimen.
// Portal guards, Rotfish and the saved roster size stay intact.
bool Garrison::releaseSpecimen(Scene &scene, int podRoom, Vec3 podCentre, Vec3 podForward, Vec3 podLanding, bool mature,
                               Combat &combat) {
    if (podRoom < 0 || static_cast<std::size_t>(podRoom) >= sectors.size())
        return false;
    const int stage = sectors[static_cast<std::size_t>(podRoom)].level;
    if (stage < 0 || static_cast<std::size_t>(stage) >= levelPatrols.size())
        return false;
    const auto specimen = specimenProfile(podRoom, mature);
    const auto &specimenBreed = kSpecimenBreeds[specimen.variant - 1];
    const Vec3 dir = planar(podForward) > .01f ? normalize(Vec3{podForward.x, 0, podForward.z}) : Vec3{1, 0, 0};
    const Vec3 side{-dir.z, 0, dir.x};

    Vec3 landing{podLanding.x, scene.navigation->ground(podLanding), podLanding.z};
    constexpr std::array<std::pair<float, float>, 7> kLandingOffsets{{
        {0.f, 0.f}, {.38f, 0.f}, {-.32f, 0.f}, {.22f, .52f}, {.22f, -.52f}, {.75f, 0.f}, {-.62f, 0.f},
    }};
    for (const auto [along, across] : kLandingOffsets) {
        Vec3 cand = podLanding + dir * along + side * across;
        cand.y = scene.navigation->ground(cand);
        const int candRoom = sectorAt(cand);
        if (candRoom >= 0 && sectors[static_cast<std::size_t>(candRoom)].level == stage &&
            scene.navigation->walkable(cand, cand + dir * .32f, specimenBreed.halfWidth)) {
            landing = cand;
            break;
        }
    }

    std::optional<std::size_t> chosen;
    float bestScore = -1.f;
    for (int pass = 0; pass < 4 && !chosen; ++pass) {
        for (const auto i : levelPatrols[static_cast<std::size_t>(stage)]) {
            if (i >= enemies_.size())
                continue;
            const auto &spawn = spawns[i];
            const auto &enemy = enemies_[i];
            if (spawn.portalGuard || spawn.kind == Kind::Rotfish || (spawn.crawler && !enemy.placed))
                continue;
            const Vec3 curPos = enemy.placed ? enemy.position : spawn.post;
            const float dist = length(curPos - landing);
            if (pass == 0) {
                if (enemy.specimen || enemy.aware || enemy.mode != Mode::Duty || dist < 18.f)
                    continue;
            } else if (pass == 1) {
                if (enemy.specimen || enemy.aware || enemy.mode != Mode::Duty || dist < 6.5f)
                    continue;
            } else if (pass == 2) {
                if (alive(enemy.mode))
                    continue;
            } else {
                if (enemy.specimen || enemy.aware || enemy.mode != Mode::Duty)
                    continue;
            }
            if (dist > bestScore) {
                bestScore = dist;
                chosen = i;
            }
        }
    }
    if (!chosen)
        return false;

    const std::size_t i = *chosen;
    auto &enemy = enemies_[i];
    enemy.placed = true;
    enemy.specimen = specimen.variant;
    enemy.position = landing;
    enemy.leapFrom = podCentre + Vec3{0, 1.28f, 0};
    enemy.leap = kBreachLeapSeconds;
    enemy.yaw = std::atan2(dir.z, dir.x);
    enemy.health = specimen.health * healthFactor;
    enemy.aware = true;
    enemy.mode = Mode::Hunt;
    enemy.cooldown = .45f;
    enemy.strikes = 0;
    enemy.struck = 0;
    enemy.way.clear();
    enemy.replan = enemy.clock = enemy.rest = 0;
    enemy.picture = pictureBase(i) + specimenBreed.pictures();

    Placement placement{.shown = true, .frame = enemy.picture, .room = sectorAt(landing)};
    placement.stand(enemy.leapFrom, enemy.yaw);
    scene.place(scene.slots.enemies + static_cast<unsigned>(i), placement);
    Box &box = scene.collision[scene.firstMovingBox + i];
    box.lo = enemy.leapFrom - Vec3{specimenBreed.halfWidth, 0, specimenBreed.halfWidth};
    box.hi = enemy.leapFrom + Vec3{specimenBreed.halfWidth, specimenBreed.height, specimenBreed.halfWidth};

    combat.heard.push_back({Noise::Alert, podCentre + dir * 1.35f + Vec3{0, 1.45f, 0}, spawns[i].kind, voiceOf(i)});
    return true;
}

std::vector<Garrison::SavedSpecimen> Garrison::activeSpecimens() const {
    std::vector<SavedSpecimen> out;
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        const Enemy &e = enemies_[i];
        if (e.specimen != 0)
            out.push_back({static_cast<int>(i), e.specimen, e.leap, e.leapFrom});
    }
    return out;
}

bool Garrison::restoreSpecimens(std::span<const SavedSpecimen> list) {
    for (std::size_t a = 0; a < list.size(); ++a) {
        const auto &s = list[a];
        if (s.slot < 0 || s.slot >= std::ssize(enemies_) || s.variant < 1 || s.variant > kSpecimenBreeds.size() ||
            s.leap < 0.f || s.leap > kBreachLeapSeconds + .05f)
            return false;
        const auto idx = static_cast<std::size_t>(s.slot);
        if (idx >= spawns.size() || spawns[idx].portalGuard || spawns[idx].kind == Kind::Rotfish)
            return false;
        for (std::size_t b = a + 1; b < list.size(); ++b)
            if (list[b].slot == s.slot)
                return false;
    }
    for (Enemy &e : enemies_) {
        e.specimen = 0;
        e.leap = 0;
        e.leapFrom = {};
    }
    for (const auto &s : list) {
        auto &e = enemies_[static_cast<std::size_t>(s.slot)];
        e.specimen = s.variant;
        e.leap = std::min(s.leap, kBreachLeapSeconds);
        e.leapFrom = s.leapFrom;
    }
    for (const auto &e : enemies_)
        if (e.mode == Mode::Traverse && (e.specimen != kCrawler || e.way.empty() || e.way.size() > 4))
            return false;
    return true;
}

void Garrison::tick(Scene &scene, Vec3 player, float dt, Combat &combat) {
    noiseTime = std::max(0.f, noiseTime - dt);
    const int playerRoom = sectorAt(player);
    const int level = sectors[playerRoom].level;
    for (const std::size_t i : levelPatrols[level]) {
        const Spawn &spawn = spawns[i];
        Enemy &enemy = enemies_[i];
        if (waves_ && !enemy.placed)
            continue;
        if (!enemy.placed && spawn.crawler)
            enemy.specimen = kCrawler;
        const Breed &breed = activeBreed(i);
        if (!std::exchange(enemy.placed, true)) {
            const Vec3 along = spawn.beat - spawn.post;
            enemy.position = spawn.post;
            // A sentry without a beat looks south, towards the door of its sector.
            enemy.yaw = spawn.post == spawn.beat ? std::numbers::pi_v<float> / 2 : std::atan2(along.z, along.x);
            enemy.health = breed.health * enemyHealthScale() * healthFactor;
            enemy.picture = pictureBase(i) + (enemy.mode == Mode::Dead
                                                  ? breed.first(Act::Death) + breed.clip(Act::Death).count * kSubFrames - 1
                                                  : breed.first(Act::Stand));
        }

        if (enemy.mode != Mode::Pain)
            enemy.braced = std::max(0.f, enemy.braced - dt);
        const Vec3 previousPosition = enemy.position;
        int enemyRoom = sectorAt(previousPosition);
        Vec3 visualPos = enemy.position;
        if (enemy.leap > 0 && alive(enemy.mode)) {
            enemy.leap = std::max(0.f, enemy.leap - dt);
            const float u = 1.f - enemy.leap / kBreachLeapSeconds;
            const float smoothXZ = u * (2.f - u);
            visualPos.x = std::lerp(enemy.leapFrom.x, enemy.position.x, smoothXZ);
            visualPos.z = std::lerp(enemy.leapFrom.z, enemy.position.z, smoothXZ);
            visualPos.y = std::lerp(enemy.leapFrom.y, enemy.position.y, u * u) + .54f * 4.f * u * (1.f - u);
            if (u > .32f)
                face(enemy.yaw, player - visualPos, dt * 2.2f);
            constexpr unsigned leapPics = kSpecimenLeapClip.count * kSubFrames;
            const auto leapFrame = std::min(leapPics - 1, static_cast<unsigned>(u * float(leapPics)));
            enemy.picture = pictureBase(i) + breed.pictures() + leapFrame;
            if (enemy.leap <= 0) {
                enemy.clock = 0;
                if (enemy.specimen == kCrawler)
                    planTraverse(scene, enemy, player);
            }
        } else if (enemy.mode != Mode::Dead) {
            // The player is seen from the same or the next sector with nothing between the two pairs of eyes,
            // and heard when close by on the same level.
            const Vec3 eyes = enemy.position + Vec3{0, breed.eyes, 0}, line = player + Vec3{0, kPlayerEyes, 0} - eyes;
            const float range = length(line);
            const bool sees = adjoining(enemyRoom, playerRoom) && (range < kSight * sightFactor || enemy.aware) &&
                              scene.castRay(eyes, normalize(line), range) >= range;
            const Vec3 toPlayer = player - enemy.position;
            const bool hears = planar(toPlayer) < (noiseTime > 0 ? 34.f : kHearing * std::min(1.f, sightFactor)) &&
                               std::abs(toPlayer.y) < kStorey && enemyRoom == playerRoom;
            // Whoever has lost the player to the portal goes back to his post.
            if (enemy.aware && enemy.mode == Mode::Hunt && sectors[enemyRoom].level != level) {
                enemy.aware = false;
                enemy.mode = Mode::Duty;
                enemy.way.clear();
            }
            if (!enemy.aware && alive(enemy.mode) && (sees || hears)) {
                enemy.aware = true;
                combat.heard.push_back({Noise::Alert, enemy.position, spawns[i].kind, voiceOf(i)});
                if (enemy.mode == Mode::Duty)
                    enemy.mode = Mode::Hunt;
                enemy.rest = 0;
            }

            if (enemy.mode != Mode::Duty)
                enemy.rest = std::max(0.f, enemy.rest - dt);
            enemy.clock += dt;
            switch (enemy.mode) {
            case Mode::Duty:
                duty(scene, i, player, dt);
                break;
            case Mode::Hunt:
                if (enemy.specimen == kCrawler && enemy.rest <= 0 && enemyRoom == playerRoom && range > 5.f)
                    planTraverse(scene, enemy, player);
                if (enemy.mode == Mode::Hunt)
                    hunt(scene, i, player, sees, dt);
                break;
            case Mode::Attack:
                if (sees)
                    attack(i, player, dt, combat);
                else {
                    enemy.mode = Mode::Hunt;
                    enemy.clock = enemy.replan = 0;
                    enemy.way.clear();
                }
                break;
            case Mode::Traverse:
                traverse(enemy, dt);
                enemy.picture = pictureBase(i) + picture(breed, Act::Run, enemy.clock);
                break;
            case Mode::Evade: {
                face(enemy.yaw, toPlayer, dt);
                const bool ready = enemy.clock >= .12f;
                const bool moving = ready && !enemy.way.empty() &&
                    advance(scene, i, enemy.way.front(), breed.runSpeed * 1.2f, player, dt, true);
                enemy.picture = pictureBase(i) + picture(breed, moving ? Act::Run : Act::Stand, enemy.clock);
                if ((ready && !moving) || enemy.clock >= .52f) {
                    enemy.mode = Mode::Hunt;
                    enemy.clock = enemy.replan = 0;
                    enemy.way.clear();
                }
                break;
            }
            case Mode::Pain:
                enemy.picture = pictureBase(i) + picture(breed, Act::Pain, enemy.clock);
                if (step(enemy.clock) >= breed.clip(Act::Pain).count) {
                    enemy.mode = Mode::Hunt;
                    enemy.clock = 0;
                }
                break;
            case Mode::Dying:
                if (enemy.specimen == kCrawler) {
                    const float fall = 18.f * enemy.clock * dt;
                    const float stepDown = scene.castRay(enemy.position + Vec3{0, .05f, 0}, {0, -1, 0}, fall + .05f);
                    enemy.position.y -= std::max(0.f, stepDown - .05f);
                    if (stepDown >= fall + .05f && enemy.clock < 2.f) {
                        enemy.picture = pictureBase(i) + picture(breed, Act::Pain, enemy.clock);
                        break;
                    }
                }
                enemy.picture = pictureBase(i) + picture(breed, Act::Death, enemy.clock);
                if (step(enemy.clock) >= breed.clip(Act::Death).count)
                    enemy.mode = Mode::Dead;
                break;
            case Mode::Dead:
                break;
            }
            visualPos = enemy.position;
        }

        // A body on the floor is no obstacle.
        const bool standing = alive(enemy.mode);
        const float top = standing ? breed.height : 0.f, sunk = standing ? 0.f : 100.f;
        Box &box = scene.collision[scene.firstMovingBox + i];
        box.lo = visualPos - Vec3{breed.halfWidth, sunk, breed.halfWidth};
        box.hi = visualPos + Vec3{breed.halfWidth, top - sunk, breed.halfWidth};
        const bool dissolved =
            enemy.mode == Mode::Dead && !enemy.specimen && (spawn.kind == Kind::OldOne || spawn.kind == Kind::Tarspawn);
        if (enemy.position.x != previousPosition.x || enemy.position.z != previousPosition.z) {
            enemyRoom = sectorAt(enemy.position);
            // One that floats, swims or flows makes no steps.
            const bool walks = enemy.specimen || (spawn.kind != Kind::Scrag && spawn.kind != Kind::Rotfish &&
                                                  spawn.kind != Kind::Tarspawn);
            enemy.tread += planar(enemy.position - previousPosition);
            if (walks && standing && enemy.leap <= 0 && enemy.mode != Mode::Traverse &&
                enemy.tread > kStride * std::max(1.f, breed.height)) {
                enemy.tread = 0;
                combat.steps.push_back({enemy.position, breed.height > 2});
            }
        }
        Placement placement{.shown = !dissolved, .frame = enemy.picture, .room = enemyRoom};
        const float hover =
            !enemy.specimen && spawn.kind == Kind::Scrag && standing ? .38f + .12f * std::sin(enemy.clock * 3.f) : 0.f;
        placement.stand(visualPos + Vec3{0, hover, 0}, enemy.yaw);
        if (enemy.mode == Mode::Traverse)
            orientCrawler(enemy, placement);

        box.lo.y += hover;
        box.hi.y += hover;
        enemy.struck = std::max(0.f, enemy.struck - dt);
        const float modelScale = enemy.specimen                ? 1.f
                                 : spawn.kind == Kind::Chthon  ? .67f
                                 : spawn.kind == Kind::OldOne  ? .70f
                                 : spawn.kind == Kind::Rotfish ? .58f
                                                               : 1.f;
        const float size =
            modelScale * (1 + (enemy.specimen ? 0.f : kBuild * (float(i * 37 % 17) / 8 - 1))) *
            (1 + kStart * enemy.struck / kStruck);
        placement.x = placement.x * size;
        placement.y = placement.y * size;
        placement.z = placement.z * size;
        if (!enemy.specimen && spawn.kind == Kind::Rotfish && standing) {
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
            else if (hitPlayer) {
                combat.damage += shot.damage;
                combat.damageFrom = shot.position - direction * 2.f;
            }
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

std::optional<WoundFluid> Garrison::shoot(Scene &scene, Vec3 eye, Vec3 direction, float reach, float damage, Combat &combat) {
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
        return std::nullopt;
    wound(hit, damage, combat);
    return fluidOf(hit);
}

void Garrison::reactToShot(const Scene &scene, Vec3 origin, Vec3 direction, float distance) {
    const Vec3 lateral = normalize(Vec3{-direction.z, 0, direction.x});
    if (planar(lateral) < .5f)
        return;
    const Vec3 shooter = origin - Vec3{0, kPlayerEyes, 0};
    for (auto i : levelPatrols[sectors[sectorAt(origin)].level]) {
        Enemy &enemy = enemies_[i];
        const Breed &breed = activeBreed(i);
        if (!enemy.placed || enemy.leap > 0 || (enemy.mode != Mode::Hunt && enemy.mode != Mode::Duty) ||
            (enemy.aware && enemy.rest > 0) || breed.runSpeed < 3.f || spawns[i].kind == Kind::Rotfish)
            continue;
        const Vec3 chest = enemy.position + Vec3{0, breed.height * .55f, 0};
        const float along = dot(chest - origin, direction);
        if (along < 1.f || along > std::min(distance, kSight))
            continue;
        const Vec3 miss = chest - (origin + direction * along);
        const float gap = length(miss);
        if (gap > breed.halfWidth + .9f ||
            scene.castRay(chest, -normalize(miss), gap) < gap)
            continue;
        const float side = dot(miss, lateral) >= 0 ? 1.f : -1.f;
        for (float sign : {side, -side}) {
            const Vec3 offset = lateral * sign;
            const Vec3 goal = enemy.position + offset * 1.65f;
            if (!clearStep(scene, i, enemy.position + offset * .45f, shooter) ||
                !clearStep(scene, i, goal, shooter))
                continue;
            enemy.way.assign(1, goal);
            enemy.mode = Mode::Evade;
            enemy.aware = true;
            enemy.rest = 2.4f + .16f * float(i % 5);
            enemy.clock = 0;
            break;
        }
    }
}

void Garrison::blast(Vec3 centre, float radius, float damage, Combat &combat) {
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        if (!enemies_[i].placed || !alive(enemies_[i].mode))
            continue;
        const Vec3 body = enemies_[i].position + Vec3{0, activeBreed(i).height * .5f, 0};
        if (const float distance = length(body - centre); distance < radius) {
            wound(i, damage * (1 - distance / radius), combat);
            combat.blastWounds.push_back({body, fluidOf(i)});
        }
    }
}

bool Garrison::hunting(const Door &door, float distance) const {
    return std::ranges::any_of(levelPatrols[sectors[door.a].level], [&](std::size_t i) {
        const auto &enemy = enemies_[i];
        return enemy.aware && alive(enemy.mode) && std::abs(enemy.position.y - door.base) < 2.f &&
               door.distance(enemy.position) < distance;
    });
}

void Garrison::glow(std::vector<gpu::Lamp> &lamps) const {
    if (boss_ && bossHealth() > 0 && lamps.size() < gpu::kFlashes) {
        const auto p = enemies_[*boss_].position;
        lamps.push_back({{p.x, p.y + 1.3f, p.z, .35f},
                         enraged(*boss_) ? gpu::vec4{18, .4f, .1f, 0} : gpu::vec4{2, 4, 9, 0},
                         {.y = 1}});
    }
    for (const Projectile &shot : projectiles_)
        if (shot.life > 0 && lamps.size() < gpu::kFlashes)
            lamps.push_back({{shot.position.x, shot.position.y, shot.position.z, .1f}, {5, 1.5f, .3f, 0}, {}});
}

void Garrison::appendStanding(int level, std::vector<Body> &bodies) const {
    for (const auto i : levelPatrols[level])
        if (spawns[i].kind != Kind::Rotfish && enemies_[i].placed && alive(enemies_[i].mode) && enemies_[i].leap <= 0)
            bodies.push_back({enemies_[i].position, activeBreed(i).halfWidth, activeBreed(i).height});
}

unsigned Garrison::guardsLeft(int stage) const {
    return static_cast<unsigned>(std::ranges::count_if(levelPatrols[stage], [&](std::size_t i) {
        return i < enemies_.size() && spawns[i].portalGuard && alive(enemies_[i].mode);
    }));
}

Garrison::Tally Garrison::tally(int level) const {
    Tally tally{};
    for (const auto i : levelPatrols[level]) {
        ++tally.all;
        tally.fallen += !alive(enemies_[i].mode);
    }
    return tally;
}

unsigned Garrison::fallen() const {
    return static_cast<unsigned>(std::ranges::count_if(enemies_, [](const Enemy &e) { return !alive(e.mode); }));
}
