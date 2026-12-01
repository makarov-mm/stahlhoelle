#include "Station.h"

#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace {

constexpr float kOpenWithin = 3.4f, kStayOpenWithin = 4.6f; // metres; the gap between them prevents chatter
constexpr float kOpenRate = 1.36f, kCloseRate = 1.04f;      // of the full travel per second
constexpr float kStorey = 3.f;                              // a door ignores somebody on a deck above it
constexpr float kGrab = .9f;                                // metres at which an item is picked up
constexpr float kReach = 120.f;                             // of a shot, metres
constexpr float kMessageLife = 3.5f, kFlashLife = .07f;     // seconds
constexpr float kGunRight = .15f, kGunDrop = .03f;          // metres from the eye to the origin of the weapon
constexpr float kSpread = .035f;                            // between the barrels of the super shotgun, radians
constexpr float kRocketLife = 6, kBlastLife = .32f;         // seconds
constexpr float kFuse = .14f;                               // seconds from one barrel to the next
constexpr float kOwnShare = .5f;                            // of his own rocket that the player suffers
constexpr Vec3 kMuzzleFlash{22, 13, 5}, kImpactFlash{6, 4, 1.5f}, kBlastFlash{90, 42, 10}, kExhaust{7, 3, .8f};
constexpr Vec3 kChest{0, .9f, 0}, kBarrelMiddle{0, .6f, 0};

} // namespace

unsigned Station::openDoors() const {
    unsigned mask = 0;
    for (std::size_t i = 0; i < phase_.size(); ++i)
        mask |= unsigned(phase_[i] > 0) << i;
    return mask;
}

void Station::notify(std::string_view text) {
    message = text;
    messageLife_ = kMessageLife;
}

void Station::flash(Vec3 at, Vec3 rgb, float span) { flashes_[flashHead_++ % flashes_.size()] = {at, rgb, span, span}; }

void Station::hurt(float damage) {
    // Armour takes its share of every wound for as long as it lasts.
    const float absorbed = std::min(loadout.armour, damage * kArmourShare);
    loadout.armour -= absorbed;
    loadout.health -= damage - absorbed;
    combat.damage += damage;
}

std::vector<Station::Keg> &Station::kegs(const Scene &scene) {
    kegs_.resize(scene.barrels.size());
    return kegs_;
}

void Station::collect(Scene &scene, Vec3 feet) {
    const auto stock = [&](Ammo kind) {
        const Supply &supply = supplies[static_cast<std::size_t>(kind)];
        int &rounds = loadout.rounds(kind);
        if (rounds >= supply.most)
            return false;
        rounds = std::min(supply.most, rounds + supply.box);
        notify(supply.name);
        return true;
    };
    const auto arm = [&](Weapon weapon) {
        stock(gunOf(weapon).ammo);
        loadout.owned[static_cast<std::size_t>(weapon)] = true;
        loadout.weapon = weapon;
        notify(std::format("{} - KEYS 1 TO 4 CHANGE WEAPONS", gunOf(weapon).name));
        return true;
    };
    for (std::size_t i = 0; i < pickups.size(); ++i) {
        const Pickup &pickup = pickups[i];
        const Vec3 d = feet - pickup.at;
        bool take = !taken_[i] && std::hypot(d.x, d.z) < kGrab && std::abs(d.y) < 1.2f;
        if (take)
            switch (pickup.item) {
            case Item::Health:
                if ((take = loadout.health < kMaxHealth)) {
                    loadout.health = std::min(float(kMaxHealth), loadout.health + kHealthKit);
                    notify("HEALTH");
                }
                break;
            case Item::Shells:
                take = stock(Ammo::Shells);
                break;
            case Item::Nails:
                take = stock(Ammo::Nails);
                break;
            case Item::Rockets:
                take = stock(Ammo::Rockets);
                break;
            case Item::Armour:
                if ((take = loadout.armour < kArmourSuit)) {
                    loadout.armour = kArmourSuit;
                    notify("ARMOUR");
                }
                break;
            case Item::SuperShotgun:
                take = arm(Weapon::SuperShotgun);
                break;
            case Item::Nailgun:
                take = arm(Weapon::Nailgun);
                break;
            case Item::RocketLauncher:
                take = arm(Weapon::RocketLauncher);
                break;
            case Item::Keycard:
                loadout.keycard = true;
                notify("KEYCARD - THE HANGAR IS UNLOCKED");
                break;
            case Item::Count:
                break;
            }
        if (take) {
            taken_[i] = true;
            ++pickedUp;
        }
        // What is left turns slowly and bobs above the floor.
        Placement placement{.shown = !taken_[i], .room = sectorAt(pickup.at)};
        if (placement.shown)
            placement.stand(pickup.at + Vec3{0, .12f + .06f * std::sin(spin_ * 1.7f + float(i)), 0}, spin_ + float(i));
        scene.place(scene.slots.items + static_cast<unsigned>(i), placement);
    }
}

