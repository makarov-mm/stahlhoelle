// Geometric optics of the transfer bench: one ray, two mirrors and a crystal.
#include "../shaders/shared.h"
#include "Station.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace {
    constexpr float tau = 2 * std::numbers::pi_v<float>, minDistance = .0003f;

    // Rotates about the vertical axis by the angle whose cosine and sine are given.
    Vec3 yaw(Vec3 p, float c, float s) {
        return {
            .x = c * p.x - s * p.z, 
            .y = p.y, 
            .z = s * p.x + c * p.z
        };
    }

    enum class Surface {
        Stop,
        Receiver, 
        Mirror1, 
        Mirror2,
        Glass
    };

    struct Hit {
        float t = std::numeric_limits<float>::infinity();
        Surface surface = Surface::Stop;
        Vec3 normal{};
    };

    // Moller-Trumbore. Both sides of a facet can be hit, including after total internal reflection.
    void intersectFacet(Vec3 p, Vec3 d, const CrystalFacet &f, Hit &hit) {
        const Vec3 u = f.b - f.a, v = f.c - f.a, h = cross(d, v);
        const float det = dot(u, h);
        if (std::abs(det) < 1e-7f)
            return;
        const Vec3 delta = p - f.a, q = cross(delta, u);
        const float a = dot(delta, h) / det, b = dot(d, q) / det;
        if (a < -1e-6f || b < -1e-6f || a + b > 1.000001f)
            return;
        const float t = dot(v, q) / det;
        if (t > minDistance && t < hit.t)
            hit = {t, Surface::Glass, normalize(cross(u, v))};
    }

    void intersectPanel(Vec3 p, Vec3 d, Hit &hit, Vec3 centre, Vec3 normal, Vec3 horizontal, float halfWidth, float halfHeight, Surface surface) {
        const float denom = dot(normal, d);

        if (std::abs(denom) < 1e-6f)
            return;

        const float t = dot(centre - p, normal) / denom;

        if (t <= minDistance || t >= hit.t)
            return;

        if (const Vec3 offset = p + d * t - centre; std::abs(dot(offset, horizontal)) <= halfWidth && std::abs(dot(offset, cross(normal, horizontal))) <= halfHeight) {
            hit = {
                .t = t, 
                .surface = surface, 
                .normal = denom < 0 
                    ? normal 
                    : -normal
            };
        }
    }

    // Returns false at total internal reflection; the caller then reflects from this same facet.
    bool transmit(Vec3 &d, Vec3 normal, bool &inside, bool &exited) {
        const float eta = inside ? gpu::kGlassIor : 1.f / gpu::kGlassIor;
        const float cos_i = std::clamp(-dot(d, normal), 0.f, 1.f);
        const float k = 1.f - eta * eta * (1.f - cos_i * cos_i);

        if (k < 0)
            return false;

        d = normalize(d * eta + normal * (eta * cos_i - std::sqrt(k)));
        exited |= inside;
        inside = !inside;
        return true;
    }
}

