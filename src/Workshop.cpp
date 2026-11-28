#include "Workshop.h"

#include "Camera.h"
#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace {
    using Promzona::Body;

    constexpr float gravity = 9.81f;
    constexpr float tau = 2 * std::numbers::pi_v<float>;
    constexpr std::uint32_t kWalkerId = 999, kFirstWallId = 1000; // actors use 1..N
    constexpr float kFloodFloor = 1.5f, kFloodRange = 3.45f;
    constexpr float kVaneClosed = -.46f, kVaneOpen = .11f;

    Vec3 centre(const Body &b) { return {float(b.p.x), float(b.height), float(b.p.z)}; }

    float planar(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

    // True if point `p` rests on the top face of an actor centred at `c`.
    bool onTop(Vec3 p, const ActorSpec &s, Vec3 c, float slack = .13f) {
        return std::abs(p.y - c.y - s.half.y) < slack && std::abs(p.x - c.x) < s.half.x + .22f && std::abs(p.z - c.z) < s.half.z + .22f;
    }

    float westWall(int room) {
        return room ? gates[room - 1].x : -11.f;
    }

    float eastWall(int room) {
        return std::cmp_less(room, gates.size()) ? gates[room].x : wingEnd;
    }

}

Vec3 cargoReceiver(int room) {
    const Vec3 c = deck_room(room).center;
    return c + (room == mainRooms + sideRoom::zenithReader ? Vec3{-2.8f, 1.62f, 2.5f} : Vec3{-2.8f, 1.34f, 2.5f});
}

const std::vector<ActorSpec> &actorSpecs() {
    static const auto list = [] {
        std::vector<ActorSpec> out;
        const auto add = [&](int room, Role r, float x, float y, float z, Vec3 h, float mass, bool ball = false,
                             bool carry = false) { out.push_back({room, r, {x, y, z}, h, mass, ball, carry}); };
        for (int r = rooms::optics; r < wingFirst; ++r) {
            const float x = gates[r - 1].x + 3.0f;
            add(r, Role::Loose, x, 1.75f, 6.f, {.55f, .55f, .55f}, 6, false, true);
        }
        // Wing props are placed relative to the centre of their cell.
        const auto prop = [&](int room, Role r, float x, float y, float z, Vec3 h, float mass, bool ball = false,
                              bool carry = false) { add(room, r, cellX(room) + x, y, z, h, mass, ball, carry); };
        prop(rooms::load_cell, Role::Freight, -4, 1.95f, -1.6f, {.85f, .75f, .78f}, 32);
        prop(rooms::load_cell, Role::Freight, -4, 1.95f, -6, {.85f, .75f, .78f}, 32);
        prop(rooms::shot_silo, Role::Hatch, -2, 2.55f, -8, {.16f, 1.30f, 1.57f}, 0);
        for (int i = 0; i < 12; i++)
            prop(rooms::shot_silo, Role::Marble, -6.85f + (i % 4) * .95f, 4.25f + .12f * (i / 4), -9.f + (i / 4) * 1.f,
                 {.39f, .39f, .39f}, 1, true);
        for (int i = 0; i < 3; i++)
            prop(rooms::arc_court, Role::Toss, -5 + i * 1.36f, 1.66f, -4.5f, {.46f, .46f, .46f}, 2, true, true);
        prop(rooms::wind_tunnel, Role::Sail, -5.6f, 1.91f, -8, {.71f, .71f, .71f}, 2.8f, true);
        prop(rooms::weigh_house, Role::Pan, 2, 1.89f, -8, {2.12f, .20f, 1.95f}, 0);
        prop(rooms::weigh_house, Role::Weight, -4.7f, 1.75f, -6, {.55f, .55f, .55f}, 8, false, true);
        prop(rooms::weigh_house, Role::Weight, 6, 1.75f, -4, {.55f, .55f, .55f}, 8, false, true);
        prop(rooms::tidal_well, Role::Float, 2, 1.98f, -8, {.96f, .64f, .86f}, 3.1f);
        prop(rooms::bell_foundry, Role::Bob, 0, 3.3f, -8, {.70f, .70f, .70f}, 7, true);
        for (int j = 0; j < 3; j++)
            prop(rooms::spring_span, Role::Step, -3.7f + 3.65f * j, 1.65f + .62f * j, -7.f - (j % 2) * 1.05f,
                 {1.12f, .20f, 1.12f}, 0);
        prop(rooms::impact_line, Role::Striker, -5.3f, 1.75f, -8, {.55f, .55f, .55f}, 3, true, true);
        prop(rooms::impact_line, Role::Relay, -.4f, 1.75f, -8, {.55f, .55f, .55f}, 2.2f, true);
        prop(rooms::polar_crane, Role::Armature, -4, 1.87f, -8, {.80f, .67f, .78f}, 15);
        prop(rooms::polar_crane, Role::Armature, -4, 1.87f, -3, {.80f, .67f, .78f}, 15);
        prop(rooms::polar_crane, Role::Carriage, -4, 6.55f, -8, {.94f, .37f, .86f}, 0);
        for (int r = wingFirst; r < wingFirst + wingRooms; ++r)
            prop(r, Role::Loose, 7.8f, 1.72f, 5.1f, {.48f, .52f, .53f}, 5, false, true);
        for (int room = mainRooms; room < totalRooms; ++room) {
            const DeckRoom d = deck_room(room);
            const Vec3 p = d.center + Vec3{-5.2f, .37f, d.slot == 0 ? -7.4f * d.side : -2.3f};
            const bool ball = d.slot != 0 && (room - mainRooms) % 3 == 2;
            add(room, Role::Loose, p.x, p.y, p.z, {.37f, .37f, .37f}, ball ? 3.f : 4.f, ball, true);
        }
        const auto cargo = [&](int source, Role role, float x, float size, float kg, bool ball = false) {
            const int room = mainRooms + source;
            const Vec3 p = deck_room(room).center + Vec3{x, size, 1.8f};
            add(room, role, p.x, p.y, p.z, {size, size, size}, kg, ball, true);
        };
        cargo(sideRoom::spectralMixer, Role::Filter, -2.8f, .32f, 1);
        cargo(sideRoom::siphon, Role::HeavyStandard, -2.8f, .40f, 4);
        cargo(sideRoom::siphon, Role::LightStandard, 2.8f, .29f, 2);
        cargo(sideRoom::footfallCipher, Role::Sample, -2.8f, .27f, 1, true);
        cargo(sideRoom::echoVault, Role::Impeller, 3.f, .36f, 7);
        return out;
    }();
    return list;
}

