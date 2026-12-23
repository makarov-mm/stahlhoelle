#pragma once
#include "world/Builder.h"

// Local geometry in metres. +X is the observer's right, +Y up, +Z towards the observer.
struct DetailFrame {
    Builder &b;
    Frame f;

    Vec3 point(Vec3 p) const { return f.at(p.x, p.y, p.z); }
    Vec3 direction(Vec3 v) const { return f.u * v.x + Vec3{0, v.y, 0} + f.n * v.z; }
    void box(Finish m, Vec3 p, Vec3 size) const { b.box(m, point(p), f.size(size.x, size.y, size.z)); }
    void rod(Finish m, Vec3 a, Vec3 end, float r, int sides = 10) const { b.tube(m, point(a), point(end), r, sides); }
    void text(Finish m, std::string_view s, Vec3 p, float pixel) const { label(b, s, point(p), f.n, pixel, m); }
    void light(Vec3 p, Vec3 colour, float r) const { b.light(point(p), colour, r); }
    void sound(SceneLoop loop, Vec3 p, float halfDistance, int podId = -1) const {
        b.scene.emitters.push_back({loop, point(p), halfDistance, podId});
    }

    DetailFrame at(Vec3 offset) const { return {b, facing(point(offset), f.n)}; }
    // Applies to the following geometry until the next animate() or still().
    void animate(Decoration::Sample sample, Vec3 pivot, float phase = 0, float roll = 0, float scale = 1) const;
    void still() const { b.group(b.room); }
    void oval(Finish m, Vec3 p, Vec3 radii, int sides = 12) const;
    void bend(Finish m, Vec3 a, Vec3 control, Vec3 end, float radius, float tip) const;
    void ring(Finish m, Vec3 p, float radius, float width, int sides = 48) const;
    void model(std::string_view name, Vec3 offset = {}, Vec3 albedo = {1, 1, 1}) const;
    // A model that never moves.
    void statue(std::string_view name) const;
};
