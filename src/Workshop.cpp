#include "Workshop.h"
#include "Scene.h"
#include <algorithm>
#include <cmath>
namespace {
using Promzona::Body;
constexpr float gravity = 9.81f;
Vec3 centre(const Body &b) { return {float(b.p.x), float(b.height), float(b.p.z)}; }
float planar(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }
bool onTop(Vec3 p, const ActorSpec &s, Vec3 c, float slack = .13f) {
    return std::abs(p.y - c.y - s.half.y) < slack && std::abs(p.x - c.x) < s.half.x + .22f &&
           std::abs(p.z - c.z) < s.half.z + .22f;
}
} // namespace
const std::vector<ActorSpec> &actorSpecs() {
    static const auto list = [] {
        std::vector<ActorSpec> out;
        auto add = [&](int room, Role r, float x, float y, float z, Vec3 h, float mass, bool ball = false,
                       bool carry = false) { out.push_back({room, r, {x, y, z}, h, mass, ball, carry}); };
        for (int r : {2, 3, 4, 5, 6, 7}) {
            float x = gates[r - 1].x + 3.0f;
            add(r, Role::Loose, x, 1.75f, 6.f, {.55f, .55f, .55f}, 6, false, true);
        }
        auto prop = [&](int room, Role r, float x, float y, float z, Vec3 h, float mass, bool ball = false,
                        bool carry = false) { add(room, r, cellX(room) + x, y, z, h, mass, ball, carry); };
        prop(8, Role::Freight, -4, 1.95f, -6, {.85f, .75f, .78f}, 32);
        prop(9, Role::Hatch, -2, 2.55f, -8, {.16f, 1.30f, 1.57f}, 0);
        for (int i = 0; i < 12; i++)
            prop(9, Role::Marble, -6.85f + (i % 4) * .95f, 4.25f + .12f * (i / 4), -9.f + (i / 4) * 1.f,
                 {.39f, .39f, .39f}, 1, true);
        for (int i = 0; i < 3; i++)
            prop(10, Role::Toss, -5 + i * 1.36f, 1.66f, -4.5f, {.46f, .46f, .46f}, 2, true, true);
        prop(11, Role::Sail, -5.6f, 1.91f, -8, {.71f, .71f, .71f}, 2.8f, true);
        prop(12, Role::Pan, 2, 1.89f, -8, {2.12f, .20f, 1.95f}, 0);
        prop(12, Role::Weight, -4.7f, 1.75f, -6, {.55f, .55f, .55f}, 8, false, true);
        prop(12, Role::Weight, 6, 1.75f, -4, {.55f, .55f, .55f}, 8, false, true);
        prop(13, Role::Float, 2, 1.98f, -8, {.96f, .64f, .86f}, 3.1f);
        prop(14, Role::Bob, 0, 3.3f, -8, {.70f, .70f, .70f}, 7, true);
        for (int j = 0; j < 3; j++)
            prop(15, Role::Step, -3.7f + 3.65f * j, 1.65f + .62f * j, -7.f - (j % 2) * 1.05f, {1.12f, .20f, 1.12f}, 0);
        prop(16, Role::Striker, -5.3f, 1.75f, -8, {.55f, .55f, .55f}, 3, true, true);
        prop(16, Role::Relay, -.4f, 1.75f, -8, {.55f, .55f, .55f}, 2.2f, true);
        prop(17, Role::Armature, -4, 1.87f, -8, {.80f, .67f, .78f}, 15);
        prop(17, Role::Carriage, -4, 6.55f, -8, {.94f, .37f, .86f}, 0);
        for (int r = 8; r < 18; ++r)
            prop(r, Role::Loose, 7.8f, 1.72f, 5.1f, {.48f, .52f, .53f}, 5, false, true);
        return out;
    }();
    return list;
}
Workshop::Workshop() {
    auto n = actorSpecs().size();
    bodies.resize(n);
    poses.resize(n);
    spin.resize(n);
    for (unsigned i = 0; i < n; ++i)
        resetBody(i);
}
void Workshop::resetBody(unsigned i) {
    const auto &s = actorSpecs()[i];
    auto &b = bodies[i];
    b = {};
    b.id = i + 1;
    b.p = {s.origin.x, s.origin.z};
    b.height = s.origin.y;
    b.halfW = s.half.x;
    b.halfH = s.half.z;
    b.verticalExtent = 2 * s.half.y;
    b.radius = s.half.x;
    b.circle = s.ball;
    b.mass(s.kg);
    b.restitution = s.ball ? .24 : .04;
    b.friction = s.ball ? .22 : .64;
    poses[i] = {s.origin};
    spin[i] = 0;
}
void Workshop::sync(Scene &scene, unsigned i) {
    auto &b = bodies[i];
    const auto &s = actorSpecs()[i];
    poses[i] = {centre(b), float(b.angle), spin[i]};
    scene.actorPoses[i] = poses[i];
    float c = float(std::abs(std::cos(b.angle))), t = float(std::abs(std::sin(b.angle)));
    Vec3 h = s.ball ? s.half : Vec3{c * s.half.x + t * s.half.z, s.half.y, t * s.half.x + c * s.half.z};
    scene.collision[scene.firstActorBox + i] = {poses[i].p - h, poses[i].p + h};
}
void Workshop::resetCell(Scene &scene, int room) {
    for (unsigned i = 0; i < bodies.size(); ++i)
        if (actorSpecs()[i].room == room) {
            if (held == int(i))
                held = -1;
            resetBody(i);
            sync(scene, i);
        }
    if (room >= wingFirst) {
        int k = room - wingFirst;
        score[k] = 0;
        switches[k] = 0;
        machine[k] = 0;
        dwell[k] = 0;
        if (room == 15)
            lastStep = -1;
        if (room == 16)
            relayHit = false;
        if (room == 13)
            scene.floodLevel = 1.5f;
        if (room == 11) {
            scene.windAngle = 0;
            scene.vaneAngle = -.46f;
        }
    }
    previousRoom = -1;
    ++revision;
}
int Workshop::pointed(int room, Vec3 eye, Vec3 ray) const {
    float best = 3.55f;
    int found = -1;
    for (unsigned i = 0; i < bodies.size(); ++i) {
        auto &s = actorSpecs()[i];
        if (s.room != room || !s.portable)
            continue;
        Vec3 delta = poses[i].p - eye;
        float t = dot(delta, ray);
        if (t > .05f && t < best && length(delta - ray * t) < std::max(s.half.x, s.half.y) + .24f) {
            found = i;
            best = t;
        }
    }
    return found;
}
void Workshop::grab(int id) {
    if (id >= 0 && unsigned(id) < bodies.size() && actorSpecs()[id].portable) {
        held = id;
        bodies[id].wake();
    }
}
void Workshop::release(Vec3 ray, bool toss) {
    if (held < 0)
        return;
    if (toss) {
        auto &b = bodies[held];
        b.wake();
        b.v = {ray.x * 10.6, ray.z * 10.6};
        b.verticalSpeed = ray.y * 10.6 + 2.25;
    }
    held = -1;
}
void Workshop::control(int room, int channel) {
    unsigned &sw = switches[room - wingFirst];
    if (room == 9)
        sw ^= 1;
    else if (room == 13)
        sw = (sw + 1) & 3u;
    else if (room == 11 || room == 17)
        sw ^= (1u << channel);
    else if (room == 14)
        for (unsigned i = 0; i < bodies.size(); ++i)
            if (actorSpecs()[i].role == Role::Bob) {
                auto &bob = bodies[i];
                if (std::abs(bob.p.x - cellX(room)) < .95 && bob.v.x > -.3)
                    bob.impulse({3.75 / bob.invMass, 0});
                break;
            }
}
void Workshop::tick(Scene &scene, int room, Vec3 feet, Vec3 drive, Vec3 aim, float dt, bool admitted) {
    if (dt <= 0)
        return;
    const auto &specs = actorSpecs();
    if (held >= 0 && specs[held].room != room)
        held = -1;
    if (previousRoom != room) {
        contacts.clear();
        walls.clear();
        previousRoom = room;
        float lo = room ? gates[room - 1].x : -11,
              hi = room < int(gates.size()) ? gates[room].x : wingStart + 10 * cellWidth;
        for (size_t i = 0; i < scene.firstActorBox; ++i) {
            auto box = scene.collision[i];
            if (box.hi.x < lo || box.lo.x > hi || box.hi.y <= floorY + .025f)
                continue;
            // Door bodies stay inside their own training cell. Door motion remains authoritative for the player.
            if (std::find(scene.doorColliders.begin(), scene.doorColliders.end(), i) != scene.doorColliders.end())
                continue;
            Body w;
            w.id = 1000 + unsigned(i);
            w.p = {(box.lo.x + box.hi.x) * .5, (box.lo.z + box.hi.z) * .5};
            w.halfW = (box.hi.x - box.lo.x) * .5;
            w.halfH = (box.hi.z - box.lo.z) * .5;
            w.height = (box.hi.y + box.lo.y) * .5;
            w.verticalExtent = box.hi.y - box.lo.y;
            walls.push_back(w);
        }
    }
    active.clear();
    for (unsigned i = 0; i < bodies.size(); ++i)
        if (specs[i].room == room)
            active.push_back(&bodies[i]);
    if (active.empty())
        return;
    int k = std::max(0, room - wingFirst);
    float cx = cellX(room);
    unsigned sw = room >= 8 ? switches[k] : 0;
    bool turningVane = false;
    if (room == 11) {
        if (sw & 1)
            scene.windAngle = std::remainder(scene.windAngle + dt * 9.f, 6.2831853f);
        float previous = scene.vaneAngle, dest = (sw & 2) ? .11f : -.46f;
        scene.vaneAngle += std::clamp(dest - previous, -dt * 1.65f, dt * 1.65f);
        turningVane = scene.vaneAngle != previous;
    }
    float travelTarget = (sw & 2) ? 4.f : -4.f;
    if (room == 13) {
        machine[k] = std::clamp(machine[k] + (sw == 1 ? 1.f : sw == 3 ? -1.f : 0.f) * dt * .70f, 0.f, 3.45f);
        scene.floodLevel = 1.5f + machine[k];
    }
    if (room == 17) {
        float dest = travelTarget + 4;
        machine[k] += std::clamp(dest - machine[k], -dt * 2.4f, dt * 2.4f);
    }
    unsigned load = 0, platform = 0, marbles = 0;
    bool achieved = false, changed = false;
    // Kinematic supports feed the same contact and player collision meshes as loose bodies.
    for (unsigned i = 0; i < bodies.size(); ++i) {
        auto &s = specs[i];
        if (s.room != room)
            continue;
        auto &b = bodies[i];
        if (s.role == Role::Pan) {
            float supportedMass = 0;
            for (unsigned j = 0; j < bodies.size(); ++j)
                if (specs[j].role == Role::Weight && int(j) != held) {
                    Vec3 base = centre(bodies[j]);
                    base.y -= specs[j].half.y;
                    if (onTop(base, s, centre(b), .19f)) {
                        ++load;
                        supportedMass += specs[j].kg;
                    }
                }
            float target = s.origin.y - supportedMass * gravity / 320.f;
            b.verticalSpeed += ((target - b.height) * 34 - b.verticalSpeed * 8) * dt;
            b.height += b.verticalSpeed * dt;
            achieved = load == 2 && b.height < s.origin.y - .38f;
            score[k] = load;
        }
        if (s.role == Role::Step) {
            bool rider = onTop(feet, s, centre(b));
            float target = s.origin.y - (rider ? .25f : 0.f);
            b.verticalSpeed += ((target - b.height) * 23 - b.verticalSpeed * 3.9) * dt;
            b.height += b.verticalSpeed * dt;
            if (rider && int(platform) == int(score[k]) && lastStep != int(platform)) {
                lastStep = platform;
                ++score[k];
            }
            ++platform;
            achieved |= score[k] >= 3;
        }
        if (s.role == Role::Hatch)
            b.height = std::clamp(b.height + ((sw & 1) ? 1. : -1.) * dt * 2.6, double(s.origin.y), 5.4);
        if (s.role == Role::Carriage)
            b.p.x = cx - 4 + machine[k];
    }
    for (unsigned i = 0; i < bodies.size(); ++i) {
        const auto &s = specs[i];
        if (s.room != room)
            continue;
        Body &b = bodies[i];
        if (b.is_static())
            continue;
        Vec3 p = centre(b);
        double ay = -gravity, ax = 0, az = 0;
        bool airborne = b.height - s.half.y > floorY + .045;
        if (int(i) == held) {
            Vec3 delta = feet + Vec3{0, 1.54f, 0} + aim * 2.05f - p;
            float len = length(delta);
            if (len > 1.2f)
                delta = delta * (1.2f / len);
            ax += 120 * delta.x - 22 * b.v.x;
            az += 120 * delta.z - 22 * b.v.z;
            ay = 120 * delta.y - 22 * b.verticalSpeed;
        }
        if (s.role == Role::Marble && p.x < cx + 6.2f && std::abs(p.z + 8) < 1.65f)
            ax += 2.45;
        if (s.role == Role::Sail && (sw & 1)) {
            // Jet pressure falls off past the diffuser. Cross-flow pushes air back toward the axis of the jet.
            double along = std::clamp(b.p.x - (cx - 6.), 0., 13.);
            double axis = -8. + along * std::tan(scene.vaneAngle);
            double pressure = std::clamp((cx + 7.8 - b.p.x) * .78, .08, 1.);
            ax += 4.6 * pressure - .62 * b.v.x;
            az += (axis - b.p.z) * 1.32 + 2.1 * std::sin(scene.vaneAngle) * pressure - .83 * b.v.z;
        }
        if (s.role == Role::Float) {
            double depth = std::clamp(double(scene.floodLevel) - b.height + s.half.y, 0., double(2 * s.half.y));
            double area = 4 * s.half.x * s.half.z;
            ay += (gravity * area * depth - (depth > 0 ? 3.0 * b.verticalSpeed * area : 0.)) * b.invMass;
        }
        if (s.role == Role::Armature && (sw & 1)) {
            Vec3 magnet{cx - 4 + machine[k], 5.20f, -8};
            if (planar(p, magnet) < 4.0f) {
                Vec3 d = magnet - p;
                ax += d.x * 13 - b.v.x * 5;
                az += d.z * 13 - b.v.z * 5;
                ay += d.y * 15 - b.verticalSpeed * 6.2;
            }
        }
        double drag = (int(i) == held || airborne) ? .10 : (s.ball ? .42 : 3.8);
        b.v *= std::exp(-drag * dt);
        b.w *= std::exp(-2.3 * dt);
        b.v += {ax * dt, az * dt};
        if (std::abs(ax) + std::abs(az) > .01)
            b.wake();
        double old = b.height;
        b.verticalSpeed += ay * dt;
        b.height += b.verticalSpeed * dt;
        double floor = floorY, ceiling = 1e6;
        if (s.role == Role::Marble && p.x < cx + 6.2f && std::abs(p.z + 8) < 1.72f)
            floor = 1.39 + std::max(0.f, cx + 6.2f - p.x) * .19;
        auto support = [&](double x, double z, double hw, double hh, double top) {
            if (std::abs(p.x - x) < hw + s.half.x * .72 && std::abs(p.z - z) < hh + s.half.z * .72 &&
                old - s.half.y >= top - .12 && b.verticalSpeed <= .1)
                floor = std::max(floor, top);
        };
        for (auto &w : walls) {
            support(w.p.x, w.p.z, w.halfW, w.halfH, w.height + w.verticalExtent * .5);
            double underside = w.height - w.verticalExtent * .5;
            if (b.verticalSpeed > 0 && old + s.half.y <= underside + .001 &&
                std::abs(p.x - w.p.x) < w.halfW + s.half.x * .72 && std::abs(p.z - w.p.z) < w.halfH + s.half.z * .72)
                ceiling = std::min(ceiling, underside);
        }
        if (b.height + s.half.y > ceiling) {
            b.height = ceiling - s.half.y - .0001;
            b.verticalSpeed = -b.verticalSpeed * b.restitution;
        }
        for (auto *other : active)
            if (other != &b && other->height < b.height)
                support(other->p.x, other->p.z, other->halfW, other->halfH, other->height + other->verticalExtent * .5);
        if (b.height - s.half.y <= floor) {
            b.height = floor + s.half.y + .0001;
            b.verticalSpeed = b.verticalSpeed < -.90 ? -b.verticalSpeed * b.restitution : std::max(0., b.verticalSpeed);
        }
        if (s.role == Role::Toss && b.verticalSpeed < 0 && old > 3.30 && b.height <= 3.30 &&
            planar(centre(b), {cx + 3, 0, -9}) < 1.05f && held != int(i))
            achieved = true;
    }
    // The walking capsule has a prescribed velocity and transfers momentum at contact.
    Body walker;
    walker.id = 999;
    walker.circle = true;
    walker.radius = .34;
    walker.height = feet.y + .81;
    walker.verticalExtent = 1.6;
    walker.p = {feet.x + drive.x * dt, feet.z + drive.z * dt};
    walker.v = {drive.x, drive.z};
    for (auto &w : walls)
        active.push_back(&w);
    active.push_back(&walker);
    contacts.step(active, dt);
    if (room == 16 && !relayHit) {
        const Body *striker = nullptr;
        const Body *relay = nullptr;
        for (unsigned i = 0; i < bodies.size(); ++i) {
            if (specs[i].role == Role::Striker)
                striker = &bodies[i];
            if (specs[i].role == Role::Relay)
                relay = &bodies[i];
        }
        if (striker && relay && contacts.normalImpulse(*striker, *relay) > .85)
            relayHit = true;
    }
    for (unsigned i = 0; i < bodies.size(); ++i) {
        const auto &s = specs[i];
        if (s.room != room)
            continue;
        auto &b = bodies[i];
        if (s.role == Role::Bob) {
            Vec3 pin{cx, 7.70f, -8}, dir = normalize(centre(b) - pin), p = pin + dir * 4.4f;
            Vec3 vel{float(b.v.x), float(b.verticalSpeed), float(b.v.z)};
            vel = vel - dir * dot(dir, vel);
            b.p = {p.x, p.z};
            b.height = p.y;
            b.v = {vel.x, vel.z};
            b.verticalSpeed = vel.y;
            achieved |= p.x > cx + 3.05f;
        }
        if (!b.is_static()) {
            float lo = room ? gates[room - 1].x + .48f : -10,
                  hi = room < int(gates.size()) ? gates[room].x - .48f : wingStart + 10 * cellWidth - .5f;
            b.p.x = std::clamp(b.p.x, double(lo + s.half.x), double(hi - s.half.x));
            b.p.z = std::clamp(b.p.z, double(-15.6 + s.half.z), double(9.6 - s.half.z));
            if (s.ball)
                spin[i] = std::remainder(spin[i] + float(b.v.x) * dt / s.half.y, 6.2831853f);
        }
        Vec3 p = centre(b);
        changed |= length(p - poses[i].p) > .00001f || std::abs(float(b.angle) - poses[i].yaw) > .00001f ||
                   spin[i] != poses[i].roll;
        sync(scene, i);
        if (s.role == Role::Freight)
            achieved = planar(p, {cx + 4.5f, 0, -6}) < 1.58f && b.v.length() < .8;
        if (s.role == Role::Marble && p.x > cx + 5.6f && std::abs(p.z + 8) < 1.65f)
            ++marbles;
        if (s.role == Role::Sail)
            achieved = (sw & 3) == 3 && planar(p, {cx + 6.4f, 0, -7}) < 1.1;
        if (s.role == Role::Float)
            achieved = (sw % 2 == 0) && std::abs(p.y - 4.32f) < .24f && std::abs(b.verticalSpeed) < .16;
        if (s.role == Role::Relay)
            achieved = relayHit && planar(p, {cx + 5.5f, 0, -8}) < 1.4f;
        if (s.role == Role::Armature)
            achieved = !(sw & 1) && planar(p, {cx + 4, 0, -8}) < 1.05f && p.y < 2.05f && std::abs(b.verticalSpeed) < 1;
    }
    if (room == 9) {
        score[k] = marbles;
        achieved = marbles >= 5 && !(sw & 1);
    }
    if (changed || turningVane || (room == 11 && (sw & 1)) ||
        (room == 13 && (sw & 1) && machine[k] > 0 && machine[k] < 3.45f))
        ++revision;
    if (room >= 8 && admitted) {
        dwell[k] = achieved ? dwell[k] + dt : 0;
        float settle = room == 8 || room == 12 || room == 13 || room == 17 ? .22f : 0.f;
        if (achieved && dwell[k] >= settle)
            cleared |= 1u << k;
    }
}