Workshop::Workshop() {
    const std::size_t n = actorSpecs().size();
    bodies_.resize(n);
    poses.resize(n);
    spin_.resize(n);
    for (std::size_t i = 0; i < n; ++i)
        reset_body(i);
}

void Workshop::reset_body(std::size_t i) {
    const ActorSpec &s = actorSpecs()[i];
    Body &b = bodies_[i];
    b = {};
    b.id = static_cast<std::uint32_t>(i) + 1;
    b.p = {s.origin.x, s.origin.z};
    b.height = s.origin.y;
    b.halfW = s.half.x;
    b.halfH = s.half.z;
    b.vertical_extent = 2 * s.half.y;
    b.radius = s.half.x;
    b.circle = s.ball;
    b.set_mass(s.kg);
    b.restitution = s.ball ? .24 : .04;
    b.friction = s.ball ? .22 : .64;
    poses[i] = {s.origin, 0, 0, s.room};
    spin_[i] = 0;
}

// Publishes a body to the scene: its pose for the renderer and its bounding box for the player.
void Workshop::sync(Scene &scene, std::size_t i) {
    const Body &b = bodies_[i];
    const ActorSpec &s = actorSpecs()[i];
    const Vec3 p = centre(b);
    const int owner = s.portable ? room_at(p) : s.room;
    const int oldRoom = scene.actorPoses[i].room;
    if (owner != oldRoom) {
        const auto box = scene.firstActorBox + i;
        std::erase(scene.solids[oldRoom], box);
        scene.solids[owner].push_back(box);
        ++scene.actorRoomRevision;
    }
    poses[i] = {p, float(b.angle), spin_[i], owner};
    scene.actorPoses[i] = poses[i];
    const float c = float(std::abs(std::cos(b.angle))), t = float(std::abs(std::sin(b.angle)));
    const Vec3 h = s.ball ? s.half : Vec3{c * s.half.x + t * s.half.z, s.half.y, t * s.half.x + c * s.half.z};
    scene.collision[scene.firstActorBox + i] = {poses[i].p - h, poses[i].p + h};
}

