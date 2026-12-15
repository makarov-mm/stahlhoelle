#include "levels/rooms/RoomArchitecture.h"

#include <algorithm>

namespace {
using Machine = Scene::Machine;
unsigned machineSlot(Builder &b, Machine::Kind kind, Vec3 hub) {
    const auto slot = static_cast<unsigned>(b.scene.machines.size());
    b.scene.machines.push_back({kind, b.room, hub, .71f * float(b.room % 11) + slot});
    return slot;
}

// Solid rib between matching sections of an arch. Both the soffit and the sides catch light.
void rib(Builder &b, Finish finish, const Frame &f, Vec3 a, Vec3 z, float width, float thickness) {
    const auto point = [&](Vec3 p, float up, float depth) { return f.at(p.x, p.y + up, depth); };
    const float d = width * .5f;
    const Vec3 al = point(a, 0, -d), ar = point(a, 0, d), zl = point(z, 0, -d), zr = point(z, 0, d);
    const Vec3 lift{0, thickness, 0};
    b.quad(finish, al, zl, zr, ar);
    b.quad(finish, ar, zr, zr + lift, ar + lift);
    b.quad(finish, zl, al, al + lift, zl + lift);
    b.quad(finish, ar + lift, zr + lift, zl + lift, al + lift);
}
} // namespace

bool hasUpperDeck(int room, int plot) {
    if (currentLayout >= LayoutVersion::Storeys)
        return false;
    const auto &s = sectors[room];
    return s.plots > 1 && ((plot + ((campaignSeed ^ room) & 1u)) % 2 == 0);
}

UpperDeck upperDeck(int room, RoomRect plot, int index) {
    const auto variant = (campaignSeed >> 3) + 7u * room + index;
    const float hand = variant & 1u ? 1.f : -1.f;
    const float z = plot.centre().z + (variant & 2u ? .27f : -.27f) * (plot.z1 - plot.z0);
    return {{hand > 0 ? plot.x0 + 2.65f : plot.x1 - 2.65f, sectors[room].base, z}, hand, plot.x1 - plot.x0 - 5.3f,
            z < plot.centre().z ? 1.f : -1.f};
}

void buildUpperDeck(Builder &b, const UpperDeck &g, const Palette &p, bool stone) {
    constexpr float landing = UpperDeck::steps * UpperDeck::tread;
    constexpr float top = UpperDeck::steps * UpperDeck::rise;
    const Finish body = stone ? p.wall : Gunmetal, surface = stone ? p.trim : Walkway;
    for (int i = 0; i < g.steps; ++i) {
        const float h = (i + 1) * g.rise, x = (i + .5f) * g.tread;
        b.box(body, g.at(x, h * .5f), {g.tread, h, 2.35f}, true);
        b.box(surface, g.at(x, h - .028f), {g.tread + .012f, .055f, 2.45f});
    }
    const float middle = (g.length + landing) * .5f, span = g.length - landing;
    b.box(surface, g.at(middle, top - .16f), {span, .32f, 2.85f}, true);
    const float out = g.inward;
    for (float side : {-1.32f, 1.32f}) {
        b.box(body, g.at(middle, top - .37f, side), {span, .25f, .22f});
        for (int j = 0; j <= 3; ++j) {
            const float x = std::lerp(landing + .18f, g.length - .18f, j / 3.f);
            b.box(body, g.at(x, top + .46f, side), {.15f, .92f, .15f}, true);
        }
        const float gap = side * out > 0 ? 3.2f : 0.f;
        b.box(stone ? body : Copper, g.at(middle - gap * .5f, top + .96f, side), {span - gap, .14f, .15f}, true);
        // Hangers leave the floor beneath the firing gallery clear for a second route.
        for (float x : {landing + .35f, g.length - .35f})
            b.tube(body, g.at(x, top + 1, side), {g.at(x, 0, side).x, sectors[b.room].roof, g.at(x, 0, side).z},
                   stone ? .21f : .085f, stone ? 4 : 8);
    }
    // A perpendicular overlook widens the upper route at its far end.
    const float end = g.length - 1.6f;
    b.box(surface, g.at(end, top - .16f, out * 2.88f), {3.15f, .32f, 2.91f}, true);
    const float roof = sectors[b.room].roof, base = sectors[b.room].base;
    const Vec3 hub = g.at(middle, roof - base - 1.30f);
    b.box(body, hub + Vec3{0, .75f, 0}, {8.4f, .25f, .36f});
    for (float x : {-3.9f, 3.9f})
        b.tube(body, hub + Vec3{x, .8f, 0}, {hub.x + x, roof, hub.z}, .085f);
    const auto slot = machineSlot(b, Machine::Kind::RailLamp, hub);
    b.group(b.room, Motion::Machine, -1, slot);
    b.box(Iron, {0, .39f, 0}, {.86f, .57f, .65f});
    b.box(Black, {}, {1.38f, .25f, .76f});
    b.box(Ivory, {0, -.17f, 0}, {1.10f, .12f, .56f});
    b.group(b.room);
}

