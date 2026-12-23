#include "levels/Objectives.h"
#include "game/Deathmatch.h"
#include "game/ai/Navigation.h"
#include "world/Scene.h"
#include "game/Station.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>

namespace {
constexpr float radius = .32f;
constexpr Vec3 chest{0, .94f, 0};

// Placement::stand uses the local positive X axis as the model's forward direction.
float facing(float yaw, Vec3 offset) {
    const float span = std::hypot(offset.x, offset.z);
    if (span < .001f)
        return 1.f;
    return (std::cos(yaw) * offset.x + std::sin(yaw) * offset.z) / span;
}

void turnToward(float &yaw, Vec3 direction, float dt) {
    if (std::hypot(direction.x, direction.z) < .01f)
        return;
    constexpr float fullTurn = 6.2831853f;
    const float delta = std::remainder(std::atan2(direction.z, direction.x) - yaw, fullTurn);
    yaw = std::remainder(yaw + std::clamp(delta, -3.8f * dt, 3.8f * dt), fullTurn);
}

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

Deathmatch::Deathmatch(const Scene &scene, int level, unsigned seed, bool infection, ArenaRules rules)
    : remaining(infection ? evacuation : 60. * std::clamp(rules.minutes, 1, 30)),
      active_(infection ? participants : std::clamp(rules.bots, 1, botCount) + 1),
      skill_(infection ? 1 : std::clamp(rules.skill, 0, 2)), infection_(infection), rng_(seed),
      reservoir_(level == levels::Reservoir && scene.pump.room >= 0) {
    if (reservoir_)
        perches_.push_back(scene.pump.overlook);
    starts_.push_back(kArrivals[level].feet);
    for (auto i : levelPatrols[level]) {
        const auto at = spawns[i].post;
        const float roomBase = sectors[spawnRooms[i]].base;
        if (scene.arenaRooms[spawnRooms[i]] && at.y > roomBase + 1.f && scene.navigation->walkable(at, at, radius))
            perches_.push_back(at);
        if (scene.arenaRooms[spawnRooms[i]] && spawns[i].kind != Kind::Rotfish && std::abs(at.y - roomBase) < .1f &&
            scene.navigation->walkable(at, at, radius) &&
            std::ranges::none_of(starts_, [&](Vec3 p) { return length(p - at) < 2; }))
            starts_.push_back(at);
    }
    for (std::size_t i = 0; i < pickups.size(); ++i)
        if (scene.arenaRooms[pickupRooms[i]] && sectors[pickupRooms[i]].level == level)
            supplies_.push_back(i);
    if (reservoir_) {
        // Give each branch a spawn even when campaign patrols all occupy the main hall.
        for (int room = 0; room < std::ssize(sectors); ++room) {
            if (!scene.arenaRooms[room])
                continue;
            const auto &s = sectors[room];
            const Vec3 origin = s.centre() + Vec3{0, s.base, 0};
            for (float dx : {0.f, -4.f, 4.f})
                for (float dz : {-4.f, 4.f}) {
                    const Vec3 point = origin + Vec3{dx, 0, dz};
                    if (!s.contains(point.x, point.z, -1.f) || !scene.navigation->walkable(point, point, .42f) ||
                        std::abs(scene.navigation->ground(point) - s.base) > .12f ||
                        std::ranges::any_of(starts_, [&](Vec3 p) { return length(p - point) < 3.f; }))
                        continue;
                    if (!scene.navigation->route(scene.pump.firstLanding, point, radius).empty())
                        starts_.push_back(point);
                }
        }
    }
    refill_.resize(supplies_.size());
}

void Deathmatch::spawn(Station &s, int id) {
    auto &f = fighters_[id];
    std::shuffle(starts_.begin(), starts_.end(), rng_);
    float best = -1e9f;
    const bool quietSpawn = id && quiet_ > 9.f && alive(0);
    const int playerRoom = quietSpawn ? sectorAt(position(0)) : -1;
    for (Vec3 point : starts_) {
        float nearest = 1000;
        int nearbyFighters = 0, sameRoom = 0;
        const int room = (reservoir_ || quietSpawn) ? sectorAt(point) : -1;
        for (int j = 0; j < active_; ++j)
            if (j != id && alive(j)) {
                const float distance = length(point - position(j));
                nearest = std::min(nearest, distance);
                nearbyFighters += distance < 12.f;
                if (reservoir_ && sectorAt(position(j)) == room) ++sameRoom;
            }
        // A little breathing room, within running distance of the next fight.
        float score = -std::abs(nearest - 16.f) - (nearest < 6.f ? 100.f : 0.f);
        score -= 4.f * nearbyFighters + 12.f * sameRoom;
        if (quietSpawn) {
            // A nearby room can still be several doors away on a folded arena.
            // Send a respawn to the same part of the map; perception still governs the duel.
            score -= 2.f * std::abs(length(point - position(0)) - 13.f);
            if (!adjoining(room, playerRoom))
                score -= 30.f;
        }
        if (score > best) {
            f.feet = point;
            best = score;
        }
    }
    if (quietSpawn && adjoining(sectorAt(f.feet), playerRoom) && length(f.feet - position(0)) < 22.f)
        quiet_ = 5.f;
    f.blocked = f.detour = f.memory = f.stride = f.patrolTime = 0;
    f.seekingHealth = false;
    f.aimTime = f.coverCooldown = 0;
    f.hitBy = f.contactId = -1;
    f.cover.reset();
    f.hasSearchFlank = f.coveringKit = false;
    f.burstShots = 0;
    f.kit = starter();
    if (infected(id)) {
        f.kit = Loadout{};
        f.kit.health = 220;
    }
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
    for (int i = 0; i < active_; ++i) {
        if (i == shooter || allies(i, shooter) || !alive(i))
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

void Deathmatch::damage(Station &s, int victim, int shooter, float amount, std::optional<Vec3> from) {
    if (allies(victim, shooter) && victim != shooter)
        return;
    if (infection_ && shooter >= 0 && infected(shooter))
        amount *= 2.5f;
    if (finished() || !alive(victim) || fighters_[victim].shield > 0 || amount <= 0)
        return;
    auto &f = fighters_[victim];
    if (!victim) {
        const std::optional<Vec3> source =
            from ? from
                 : (shooter > 0 && shooter < active_ ? std::optional<Vec3>{fighters_[shooter].feet} : std::nullopt);
        s.hurt(amount, source);
    } else {
        const float absorbed = std::min(f.kit.armour, amount * kArmourShare);
        f.kit.armour -= absorbed;
        f.kit.health -= amount - absorbed;
        if (shooter >= 0 && shooter != victim && f.coverCooldown <= 0)
            f.hitBy = shooter;
    }
    const bool fatal = victim ? f.kit.health <= 0 : s.dead;
    if (victim && !shooter)
        s.credit(fatal);
    if (!fatal)
        return;
    fall(victim);
    if (shooter >= 0)
        fighters_[shooter].frags += shooter == victim ? -1 : 1;
    s.notify(shooter < 0 || shooter == victim ? std::format("{} FELL", names[victim])
                                              : std::format("{} FRAGGED {}", names[shooter], names[victim]));
}

void Deathmatch::fall(int id) {
    auto &f = fighters_[id];
    if (infection_ && outbreak_) {
        if (!infected_[id])
            changing_[id] = 3.4f;
        infected_[id] = true;
        if (humans() == 0)
            remaining = 0;
    }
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
        for (int id = 0; refill_[n] <= 0.f && id < active_; ++id) {
            if (infected(id) || !alive(id) || length(position(id) - p.at) > 1.1f)
                continue;
            const Weapon before = s.loadout.weapon;
            if (auto take = give(id ? fighters_[id].kit : s.loadout, p.item)) {
                refill_[n] = *take == Take::Weapon ? 20.f : 15.f;
                if (!id) {
                    if (s.loadout.weapon != before) {
                        s.previousWeapon_ = before;
                        s.equip_ = 1.f;
                    }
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

void Deathmatch::hear(const Station &s, const Scene &scene, int source, Vec3 at, float range) {
    if (finished())
        return;
    for (int id = 1; id < active_; ++id) {
        auto &f = fighters_[id];
        if (id == source || allies(id, source) || !alive(id) || length(at - f.feet) > range ||
            (f.target >= 0 && alive(f.target) && sees(scene, f, fighters_[f.target])))
            continue;
        const float gain = s.soundTransmission(scene, at + Vec3{0, 1, 0}, f.feet + Vec3{0, 1.45f, 0});
        if (length(at - f.feet) > range * gain || gain <= 0)
            continue;
        f.contactId = source;
        f.contact = at;
        f.memory = 4.f;
    }
}

void Deathmatch::footsteps(Station &s, const Scene &scene, int id, float travelled, bool quiet) {
    auto &f = fighters_[id];
    if (travelled <= 0 || travelled > 1.5f)
        return;
    f.stride += travelled;
    if (f.stride < 1.45f)
        return;
    f.stride = std::fmod(f.stride, 1.45f);
    const auto surface = scene.foot_surface(f.feet);
    if (surface == StepSurface::Air)
        return;
    if (id)
        s.botSteps.emplace_back(surface, f.feet);
    const float range = surface == StepSurface::Water ? 23.f : surface == StepSurface::Metal ? 15.f : 7.f;
    hear(s, scene, id, f.feet, range * (quiet ? .15f : 1.f));
}

bool Deathmatch::sees(const Scene &scene, const Fighter &observer, const Fighter &other) const {
    const Vec3 eye = observer.feet + Vec3{0, 1.5f, 0}, delta = other.feet + chest - eye;
    const float forward = facing(observer.yaw, delta), distance = length(delta);
    // Outer vision picks up movement; still silhouettes are visible in a narrower cone at close range.
    const bool central = forward >= .67f;
    const bool peripheral = other.moving ? forward >= .10f && distance < 19.f : forward >= .46f && distance < 8.f;
    return distance < 30.f && (central || peripheral) && adjoining(sectorAt(observer.feet), sectorAt(other.feet)) &&
           scene.castRay(eye, normalize(delta), distance) >= distance;
}

// Only choose spots a bot can reach in one short dash. Probe the two shoulders as well
// as the torso so a thin post or the very edge of a crate does not count as shelter.
void Deathmatch::seekCover(const Scene &scene, Fighter &f) {
    const Vec3 threatEye = f.contact + Vec3{0, 1.5f, 0};
    const Vec3 forward = normalize(Vec3{f.contact.x - f.feet.x, 0, f.contact.z - f.feet.z});
    const Vec3 side{-forward.z, 0, forward.x};
    const auto screened = [&](Vec3 at) {
        const Vec3 ray = threatEye - at;
        const float reach = std::min(length(ray), 5.f);
        return scene.castRay(at, normalize(ray), reach) < reach;
    };
    if (length(f.contact - f.feet) < 3.f || screened(f.feet + chest))
        return;
    for (float distance : {1.5f, 3.f, 4.5f}) {
        for (const Vec3 dir : {side, -side, normalize(side - forward), normalize(-side - forward),
                               normalize(side + forward), normalize(-side + forward), -forward}) {
            Vec3 spot = f.feet + dir * distance;
            spot.y = scene.navigation->ground(spot);
            if (!scene.navigation->walkable(f.feet, spot, radius) || !screened(spot + chest))
                continue;
            const Vec3 head = spot + Vec3{0, 1.62f, 0};
            if (!screened(head + side * radius) || !screened(head - side * radius))
                continue;
            // Keep the firing position on the same verified path, just beyond the silhouette.
            Vec3 edge = f.feet;
            for (float step = .35f; step < distance; step += .35f) {
                Vec3 probe = f.feet + dir * step;
                probe.y = scene.navigation->ground(probe);
                const Vec3 eye = probe + Vec3{0, 1.5f, 0}, ray = f.contact + chest - eye;
                if (scene.castRay(eye, normalize(ray), length(ray)) < length(ray))
                    break;
                // Leave room for the shoulders and gun to clear the edge when stepping out.
                edge = f.feet + dir * std::max(0.f, step - .45f);
                edge.y = scene.navigation->ground(edge);
            }
            f.cover = CoverMove{spot, edge};
            f.route.clear();
            f.detour = f.blocked = 0;
            return;
        }
    }
}

bool Deathmatch::CandidateRoute::find(const Scene &scene, Vec3 from, Vec3 to) {
    auto path = scene.navigation->route(from, to, radius);
    if (path.empty())
        return false;
    goal = to;
    way = std::move(path);
    return true;
}

Vec3 Deathmatch::searchGoal(const Scene &scene, int id, CandidateRoute &candidate) {
    auto &f = fighters_[id];
    if (id == 1 && reservoir_ && length(f.feet - scene.pump.overlook) < 3.f && f.contact.y < f.feet.y - .8f)
        return scene.pump.overlook;
    if (id != 2)
        return f.contact;
    if (!f.hasSearchFlank || length(f.flankOrigin - f.contact) > 2.f) {
        f.hasSearchFlank = true;
        f.flankOrigin = f.contact;
        f.flankPoint = f.contact;
        const Vec3 toward = f.contact - f.feet, side = normalize(Vec3{-toward.z, 0, toward.x});
        const float hand = (rng_() & 1u) ? 1.f : -1.f;
        for (float sign : {hand, -hand}) {
            Vec3 point = f.contact + side * (4.f * sign);
            point.y = scene.navigation->ground(point);
            if (!scene.navigation->walkable(point, point, radius) ||
                !candidate.find(scene, f.feet, point))
                continue;
            f.flankPoint = point;
            break;
        }
    }
    if (length(f.flankPoint - f.feet) < .8f)
        f.flankPoint = f.contact;
    return f.flankPoint;
}

Vec3 Deathmatch::searchLook(const Scene &scene, const Fighter &f, int id) const {
    if (id == 1 && reservoir_ && f.memory < 3.6f && length(f.feet - scene.pump.overlook) < 3.f &&
        f.contact.y < f.feet.y - .8f) {
        const auto &exits = scene.pump.channelExits;
        const int nearest = length(exits[0] - f.contact) <= length(exits[1] - f.contact) ? 0 : 1;
        return exits[f.memory > 1.8f ? nearest : 1 - nearest] - f.feet;
    }
    if (f.coveringKit) {
        const int here = sectorAt(f.feet), threat = sectorAt(f.contact);
        for (auto i : roomDoors[here]) {
            const auto &d = doors[i];
            if (here != threat && (d.a == threat || d.b == threat))
                return Vec3{d.x, 0, d.z} - f.feet;
        }
    }
    return f.contact - f.feet;
}

void Deathmatch::bot(Station &s, Scene &scene, int id, float dt) {
    auto &f = fighters_[id];
    const Vec3 eye = f.feet + Vec3{0, 1.5f, 0};
    f.memory -= dt;
    f.patrolTime -= dt;
    f.think -= dt;
    f.reload -= dt;
    f.detour -= dt;
    f.coverCooldown -= dt;
    f.moving = false;
    if (f.think <= 0) {
        f.think = .32f + .035f * id;
        const int previousTarget = f.target;
        f.target = -1;
        float best = 1e9f;
        Vec3 goal = f.feet;
        CandidateRoute candidate;
        for (int j = 0; j < active_; ++j) {
            if (id == j || allies(id, j) || !alive(j))
                continue;
            const float distance = length(position(j) - f.feet);
            if (distance < best && sees(scene, f, fighters_[j])) {
                best = distance;
                f.target = j;
                goal = position(j);
            }
        }
        if (infected(id) && f.target < 0) {
            float nearest = 1.e9f;
            for (int j = 0; j < active_; ++j) {
                const float distance = length(f.feet - position(j));
                if (!infected(j) && alive(j) && distance < nearest) {
                    nearest = distance;
                    f.contact = position(j);
                    f.contactId = j;
                    f.memory = 4;
                }
            }
        }
        if (f.target != previousTarget)
            f.aimTime = 0;
        f.coveringKit = false;
        if (f.target >= 0) {
            f.hasSearchFlank = false;
            f.contactId = f.target;
            f.contact = goal;
            f.memory = 4.f;
        } else if (f.memory > 0) {
            goal = f.cover ? f.feet : searchGoal(scene, id, candidate);
        } else {
            f.hasSearchFlank = false;
            if (f.patrolTime <= 0 || length(f.patrol - f.feet) < 1.4f) {
                f.patrol = starts_[std::uniform_int_distribution<std::size_t>(0, starts_.size() - 1)(rng_)];
                f.patrolTime = 6.f;
            }
            goal = f.patrol;
        }
        if (id == 1 && (f.target >= 0 || f.memory <= 0) && f.kit.weapon != Weapon::Axe) {
            float nearest = 28.f;
            for (const Vec3 perch : perches_) {
                const float distance = length(f.feet - perch);
                if (distance >= nearest || (distance < .5f && f.target < 0))
                    continue;
                if (f.target < 0 && length(perch - goal) > 24.f)
                    continue;
                if (distance > .5f && !candidate.find(scene, f.feet, perch))
                    continue;
                nearest = distance;
                goal = perch;
            }
        }
        // On the way to a fight, detour for an upgrade, shells or a needed medkit.
        f.seekingHealth = id == 3 && f.kit.health < (f.seekingHealth ? 80.f : 60.f);
        if (!infected(id) && ((f.target < 0 && f.memory <= 0) || f.kit.health < 40 || f.seekingHealth)) {
            float near = f.seekingHealth ? 42.f : f.kit.health < 40 ? 16.f : 9.f;
            for (std::size_t n = 0; n < supplies_.size(); ++n) {
                const auto &p = pickups[supplies_[n]];
                const float distance = length(p.at - f.feet);
                Loadout preview = f.kit;
                if (refill_[n] == 0 && distance < near && give(preview, p.item) &&
                    ((f.kit.health >= 40 && !f.seekingHealth) || p.item == Item::Health)) {
                    if (f.seekingHealth && !scene.navigation->walkable(f.feet, p.at, radius) &&
                        !candidate.find(scene, f.feet, p.at))
                        continue;
                    near = distance;
                    goal = p.at;
                    f.coveringKit = f.seekingHealth;
                }
            }
        }
        // Break a repeated failed approach (a blocked doorway or unreachable pickup).
        if (!f.cover && f.blocked > 1.4f) {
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
        if (!f.cover && f.detour <= 0 && (f.route.empty() || length(goal - f.goal) > 1.f)) {
            f.goal = goal;
            if (scene.navigation->walkable(f.feet, goal, radius))
                f.route = {goal};
            else if (!candidate.way.empty() && candidate.goal == goal)
                f.route = std::move(candidate.way);
            else
                f.route = scene.navigation->route(f.feet, goal, radius);
        }
    }
    if (f.target >= 0 && (allies(id, f.target) || !alive(f.target) || !sees(scene, f, fighters_[f.target]))) {
        f.target = -1;
        f.think = 0;
        f.aimTime = 0;
    }
    if (f.hitBy >= 0) {
        if (!f.cover && f.kit.weapon != Weapon::Axe && f.kit.ready(f.kit.weapon) && f.memory > 0 &&
            f.contactId == f.hitBy) {
            seekCover(scene, f);
            f.coverCooldown = f.cover ? 5.f : 1.f;
        }
        f.hitBy = -1;
    }
    if (f.cover) {
        auto &cover = *f.cover;
        cover.remaining -= dt;
        if (!cover.peeking && length(f.feet - cover.shelter) < .10f) {
            cover.shelteredTime += dt;
            cover.peeking = cover.shelteredTime >= .30f && f.reload <= 0;
        }
        // Yield immediately if someone rounds our cover, or if another fighter blocks the dash.
        const bool exposed = cover.shelteredTime > 0 && !cover.peeking && f.target >= 0;
        if (exposed || f.blocked > .4f || cover.remaining <= 0 ||
            (cover.peeking && length(f.feet - cover.edge) < .10f)) {
            f.cover.reset();
            f.think = 0;
        }
    }
    const bool duel = f.target >= 0;
    bool firingLane = false;
    Vec3 heading{};
    if (duel) {
        const Vec3 delta = position(f.target) + chest - eye;
        const float distance = length(delta);
        heading = normalize(delta);
        turnToward(f.yaw, heading, dt);
        f.contactId = f.target;
        f.contact = position(f.target);
        f.memory = 4.f;
        firingLane = facing(f.yaw, heading) > .98f;
        f.aimTime = firingLane ? f.aimTime + dt : 0.f;
        if (!f.cover && firingLane && f.aimTime >= std::array{.34f, .12f, .06f}[skill_] && f.reload <= 0) {
            if (!f.kit.ready(f.kit.weapon)) {
                f.kit.weapon = Weapon::Axe;
                for (std::size_t j = 1; j < guns.size(); ++j)
                    if (f.kit.ready(static_cast<Weapon>(j)))
                        f.kit.weapon = static_cast<Weapon>(j);
            }
            const auto &gun = gunOf(f.kit.weapon);
            if (gun.fire != Fire::Melee || distance < 1.8f) {
                const Vec3 side = normalize(Vec3{-heading.z, 0, heading.x});
                const float spread = std::array{.14f, .065f, .035f}[skill_];
                std::uniform_real_distribution<float> error(-spread, spread);
                CameraView aim{
                    .eye = eye, .forward = normalize(heading + side * error(rng_)), .right = side, .up = {0, 1, 0}};
                s.discharge(scene, aim, f.kit.weapon, id);
                f.kit.rounds(gun.ammo) -= gun.perShot;
                f.reload = gun.reload + std::array{.3f, .10f, .04f}[skill_];
                if (!f.cover && id == 2 && gun.fire != Fire::Melee && ++f.burstShots >= 2 && f.detour <= 0) {
                    f.burstShots = 0;
                    const float hand = (rng_() & 1u) ? 1.f : -1.f;
                    for (float sign : {hand, -hand}) {
                        Vec3 flank = f.feet + side * (sign * 5.f);
                        flank.y = scene.navigation->ground(flank);
                        if (!scene.navigation->walkable(f.feet, flank, radius))
                            continue;
                        f.goal = flank;
                        f.route = {flank};
                        f.detour = 1.4f;
                        break;
                    }
                }
                s.botReports.emplace_back(f.kit.weapon, f.feet);
            }
        }
    }
    while (!f.route.empty() && length(f.route.front() - f.feet) < .37f)
        f.route.erase(f.route.begin());
    Vec3 walk = f.route.empty() ? Vec3{} : f.route.front() - f.feet;
    if (f.cover)
        walk = (f.cover->peeking ? f.cover->edge : f.cover->shelter) - f.feet;
    const Vec3 alongRoute = walk;
    if (firingLane && f.target == 0)
        quiet_ = 0;
    if (!f.cover && f.detour <= 0 && firingLane && f.kit.weapon != Weapon::Axe &&
        length(position(f.target) - f.feet) < 10.f && length(f.goal - position(f.target)) < 2.f) {
        const float hand = std::sin(s.elapsed * .95f + id) < 0 ? -1.f : 1.f;
        walk = Vec3{-heading.z, 0, heading.x} * hand;
    }
    const auto step = [&](Vec3 direction) {
        direction.y = 0;
        const Vec3 next =
            f.feet + normalize(direction) * std::min(length(direction), (infected(id) ? 6.7f : 4.8f) * dt);
        if (next == f.feet || !scene.navigation->walkable(f.feet, next, radius))
            return false;
        for (int j = 0; j < active_; ++j) {
            if (j == id || !alive(j))
                continue;
            const float distance = length(next - position(j));
            if (distance < .72f && distance < length(f.feet - position(j)))
                return false;
        }
        f.feet = {next.x, scene.navigation->ground(next), next.z};
        return true;
    };
    const Vec3 previous = f.feet;
    f.moving = step(walk) || (walk != alongRoute && (step(alongRoute) || step(walk * -1.f)));
    if (f.moving) {
        footsteps(s, scene, id, std::hypot(f.feet.x - previous.x, f.feet.z - previous.z));
        f.gait += dt;
        f.blocked = 0;
    } else if (length(walk) > .1f)
        f.blocked += dt;
    if (!duel)
        turnToward(f.yaw, f.cover ? f.contact - f.feet : f.memory > 0 ? searchLook(scene, f, id) : walk, dt);
}

void Deathmatch::tick(Station &s, Scene &scene, Vec3 player, float dt) {
    if (!started_) {
        for (auto &f : fighters_)
            f.respawn = 1;
        for (int id = 0; id < active_; ++id)
            spawn(s, id);
        started_ = true;
    } else if (!playerSpawn) {
        const auto previous = fighters_[0].feet;
        fighters_[0].feet = player;
        const float travel=std::hypot(player.x-previous.x,player.z-previous.z);
        fighters_[0].moving=dt>0 && travel<=1.5f && travel>dt*.5f;
        if (alive(0) && !s.dead && dt>0)
            footsteps(s,scene,0,travel,travel<=dt*2.f);
    }
    if (alive(0)) {
        quiet_ += dt;
        const auto axis = scene.placements[scene.slots.body].x;
        fighters_[0].yaw = std::atan2(axis.z, axis.x);
    } else
        quiet_ = 0;
    remaining = std::max(0., remaining - dt);
    if (infection_ && !outbreak_ && remaining <= evacuation - incubation) {
        outbreak_ = true;
        const int carrier = std::uniform_int_distribution<int>(1, botCount)(rng_);
        infected_[carrier] = true;
        changing_[carrier] = .9f;
        auto &f = fighters_[carrier];
        f.kit = Loadout{};
        f.kit.health = 260;
        f.think = f.shield = 0;
        f.cover.reset();
        s.notify(std::format("{} TURNED - SURVIVE", names[carrier]));
    }
    if (finished())
        return;
    // Environmental damage also counts as a death and starts the same respawn timer.
    if (s.dead && alive(0)) {
        fall(0);
    }
    for (int id = 0; id < active_; ++id) {
        auto &f = fighters_[id];
        changing_[id] = std::max(0.f, changing_[id] - dt);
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
        if (infection_) {
            Placement mutant = pose;
            mutant.shown = pose.shown && infected(id);
            if (mutant.shown) {
                const float t = changing_[id] / .9f;
                if (t > 0 && t <= 1) {
                    mutant.y = mutant.y * (1.f - .60f * t);
                    mutant.x = mutant.x * (1.f + .25f * t);
                    mutant.z = mutant.z * (1.f + .25f * t);
                    mutant.origin.x += .06f * t * std::sin(t * 60);
                }
                const auto &breed = breedOf(Kind::Zombie);
                const Act act = f.moving ? Act::Run : Act::Stand;
                mutant.frame = breed.first(act) + unsigned(s.elapsed * 30) % (breed.clip(act).count * kSubFrames);
            }
            scene.place(scene.slots.infected + id - 1, mutant);
            if (infected(id))
                pose.shown = false;
        }
        scene.place(scene.slots.enemies + id - 1, pose);
        scene.collision[scene.firstMovingBox + id - 1] =
            alive(id) ? Box{f.feet - Vec3{radius, 0, radius}, f.feet + Vec3{radius, 1.72f, radius}}
                      : Box{{0, -100, 0}, {0, -100, 0}};
    }
    updateBodies(scene, dt);
    collect(s, scene, dt);
}

int Deathmatch::humans() const {
    return static_cast<int>(std::ranges::count(std::span{infected_}.first(active_), false));
}

std::string Deathmatch::status() const {
    const int seconds = static_cast<int>(std::ceil(remaining));
    if (infection_) {
        if (!outbreak_)
            return std::format("OUTBREAK IN {} S", seconds - int(evacuation - incubation));
        return std::format("{}  {}:{:02}  HUMANS {}", infected(0) ? "INFECT" : "SURVIVE", seconds / 60, seconds % 60,
                           humans());
    }
    return std::format("DEATHMATCH  {}:{:02}   FRAGS {}", seconds / 60, seconds % 60, frags(0));
}

std::array<int, Deathmatch::participants> Deathmatch::standings() const {
    std::array<int, participants> order{};
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.begin() + active_, [&](int a, int b) {
        if (frags(a) != frags(b))
            return frags(a) > frags(b);
        return fighters_[a].deaths < fighters_[b].deaths;
    });
    return order;
}

bool Deathmatch::playerWon() const {
    return finished() && (infection_ ? infected(0) == (humans() == 0) : standings().front() == 0);
}

std::vector<std::string> Deathmatch::results() const {
    const auto order = standings();
    std::vector<std::string> lines{"DEATHMATCH RESULTS", "NAME           FRAGS   DEATHS"};
    if (infection_) {
        lines[0] = humans() ? "SURVIVORS EVACUATED" : "INFECTION SPREAD";
        lines[1] = "CREW             STATUS";
        for (int i : std::span{order}.first(active_))
            lines.push_back(std::format("{:<12} {:>10}", names[i], infected(i) ? "INFECTED" : "HUMAN"));
        return lines;
    }
    for (int i : std::span{order}.first(active_))
        lines.push_back(std::format("{:<12} {:>5} {:>8}", names[i], frags(i), fighters_[i].deaths));
    return lines;
}