void Workshop::resetCell(Scene &scene, int room) {
    for (std::size_t i = 0; i < bodies_.size(); ++i)
        if ((actorSpecs()[i].room == room || poses[i].room == room) &&
            !(pumpOnline && actorSpecs()[i].role == Role::Impeller)) {
            if (held == int(i))
                held = -1;
            reset_body(i);
            sync(scene, i);
        }
    if (room >= wingFirst && room < mainRooms) {
        const int k = room - wingFirst;
        score[k] = 0;
        switches[k] = 0;
        machine[k] = 0;
        if (room == rooms::polar_crane)
            track = 0;
        dwell_[k] = 0;
        if (room == rooms::spring_span)
            last_step_ = -1;
        if (room == rooms::impact_line)
            relay_hit_ = false;
        if (room == rooms::tidal_well)
            scene.floodLevel = kFloodFloor;
        if (room == rooms::wind_tunnel) {
            scene.windAngle = 0;
            scene.vaneAngle = kVaneClosed;
        }
    }
    previous_room_ = -1; // the walls are rebuilt and the contact cache is dropped on the next tick
    ++revision;
}

int Workshop::pointed(int room, Vec3 eye, Vec3 ray) const {
    float best = 3.55f; // reach
    int found = -1;
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const ActorSpec &s = actorSpecs()[i];
        if ((pumpOnline && s.role == Role::Impeller) || !s.portable ||
            (poses[i].room != room && parent_room(poses[i].room) != room && parent_room(room) != poses[i].room))
            continue;
        const Vec3 delta = poses[i].p - eye;
        const float t = dot(delta, ray);
        if (t > .05f && t < best && length(delta - ray * t) < std::max(s.half.x, s.half.y) + .24f) {
            found = int(i);
            best = t;
        }
    }
    return found;
}

void Workshop::grab(int id) {
    if (id >= 0 && std::size_t(id) < bodies_.size() && actorSpecs()[id].portable &&
        !(pumpOnline && actorSpecs()[id].role == Role::Impeller)) {
        held = id;
        bodies_[id].wake();
    }
}

void Workshop::release(Vec3 ray, bool toss) {
    if (held < 0)
        return;
    if (toss) {
        constexpr double speed = 10.6, lift = 2.25;
        Body &b = bodies_[held];
        b.wake();
        b.v = {ray.x * speed, ray.z * speed};
        b.verticalSpeed = ray.y * speed + lift;
    }
    held = -1;
}

bool Workshop::installImpeller() {
    if (pumpOnline || held < 0 || actorSpecs()[held].role != Role::Impeller)
        return false;
    held = -1;
    pumpOnline = true;
    return true;
}

void Workshop::moveLiftCargo(Scene &scene, int room, const Box &deck, float oldTop, float newTop) {
    if (std::abs(oldTop - newTop) < .000001f)
        return;
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const auto &s = actorSpecs()[i];
        const Vec3 p = poses[i].p;
        if (!s.portable || int(i) == held || poses[i].room != room || (pumpOnline && s.role == Role::Impeller) ||
            std::abs(p.y - s.half.y - oldTop) > .035f || std::abs(bodies_[i].verticalSpeed) > .3 || p.x < deck.lo.x ||
            p.x > deck.hi.x || p.z < deck.lo.z || p.z > deck.hi.z)
            continue;
        bodies_[i].height += newTop - oldTop;
        bodies_[i].verticalSpeed = 0;
        sync(scene, i);
        ++revision;
    }
}

void Workshop::advanceFloat(const Scene &scene, int room, const Box &deck, Vec3 feet, float water, float &rise,
                            float &speed, float dt) const {
    // The pontoon is guided in X/Z. Draft and water drag give a damped heave as the tank fills.
    auto supported = [&](Vec3 p) {
        return std::abs(p.y - deck.hi.y) < .045f && p.x >= deck.lo.x && p.x <= deck.hi.x && p.z >= deck.lo.z &&
               p.z <= deck.hi.z;
    };
    float payload = supported(feet) ? 75.f : 0.f;
    for (auto box : scene.solids[room]) {
        if (box < scene.firstActorBox)
            continue;
        const auto id = box - scene.firstActorBox;
        if (int(id) != held && supported(poses[id].p - Vec3{0, actorSpecs()[id].half.y, 0}))
            payload += actorSpecs()[id].kg;
    }
    // The twin floats displace about 1.5 tonnes per metre of additional draft.
    const float equilibrium = std::max(0.f, water - payload / 1500.f);
    speed += (18.f * (equilibrium - rise) - 7.f * speed) * dt;
    rise = std::max(0.f, rise + speed * dt);
    if (std::abs(equilibrium - rise) < .0001f && std::abs(speed) < .001f) {
        rise = equilibrium;
        speed = 0;
    }
}