void Station::explode(const Scene &scene, Vec3 centre, float radius, float damage, float share) {
    ++combat.blasts;
    garrison_.blast(centre, radius, damage, combat);
    const auto near = [&](Vec3 body) { return std::max(0.f, 1 - length(body - centre) / radius); };
    if (const float part = near(feet_ + kChest); part > 0)
        hurt(damage * share * part);
    // A barrel that has had enough goes up a moment later, which sends a row of them off one by one.
    for (std::size_t i = 0; i < kegs(scene).size(); ++i) {
        Keg &keg = kegs_[i];
        const float part = near(scene.barrels[i].base + kBarrelMiddle);
        if (!keg.gone && keg.fuse < 0 && part > 0 && (keg.health -= damage * part) <= 0)
            keg.fuse = kFuse;
    }
    blasts_[blastHead_++ % blasts_.size()] = {centre, 0, radius};
    flash(centre + Vec3{0, .3f, 0}, kBlastFlash, kBlastLife);
}

void Station::fly(Scene &scene, float dt) {
    for (std::size_t i = 0; i < rockets_.size(); ++i) {
        Rocket &rocket = rockets_[i];
        if (rocket.life > 0) {
            const Vec3 direction = normalize(rocket.velocity);
            const float reach = length(rocket.velocity) * dt;
            const float wall = scene.castRay(rocket.position, direction, reach);
            const float hit = garrison_.nearest(scene, rocket.position, direction, wall);
            rocket.position = rocket.position + direction * hit;
            rocket.life = hit < reach ? 0 : rocket.life - dt;
            if (rocket.life <= 0)
                explode(scene, rocket.position - direction * .1f, kRocketRadius, gunOf(Weapon::RocketLauncher).damage,
                        kOwnShare);
        }
        Placement placement{.shown = rocket.life > 0};
        if (placement.shown)
            placement.aim(rocket.position, rocket.velocity);
        scene.place(scene.slots.rockets + static_cast<unsigned>(i), placement);
    }
}

void Station::burn(Scene &scene, float dt) {
    for (std::size_t i = 0; i < kegs(scene).size(); ++i) {
        Keg &keg = kegs_[i];
        const Barrel &barrel = scene.barrels[i];
        if (keg.fuse >= 0 && !keg.gone && (keg.fuse -= dt) <= 0) {
            keg.gone = true;
            explode(scene, barrel.base + kBarrelMiddle, kBarrelRadius, kBarrelDamage);
        }
        // What is left of a barrel stops nobody.
        scene.collision[barrel.box] =
            keg.gone ? Box{barrel.base - Vec3{0, 50, 0}, barrel.base - Vec3{0, 50, 0}} : barrel.shape;
        Placement placement{.shown = !keg.gone, .room = sectorAt(barrel.base)};
        placement.stand(barrel.base, 0);
        scene.place(scene.slots.barrels + static_cast<unsigned>(i), placement);
    }
    // The fireball swells and is gone.
    for (std::size_t i = 0; i < blasts_.size(); ++i) {
        Blast &blast = blasts_[i];
        blast.age += dt;
        const float t = blast.age / kBlastLife, size = blast.radius * (.35f + .75f * t);
        scene.place(scene.slots.blasts + static_cast<unsigned>(i),
                    {.shown = t < 1, .origin = blast.at, .x = {size, 0, 0}, .y = {0, size, 0}, .z = {0, 0, size}});
    }
}

