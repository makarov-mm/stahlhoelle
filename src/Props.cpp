#include "Props.h"

#include "Items.h"
#include "Scene.h"

#include <algorithm>
#include <cmath>

namespace {

using Promzona::Body;
using Promzona::Vec2;

constexpr float kGravity = 9.8f;  // m/s^2
constexpr double kDrag = 5.5;     // deceleration of a body sliding on the deck, m/s^2
constexpr double kSpinDrag = 3.5; // 1/s
constexpr float kFuse = .14f;     // seconds from one barrel to the next
constexpr float kShotPush = 2.2f; // kg m/s for each point of damage
constexpr float kBlastPush = 9.f;
constexpr float kReach = 1.6f; // metres from a walker at which a sleeping prop wakes up
constexpr std::uint32_t kWallIds = 1u << 20, kWalkerIds = 1u << 24;

Body wall(const Box &box, std::uint32_t id) {
    Body body;
    body.p = {(box.lo.x + box.hi.x) * .5, (box.lo.z + box.hi.z) * .5};
    body.halfW = (box.hi.x - box.lo.x) * .5;
    body.halfH = (box.hi.z - box.lo.z) * .5;
    body.height = (box.lo.y + box.hi.y) * .5;
    body.vertical_extent = box.hi.y - box.lo.y;
    body.friction = .5;
    body.id = id;
    return body;
}

} // namespace

Vec3 Props::middle(std::size_t i) const {
    const Item &item = items_[i];
    return {float(item.body.p.x), item.y + scene_->props[i].height * .5f, float(item.body.p.z)};
}

void Props::prepare(const Scene &scene) {
    scene_ = &scene;
    items_.resize(scene.props.size());
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const Prop &prop = scene.props[i];
        Item &item = items_[i];
        item.y = prop.base.y;
        item.health = kBarrelHealth;
        Body &body = item.body;
        body.p = {prop.base.x, prop.base.z};
        body.circle = prop.kind != Prop::Kind::Crate;
        body.radius = body.halfW = body.halfH = prop.half;
        body.angle = prop.kind == Prop::Kind::Crate ? std::fmod(double(i) * .7, .5) - .25 : 0;
        body.set_mass(prop.kind == Prop::Kind::Crate  ? 90. * prop.half * prop.half * 4 * prop.height
                      : prop.kind == Prop::Kind::Fuel ? 90.
                                                      : 45.);
        body.friction = .5;
        body.restitution = .05;
        body.sleeping = true;
        body.id = static_cast<std::uint32_t>(i + 1);
    }
    // Everything that stands still: the collision boxes of the level, door panels among them.
    for (std::size_t i = 0; i < scene.firstMovingBox; ++i) {
        if (std::ranges::contains(scene.doorColliders, i))
            doors_.push_back(walls_.size());
        walls_.push_back(wall(scene.collision[i], kWallIds + static_cast<std::uint32_t>(i)));
    }
}