void Workshop::updatePump(Scene &scene, Vec3 feet, float dt) {
    if (pumpOnline) {
        static const auto id =
            std::size_t(std::ranges::find(actorSpecs(), Role::Impeller, &ActorSpec::role) - actorSpecs().begin());
        Body &part = bodies_[id];
        const Vec3 seat = transferPump::socket();
        if (poses[id].p != seat || !scene.pumpOnline) {
            part.p = {seat.x, seat.z};
            part.height = seat.y;
            part.v = {};
            part.verticalSpeed = part.w = 0;
            sync(scene, id);
            ++revision;
        }
    }
    if (pumpOnline && dt > 0) {
        dockFill = std::min(transferPump::head, dockFill + .47f * dt);
        advanceFloat(scene, transferPump::dock_room, scene.collision[scene.pontoonBox], feet, dockFill, pontoonRise,
                     pontoonSpeed, dt);
    }
    const float open = 3.3f * std::clamp((dockFill - 2.12f) / .36f, 0.f, 1.f);
    if (scene.dockFill != dockFill || scene.pontoonRise != pontoonRise || scene.shutterRise != open ||
        scene.pumpOnline != pumpOnline)
        ++scene.geometryRevision;
    scene.pumpOnline = pumpOnline;
    scene.dockFill = dockFill;
    scene.pontoonRise = pontoonRise;
    scene.shutterRise = open;
    auto &raft = scene.collision[scene.pontoonBox];
    raft.hi.y = transferPump::floatBase().y + pontoonRise;
    raft.lo.y = raft.hi.y - .24f;
    auto &shutter = scene.collision[scene.shutterBox];
    shutter.lo.y = deck_room(transferPump::dock_room).base + transferPump::sill + open;
    shutter.hi.y = shutter.lo.y + 3.25f;
}

void Workshop::control(int room, int channel) {
    unsigned &sw = switches[room - wingFirst];
    if (room == rooms::shot_silo)
        sw ^= 1;
    else if (room == rooms::tidal_well)
        sw = (sw + 1) & 3u; // hold, fill, hold, drain
    else if (room == rooms::wind_tunnel || room == rooms::polar_crane)
        sw ^= 1u << channel;
    else if (room == rooms::bell_foundry)
        for (std::size_t i = 0; i < bodies_.size(); ++i)
            if (actorSpecs()[i].role == Role::Bob) {
                // A kick only counts near the bottom of the swing and never against the motion.
                Body &bob = bodies_[i];
                if (std::abs(bob.p.x - cellX(room)) < .95 && bob.v.x > -.3)
                    bob.apply_impulse({3.75 / bob.invMass, 0});
                break;
            }
}

// Static boxes of the room for the contact solver, taken from the player's collision boxes.
void Workshop::rebuild_walls(const Scene &scene, int room) {
    walls_.clear();
    std::vector<std::size_t> indices;
    for (int r = 0; r < totalRooms; ++r) {
        nearby_rooms_[r] = r == room || parent_room(r) == room || parent_room(room) == r;
        if (nearby_rooms_[r])
            for (auto id : scene.solids[r])
                if (id < scene.firstActorBox)
                    indices.push_back(id);
    }
    std::ranges::sort(indices);
    auto duplicates = std::ranges::unique(indices);
    indices.erase(duplicates.begin(), duplicates.end());
    for (auto i : indices) {
        const Box &box = scene.collision[i];
        Body w;
        w.id = kFirstWallId + static_cast<std::uint32_t>(i);
        w.p = {(box.lo.x + box.hi.x) * .5, (box.lo.z + box.hi.z) * .5};
        w.halfW = (box.hi.x - box.lo.x) * .5;
        w.halfH = (box.hi.z - box.lo.z) * .5;
        w.height = (box.hi.y + box.lo.y) * .5;
        w.vertical_extent = box.hi.y - box.lo.y;
        walls_.push_back(w);
    }
}