BeamPath traceBench(const OpticsPose &pose) {
    const float angle = pose[2], c = std::cos(angle), s = std::sin(angle);
    Vec3 p = beamSource, d{1, 0, 0};
    BeamPath path;
    bool inside = false, transmitted = false;
    unsigned mirrors = 0; // bit per mirror the beam has met
    while (path.count < maxBeamSegments) {
        Hit hit;
        if (!inside) {
            // Finite rectangular optical surfaces in the same world coordinates as the meshes.
            // Walls, floor and ceiling of the room.
            intersectPanel(p, d, hit, {27.2f, 4.5f, -15.77f}, {0, 0, 1}, {1, 0, 0}, 8.6f, 3.3f, Surface::Stop);
            intersectPanel(p, d, hit, {27.2f, 4.5f, 9.77f}, {0, 0, -1}, {1, 0, 0}, 8.6f, 3.3f, Surface::Stop);
            intersectPanel(p, d, hit, {27.2f, floorY, -3}, {0, 1, 0}, {1, 0, 0}, 8.6f, 13.f, Surface::Stop);
            intersectPanel(p, d, hit, {27.2f, 7.8f, -3}, {0, -1, 0}, {1, 0, 0}, 8.6f, 13.f, Surface::Stop);
            intersectPanel(p, d, hit, {18.85f, 4.5f, -3}, {1, 0, 0}, {0, 0, 1}, 13.f, 3.3f, Surface::Stop);
            intersectPanel(p, d, hit, {35.55f, 4.5f, -3}, {-1, 0, 0}, {0, 0, 1}, 13.f, 3.3f, Surface::Stop);
            // Beam dumps behind the mirrors, and the housing of the source itself.
            intersectPanel(p, d, hit, {26.f, 3.12f, -5.25f}, {0, 0, -1}, {1, 0, 0}, .325f, .335f, Surface::Stop);
            intersectPanel(p, d, hit, {20.1f, 3.12f, -13.f}, {1, 0, 0}, {0, 0, 1}, .325f, .335f, Surface::Stop);
            if (d.x < 0)
                intersectPanel(p, d, hit, beamSource + Vec3{.01f, 0, 0}, {1, 0, 0}, {0, 0, 1}, .32f, .32f,
                               Surface::Stop);
            intersectPanel(p, d, hit, {receiver.x, 4.f, -11.6f}, {-1, 0, 0}, {0, 0, 1}, 3.4f, 2.35f, Surface::Receiver);
            for (int i = 0; i < 2; ++i) {
                const Vec3 n = mirrorNormal(pose, i);
                intersectPanel(p, d, hit, mirrorCenters[i], n, {-n.z, 0, n.x}, 1.02f, .84f,
                               i == 0 ? Surface::Mirror1 : Surface::Mirror2);
            }
        }
        // The facets are stored in the crystal's own frame: turn the ray instead of the mesh.
        Hit facet;
        facet.t = hit.t;
        const Vec3 localP = yaw(p - crystalPivot, c, -s), localD = yaw(d, c, -s);
        for (const CrystalFacet &f : crystalFacets())
            intersectFacet(localP, localD, f, facet);
        if (facet.surface == Surface::Glass) {
            hit = facet;
            hit.normal = yaw(facet.normal, c, s);
            if (dot(hit.normal, d) > 0)
                hit.normal = -hit.normal;
        }
        if (!std::isfinite(hit.t))
            break;
        const Vec3 end = p + d * hit.t;
        path.segments[path.count++] = {p, end, inside};
        p = end;
        if (hit.surface == Surface::Glass) {
            // Snell's law; without a real solution the facet reflects totally.
            if (transmit(d, hit.normal, inside, transmitted))
                continue;
        } else if (hit.surface == Surface::Mirror1 || hit.surface == Surface::Mirror2) {
            mirrors |= hit.surface == Surface::Mirror1 ? 1u : 2u;
        } else {
            path.impactNormal = hit.normal;
            // Only a beam that took the whole route counts: both mirrors, then through the crystal.
            path.received = hit.surface == Surface::Receiver && d.x > 0 && mirrors == 3u && transmitted &&
                            length(p - receiver) <= receiverRadius;
            break;
        }
        d = normalize(d - hit.normal * (2.f * dot(d, hit.normal)));
    }
    return path;
}