void Station::tick(Scene &scene, Vec3 feet, float dt) {
    feet_ = feet;
    visited |= 1u << sectorAt(feet);
    if (!std::exchange(briefed_, true))
        notify("FIND THE KEYCARD AND REACH THE DROPSHIP");
    messageLife_ = std::max(0.f, messageLife_ - dt);
    if (messageLife_ <= 0 && !complete)
        message.clear();
    sinceShot_ += dt;

    // Ripples, enemies and items hold still while a path-traced image converges, and after the mission.
    if (!scene.freezeFx && !complete) {
        elapsed += dt;
        spin_ = std::fmod(spin_ + dt, 2000.f);
        scene.rippleClock = std::fmod(scene.rippleClock + dt, 7200.f);
        Combat round;
        garrison_.tick(scene, feet, dt, round);
        combat.lasers += round.lasers;
        combat.shots += round.shots;
        combat.bites += round.bites;
        combat.pains += round.pains;
        combat.deaths += round.deaths;
        combat.alerts += round.alerts;
        if (round.damage > 0)
            hurt(round.damage);
        for (const Vec3 at : round.grenades)
            explode(scene, at, kGrenadeRadius, breedOf(Kind::Ogre).damage);
        fly(scene, dt);
        burn(scene, dt);
        collect(scene, feet);
        if (loadout.keycard && length(feet - kExit) < 1.1f) {
            complete = true;
            message = std::format("ENEMIES {} OF {}   TIME {}:{:02}   R TO PLAY AGAIN", fallen(), spawns.size(),
                                  static_cast<int>(elapsed) / 60, static_cast<int>(elapsed) % 60);
        }
    }

    // ---- Lights of the fight: flashes fade, rockets and enemy fire glow ----
    scene.flashes.clear();
    for (Flash &flash : flashes_) {
        if (flash.life <= 0)
            continue;
        const Vec3 rgb = flash.rgb * (flash.life / flash.span);
        flash.life -= dt;
        scene.flashes.push_back({{flash.at.x, flash.at.y, flash.at.z, .12f}, {rgb.x, rgb.y, rgb.z, 0}});
    }
    for (const Rocket &rocket : rockets_)
        if (rocket.life > 0 && scene.flashes.size() < gpu::kFlashes)
            scene.flashes.push_back({{rocket.position.x, rocket.position.y, rocket.position.z, .1f},
                                     {kExhaust.x, kExhaust.y, kExhaust.z, 0}});
    garrison_.glow(scene.flashes);

    // ---- Doors: open for the player and for an enemy on the hunt, unless locked ----
    for (std::size_t i = 0; i < doors.size(); ++i) {
        const float within = opening_[i] ? kStayOpenWithin : kOpenWithin;
        const bool player = std::abs(feet.y - floorY) < kStorey && doors[i].distance(feet) < within;
        const bool locked = (lockedDoors() >> i) & 1u;
        if (player && locked && !opening_[i] && messageLife_ <= 0)
            notify("KEYCARD REQUIRED");
        opening_[i] = !locked && (player || garrison_.hunting(doors[i], within));
        const float t = phase_[i] = std::clamp(phase_[i] + (opening_[i] ? kOpenRate : -kCloseRate) * dt, 0.f, 1.f);
        lift[i] = doorTravel * t * t * (3.f - 2.f * t);
        Box &panel = scene.collision[scene.doorColliders[i]];
        panel.lo.y = floorY + lift[i];
        panel.hi.y = panel.lo.y + doorHeight;
    }
}

