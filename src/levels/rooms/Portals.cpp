#include "levels/Objectives.h"
#include "levels/authored/Rooms.h"
#include "world/DetailFrame.h"

#include <cmath>

namespace {
struct Gateway {
    Finish casing, rim, lamp;
    int segments;
    Vec3 energy;
};
constexpr std::array<Gateway, kLevels> gates{{{Gunmetal, Iron, Jade, 24, {1, 9, 9}},
                                              {Soot, Rust, Ember, 18, {15, 3.8f, .8f}},
                                              {Sandstone, Gold, Amber, 12, {12, 8, 2}},
                                              {Ice, Snow, Arc, 19, {3, 8, 14}},
                                              {Pearl, Gunmetal, Arc, 8, {3, 5, 15}},
                                              {Basalt, Flesh, Red, 16, {17, 1.8f, .6f}},
                                              {Gunmetal, Copper, Jade, 20, {1, 10, 7}},
                                              {Timber, Gold, Ivory, 32, {12, 6, 2}},
                                              {Basalt, Gold, Violet, 12, {8, 2, 15}}}};
constexpr float bore = 2.26f;
constexpr std::array sides{-1.f, 1.f};
Vec3 polar(float a, float radius, float z) { return {std::cos(a) * radius, std::sin(a) * radius, z}; }

// Closed trapezoidal sections keep the outer silhouette and both faces distinct.
void course(Builder &b, Vec3 hub, Finish material, float a, float halfAngle, float inner, float outer, float depth) {
    Vec3 v[4]{hub + polar(a - halfAngle, inner, -depth), hub + polar(a + halfAngle, inner, -depth),
              hub + polar(a + halfAngle, outer, -depth), hub + polar(a - halfAngle, outer, -depth)};
    const Vec3 dz{0, 0, 2 * depth};
    b.quad(material, v[0], v[1], v[2], v[3]);
    b.quad(material, v[3] + dz, v[2] + dz, v[1] + dz, v[0] + dz);
    for (int i = 0; i < 4; i++) {
        const auto j = (i + 1) % 4;
        b.quad(material, v[i], v[i] + dz, v[j] + dz, v[j]);
    }
}

void crystal(Builder &b, Vec3 base, Vec3 tip, Finish m, float width) {
    const Vec3 normal = normalize(cross(tip - base, {0, 0, 1})) * width;
    const Vec3 forward{0, 0, width};
    const std::array points{base + normal, base + forward, base - normal, base - forward};
    for (int i = 0; i < 4; i++)
        b.triangle(m, points[i], points[(i + 1) % 4], tip);
    b.quad(m, points[3], points[2], points[1], points[0]);
}

void surround(Builder &b, Vec3 hub, int stage, const Gateway &g) {
    const DetailFrame f{b, facing(hub, {0, 0, 1})};
    for (float s : sides) {
        f.box(g.casing, {s * 2.35f, -2.53f, 0}, {1.15f, .56f, 1.52f});
        f.box(g.rim, {s * 2.35f, -2.21f, 0}, {.91f, .12f, 1.27f});
        if (stage == levels::Base || stage == levels::Reservoir) {
            const float x = s * 3.23f;
            f.rod(g.rim, {x, -2.78f, 0}, {x, 1.78f, 0}, .32f, 24);
            f.rod(g.casing, {x, 1.75f, 0}, {s * 1.94f, 2.4f, 0}, .27f);
            for (float y : {-2.4f, -.5f, .5f, 1.61f})
                f.rod(g.casing, {x, y - .085f, 0}, {x, y + .085f, 0}, .42f, 24);
            for (float z : sides)
                f.box(g.lamp, {x, .06f, z * .334f}, {.082f, 2.91f, .08f});
        }
        if (stage == levels::Temple || stage == levels::Citadel) {
            const float x = s * 3.42f;
            f.box(g.casing, {x, -.21f, 0}, {.66f, 5.16f, .87f});
            for (float y : {-2.5f, -2.1f, 1.78f, 2.32f})
                f.box(g.rim, {x, y, 0}, {.83f, .18f, 1.02f});
            for (float z : sides) {
                f.box(g.lamp, {x, -.11f, z * .46f}, {.085f, 3.28f, .06f});
                f.rod(g.rim, {x, 2.41f, z * .34f}, {0, 3.75f, z * .34f}, .123f);
            }
            if (stage == levels::Citadel)
                crystal(b, f.point({x, 2.4f, 0}), f.point({x, 4.5f, 0}), Gold, .46f);
        }
        if (stage == levels::Archive) {
            // Nested brass meridians, inclined to the plane of the gate.
            for (int i = 0; i < 48; i++) {
                const auto point = [&](int j) {
                    const float t = tau * j / 48;
                    return Vec3{3.28f * std::cos(t), 2.88f * std::sin(t),
                                s * (1.09f * std::cos(t) + .32f * std::sin(t))};
                };
                f.rod(Gold, point(i), point(i + 1), .044f);
                if (i % 8 == 0)
                    f.oval(Ivory, point(i), {.105f, .105f, .105f});
            }
        }
        f.ring(g.rim, {0, 0, s * .394f}, 2.52f, .065f, 72);
        f.ring(g.lamp, {0, 0, s * .397f}, 2.37f, .034f, 72);
    }
}
} // namespace

void riftGate(Builder &b, Vec3 hub) {
    const int stage = sectors[b.room].level;
    const auto &g = gates[stage];
    b.scene.emitters.push_back({portalLoop(stage), hub, 5.2f});
    for (float side : sides)
        b.light(hub + Vec3{0, .1f, side * 1.56f}, g.energy, .83f);
    if (!b.scene.includes(b.room))
        return;
    b.tube(Rift, hub - Vec3{0, 0, .03f}, hub + Vec3{0, 0, .03f}, 2.34f, 64);
    surround(b, hub, stage, g);
    const float step = tau / g.segments;
    for (int i = 0; i < g.segments; i++) {
        const float a = step * (i + .5f);
        const float radius = stage == levels::Orbital ? 3.12f : 2.86f;
        course(b, hub, g.casing, a, step * .5f, bore, radius, .31f);
        course(b, hub, i % 3 == 0 ? g.rim : g.casing, a, step * .45f, bore + .09f, radius + .035f, .385f);
        const bool above = std::sin(a) > -.61f;
        if (stage == levels::Foundry || stage == levels::Orbital || stage == levels::Base)
            course(b, hub, g.rim, a, step * .21f, radius - .08f, radius + (stage == levels::Foundry ? .53f : .19f),
                   .34f);
        if (above && (stage == levels::Glacier || stage == levels::Inferno || stage == levels::Citadel)) {
            const float length = .71f + .59f * std::sin(7.46f * i);
            const float sweep = stage == levels::Inferno ? .23f : 0.f;
            crystal(b, hub + polar(a, 2.65f, 0), hub + polar(a + sweep, radius + length, 0),
                    stage == levels::Inferno ? Pearl : g.rim, .27f);
        }
        if (stage == levels::Temple)
            course(b, hub, Gold, a, step * .053f, 2.49f, 3.04f, .41f);
        for (float side : sides) {
            const Vec3 at = hub + polar(a, radius - .17f, side * .4f);
            if (stage == levels::Reservoir || stage == levels::Foundry)
                b.tube(Iron, at, at + Vec3{0, 0, side * .13f}, .095f, 10);
            if (i % 2 == 0 || stage == levels::Orbital)
                b.tube(g.lamp, hub + polar(a - step * .12f, 2.596f, side * .407f),
                       hub + polar(a + step * .12f, 2.596f, side * .407f), .034f, 10);
        }
    }
}