const std::array<CrystalFacet, crystalSides * 10> &crystalFacets() {
    // Five rings of vertices, alternate rings twisted, closed by a fan at either end.
    static const auto mesh = [] {
        static constexpr float radii[]{.18f, 1.21f, 1.36f, .90f, .59f}, heights[]{1.98f, 2.90f, 3.76f, 4.38f, 4.64f};
        const auto vertex = [](int side, int row) {
            const float a = tau * (side % crystalSides) / float(crystalSides) + (row % 2) * .20f;
            return Vec3{radii[row] * std::cos(a), heights[row], .88f * radii[row] * std::sin(a)};
        };
        std::array<CrystalFacet, crystalSides * 10> faces{};
        int i = 0;
        for (int j = 0; j < crystalSides; ++j) {
            for (int k = 0; k < 4; ++k) {
                const Vec3 a = vertex(j, k), c = vertex(j + 1, k + 1);
                faces[i++] = {a, vertex(j, k + 1), c};
                faces[i++] = {a, c, vertex(j + 1, k)};
            }
            faces[i++] = {{0, heights[4], 0}, vertex(j + 1, 4), vertex(j, 4)};
            faces[i++] = {{0, heights[0], 0}, vertex(j, 0), vertex(j + 1, 0)};
        }
        return faces;
    }();
    return mesh;
}

Vec3 mirrorNormal(const OpticsPose &pose, int mirror) { return {std::cos(pose[mirror]), 0, std::sin(pose[mirror])}; }

