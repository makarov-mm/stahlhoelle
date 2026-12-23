#include "levels/authored/Rooms.h"

#include <algorithm>
#include <cmath>

Placement Scene::SpikeRotor::pose(float time) const {
    Placement p;
    p.stand(hub, phase + time * 1.55f);
    return p;
}

Vec3 Scene::SpikeRotor::lamp(const Placement &p) const { return p.origin + p.toWorld({1.60f, .26f, 0}); }

bool Scene::SpikeRotor::touches(Vec3 feet, float time) const {
    if (feet.y > hub.y + .22f || feet.y + 1.6f < hub.y - .22f)
        return false;
    const auto local = pose(time).toLocal(feet - hub);
    const float x = std::abs(local.x), z = std::abs(local.z);
    return std::min(x, z) <= .44f && std::max(x, z) < 2.73f;
}

void buildSpikeRotor(Builder &b, Vec3 floor, bool stone) {
    const Vec3 hub = floor + Vec3{0, 1.04f, 0};
    b.tube(stone ? Basalt : Iron, floor, floor + Vec3{0, .33f, 0}, 1.0f, 12);
    b.tube(Copper, floor + Vec3{0, .32f, 0}, hub, .49f, 12);
    b.block(floor - Vec3{.55f, 0, .55f}, hub + Vec3{.55f, .15f, .55f});
    const auto slot = static_cast<unsigned>(b.scene.rotors.size());
    b.scene.rotors.push_back({b.room, hub, .71f * float(b.room % 11) + slot});
    b.group(b.room, Motion::SpikeRotor, -1, slot);
    b.tube(Gunmetal, {0, -.24f, 0}, {0, .24f, 0}, .80f, 12);
    for (const Vec3 axis : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}}) {
        const auto side = cross(axis, {0, 1, 0}) * .22f, up = Vec3{0, .18f, 0};
        b.tube(stone ? Copper : Silver, axis * .56f, axis * 1.78f, .18f, 8);
        b.tube(Gunmetal, axis * 1.53f, axis * 1.70f, .235f, 8);
        const auto base = axis * 1.66f, tip = axis * 2.48f;
        const std::array ring{base + side, base + up, base - side, base - up};
        for (int i = 0; i < 4; ++i)
            b.triangle(Pearl, ring[i], ring[(i + 1) % 4], tip);
    }
    b.box(Amber, {1.60f, .21f, 0}, {.15f, .07f, .16f});
    b.group(b.room);
}