void Station::select(Weapon weapon) {
    if (loadout.owned[static_cast<std::size_t>(weapon)])
        loadout.weapon = weapon;
}

void Station::shot(Scene &scene, Vec3 eye, Vec3 direction, float damage) {
    const Scene::Hit wall = scene.strike(eye, direction, kReach);
    if (garrison_.shoot(scene, eye, direction, wall.distance, damage, combat) || wall.distance >= kReach)
        return;
    const Vec3 at = eye + direction * wall.distance + wall.normal * .012f;
    flash(at + wall.normal * .1f, kImpactFlash, kFlashLife);
    if (const auto barrel = std::ranges::find(scene.barrels, wall.box, &Barrel::box); barrel != scene.barrels.end()) {
        Keg &keg = kegs(scene)[static_cast<std::size_t>(barrel - scene.barrels.begin())];
        if ((keg.health -= damage) <= 0 && keg.fuse < 0)
            keg.fuse = 0;
        return;
    }
    // A miss leaves a scorch mark on whatever stopped it.
    Placement mark{.shown = true};
    mark.aim(at, wall.normal);
    scene.place(scene.slots.marks + marks_++ % kMarks, mark);
}

bool Station::fire(Scene &scene, const CameraView &view) {
    const Gun &gun = gunOf(loadout.weapon);
    int &rounds = loadout.rounds(gun.ammo);
    if (complete || sinceShot_ < gun.reload || rounds < gun.perShot)
        return false;
    rounds -= gun.perShot;
    sinceShot_ = 0;
    ++shots_;
    recoil += gun.kick;
    const Vec3 direction = normalize(view.forward), right = normalize(view.right);
    const Vec3 muzzle = view.eye + direction * .8f + right * kGunRight;
    flash(muzzle, kMuzzleFlash, kFlashLife);
    switch (gun.fire) {
    case Fire::Ray:
        shot(scene, view.eye, direction, gun.damage);
        break;
    case Fire::TwinRay:
        for (const float side : {-.5f, .5f})
            shot(scene, view.eye, normalize(direction + right * (side * kSpread)), gun.damage);
        break;
    case Fire::Rocket:
        if (const auto free = std::ranges::find_if(rockets_, [](const Rocket &r) { return r.life <= 0; });
            free != rockets_.end()) {
            // From the muzzle towards what the sight is on.
            const float wall = scene.castRay(view.eye, direction, kReach);
            const Vec3 target = view.eye + direction * garrison_.nearest(scene, view.eye, direction, wall);
            const Vec3 from = muzzle - normalize(view.up) * .12f;
            *free = {from, normalize(target - from) * kRocketSpeed, kRocketLife};
        }
        break;
    }
    return true;
}

void Station::hold(Scene &scene, const CameraView &view) {
    const Gun &gun = gunOf(loadout.weapon);
    // Picture 0 is the weapon at rest. A shot plays the clip from its second key frame once; an automatic
    // weapon moves on by one key frame with every round.
    unsigned picture = 0;
    if (gun.automatic) {
        if (sinceShot_ < gun.reload * 1.5f) {
            const unsigned key = 1 + (shots_ + gun.frames - 2) % (gun.frames - 1);
            const auto sub = std::min(kSubFrames - 1, static_cast<unsigned>(sinceShot_ / gun.reload * kSubFrames));
            picture = key * kSubFrames + (key + 1 < gun.frames ? sub : 0);
        }
    } else if (const auto at = kSubFrames + static_cast<unsigned>(sinceShot_ * kFramesPerSecond * kSubFrames);
               at < gun.frames * kSubFrames)
        picture = at;
    const Vec3 forward = normalize(view.forward), up = normalize(view.up), right = normalize(view.right);
    scene.place(scene.slots.weapon, {.shown = !complete,
                                     .frame = static_cast<unsigned>(loadout.weapon) * kGunPictures + picture,
                                     .origin = view.eye + right * kGunRight - up * kGunDrop,
                                     .x = forward,
                                     .y = up,
                                     .z = right});
}