std::vector<Vec3> Props::tick(Scene &scene, std::span<const Walker> walkers, float dt) {
    if (!scene_)
        prepare(scene);
    for (std::size_t k = 0; k < doors_.size(); ++k) {
        const Box &panel = scene.collision[scene.doorColliders[k]];
        walls_[doors_[k]].height = (panel.lo.y + panel.hi.y) * .5;
    }
    walkers_.resize(walkers.size());
    for (std::size_t k = 0; k < walkers.size(); ++k) {
        Body &body = walkers_[k];
        body.p = {walkers[k].feet.x, walkers[k].feet.z};
        body.v = {walkers[k].velocity.x, walkers[k].velocity.z};
        body.circle = true;
        body.radius = body.halfW = body.halfH = walkers[k].radius;
        body.height = walkers[k].feet.y + walkers[k].height * .5;
        body.vertical_extent = walkers[k].height;
        // Without mass a body is not moved by the solver, but what it meets is pushed at its speed.
        body.invMass = body.invI = 0;
        body.w = 0;
        body.id = kWalkerIds + static_cast<std::uint32_t>(k);
        // Whoever comes close wakes what he is about to walk into.
        for (std::size_t i = 0; i < items_.size(); ++i) {
            Item &item = items_[i];
            if (!item.gone && item.body.sleeping && body.v.length2() > .01 &&
                (item.body.p - body.p).length() < kReach + body.radius &&
                std::abs(body.height - item.body.height) < body.vertical_extent)
                item.body.wake();
        }
    }

    // ---- The contact solver runs only while something is on the move ----
    bodies_.clear();
    bool moving = false;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        Item &item = items_[i];
        if (item.gone)
            continue;
        Body &body = item.body;
        body.height = item.y + scene.props[i].height * .5;
        body.vertical_extent = scene.props[i].height * .9;
        if (!body.sleeping) {
            moving = true;
            // The deck brakes whatever slides or spins on it.
            const double speed = body.v.length();
            body.v *= speed > 1e-6 ? std::max(0., speed - kDrag * dt) / speed : 0.;
            body.w *= std::exp(-kSpinDrag * dt);
        }
        bodies_.push_back(&body);
    }
    if (moving) {
        for (Body &body : walkers_)
            bodies_.push_back(&body);
        for (Body &body : walls_)
            bodies_.push_back(&body);
        world_.step(bodies_, std::min(dt, .05f));
    }

    std::vector<Vec3> blown;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        Item &item = items_[i];
        const Prop &prop = scene.props[i];
        if (!item.gone && !item.body.sleeping) {
            // Under its middle is the deck, or the top of whatever it stands on.
            float ground = -40;
            const float x = float(item.body.p.x), z = float(item.body.p.z);
            for (std::size_t j = 0; j < scene.firstMovingBox; ++j) {
                const Box &box = scene.collision[j];
                if (x > box.lo.x && x < box.hi.x && z > box.lo.z && z < box.hi.z && box.hi.y <= item.y + .3f)
                    ground = std::max(ground, box.hi.y);
            }
            if (item.y > ground || item.fall > 0) {
                item.fall -= kGravity * dt;
                item.y += item.fall * dt;
                if (item.y <= ground) {
                    item.y = ground;
                    item.fall = item.fall < -3 ? -.3f * item.fall : 0;
                }
                item.body.wake();
            }
        }
        if (!item.gone && item.fuse >= 0 && (item.fuse -= dt) <= 0) {
            item.gone = true;
            blown.push_back(middle(i));
        }
        Placement placement{.shown = !item.gone};
        placement.stand({float(item.body.p.x), item.y, float(item.body.p.z)}, float(item.body.angle));
        placement.room = sectorAt(placement.origin);
        if (prop.kind == Prop::Kind::Crate) { // the model of a crate is a cube of one metre
            placement.x = placement.x * (prop.half * 2);
            placement.y = placement.y * prop.height;
            placement.z = placement.z * (prop.half * 2);
        }
        scene.place(scene.slots.props + static_cast<unsigned>(i), placement);
    }
    return blown;
}

float Props::nearest(Vec3 origin, Vec3 direction, float limit, std::size_t *which) const {
    if (which)
        *which = kNone;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].gone)
            continue;
        const Prop &prop = scene_->props[i];
        const Vec3 half{prop.half, prop.height * .5f, prop.half};
        const float distance = Box{middle(i) - half, middle(i) + half}.enteredBy(origin, direction, limit);
        if (distance < limit) {
            limit = distance;
            if (which)
                *which = i;
        }
    }
    return limit;
}

void Props::hit(std::size_t which, Vec3 direction, float damage) {
    Item &item = items_[which];
    const Vec2 push = Vec2{direction.x, direction.z} * double(damage * kShotPush);
    // Off the middle, so that a crate also turns.
    item.body.apply_impulse(push, Promzona::perpendicular(push.unit()) * (double((which * 37) % 9) - 4) * .04);
    if (scene_->props[which].kind == Prop::Kind::Fuel && (item.health -= damage) <= 0 && item.fuse < 0)
        item.fuse = 0;
}

void Props::blast(Vec3 centre, float radius, float damage) {
    for (std::size_t i = 0; i < items_.size(); ++i) {
        Item &item = items_[i];
        const Vec3 away = middle(i) - centre;
        const float part = 1 - length(away) / (radius * 1.25f);
        if (item.gone || part <= 0)
            continue;
        const Vec2 flat{away.x, away.z};
        item.body.apply_impulse(flat.unit() * double(damage * kBlastPush * part), Vec2{.05, -.04});
        item.fall = std::max(item.fall, 4.5f * part);
        if (scene_->props[i].kind == Prop::Kind::Fuel && item.fuse < 0 && (item.health -= damage * part) <= 0)
            item.fuse = kFuse;
    }
}