Placement Scene::Machine::pose(float time) const {
    Placement p;
    if (kind == Kind::SpikeRotor)
        p.stand(hub, phase + time * 1.55f);
    else
        p.stand(hub + Vec3{3.50f * std::sin(phase + time * .48f), 0, 0}, 0);
    return p;
}

Vec3 Scene::Machine::lamp(const Placement &p) const {
    return p.origin + (kind == Kind::SpikeRotor ? p.toWorld({1.60f, .26f, 0}) : Vec3{0, -.29f, 0});
}

bool Scene::Machine::touches(Vec3 feet, float time) const {
    if (kind != Kind::SpikeRotor || feet.y > hub.y + .22f || feet.y + 1.6f < hub.y - .22f)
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
    const auto slot = machineSlot(b, Machine::Kind::SpikeRotor, hub);
    b.group(b.room, Motion::Machine, -1, slot);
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

void slopeWall(Builder &b, const Frame &f, float span, float roof, const Palette &p, int style) {
    if (span < 3.2f)
        return;
    const float end = span * .5f - .16f, h = roof - f.origin.y;
    // Clipped ends meet at inside corners while keeping door heads clear.
    const float depth = std::min(end * .48f, style == 0 ? 1.75f : 2.3f);
    const auto band = [&](float d0, float d1, float y0, float y1, Finish finish) {
        b.quad(finish, f.at(-end + d0, y0, d0), f.at(end - d0, y0, d0), f.at(end - d1, y1, d1),
               f.at(-end + d1, y1, d1));
    };
    if (style == 0) {
        band(.05f, depth, h - 2.15f, h - .15f, p.wall);
    } else {
        for (int i = 0; i < 5; ++i) {
            const auto point = [&](int j) {
                const float a = j * (tau / 4.f) / 5.f;
                return Vec3{.04f + depth * (1 - std::cos(a)), h - 2.25f + 2.15f * std::sin(a), 0};
            };
            const auto a = point(i), z = point(i + 1);
            band(a.x, z.x, a.y, z.y, p.wall);
        }
    }
}

void buildVault(Builder &b, RoomRect plot, const Palette &p, int style) {
    const auto c = plot.centre();
    const float w = (plot.x1 - plot.x0) * .5f - .32f, d = (plot.z1 - plot.z0) * .5f;
    const float roof = sectors[b.room].roof;
    for (float z : {-.50f * d, .50f * d}) {
        const Frame f = facing({c.x, 0, c.z + z}, {0, 0, 1});
        for (float hand : {-1.f, 1.f}) {
            const std::array points{Vec3{hand * w, roof - 2.6f, 0}, Vec3{hand * (w - 1.6f), roof - 1.36f, 0},
                                    Vec3{hand * (w * .58f), roof - .75f, 0}, Vec3{0, roof - .32f, 0}};
            for (int i = 1; i < 4; ++i)
                rib(b, style == 2 ? p.trim : Gunmetal, f, points[i - 1], points[i], style == 2 ? .82f : .48f, .31f);
            if (style != 2)
                b.tube(Copper, f.at(hand * (w - .6f), roof - 1.55f, .3f), f.at(hand * w * .42f, roof - .38f, .3f),
                       .085f);
        }
    }
}
