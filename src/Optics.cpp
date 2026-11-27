#include "Station.h"
#include "../shaders/shared.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace {
constexpr float tau = 2 * std::numbers::pi_v<float>, minDistance = .0003f;
Vec3 yaw(Vec3 p, float c, float s) { return {c * p.x - s * p.z, p.y, s * p.x + c * p.z}; }

enum class Surface { Stop, Receiver, Mirror1, Mirror2, Glass };
struct Hit {
    float t = std::numeric_limits<float>::infinity();
    Surface surface = Surface::Stop;
    Vec3 normal{};
};

// Both sides of a facet can be hit, including after total internal reflection.
void intersectFacet(Vec3 p, Vec3 d, const CrystalFacet &f, Hit &hit) {
    Vec3 u = f.b - f.a, v = f.c - f.a, h = cross(d, v);
    float det = dot(u, h);
    if (std::abs(det) < 1e-7f)
        return;
    Vec3 delta = p - f.a, q = cross(delta, u);
    float a = dot(delta, h) / det, b = dot(d, q) / det;
    if (a < -1e-6f || b < -1e-6f || a + b > 1.000001f)
        return;
    float t = dot(v, q) / det;
    if (t > minDistance && t < hit.t)
        hit = {t, Surface::Glass, normalize(cross(u, v))};
}

} // namespace

BeamPath traceBench(const OpticsPose &pose) {
    const float angle = pose[2], c = std::cos(angle), s = std::sin(angle);
    Vec3 p = beamSource, d{1, 0, 0};
    BeamPath path;
    bool inside = false, transmitted = false;
    unsigned mirrors = 0;
    while (path.count < maxBeamSegments) {
        Hit hit;
        if (!inside) {
            // Finite rectangular optical surfaces in the same world coordinates as the meshes.
            auto panel = [&](Vec3 centre, Vec3 normal, Vec3 horizontal, float halfWidth, float halfHeight,
                             Surface surface) {
                float denom = dot(normal, d);
                if (std::abs(denom) < 1e-6f)
                    return;
                float t = dot(centre - p, normal) / denom;
                if (t <= minDistance || t >= hit.t)
                    return;
                Vec3 offset = p + d * t - centre;
                if (std::abs(dot(offset, horizontal)) <= halfWidth &&
                    std::abs(dot(offset, cross(normal, horizontal))) <= halfHeight)
                    hit = {t, surface, denom < 0 ? normal : -normal};
            };
            panel({27.2f, 4.5f, -15.77f}, {0, 0, 1}, {1, 0, 0}, 8.6f, 3.3f, Surface::Stop);
            panel({27.2f, 4.5f, 9.77f}, {0, 0, -1}, {1, 0, 0}, 8.6f, 3.3f, Surface::Stop);
            panel({27.2f, floorY, -3}, {0, 1, 0}, {1, 0, 0}, 8.6f, 13.f, Surface::Stop);
            panel({27.2f, 7.8f, -3}, {0, -1, 0}, {1, 0, 0}, 8.6f, 13.f, Surface::Stop);
            panel({18.85f, 4.5f, -3}, {1, 0, 0}, {0, 0, 1}, 13.f, 3.3f, Surface::Stop);
            panel({35.55f, 4.5f, -3}, {-1, 0, 0}, {0, 0, 1}, 13.f, 3.3f, Surface::Stop);
            panel({26.f, 3.12f, -5.25f}, {0, 0, -1}, {1, 0, 0}, .325f, .335f, Surface::Stop);
            panel({20.1f, 3.12f, -13.f}, {1, 0, 0}, {0, 0, 1}, .325f, .335f, Surface::Stop);
            if (d.x < 0)
                panel(beamSource + Vec3{.01f, 0, 0}, {1, 0, 0}, {0, 0, 1}, .32f, .32f, Surface::Stop);
            panel({receiver.x, 4.f, -11.6f}, {-1, 0, 0}, {0, 0, 1}, 3.4f, 2.35f, Surface::Receiver);
            for (int i = 0; i < 2; ++i) {
                Vec3 n = mirrorNormal(pose, i);
                panel(mirrorCenters[i], n, {-n.z, 0, n.x}, 1.02f, .84f, i == 0 ? Surface::Mirror1 : Surface::Mirror2);
            }
        }
        Hit facet;
        facet.t = hit.t;
        Vec3 localP = yaw(p - crystalPivot, c, -s), localD = yaw(d, c, -s);
        for (const auto &f : crystalFacets())
            intersectFacet(localP, localD, f, facet);
        if (facet.surface == Surface::Glass) {
            hit = facet;
            hit.normal = yaw(facet.normal, c, s);
            if (dot(hit.normal, d) > 0)
                hit.normal = -hit.normal;
        }
        if (!std::isfinite(hit.t))
            break;
        Vec3 end = p + d * hit.t;
        path.segments[path.count++] = {p, end, inside};
        p = end;
        if (hit.surface == Surface::Glass) {
            float eta = inside ? gpu::kGlassIor : 1.f / gpu::kGlassIor;
            float cosI = std::clamp(-dot(d, hit.normal), 0.f, 1.f);
            float k = 1.f - eta * eta * (1.f - cosI * cosI);
            if (k >= 0.f) {
                d = normalize(d * eta + hit.normal * (eta * cosI - std::sqrt(k)));
                transmitted |= inside;
                inside = !inside;
                continue;
            }
        } else if (hit.surface == Surface::Mirror1 || hit.surface == Surface::Mirror2) {
            mirrors |= hit.surface == Surface::Mirror1 ? 1u : 2u;
        } else {
            path.impactNormal = hit.normal;
            path.received = hit.surface == Surface::Receiver && d.x > 0 && mirrors == 3u && transmitted &&
                            length(p - receiver) <= receiverRadius;
            break;
        }
        d = normalize(d - hit.normal * (2.f * dot(d, hit.normal)));
    }
    return path;
}

const std::array<CrystalFacet, crystalSides * 10> &crystalFacets() {
    static const auto mesh = [] {
        static constexpr float radii[]{.18f, 1.21f, 1.36f, .90f, .59f}, heights[]{1.98f, 2.90f, 3.76f, 4.38f, 4.64f};
        auto vertex = [](int side, int row) {
            float a = tau * (side % crystalSides) / float(crystalSides) + (row % 2) * .20f;
            return Vec3{radii[row] * std::cos(a), heights[row], .88f * radii[row] * std::sin(a)};
        };
        std::array<CrystalFacet, crystalSides * 10> faces{};
        int i = 0;
        for (int j = 0; j < crystalSides; ++j) {
            for (int k = 0; k < 4; ++k) {
                Vec3 a = vertex(j, k), c = vertex(j + 1, k + 1);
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
