#include "Deathmatch.h"
#include "Navigation.h"
#include "Scene.h"
#include "Station.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>

namespace {
constexpr float radius = .32f;
constexpr Vec3 chest{0, .94f, 0};

Loadout starter() {
    Loadout kit;
    kit.weapon = Weapon::Shotgun;
    kit.owned[static_cast<unsigned>(kit.weapon)] = true;
    kit.rounds(Ammo::Shells) = 20;
    return kit;
}

std::optional<Take> give(Loadout &kit, Item item) {
    if (item == Item::Health && kit.health < kMaxHealth) {
        kit.health = std::min(float(kMaxHealth), kit.health + kHealthKit);
        return Take::Health;
    }
    if (item == Item::Armour && kit.armour < kArmourSuit) {
        kit.armour = kArmourSuit;
        return Take::Armour;
    }
    const auto found = std::ranges::find(weaponItems, item);
    const bool weapon = found != weaponItems.end();
    if (!weapon && (item < Item::Shells || item > Item::Cells))
        return {};
    const auto slot = weapon ? 1 + (found - weaponItems.begin()) : 0;
    const Ammo ammo = weapon ? guns[slot].ammo : static_cast<Ammo>(int(item) - int(Item::Shells));
    const auto supply = supplies[static_cast<unsigned>(ammo)];
    const bool newlyArmed = weapon && !kit.owned[slot];
    if (!newlyArmed && kit.rounds(ammo) >= supply.most)
        return {};
    const auto hasRounds = [&](const Gun &gun) {
        return gun.perShot && kit.ready(static_cast<Weapon>(&gun - guns.data()));
    };
    const bool outOfAmmo = kit.weapon == Weapon::Axe && std::ranges::none_of(guns, hasRounds);
    kit.rounds(ammo) = std::min(supply.most, kit.rounds(ammo) + supply.box);
    if (newlyArmed) {
        kit.owned[slot] = true;
        kit.weapon = static_cast<Weapon>(slot);
    } else if (outOfAmmo) {
        for (std::size_t n = 1; n < guns.size(); ++n)
            if (guns[n].ammo == ammo && kit.ready(static_cast<Weapon>(n)))
                kit.weapon = static_cast<Weapon>(n);
    }
    return weapon ? Take::Weapon : Take::Ammo;
}
} // namespace

Deathmatch::Deathmatch(const Scene &scene, int level, unsigned seed) : rng_(seed) {
    starts_.push_back(kArrivals[level].feet);
    for (auto i : levelPatrols[level]) {
        const auto at = spawns[i].post;
        if (spawns[i].kind != Kind::Rotfish && std::abs(at.y - floorY) < .1f &&
            scene.navigation->walkable(at, at, radius) &&
            std::ranges::none_of(starts_, [&](Vec3 p) { return length(p - at) < 2; }))
            starts_.push_back(at);
    }
    for (std::size_t i = 0; i < pickups.size(); ++i)
        if (sectors[pickupRooms[i]].level == level)
            supplies_.push_back(i);
    refill_.resize(supplies_.size());
}

void Deathmatch::spawn(Station &s, int id) {
    auto &f = fighters_[id];
    std::shuffle(starts_.begin(), starts_.end(), rng_);
    float best = -1e9f;
    for (Vec3 point : starts_) {
        float nearest = 1000;
        int nearbyFighters = 0;
        for (int j = 0; j < participants; ++j)
            if (j != id && alive(j)) {
                const float distance = length(point - position(j));
                nearest = std::min(nearest, distance);
                nearbyFighters += distance < 12.f;
            }
        // A little breathing room, within running distance of the next fight.
        float score = -std::abs(nearest - 16.f) - (nearest < 6.f ? 100.f : 0.f);
        score -= 4.f * nearbyFighters;
        if (id && quiet_ > 9.f && alive(0))
            score -= .8f * std::abs(length(point - position(0)) - 16.f);
        if (score > best) {
            f.feet = point;
            best = score;
        }
    }
    if (id && quiet_ > 9.f && length(f.feet - position(0)) < 22.f)
        quiet_ = 0;
    f.blocked = f.detour = 0;
    f.kit = starter();
    f.respawn = f.think = f.gait = 0;
    f.moving = false;
    f.shield = 1.5f;
    f.reload = .5f;
    if (!id)
        s.protection = f.shield;
    f.target = -1;
    f.route.clear();
    if (!id) {
        s.loadout = f.kit;
        s.dead = false;
        s.fade = s.recoil = 0;
        s.sinceShot_ = 10;
        s.feet_ = f.feet;
        playerSpawn = f.feet;
    }
}

