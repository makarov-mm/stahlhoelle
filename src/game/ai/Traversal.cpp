#include "game/ai/Garrison.h"
#include "game/ai/Navigation.h"
#include "world/Scene.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr float half = kCrawlerBreed.height * .5f;
constexpr float clearance = kCrawlerBreed.halfWidth + .04f;
constexpr Vec3 up{0, 1, 0};

bool clearLeg(const Scene &scene, int room, Vec3 start, Vec3 end) {
    const Vec3 delta = end - start;
    const float span = length(delta);
    const Vec3 dir = normalize(delta);
    const Vec3 pad{kCrawlerBreed.halfWidth, half - .01f, kCrawlerBreed.halfWidth};
    for (auto index : scene.solids[room]) {
        if (index >= scene.firstMovingBox)
            continue;
        const auto &b = scene.collision[index];
        const Box expanded{b.lo - pad, b.hi + pad};
        if (expanded.enteredBy(start, dir, span) < span)
            return false;
    }
    return true;
}
} // namespace

// Four waypoints use the ordinary saved patrol route. Every leg is swept before committing
// so a gallery, a door opening or a low ceiling can force an ordinary ground pursuit.
void Garrison::planTraverse(const Scene &scene, Enemy &e, Vec3 player) {
    // Give the player time to fight it on the ground before another attempt.
    e.rest = 7.f;
    const int room = sectorAt(e.position);
    const auto &s = sectors[room];
    const Vec3 base = e.position + up * half;
    const float roof = s.roof - clearance;
    if (roof - base.y < 2.f)
        return;
    float best = 1e9f;
    for (Vec3 n : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}}) {
        const Vec3 tangent{-n.z, 0, n.x};
        for (float offset : {0.f, 1.8f, -1.8f, 3.2f, -3.2f}) {
            const Vec3 from = base + tangent * offset;
            if (!s.contains(from.x, from.z))
                continue;
            const auto hit = scene.strike(from, n * -1.f, 12.f);
            if (hit.distance >= 12.f || hit.distance < clearance || dot(hit.normal, n) < .99f)
                continue;
            const auto &wall = scene.collision[hit.box];
            if (wall.hi.y < roof || wall.lo.y > base.y)
                continue;
            const Vec3 foot = from - n * (hit.distance - clearance);
            const Vec3 corner{foot.x, roof, foot.z};
            if (scene.castRay(corner, up, clearance + .08f) > clearance + .04f || !clearLeg(scene, room, base, foot) ||
                !clearLeg(scene, room, foot, corner))
                continue;
            const float hunt = std::clamp(dot(player - foot, n) - 1.2f, 3.f, 10.f);
            for (float run = hunt; run >= 2.45f; run -= 1.f) {
                const Vec3 over = corner + n * run;
                if (!s.contains(over.x, over.z, -.65f) || scene.castRay(over, up, clearance + .08f) > clearance + .04f)
                    continue;
                const Vec3 land{over.x, e.position.y, over.z};
                const float score = length(land - player) + .43f * length(foot - base);
                if (score >= best || length(land - player) < .95f ||
                    scene.castRay(land + up * .1f, up * -1.f, .2f) >= .19f ||
                    std::abs(scene.navigation->ground(land) - land.y) > .12f || !clearLeg(scene, room, corner, over) ||
                    !clearLeg(scene, room, over, land + up * half))
                    continue;
                e.way = {foot - up * half, corner - up * half, over - up * half, land};
                e.yaw = std::atan2(n.z, n.x);
                e.clock = 0;
                e.mode = Mode::Traverse;
                best = score;
            }
        }
    }
}

void Garrison::traverse(Enemy &e, float dt) {
    const Vec3 delta = e.way.front() - e.position;
    const float distance = length(delta);
    const float speed = e.way.size() == 1 ? std::min(14.f, 1.f + 18.f * e.clock) : kCrawlerBreed.runSpeed;
    if (distance > speed * dt) {
        e.position = e.position + delta * (speed * dt / distance);
        return;
    }
    e.position = e.way.front();
    e.way.erase(e.way.begin());
    e.clock = 0;
    if (e.way.empty()) {
        e.mode = Mode::Hunt;
        e.replan = 0;
        e.cooldown = .45f;
        e.rest = 7.f;
    }
}

void Garrison::orientCrawler(const Enemy &e, Placement &p) {
    // The logical position is always the bottom of the target box, even when inverted.
    const Vec3 centre = p.origin + up * half;
    const Vec3 inward = p.x;
    constexpr float quarterTurn = std::numbers::pi_v<float> * .5f;
    const float bend = quarterTurn * std::clamp(1.f - length(e.way.front() - e.position) / .75f, 0.f, 1.f);
    if (e.way.size() == 4) {
        const Vec3 delta = e.way.front() - e.position;
        const Vec3 forward = length(delta) > .001f ? normalize(delta) : inward * -1.f;
        p.x = forward * std::cos(bend) + up * std::sin(bend);
        p.y = up * std::cos(bend) - forward * std::sin(bend);
    } else if (e.way.size() == 3) {
        p.x = up * std::cos(bend) + inward * std::sin(bend);
        p.y = inward * std::cos(bend) - up * std::sin(bend);
    } else if (e.way.size() == 2) {
        p.y = up * -1.f;
    } else {
        const float turn = std::min(1.f, e.clock / .47f) * std::numbers::pi_v<float>;
        p.x = inward * std::cos(turn) - up * std::sin(turn);
        p.y = up * -std::cos(turn) - inward * std::sin(turn);
    }
    p.z = cross(p.x, p.y);
    p.origin = centre - p.y * half;
}