void Workshop::tick(Scene &scene, int room, Vec3 feet, Vec3 drive, Vec3 aim, float dt, bool admitted) {
    if (dt <= 0)
        return;
    const auto &specs = actorSpecs();
    if (held >= 0 && length(poses[held].p - (feet + Vec3{0, k_eye_height, 0})) > 5.f)
        release({}, false);
    if (previous_room_ != room) {
        contacts_.clear();
        rebuild_walls(scene, room);
        previous_room_ = room;
    }
    for (Body &wall : walls_) {
        const Box &box = scene.collision[wall.id - kFirstWallId];
        wall.height = (box.hi.y + box.lo.y) * .5;
        wall.vertical_extent = box.hi.y - box.lo.y;
    }
    const auto relevant = [&](std::size_t i) {
        if (pumpOnline && specs[i].role == Role::Impeller)
            return false;
        const int owner = poses[i].room;
        return owner == room || int(i) == held || (specs[i].portable && nearby_rooms_[owner]);
    };
    active_.clear();
    simulating_.resize(bodies_.size());
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        simulating_[i] = relevant(i);
        if (simulating_[i])
            active_.push_back(&bodies_[i]);
    }
    if (active_.empty())
        return;

    const bool inWing = room >= wingFirst && room < mainRooms;
    const int k = std::max(0, room - wingFirst);
    const float cx = cellX(room);
    const unsigned sw = inWing ? switches[k] : 0;

    // ---- Machines driven by the consoles --------------------------------------
    bool turningVane = false;
    if (room == rooms::wind_tunnel) {
        if (sw & 1)
            scene.windAngle = std::remainder(scene.windAngle + dt * 9.f, tau);
        const float previous = scene.vaneAngle, target = (sw & 2) ? kVaneOpen : kVaneClosed;
        scene.vaneAngle += std::clamp(target - previous, -dt * 1.65f, dt * 1.65f);
        turningVane = scene.vaneAngle != previous;
    }
    if (room == rooms::tidal_well) {
        const float rate = sw == 1 ? 1.f : sw == 3 ? -1.f : 0.f;
        machine[k] = std::clamp(machine[k] + rate * dt * .70f, 0.f, kFloodRange);
        scene.floodLevel = kFloodFloor + machine[k];
    }
    if (room == rooms::polar_crane) {
        track += std::clamp(((sw & 4) ? 5.f : 0.f) - track, -dt * 2.4f, dt * 2.4f);
        const float travel = (sw & 2) ? 8.f : 0.f;
        machine[k] += std::clamp(travel - machine[k], -dt * 2.4f, dt * 2.4f);
    }

    unsigned load = 0, platform = 0, marbles = 0, occupied = 0;
    bool achieved = false, changed = false;

    // ---- Kinematic supports ------------------------------------------------------
    // They feed the same contact and player collision meshes as loose bodies.
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const ActorSpec &s = specs[i];
        if (!simulating_[i])
            continue;
        Body &b = bodies_[i];
        if (s.role == Role::Pan) {
            float supportedMass = 0;
            for (std::size_t j = 0; j < bodies_.size(); ++j)
                if (specs[j].role == Role::Weight && int(j) != held) {
                    Vec3 base = centre(bodies_[j]);
                    base.y -= specs[j].half.y;
                    if (onTop(base, s, centre(b), .19f)) {
                        ++load;
                        supportedMass += specs[j].kg;
                    }
                }
            // The pan sinks on its spring in proportion to the load.
            const float target = s.origin.y - supportedMass * gravity / 320.f;
            b.verticalSpeed += ((target - b.height) * 34 - b.verticalSpeed * 8) * dt;
            b.height += b.verticalSpeed * dt;
            achieved = load == 2 && b.height < s.origin.y - .38f;
            score[k] = load;
        }
        if (s.role == Role::Step) {
            // The steps have to be visited in order, one after another.
            const bool rider = onTop(feet, s, centre(b));
            const float target = s.origin.y - (rider ? .25f : 0.f);
            b.verticalSpeed += ((target - b.height) * 23 - b.verticalSpeed * 3.9) * dt;
            b.height += b.verticalSpeed * dt;
            if (rider && platform == score[k] && last_step_ != int(platform)) {
                last_step_ = int(platform);
                ++score[k];
            }
            ++platform;
            achieved |= score[k] >= 3;
        }
        if (s.role == Role::Hatch)
            b.height = std::clamp(b.height + ((sw & 1) ? 1. : -1.) * dt * 2.6, double(s.origin.y), 5.4);
        if (s.role == Role::Carriage) {
            b.p.x = cx - 4 + machine[k];
            b.p.z = -8 + track;
        }
    }

    // ---- Forces and vertical motion of the loose bodies -----------------------
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const ActorSpec &s = specs[i];
        if (!simulating_[i])
            continue;
        Body &b = bodies_[i];
        if (b.isStatic())
            continue;
        const bool carried = int(i) == held;
        const Vec3 p = centre(b);
        double ay = -gravity, ax = 0, az = 0;
        const int owner = poses[i].room;
        const float base = owner >= mainRooms ? deck_room(owner).base : floorY;
        const bool airborne = b.height - s.half.y > base + .045;
        if (carried) {
            // A critically damped spring pulls the body to a point in front of the eyes.
            Vec3 delta = feet + Vec3{0, k_eye_height, 0} + aim * 2.05f - p;
            const float len = length(delta);
            if (len > 1.2f)
                delta = delta * (1.2f / len);
            ax += 120 * delta.x - 22 * b.v.x;
            az += 120 * delta.z - 22 * b.v.z;
            ay = 120 * delta.y - 22 * b.verticalSpeed;
        }
        if (s.role == Role::Marble && p.x < cx + 6.2f && std::abs(p.z + 8) < 1.65f)
            ax += 2.45; // the slope of the shot bed
        if (s.role == Role::Sail && (sw & 1)) {
            // Jet pressure falls off past the diffuser. Cross-flow pushes air back toward the axis of the jet.
            const double along = std::clamp(b.p.x - (cx - 6.), 0., 13.);
            const double axis = -8. + along * std::tan(scene.vaneAngle);
            const double pressure = std::clamp((cx + 7.8 - b.p.x) * .78, .08, 1.);
            ax += 4.6 * pressure - .62 * b.v.x;
            az += (axis - b.p.z) * 1.32 + 2.1 * std::sin(scene.vaneAngle) * pressure - .83 * b.v.z;
        }
        if (s.role == Role::Float) {
            // Buoyancy of the submerged part, with drag while it is in the water.
            const double depth = std::clamp(double(scene.floodLevel) - b.height + s.half.y, 0., double(2 * s.half.y));
            const double area = 4 * s.half.x * s.half.z;
            ay += (gravity * area * depth - (depth > 0 ? 3.0 * b.verticalSpeed * area : 0.)) * b.invMass;
        }
        if (s.role == Role::Armature && (sw & 1)) {
            const Vec3 magnet{cx - 4 + machine[k], 5.20f, -8 + track};
            if (planar(p, magnet) < 4.0f) {
                const Vec3 d = magnet - p;
                ax += d.x * 13 - b.v.x * 5;
                az += d.z * 13 - b.v.z * 5;
                ay += d.y * 15 - b.verticalSpeed * 6.2;
            }
        }
        const double drag = (carried || airborne) ? .10 : (s.ball ? .42 : 3.8);
        b.v *= std::exp(-drag * dt);
        b.w *= std::exp(-2.3 * dt);
        b.v += {ax * dt, az * dt};
        if (std::abs(ax) + std::abs(az) > .01)
            b.wake();
        const double old = b.height;
        b.verticalSpeed += ay * dt;
        b.height += b.verticalSpeed * dt;

        // The contact solver is planar: floors, ceilings and stacking are resolved here.
        double floor = owner > rooms::intake && owner < mainRooms ? floorY : -30., ceiling = 1e6;
        if (s.role == Role::Marble && p.x < cx + 6.2f && std::abs(p.z + 8) < 1.72f)
            floor = 1.39 + std::max(0.f, cx + 6.2f - p.x) * .19;
        const auto overlaps = [&](double x, double z, double halfW, double halfH) {
            return std::abs(p.x - x) < halfW + s.half.x * .72 && std::abs(p.z - z) < halfH + s.half.z * .72;
        };
        const auto support = [&](double x, double z, double halfW, double halfH, double top) {
            if (overlaps(x, z, halfW, halfH) && old - s.half.y >= top - .12 && b.verticalSpeed <= .1)
                floor = std::max(floor, top);
        };
        for (const Body &w : walls_) {
            support(w.p.x, w.p.z, w.halfW, w.halfH, w.height + w.vertical_extent * .5);
            const double underside = w.height - w.vertical_extent * .5;
            if (b.verticalSpeed > 0 && old + s.half.y <= underside + .001 && overlaps(w.p.x, w.p.z, w.halfW, w.halfH))
                ceiling = std::min(ceiling, underside);
        }
        if (b.height + s.half.y > ceiling) {
            b.height = ceiling - s.half.y - .0001;
            b.verticalSpeed = -b.verticalSpeed * b.restitution;
        }
        for (const Body *other : active_)
            if (other != &b && other->height < b.height)
                support(other->p.x, other->p.z, other->halfW, other->halfH, other->height + other->vertical_extent * .5);
        if (b.height - s.half.y <= floor) {
            if (b.verticalSpeed < -2.3 && !carried)
                ++scene.impactSerial;
            b.height = floor + s.half.y + .0001;
            b.verticalSpeed = b.verticalSpeed < -.90 ? -b.verticalSpeed * b.restitution : std::max(0., b.verticalSpeed);
        }
        // A ball falling through the hoop.
        if (room == rooms::arc_court && s.role == Role::Toss && b.verticalSpeed < 0 && old > 3.30 && b.height <= 3.30 &&
            planar(centre(b), {cx + 3, 0, -9}) < 1.05f && !carried)
            achieved = true;
    }

    // ---- Planar contacts ---------------------------------------------------------
    // The walking capsule has a prescribed velocity and transfers momentum at contact.
    walker_ = {};
    walker_.id = kWalkerId;
    walker_.circle = true;
    walker_.radius = .34;
    walker_.height = feet.y + .81;
    walker_.vertical_extent = 1.6;
    walker_.p = {feet.x + drive.x * dt, feet.z + drive.z * dt};
    walker_.v = {drive.x, drive.z};
    const std::size_t actorCount = active_.size();
    for (Body &w : walls_) {
        const auto close = [&](const Body *b) {
            return std::abs(w.height - b->height) < (w.vertical_extent + b->vertical_extent) * .5 &&
                   std::abs(w.p.x - b->p.x) < w.halfW + b->halfW + b->halfH + .25 &&
                   std::abs(w.p.z - b->p.z) < w.halfH + b->halfW + b->halfH + .25;
        };
        if (std::ranges::any_of(std::span(active_).first(actorCount), close))
            active_.push_back(&w);
    }
    active_.push_back(&walker_);
    contacts_.step(active_, dt);

    if (room == rooms::impact_line && !relay_hit_) {
        const Body *striker = nullptr;
        const Body *relay = nullptr;
        for (std::size_t i = 0; i < bodies_.size(); ++i) {
            if (specs[i].role == Role::Striker)
                striker = &bodies_[i];
            if (specs[i].role == Role::Relay)
                relay = &bodies_[i];
        }
        if (striker && relay && contacts_.normalImpulse(*striker, *relay) > .85)
            relay_hit_ = true;
    }

    if (room == mainRooms + sideRoom::trackScale)
        scaleLoad = {};
    bool filterInBeam = false;
    // ---- Constraints, publication and goals ----------------------------------
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const ActorSpec &s = specs[i];
        if (!simulating_[i])
            continue;
        Body &b = bodies_[i];
        if (s.role == Role::Bob) {
            // The pendulum rod keeps the bob on a sphere around the pin and removes the radial velocity.
            const Vec3 pin{cx, 7.70f, -8}, dir = normalize(centre(b) - pin), p = pin + dir * 4.4f;
            Vec3 vel{float(b.v.x), float(b.verticalSpeed), float(b.v.z)};
            vel = vel - dir * dot(dir, vel);
            b.p = {p.x, p.z};
            b.height = p.y;
            b.v = {vel.x, vel.z};
            b.verticalSpeed = vel.y;
            achieved |= p.x > cx + 3.05f;
        }
        if (!s.portable && !b.isStatic()) {
            // Keep clear of the bulkheads and the side walls.
            const float lo = room ? westWall(room) + .48f : -10.f;
            const float hi = room < int(gates.size()) ? eastWall(room) - .48f : wingEnd - .5f;
            b.p.x = std::clamp(b.p.x, double(lo + s.half.x), double(hi - s.half.x));
            b.p.z = std::clamp(b.p.z, double(-15.6 + s.half.z), double(9.6 - s.half.z));
        }
        if (s.ball)
            spin_[i] = std::remainder(spin_[i] + float(b.v.x) * dt / s.half.y, tau);
        if (b.height < -15.) {
            reset_body(i);
            if (held == int(i))
                held = -1;
        }
        const Vec3 p = centre(b);
        changed |= length(p - poses[i].p) > .00001f || std::abs(float(b.angle) - poses[i].yaw) > .00001f ||
                   spin_[i] != poses[i].roll;
        auto oldPose = poses[i].p;
        for (const auto &water : scene.pools)
            if (water.room == poses[i].room && std::abs(p.x - water.center.x) < water.w &&
                std::abs(p.z - water.center.z) < water.d) {
                float y = scene.surfaceY(water);
                if (oldPose.y - s.half.y >= y && p.y - s.half.y < y)
                    scene.disturb(p, .35f);
            }
        sync(scene, i);
        if (room == mainRooms + sideRoom::zenithReader && s.role == Role::Filter && int(i) == held)
            filterInBeam = length(p - cargoReceiver(room)) < .60f;
        if (s.role == Role::Sample && poses[i].room == mainRooms + sideRoom::gasChromatograph && int(i) != held) {
            const Vec3 inlet = cargoReceiver(poses[i].room);
            if (oldPose.y >= inlet.y && p.y < inlet.y && planar(p, inlet) < .66f && b.verticalSpeed < -.6)
                calibrated |= 1u << sideRoom::gasChromatograph;
        }
        if (room == mainRooms + sideRoom::trackScale && int(i) != held && s.portable &&
            std::abs(b.verticalSpeed) < .15 && b.v.length() < .25) {
            for (int pan = 0; pan < 2; ++pan) {
                const Vec3 pad = device_position(room, pan);
                if (std::abs(p.x - pad.x) < .72f && std::abs(p.z - pad.z) < .72f &&
                    std::abs(p.y - s.half.y - pad.y - .12f) < .17f)
                    scaleLoad[pan] += int(std::lround(s.kg));
            }
        }
        if (s.role == Role::Freight && b.v.length() < .8) {
            for (int j = 0; j < 2; j++)
                if (planar(p, {cx + 4.5f, 0, -6.f + 4.4f * j}) < 1.58f)
                    occupied |= 1u << j;
        }
        if (s.role == Role::Marble && p.x > cx + 5.6f && std::abs(p.z + 8) < 1.65f)
            ++marbles;
        if (s.role == Role::Sail)
            achieved = (sw & 3) == 3 && planar(p, {cx + 6.4f, 0, -7}) < 1.1;
        if (s.role == Role::Float)
            achieved = (sw % 2 == 0) && std::abs(p.y - 4.32f) < .24f && std::abs(b.verticalSpeed) < .16;
        if (s.role == Role::Relay)
            achieved = relay_hit_ && planar(p, {cx + 5.5f, 0, -8}) < 1.4f;
        if (s.role == Role::Armature && !(sw & 1) && p.y < 2.05f && std::abs(b.verticalSpeed) < 1) {
            for (int j = 0; j < 2; j++)
                if (planar(p, {cx + 4, 0, -8.f + 5.f * j}) < 1.05f)
                    occupied |= 1u << j;
        }
    }
    filterExposure = filterInBeam ? std::min(.60f, filterExposure + dt) : 0.f;
    if (filterExposure >= .55f)
        calibrated |= 1u << sideRoom::zenithReader;
    if (room == rooms::load_cell || room == rooms::polar_crane) {
        score[k] = (occupied & 1u) + (occupied >> 1);
        achieved = occupied == 3;
    }
    if (room == rooms::shot_silo) {
        score[k] = marbles;
        achieved = marbles >= 5 && !(sw & 1);
    }

    const bool blowing = room == rooms::wind_tunnel && (sw & 1);
    const bool flooding = room == rooms::tidal_well && (sw & 1) && machine[k] > 0 && machine[k] < kFloodRange;
    if (changed || turningVane || blowing || flooding)
        ++revision;
    if (inWing && admitted) {
        dwell_[k] = achieved ? dwell_[k] + dt : 0;
        // Goals that a passing body could meet by chance have to hold for a moment.
        const bool mustSettle = room == rooms::load_cell || room == rooms::weigh_house || room == rooms::tidal_well ||
                                room == rooms::polar_crane;
        if (achieved && dwell_[k] >= (mustSettle ? .22f : 0.f))
            cleared |= 1u << k;
    }
}