float Deathmatch::trace(Vec3 eye, Vec3 dir, float reach, int shooter, int &victim) const {
    victim = -1;
    for (int i = 0; i < participants; ++i) {
        if (i == shooter || !alive(i))
            continue;
        const Vec3 at = position(i);
        const Box box{at - Vec3{radius, 0, radius}, at + Vec3{radius, 1.72f, radius}};
        const float hit = box.enteredBy(eye, dir, reach);
        if (hit < reach) {
            reach = hit;
            victim = i;
        }
    }
    return reach;
}

void Deathmatch::damage(Station &s, int victim, int shooter, float amount) {
    if (finished() || !alive(victim) || fighters_[victim].shield > 0 || amount <= 0)
        return;
    auto &f = fighters_[victim];
    if (!victim)
        s.hurt(amount);
    else {
        const float absorbed = std::min(f.kit.armour, amount * kArmourShare);
        f.kit.armour -= absorbed;
        f.kit.health -= amount - absorbed;
    }
    if (victim ? f.kit.health > 0 : !s.dead)
        return;
    fall(victim);
    if (shooter >= 0)
        fighters_[shooter].frags += shooter == victim ? -1 : 1;
    s.notify(shooter < 0 || shooter == victim ? std::format("{} FELL", names[victim])
                                              : std::format("{} FRAGGED {}", names[shooter], names[victim]));
}

void Deathmatch::fall(int id) {
    auto &f = fighters_[id];
    auto &body = bodies_[id * bodiesPerFighter + (f.deaths++ % bodiesPerFighter)];
    body = {.feet = f.feet, .yaw = f.yaw, .age = 0};
    f.respawn = 2.5f;
}

void Deathmatch::updateBodies(Scene &scene, float dt) {
    constexpr unsigned poses = deathClip.count * kSubFrames;
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        auto &body = bodies_[i];
        if (body.age >= bodyLifetime)
            continue;
        body.age += dt;
        Placement pose{.shown = body.age < bodyLifetime, .room = sectorAt(body.feet)};
        if (pose.shown) {
            body.speed += 9.8f * dt;
            const float drop = body.speed * dt;
            const float dist = scene.castRay(body.feet + Vec3{0, .05f, 0}, {0, -1, 0}, drop + .051f);
            body.feet.y -= std::clamp(dist - .05f, 0.f, drop);
            if (dist < drop + .05f)
                body.speed = 0;
            pose.frame = std::min(poses - 1, static_cast<unsigned>(body.age * 10 * kSubFrames));
            if (body.age > restUntil)
                pose.frame +=
                    static_cast<unsigned>(crumbleFrames * (body.age - restUntil) / (bodyLifetime - restUntil));
            pose.stand(body.feet, body.yaw);
        }
        scene.place(scene.slots.corpses + static_cast<unsigned>(i), pose);
    }
}

void Deathmatch::collect(Station &s, Scene &scene, float dt) {
    for (std::size_t n = 0; n < supplies_.size(); ++n) {
        const auto i = supplies_[n];
        const auto &p = pickups[i];
        refill_[n] = std::max(0.f, refill_[n] - dt);
        for (int id = 0; !refill_[n] && id < participants; ++id) {
            if (!alive(id) || length(position(id) - p.at) > 1.1f)
                continue;
            if (auto take = give(id ? fighters_[id].kit : s.loadout, p.item)) {
                refill_[n] = *take == Take::Weapon ? 20.f : 15.f;
                if (!id) {
                    s.taken.push_back(*take);
                    s.notify(*take == Take::Weapon
                                 ? guns[1 + (std::ranges::find(weaponItems, p.item) - weaponItems.begin())].name
                             : *take == Take::Armour ? "ARMOUR"
                             : *take == Take::Health ? "HEALTH"
                                                     : "AMMO");
                }
            }
        }
        Placement item{.shown = refill_[n] == 0, .room = pickupRooms[i]};
        if (item.shown)
            item.stand(p.at + Vec3{0, .17f, 0}, s.elapsed + float(i));
        scene.place(scene.slots.items + static_cast<unsigned>(i), item);
    }
}