namespace lightWell {
float Optics::target(int axis) const {
    if (axis == 0)
        return eighthTurn + .24f * (int(stops[0]) - 1);
    if (axis == 1) {
        constexpr std::array<float, 3> tilt{-.46f, -.18f, 0.f};
        return eighthTurn + tilt[stops[1]];
    }
    return -eighthTurn * float(stops[2]);
}

bool Optics::settled() const {
    for (int i = 0; i < 3; ++i)
        if (std::abs(std::remainder(target(i) - pose[i], tau)) > .00001f)
            return false;
    return true;
}

void Optics::advance(float dt) {
    for (int i = 0; i < 3; ++i) {
        const float dest = target(i);
        if (pose[i] == dest)
            continue;
        const float diff = std::remainder(dest - pose[i], tau);
        if (std::abs(diff) < .00001f || dt <= 0)
            continue;
        const float step = 1.f - std::exp(-16.f * dt);
        pose[i] = std::abs(diff) < .001f ? dest : std::remainder(pose[i] + diff * step, tau);
    }
}

Vec3 normal(const OpticsPose &pose, int i) {
    const float c = std::cos(pose[i]), s = std::sin(pose[i]);
    return i == 0 ? Vec3{c, 0, s} : Vec3{c, s, 0};
}

const std::array<CrystalFacet, 8> &facets() {
    constexpr float h = .58f, z = .48f;
    constexpr Vec3 a{-h, h, -z}, b{h, h, -z}, c{h, -h, -z}, A{-h, h, z}, B{h, h, z}, C{h, -h, z};
    static constexpr std::array<CrystalFacet, 8> mesh{
        {{a, b, c}, {A, C, B}, {a, A, B}, {a, B, b}, {b, B, C}, {b, C, c}, {c, C, A}, {c, A, a}}};
    return mesh;
}

BeamPath trace(const OpticsPose &pose) {
    BeamPath path;
    const Vec3 origin = deck_room(room).center;
    Vec3 p = source, d{0, 0, -1};
    const float cs = std::cos(pose[2]), sn = std::sin(pose[2]);
    bool inside = false, exited = false, turnedInside = false;
    unsigned mirrors = 0;
    while (path.count < maxBeamSegments) {
        Hit hit;
        if (!inside) {
            // The shell absorbs stray light. The upper deck has a real aperture with four narrow reveals.
            auto panel = [&](Vec3 centre, Vec3 n, Vec3 u, float w, float h, Surface surface = Surface::Stop) {
                intersectPanel(p, d, hit, centre, n, u, w, h, surface);
            };
            constexpr float mid = (west + east) * .5f, wide = (east - west) * .5f, midY = (lower + ceiling) * .5f,
                            tall = (ceiling - lower) * .5f;
            for (float x : {west, east})
                panel({x, midY, 0}, {1, 0, 0}, {0, 0, 1}, endZ, tall);
            for (float z : {-endZ, endZ})
                panel({mid, midY, z}, {0, 0, 1}, {1, 0, 0}, wide, tall);
            for (float y : {lower, ceiling})
                panel({mid, y, 0}, {0, 1, 0}, {1, 0, 0}, wide, endZ);
            for (float y : {0.f, -slab}) {
                if (std::abs(d.y) < 1e-6f)
                    continue;
                const Vec3 at = p + d * ((y - p.y) / d.y);
                if (std::abs(at.x - mirrorB.x) > holeX || std::abs(at.z - mirrorB.z) > holeZ)
                    panel({mid, y, 0}, {0, 1, 0}, {1, 0, 0}, wide, endZ);
            }
            for (float sign : {-1.f, 1.f}) {
                panel({mirrorB.x + sign * holeX, -slab * .5f, mirrorB.z}, {1, 0, 0}, {0, 0, 1}, holeZ, slab * .5f);
                panel({mirrorB.x, -slab * .5f, mirrorB.z + sign * holeZ}, {0, 0, 1}, {1, 0, 0}, holeX, slab * .5f);
            }
            for (int i = 0; i < 2; ++i) {
                const Vec3 n = normal(pose, i), u = normalize(cross(n, {0, 1, 0}));
                panel(i == 0 ? mirrorA : mirrorB, n, u, mirrorWidth, mirrorHeight,
                      i == 0 ? Surface::Mirror1 : Surface::Mirror2);
            }
            panel(detector, {0, 0, 1}, {1, 0, 0}, .80f, .79f, Surface::Receiver);
        }
        Hit glass;
        glass.t = hit.t;
        const Vec3 localP = yaw(p - prism, cs, -sn), localD = yaw(d, cs, -sn);
        for (const auto &f : facets())
            intersectFacet(localP, localD, f, glass);
        if (glass.surface == Surface::Glass) {
            hit = glass;
            hit.normal = yaw(hit.normal, cs, sn);
            if (dot(d, hit.normal) > 0)
                hit.normal = -hit.normal;
        }
        if (!std::isfinite(hit.t))
            break;
        const Vec3 end = p + d * hit.t;
        path.segments[path.count++] = {origin + p, origin + end, inside};
        p = end;
        if (hit.surface == Surface::Glass) {
            if (transmit(d, hit.normal, inside, exited))
                continue;
            turnedInside |= inside;
        } else if (hit.surface == Surface::Mirror1 || hit.surface == Surface::Mirror2) {
            mirrors |= hit.surface == Surface::Mirror1 ? 1u : 2u;
        } else {
            path.impactNormal = hit.normal;
            path.received = hit.surface == Surface::Receiver && mirrors == 3 && turnedInside && exited &&
                            length(end - detector) <= rxRadius;
            break;
        }
        d = normalize(d - hit.normal * (2.f * dot(d, hit.normal)));
    }
    return path;
}
} // namespace lightWell

BeamPath mirrorPool::trace(float rise) {
    const Vec3 centre = world(mirror + Vec3{0, rise, 0}), emitter = world(source);

    constexpr Vec3 incident{
        .x = 0,
        .y = -1,
        .z = 0
    };

    Hit face;
    intersectPanel(emitter, incident, face, centre, normal, {1, 0, 0}, .81f, .73f, Surface::Mirror1);
    BeamPath path;

    if (!std::isfinite(face.t))
        return path;

    const Vec3 bounce = emitter + incident * face.t;

    path.segments[path.count++] = {
        .a = emitter, 
        .b = bounce
    };

    const Vec3 reflected = normalize(incident - normal * (2 * dot(normal, incident)));
    Hit screen;
    const Vec3 rx = world(receiver);
    intersectPanel(bounce, reflected, screen, rx, {0, 0, -1}, {1, 0, 0}, .98f, 2.44f, Surface::Receiver);

    if (!std::isfinite(screen.t)) {
        return path;
    }

    const Vec3 spot = bounce + reflected * screen.t;

    path.segments[path.count++] = {
        .a = bounce, 
        .b = spot
    };

    path.received = length(spot - rx) <= radius;
    path.impactNormal = screen.normal;
    return path;
}
