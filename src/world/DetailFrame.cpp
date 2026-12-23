#include "world/DetailFrame.h"

#include <algorithm>
#include <cmath>

void DetailFrame::animate(Decoration::Sample sample, Vec3 pivot, float phase, float roll, float scale) const {
    const float c = std::cos(roll) * scale, s = std::sin(roll) * scale;
    const Vec3 right = f.u * c + Vec3{0, s, 0};
    const Vec3 up = Vec3{0, c, 0} - f.u * s;
    const auto slot = static_cast<unsigned>(b.scene.decorations.size());
    b.scene.decorations.push_back({{.origin = point(pivot), .x = right, .y = up, .z = f.n * scale}, sample, phase});
    b.group(b.room, Motion::Decoration, -1, slot);
}

Placement Decoration::pose(float seconds, Vec3 playerEye) const {
    const auto local = sample(seconds, frame.toLocal(playerEye - frame.origin), phase);
    return {.origin = frame.origin + frame.toWorld(local.origin),
            .x = frame.toWorld(local.x),
            .y = frame.toWorld(local.y),
            .z = frame.toWorld(local.z)};
}

// Smooth ellipsoids. Use inverse scale on normals, including the very flat lenses and stains.
void DetailFrame::oval(Finish m, Vec3 p, Vec3 r, int sides) const {
    const int rings = sides / 2;
    const auto vertex = [&](int i, int j) {
        const float a = tau * (i % sides) / sides, t = tau * (.5f * j / rings - .25f);
        const Vec3 v{std::cos(a) * std::cos(t), std::sin(t), std::sin(a) * std::cos(t)};
        return Vertex{point(p + Vec3{v.x * r.x, v.y * r.y, v.z * r.z}),
                      normalize(direction({v.x / r.x, v.y / r.y, v.z / r.z}))};
    };
    for (int j = 0; j < rings; ++j) {
        auto a = vertex(0, j), d = vertex(0, j + 1);
        for (int i = 1; i <= sides; ++i) {
            const auto c = vertex(i, j + 1), e = vertex(i, j);
            if (j > 0)
                b.triangle(m, a.position, c.position, e.position, a.normal, c.normal, e.normal);
            if (j + 1 < rings)
                b.triangle(m, a.position, d.position, c.position, a.normal, d.normal, c.normal);
            a = e;
            d = c;
        }
    }
}

// Sweep one continuous skin along a quadratic bend, tapering to a tip for claws and horns.
void DetailFrame::bend(Finish m, Vec3 a, Vec3 control, Vec3 end, float radius, float tip) const {
    constexpr int sides = 7, steps = 8;
    const Vec3 axis = normalize(cross(control - a, end - a));
    std::array<Vec3, sides> last{}, previousNormals{};
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i) / steps, s = 1 - t;
        const Vec3 p = a * (s * s) + control * (2 * s * t) + end * (t * t);
        const Vec3 tangent = normalize((control - a) * s + (end - control) * t);
        const Vec3 across = cross(tangent, axis);
        std::array<Vec3, sides> rim, normals;
        const float speed = 2 * length((control - a) * s + (end - control) * t);
        const float taper = (radius - tip) / std::max(.0001f, speed);
        for (int j = 0; j < sides; ++j) {
            const float angle = tau * j / sides;
            const Vec3 radial = axis * std::cos(angle) + across * std::sin(angle);
            rim[j] = point(p + radial * (s * radius + t * tip));
            normals[j] = normalize(direction(radial + tangent * taper));
        }
        if (i)
            for (int j = 0; j < sides; ++j) {
                const int k = (j + 1) % sides;
                b.triangle(m, last[j], last[k], rim[k], previousNormals[j], previousNormals[k], normals[k]);
                b.triangle(m, last[j], rim[k], rim[j], previousNormals[j], normals[k], normals[j]);
            }
        last = rim;
        previousNormals = normals;
    }
}

// Flat annulus parallel to the frame, with an open centre.
void DetailFrame::ring(Finish m, Vec3 p, float radius, float width, int sides) const {
    for (int i = 0; i < sides; ++i) {
        const float a = tau * i / sides, c = tau * (i + 1) / sides;
        const Vec3 u{std::cos(a), std::sin(a), 0}, v{std::cos(c), std::sin(c), 0};
        b.quad(m, point(p + u * radius), point(p + v * radius), point(p + v * (radius - width)),
               point(p + u * (radius - width)));
    }
}

void DetailFrame::model(std::string_view name, Vec3 offset, Vec3 albedo) const {
    b.model(name, offset, albedo, {.origin = f.origin, .x = f.u, .z = f.n});
}

void DetailFrame::statue(std::string_view name) const {
    animate([](float, Vec3, float) { return Placement{}; }, {});
    model(name);
    still();
}