void Deathmatch::bot(Station &s, Scene &scene, int id, float dt) {
    auto &f = fighters_[id];
    const Vec3 eye = f.feet + Vec3{0, 1.5f, 0};
    f.think -= dt;
    f.reload -= dt;
    f.detour -= dt;
    f.moving = false;
    if (f.think <= 0) {
        f.think = .32f + .035f * id;
        f.target = -1;
        float best = 1e9f;
        Vec3 goal = f.feet;
        for (int j = 0; j < participants; ++j) {
            if (id == j || !alive(j))
                continue;
            const Vec3 delta = position(j) + chest - eye;
            const float distance = length(delta);
            const bool visible = distance < 30 && adjoining(sectorAt(f.feet), sectorAt(position(j))) &&
                                 scene.castRay(eye, normalize(delta), distance) >= distance;
            const float cost = distance + (visible ? 0.f : 1000.f);
            if (cost < best) {
                best = cost;
                f.target = visible ? j : -1;
                goal = position(j);
            }
        }
        // On the way to a fight, detour for an upgrade, shells or a needed medkit.
        if (f.target < 0 || f.kit.health < 40) {
            float near = f.kit.health < 40 ? 16.f : 9.f;
            for (std::size_t n = 0; n < supplies_.size(); ++n) {
                const auto &p = pickups[supplies_[n]];
                const float distance = length(p.at - f.feet);
                Loadout preview = f.kit;
                if (refill_[n] == 0 && distance < near && give(preview, p.item) &&
                    (f.kit.health >= 40 || p.item == Item::Health)) {
                    near = distance;
                    goal = p.at;
                }
            }
        }
        // Break a repeated failed approach (a blocked doorway or unreachable pickup).
        if (f.blocked > 1.4f) {
            std::uniform_int_distribution<std::size_t> pick(0, starts_.size() - 1);
            for (int attempt = 0; attempt < 4; ++attempt) {
                const Vec3 exit = starts_[pick(rng_)];
                if (length(exit - f.feet) < 3.f)
                    continue;
                auto way = scene.navigation->route(f.feet, exit, radius);
                if (way.empty())
                    continue;
                f.route = std::move(way);
                f.goal = exit;
                f.detour = 3.f;
                break;
            }
            f.blocked = 0;
        }
        if (f.detour <= 0 && (f.route.empty() || length(goal - f.goal) > 1.f)) {
            f.goal = goal;
            f.route = scene.navigation->walkable(f.feet, goal, radius) ? std::vector<Vec3>{goal}
                                                                       : scene.navigation->route(f.feet, goal, radius);
        }
    }
    const bool duel = f.target >= 0 && alive(f.target);
    bool firingLane = false;
    Vec3 heading{};
    if (duel) {
        const Vec3 delta = position(f.target) + chest - eye;
        const float distance = length(delta);
        heading = normalize(delta);
        firingLane = scene.castRay(eye, heading, distance) >= distance;
        if (firingLane && f.reload <= 0) {
            if (!f.kit.ready(f.kit.weapon)) {
                f.kit.weapon = Weapon::Axe;
                for (std::size_t j = 1; j < guns.size(); ++j)
                    if (f.kit.ready(static_cast<Weapon>(j)))
                        f.kit.weapon = static_cast<Weapon>(j);
            }
            const auto &gun = gunOf(f.kit.weapon);
            if (gun.fire != Fire::Melee || distance < 1.8f) {
                const Vec3 side = normalize(Vec3{-heading.z, 0, heading.x});
                std::uniform_real_distribution<float> error(-.065f, .065f);
                CameraView aim{
                    .eye = eye, .forward = normalize(heading + side * error(rng_)), .right = side, .up = {0, 1, 0}};
                s.discharge(scene, aim, f.kit.weapon, id);
                f.kit.rounds(gun.ammo) -= gun.perShot;
                f.reload = gun.reload + .10f;
                s.botReports.emplace_back(f.kit.weapon, f.feet);
            }
        }
    }
    while (!f.route.empty() && length(f.route.front() - f.feet) < .37f)
        f.route.erase(f.route.begin());
    Vec3 walk = f.route.empty() ? Vec3{} : f.route.front() - f.feet;
    const Vec3 alongRoute = walk;
    if (firingLane && f.target == 0)
        quiet_ = 0;
    if (f.detour <= 0 && firingLane && f.kit.weapon != Weapon::Axe && length(position(f.target) - f.feet) < 10.f &&
        length(f.goal - position(f.target)) < 2.f) {
        const float hand = std::sin(s.elapsed * .95f + id) < 0 ? -1.f : 1.f;
        walk = Vec3{-heading.z, 0, heading.x} * hand;
    }
    const auto step = [&](Vec3 direction) {
        direction.y = 0;
        const Vec3 next = f.feet + normalize(direction) * std::min(length(direction), 4.8f * dt);
        if (next == f.feet || !scene.navigation->walkable(f.feet, next, radius))
            return false;
        for (int j = 0; j < participants; ++j) {
            if (j == id || !alive(j))
                continue;
            const float distance = length(next - position(j));
            if (distance < .72f && distance < length(f.feet - position(j)))
                return false;
        }
        f.feet = {next.x, scene.navigation->ground(next), next.z};
        return true;
    };
    f.moving = step(walk) || (walk != alongRoute && (step(alongRoute) || step(walk * -1.f)));
    if (f.moving) {
        f.gait += dt;
        f.blocked = 0;
    } else if (!firingLane || length(walk) > .1f)
        f.blocked += dt;
    if (!duel)
        heading = walk;
    if (std::hypot(heading.x, heading.z) > .01f)
        f.yaw = std::atan2(heading.z, heading.x);
}

