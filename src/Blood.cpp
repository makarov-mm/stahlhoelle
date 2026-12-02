#include "Effects.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr std::size_t noBox = ~std::size_t{};
} // namespace

void Effects::bleed(Vec3 wound, Vec3 direction) {
    for (int i = 0; i < 6; ++i)
        drops_[dropHead_++ % kDrops] = {wound, (direction * .72f + scatter(.25f)) * (2.5f + random() * 3.4f), 1.25f};
}

void Effects::mark(Scene &scene, Vec3 at, Vec3 normal, float size, bool print, int prop, std::size_t collider) {
    const unsigned i = stainHead_++ % kStains;
    Stain &s = stains_[i];
    s = {at + normal * .006f, normal, prop, size, print, collider};
    if (prop >= 0) {
        const auto &p = scene.placements[scene.slots.props + prop];
        s.point = p.toLocal(s.point - p.origin);
        s.normal = p.toLocal(normal);
    } else if (collider != noBox)
        s.surfaceHeight = scene.collision[collider].lo.y;
    showStain(scene, i);
}

void Effects::showStain(Scene &scene, unsigned i) const {
    const Stain &s = stains_[i];
    Vec3 at = s.point, n = s.normal;
    Placement decal{.shown = true};
    if (s.prop >= 0) {
        const auto &p = scene.placements[scene.slots.props + s.prop];
        decal.shown = p.shown;
        at = p.origin + p.toWorld(at);
        n = normalize(p.toWorld(n));
    } else if (s.collider != noBox)
        at.y += scene.collision[s.collider].lo.y - s.surfaceHeight;
    decal.room = sectorAt(at);
    decal.aim(at, n);
    if (s.print && length(s.heading) > .1f) {
        decal.y = normalize(s.heading - n * dot(n, s.heading));
        decal.z = normalize(cross(n, decal.y));
    }
    decal.y = decal.y * s.size;
    decal.z = decal.z * (s.size * (s.print ? .46f : 1.f));
    scene.place(scene.slots.stains + i, decal);
}

void Effects::bloodStep(Scene &scene, float dt) {
    for (unsigned i = 0; i < kStains; ++i)
        if (stains_[i].size > 0 && (stains_[i].prop >= 0 || stains_[i].collider != noBox))
            showStain(scene, i);
    for (unsigned i = 0; i < kDrops; ++i) {
        auto &drop = drops_[i];
        Placement shape{};
        if (drop.life > 0 && dt > 0) {
            drop.life -= dt;
            drop.velocity.y -= 9.8f * dt;
            const Vec3 way = normalize(drop.velocity);
            const float reach = length(drop.velocity) * dt;
            auto hit = scene.strike(drop.at, way, reach);
            int prop = -1;
            for (std::size_t j = 0; j < scene.props.size(); ++j) {
                const auto &p = scene.placements[scene.slots.props + j];
                if (std::abs(p.origin.x - drop.at.x) > 2.5f || std::abs(p.origin.z - drop.at.z) > 2.5f)
                    continue;
                if (scene.strikeProp(j, drop.at, way, hit.distance, hit.normal))
                    prop = int(j);
            }
            drop.at = drop.at + way * hit.distance;
            if (hit.distance < reach) {
                mark(scene, drop.at, hit.normal, .55f + random() * .85f, false, prop, hit.box);
                drop.life = 0;
            } else {
                shape.shown = true;
                shape.room = sectorAt(drop.at);
                shape.aim(drop.at, way);
                shape.x = shape.x * 1.65f;
            }
        }
        scene.place(scene.slots.drops + i, shape);
    }
}

void Effects::track(Scene &scene, Vec3 feet, Vec3 velocity, float dt) {
    for (const Stain &s : stains_)
        if (s.size > 0 && !s.print && s.prop < 0 && s.normal.y > .8f && length(feet - s.point) < .37f) {
            tread_ = 1.f;
            break;
        }
    const float speed = std::hypot(velocity.x, velocity.z);
    if (tread_ <= .12f || speed < .5f)
        return;
    stride_ += speed * dt;
    if (stride_ < .78f)
        return;
    stride_ = 0;
    const float side = steps_++ % 2 ? .11f : -.11f;
    const Vec3 origin = feet + Vec3{-velocity.z / speed * side, .12f, velocity.x / speed * side};
    const auto ground = scene.strike(origin, {0, -1, 0}, .22f);
    if (ground.distance >= .22f || ground.normal.y < .8f)
        return;
    mark(scene, origin - Vec3{0, ground.distance, 0}, ground.normal, tread_, true, -1, ground.box);
    const auto index = (stainHead_ - 1) % kStains;
    stains_[index].heading = {velocity.x / speed, 0, velocity.z / speed};
    showStain(scene, index);
    tread_ *= .81f;
}