void Deathmatch::tick(Station &s, Scene &scene, Vec3 player, float dt) {
    if (!started_) {
        for (auto &f : fighters_)
            f.respawn = 1;
        for (int id = 0; id < participants; ++id)
            spawn(s, id);
        started_ = true;
    } else if (!playerSpawn)
        fighters_[0].feet = player;
    if (alive(0)) {
        quiet_ += dt;
        const auto axis = scene.placements[scene.slots.body].x;
        fighters_[0].yaw = std::atan2(axis.z, axis.x);
    } else
        quiet_ = 0;
    remaining = std::max(0., remaining - dt);
    if (finished())
        return;
    // Environmental damage also counts as a death and starts the same respawn timer.
    if (s.dead && alive(0)) {
        fall(0);
    }
    for (int id = 0; id < participants; ++id) {
        auto &f = fighters_[id];
        f.shield = std::max(0.f, f.shield - dt);
        if (f.respawn > 0) {
            f.respawn -= dt;
            if (f.respawn <= 0)
                spawn(s, id);
        } else if (id)
            bot(s, scene, id, dt);
        if (!id)
            continue;
        Placement pose{.shown = alive(id), .room = sectorAt(f.feet)};
        if (pose.shown) {
            const bool running = f.moving;
            const auto clip = kBodyClips[running ? 1 : 0];
            pose.frame =
                (running ? kBodyClips[0].count * kSubFrames : 0) +
                static_cast<unsigned>((running ? f.gait : s.elapsed) * 10 * kSubFrames) % (clip.count * kSubFrames);
            pose.stand(f.feet, f.yaw);
        }
        scene.place(scene.slots.enemies + id - 1, pose);
        scene.collision[scene.firstMovingBox + id - 1] =
            pose.shown ? Box{f.feet - Vec3{radius, 0, radius}, f.feet + Vec3{radius, 1.72f, radius}}
                       : Box{{0, -100, 0}, {0, -100, 0}};
    }
    updateBodies(scene, dt);
    collect(s, scene, dt);
}

std::string Deathmatch::status() const {
    const int seconds = static_cast<int>(std::ceil(remaining));
    return std::format("DEATHMATCH  {}:{:02}   FRAGS {}", seconds / 60, seconds % 60, frags(0));
}

std::vector<std::string> Deathmatch::results() const {
    std::array<int, participants> order{};
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (frags(a) != frags(b))
            return frags(a) > frags(b);
        return fighters_[a].deaths < fighters_[b].deaths;
    });
    std::vector<std::string> lines{"DEATHMATCH RESULTS", "NAME           FRAGS   DEATHS"};
    for (int i : order)
        lines.push_back(std::format("{:<12} {:>5} {:>8}", names[i], frags(i), fighters_[i].deaths));
    return lines;
}
