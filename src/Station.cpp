#include "Station.h"

#include "Player.h"
#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    using namespace stationBits;

    constexpr float k_mirror_turn_time = .26f, k_crystal_turn_time = .32f; // seconds per eighth of a turn
    constexpr int k_crystal_axis = 2;                                  // index into OpticsPose
    constexpr unsigned kFullTankA = 5, kFullTankB = 3, kTargetTankA = 4;
    constexpr unsigned kMaxPressure = 9, kTargetPressure = 4, kUplinkChannel = 2, kLatchCount = 3;
    constexpr float kLatchPhase = .25f, kLatchTolerance = .09f;

    constexpr float smoothstep(float t) { return t * t * (3 - 2 * t); }
}

int roomAt(float x) {
    int room = 0;

    while (std::cmp_less(room, gates.size()) && x > gates[room].x) {
        ++room;
    }

    return room;
}

int nearbyTerminal(Vec3 feet, Vec3 facing) {
    const int room = room_at(feet);
    if (room == mirrorPool::room) {
        if (length(feet - mirrorPool::world(mirrorPool::pump)) < 1.73f)
            return mirrorPool::startPump;
        if (length(feet - mirrorPool::world(mirrorPool::valve)) < 1.73f)
            return mirrorPool::holdValve;
    }
    if (room == lightWell::room) {
        for (int axis = 0; axis < 3; ++axis)
            if (length(feet - lightWell::world(lightWell::consoles[axis])) < 1.76f)
                return lightWell::firstConsole + axis;
    }
    if (room == transferPump::lift_room && length(feet + Vec3{0, 1.17f, 0} - transferPump::socket()) < 1.68f)
        return pumpSocketConsole;
    if (room == transferPump::lift_room) {
        const Vec3 delta = feet - elevator_position(room);
        if (delta.x < -1.52f && length(delta - Vec3{-2.14f, 0, 0}) < 1.30f)
            return freightLowerCall;
        if (delta.z > 1.40f && length(delta - Vec3{.98f, transferPump::travel, 1.98f}) < 1.18f)
            return freightUpperCall;
    }
    if (room == transferPump::dock_room && length(feet - transferPump::bypass()) < 1.78f)
        return bypassConsole;
    if (room >= mainRooms) {
        const int key = nearDevice(room, feet);
        return key < 0 ? -1 : deckDevice(room, key);
    }
    if (room == rooms::polar_crane && length(feet - Vec3{cellX(room) + 7, floorY, 0}) < 2.35f)
        return trackConsole;
    int best = -1;
    float bestPriority = 4.f;
    for (int i = 0; i < int(terminals.size()); ++i) {
        const float d = length(feet - terminals[i].position);
        Vec3 to = terminals[i].position - feet;
        to.y = 0;
        // Of the consoles within reach, the one faced wins over the nearest one.
        const float priority = d - .55f * dot(normalize(to), facing);
        if (terminals[i].room == room && d < 2.65f && priority < bestPriority) {
            best = i;
            bestPriority = priority;
        }
    }
    return best;
}

unsigned coilLights(unsigned state) { return coils.get(state); }

void Station::turn_optic(int axis) {
    startPose[axis] = pose[axis];
    if (axis == k_crystal_axis) {
        state = detent.set(state, detent.get(state) + 1);
        targetPose[axis] += eighthTurn;
    } else {
        const unsigned turned = 1u << (mirrors.shift + axis);
        state ^= turned;
        targetPose[axis] = (state & turned) ? eighthTurn : -eighthTurn;
    }
    turnTime[axis] = 0;
}

void Station::advance_optics(float dt) {
    const auto settled = [&] { return std::ranges::all_of(turnTime, [](float t) { return t >= 1; }); };
    if (settled())
        return;
    for (int i = 0; i < 3; ++i) {
        if (turnTime[i] >= 1)
            continue;
        const float t = turnTime[i] =
            std::min(1.f, turnTime[i] + dt / (i == k_crystal_axis ? k_crystal_turn_time : k_mirror_turn_time));
        pose[i] = std::lerp(startPose[i], targetPose[i], smoothstep(t));
        // The crystal keeps turning the same way; snapping to its detent keeps the angle bounded.
        if (i == k_crystal_axis && t == 1.f)
            pose[i] = targetPose[i] = float(detent.get(state)) * eighthTurn;
    }
    beam = traceBench(pose);
    if (beam.received)
        state |= gpu::kReceiverLit;
    else
        state &= ~gpu::kReceiverLit;
    // The gate latches only once the optics have come to rest on the solution.
    if (beam.received && settled())
        state |= gates[rooms::optics].unlock;
}

void Station::use(int id) {
    if (id == mirrorPool::startPump || id == mirrorPool::holdValve) {
        if (!gateOpen(edge_for(mirrorPool::room)))
            return;
        if (id == mirrorPool::startPump && floatCircuit.primed)
            floatCircuit.started = true;
        else if (id == mirrorPool::holdValve && floatCircuit.started)
            floatCircuit.held = !floatCircuit.held;
        else {
            errorTime = 1.1f;
            return;
        }
        errorTime = 0;
        return;
    }
    if (id >= lightWell::firstConsole && id < lightWell::firstConsole + 3) {
        if (!gateOpen(edge_for(lightWell::room)))
            return;
        const int axis = id - lightWell::firstConsole;
        shaft.stops[axis] = (shaft.stops[axis] + 1) % lightWell::stopCounts[axis];
        errorTime = 0;
        return;
    }
    if (id == freightLowerCall || id == freightUpperCall) {
        decks.ascending[sideRoom::saltSeparator] = id == freightUpperCall;
        return;
    }
    if (id == pumpSocketConsole) {
        errorTime =
            wing.pumpOnline || (gateOpen(edge_for(transferPump::lift_room)) && wing.installImpeller()) ? 0.f : 1.1f;
        return;
    }
    if (id == bypassConsole) {
        const auto &m = decks.meters[sideRoom::relayLoom];
        if (gateOpen(edge_for(transferPump::dock_room)) && wing.dockFill >= 2.45f && m == Reading{1, 0, 1}) {
            decks.solved |= 1u << sideRoom::relayLoom;
            errorTime = 0;
        } else
            errorTime = 1.1f;
        return;
    }
    if (id == trackConsole) {
        if (gateOpen(edge_for(rooms::polar_crane)))
            wing.control(rooms::polar_crane, 2);
        return;
    }
    if (id >= firstDeckDevice && id < firstDeckDevice + annexCount * devicesPerRoom) {
        const int device = id - firstDeckDevice, room = mainRooms + device / devicesPerRoom;
        const int key = device % devicesPerRoom;
        const int index = room - mainRooms;
        if (key != liftKey && !decks.complete(room) &&
            (index == sideRoom::zenithReader || index == sideRoom::gasChromatograph) &&
            !(wing.calibrated & (1u << index))) {
            errorTime = 1.1f;
            return;
        }
        if (gateOpen(edge_for(room)) && !(room == lightWell::room && shaft.powered) &&
            !(room == mirrorPool::room && floatCircuit.primed)) {
            const auto result = decks.use(room, key);
            if (room == lightWell::room && result == DeviceResult::solved)
                shaft.powered = true;
            if (room == mirrorPool::room && result == DeviceResult::solved)
                floatCircuit.primed = true;
            errorTime = result == DeviceResult::rejected ? 1.1f : 0.f;
        }
        return;
    }
    if (id < 0 || id >= int(terminals.size()))
        return;
    const int room = terminals[id].room;
    if (room > 0 && !gateOpen(room - 1))
        return;
    // A solved room of the old station is locked in; the optical bench and the wing stay live.
    if (room < wingFirst && room != rooms::optics && localDone(room))
        return;
    errorTime = 0;
    if (room >= wingFirst) {
        wing.control(room, id == terminal::vane || id == terminal::travel ? 1 : 0);
        return;
    }
    switch (room) {
    case rooms::intake: {
        // Relay B, then relay A, then the pump; anything else drops both relays.
        const unsigned armed = state & relays;
        if (id == terminal::relayB && armed == 0)
            state |= relayB;
        else if (id == terminal::relayA && armed == relayB)
            state |= relayA;
        else if (id == terminal::pump && armed == relays)
            state |= gates[rooms::intake].unlock;
        else {
            state &= ~relays;
            errorTime = 1.7f;
        }
        break;
    }
    case rooms::pressure_trim: {
        const int trimmed = int(pressure.get(state)) + (id == terminal::pressureUp ? 3 : -2);
        if (trimmed < 0 || trimmed > int(kMaxPressure)) {
            errorTime = 1.7f;
            return;
        }
        state = pressure.set(state, unsigned(trimmed));
        if (unsigned(trimmed) == kTargetPressure)
            state |= gates[rooms::pressure_trim].unlock;
        break;
    }
    case rooms::optics:
        turn_optic(id == terminal::crystal ? k_crystal_axis : id - terminal::mirror1);
        break;
    case rooms::induction_grid: {
        // Each console also flips a neighbouring coil: L -> L+C, C -> all, R -> C+R.
        constexpr unsigned toggles[]{3, 7, 6};
        state ^= toggles[id - terminal::coilLeft] << coils.shift;
        if (coils.get(state) == 7)
            state |= gates[rooms::induction_grid].unlock;
        break;
    }
    case rooms::observatory: {
        const unsigned tuned = channel.get(state);
        if (id == terminal::tune)
            state = channel.set(state, tuned + 1);
        else if (tuned == kUplinkChannel)
            state |= gates[rooms::observatory].unlock;
        else
            errorTime = 1.7f;
        break;
    }
    case rooms::cryogenics: {
        // Two tanks of 5 and 3 litres; the goal is 4 litres in tank A.
        unsigned a = tankA.get(state), b = tankB.get(state);
        const unsigned before = a + 8 * b;
        if (id == terminal::fillA)
            a = kFullTankA;
        else if (id == terminal::pourAToB) {
            const unsigned amount = std::min(a, kFullTankB - b);
            a -= amount;
            b += amount;
        } else
            b = 0;
        state = tankB.set(tankA.set(state, a), b);
        if (before == a + 8 * b)
            errorTime = 1.2f;
        if (a == kTargetTankA)
            state |= gates[rooms::cryogenics].unlock;
        break;
    }
    case rooms::resonance: {
        if (std::abs(phase - kLatchPhase) > kLatchTolerance) {
            errorTime = 1.f;
            return;
        }
        const unsigned locked = latches.get(state) + 1;
        state = latches.set(state, locked);
        phase = 0;
        if (locked == kLatchCount)
            state |= gates[rooms::resonance].unlock;
        break;
    }
    default:
        break;
    }
}

void Station::update_mirror_pool(Scene &scene, Vec3 feet, float dt) {
    using namespace mirrorPool;
    auto &f = floatCircuit;
    const auto previous = scene.mirrorCircuit;
    if (f.started && !f.held && dt > 0) {
        f.level = std::clamp(f.level + (f.draining ? -.34f : .23f) * dt, 0.f, maxLevel);
        if (f.level == maxLevel || f.level == 0)
            f.draining = (f.level == maxLevel);
    }
    auto &raft = scene.collision[scene.mirrorFloatBox];
    if (dt > 0 && f.started)
        wing.advanceFloat(scene, room, raft, feet, f.level, f.rise, f.speed, dt);
    const float oldTop = raft.hi.y;
    raft.hi.y = world({0, floatTop + f.rise, 0}).y;
    raft.lo.y = raft.hi.y - .25f;
    if (dt > 0)
        wing.moveLiftCargo(scene, room, raft, oldTop, raft.hi.y);
    auto &face = scene.collision[scene.mirrorFaceBox];
    face.lo.y = world(mirror).y + f.rise - .52f;
    face.hi.y = face.lo.y + 1.04f;
    if (f.rise != previous.rise || f.started != previous.started)
        scene.poolBeam = f.started ? trace(f.rise) : BeamPath{};
    if (f.held && scene.poolBeam.received && std::abs(f.speed) < .04f)
        f.exposure = std::min(.55f, f.exposure + dt);
    else
        f.exposure = 0;
    if (f.exposure >= .55f)
        decks.solved |= 1u << sideRoom::sedimentPress;
    scene.mirrorCircuit = f;
    if ((f.level != previous.level || f.rise != previous.rise || f.started != previous.started ||
         f.held != previous.held || f.draining != previous.draining) &&
        graphDistance(room_at(feet), room) <= 1)
        ++scene.geometryRevision;
}

void Station::tick(Scene &scene, Vec3 p, float dt, Vec3 drive, Vec3 aim) {
    errorTime = std::max(0.f, errorTime - dt);
    const int room = room_at(p);
    // The sweep speeds up with every latch that has been set.
    if (room == rooms::resonance && !localDone(rooms::resonance))
        phase = std::fmod(phase + dt * (.38f + .12f * latches.get(state)), 1.f);
    shaft.advance(dt);
    if (shaft.pose != scene.shaftPose || shaft.powered != scene.emitterOpen) {
        scene.shaftPose = shaft.pose;
        scene.emitterOpen = shaft.powered;
        scene.shaftBeam = shaft.powered ? lightWell::trace(shaft.pose) : BeamPath{};
        ++scene.geometryRevision;
    }
    if (shaft.powered && scene.shaftBeam.received && shaft.settled())
        decks.solved |= 1u << sideRoom::airManifold;
    update_mirror_pool(scene, p, dt);
    wing.updatePump(scene, p, dt);
    wing.tick(scene, room, p, drive, aim, dt, room < wingFirst || gateOpen(edge_for(room)));
    if (room == mainRooms + sideRoom::trackScale && dt > 0) {
        auto &scale = decks.meters[sideRoom::trackScale];
        scale.a = std::min(wing.scaleLoad[0], 32);
        scale.b = std::min(wing.scaleLoad[1], 32);
    }
    scene.calibrated = wing.calibrated;
    const int lastSurge = int(decks.clock * 1.25f);
    decks.clock = std::fmod(decks.clock + dt, 7200.f);
    if (room == transferPump::dock_room && wing.pumpOnline && !scene.freezeFx && int(decks.clock * 1.25f) != lastSurge)
        scene.disturb(transferPump::spout(), .17f);
    if (room == mirrorPool::room && floatCircuit.started && !floatCircuit.held && !scene.freezeFx &&
        int(decks.clock * 1.25f) != lastSurge)
        scene.disturb(
            mirrorPool::world({mirrorPool::x0 + .6f, mirrorPool::waterBase + floatCircuit.level, mirrorPool::z0 + .4f}),
            .17f);
    decks.visited |= 1ull << room;
    // Floor plates act once when stepped on; stepping off arms them again.
    int contact = -1;
    if (room >= mainRooms && room != mainRooms + sideRoom::trackScale)
        for (int key = 0; key < deviceKeys; ++key)
            if (floorInput(room, key)) {
                const Vec3 d = p - device_position(room, key);
                if (std::abs(d.x) < .78f && std::abs(d.z) < .78f && std::abs(d.y) < .23f)
                    contact = (room - mainRooms) * devicesPerRoom + key;
            }
    if (contact >= 0 && contact != decks.plate)
        use(firstDeckDevice + contact);
    decks.plate = contact;
    // Star chart: the plates of the route have to be stepped on in order.
    int plate = -1;
    if (room == rooms::launch_dock && gateOpen(rooms::resonance) && !(state & flightPathAccepted) &&
        std::abs(p.y - floorY) < .075f) {
        for (int i = 0; i < 9; ++i) {
            const Vec3 delta = p - starPlate(i);
            if (std::abs(delta.x) < 1.03f && std::abs(delta.z) < 1.03f) {
                plate = i;
                break;
            }
        }
        if (plate >= 0 && plate != lastPlate) {
            if (plate == starRoute[stars]) {
                errorTime = 0;
                if (++stars == starRoute.size())
                    state |= flightPathAccepted;
            } else {
                stars = plate == starRoute[0] ? 1 : 0;
                errorTime = 1.1f;
            }
        }
    }
    lastPlate = plate;

    // ---- Side decks: progress, doors, lifts and effects --------------------------------
    scene.visited = decks.visited;
    scene.solved = 0;
    scene.unlocked = 0;
    for (int r = 0; r < totalRooms; ++r) {
        if (localDone(r))
            scene.solved |= 1ull << r;
        if (r && gateOpen(edge_for(r)))
            scene.unlocked |= 1ull << edge_for(r);
    }
    // A rising shutter stays clear while a parcel straddles its sill after the player leaves.
    const auto cargoInDoor = [&](std::size_t collider, float sill) {
        const Box &door = scene.collision[collider];
        for (std::size_t i = 0; i < wing.poses.size(); ++i) {
            if (!actorSpecs()[i].portable)
                continue;
            const Box &body = scene.collision[scene.firstActorBox + i];
            if (body.hi.x > door.lo.x - .08f && body.lo.x < door.hi.x + .08f && body.hi.z > door.lo.z - .08f &&
                body.lo.z < door.hi.z + .08f && body.hi.y > sill && body.lo.y < sill + gateHeight)
                return true;
        }
        return false;
    };
    for (int i = 0; i < annexCount; ++i) {
        const int annexRoom = mainRooms + i;
        const DeckRoom d = deck_room(annexRoom);
        const Vec3 delta = p - d.entrance;
        const bool approached = std::hypot(delta.x, delta.z) < 4.5f && std::abs(delta.y) < 3.f;
        const bool occupied = decks.doors[i] > 0 && cargoInDoor(scene.extraDoors[i], d.entrance.y);
        const bool remoteRelease =
            (room == lightWell::room && annexRoom == lightWell::room + 1 && scene.shaftBeam.received) ||
            (room == mirrorPool::room && annexRoom == mirrorPool::room + 1 && scene.poolBeam.received);
        const float target = gateOpen(edge_for(annexRoom)) && (approached || occupied || remoteRelease) ? 3.9f : 0.f;
        decks.doors[i] += std::clamp(target - decks.doors[i], -dt * 4.2f, dt * 5.4f);
        Box &door = scene.collision[scene.extraDoors[i]];
        door.lo.y = d.entrance.y + decks.doors[i];
        door.hi.y = door.lo.y + 3.8f;
        if (has_lift(annexRoom)) {
            float desired =
                decks.ascending[i] ? (annexRoom == transferPump::lift_room ? transferPump::travel : 3.15f) : 0.f;
            float &height = decks.drive[i];
            if (annexRoom == transferPump::lift_room && desired < height) {
                const Box &platform = scene.collision[scene.elevators[i]];
                if (p.x > platform.lo.x - .26f && p.x < platform.hi.x + .26f && p.z > platform.lo.z - .26f &&
                    p.z < platform.hi.z + .26f && p.y < platform.lo.y - .05f)
                    desired = std::min(height, std::max(0.f, p.y + 1.76f - elevator_position(annexRoom).y));
            }
            height += std::clamp(desired - height, -dt * 1.5f, dt * 1.5f);
            Box &platform = scene.collision[scene.elevators[i]];
            const float oldTop = platform.hi.y;
            platform.hi.y = elevator_position(annexRoom).y + .10f + height;
            platform.lo.y = platform.hi.y - .17f;
            if (dt > 0)
                wing.moveLiftCargo(scene, annexRoom, platform, oldTop, platform.hi.y);
        }
    }
    if (scene.extraLift != decks.doors || scene.platformHeight != decks.drive || scene.meters != decks.meters)
        ++scene.geometryRevision;
    scene.extraLift = decks.doors;
    scene.platformHeight = decks.drive;
    scene.meters = decks.meters;
    scene.clock = decks.clock;
    scene.pressedPlate = contact;
    if (!scene.freezeFx)
        scene.rippleClock = std::fmod(scene.rippleClock + dt, 7200.f);
    if (room >= mainRooms && !scene.freezeFx)
        scene.animateFabric(dt, room);
    // Unlocked gates rise as the player approaches and close behind; the wider release distance prevents chatter.
    for (std::size_t i = 0; i < gates.size(); i++) {
        const Gate &g = gates[i];
        const float dx = std::abs(p.x - g.x), dz = std::max(0.f, std::abs(p.z - g.z) - gateHalfWidth);
        const float distance = std::hypot(dx, dz);
        const bool occupied = motor_phase_[i] > 0 && cargoInDoor(scene.doorColliders[i], floorY);
        approaching_[i] = gateOpen(int(i)) && (distance < (approaching_[i] ? 4.6f : 3.4f) || occupied);
        const float speed = approaching_[i] ? 1.36f : -1.04f;
        const float doorPhase = motor_phase_[i] = std::clamp(motor_phase_[i] + speed * dt, 0.f, 1.f);
        lift[i] = gateTravel * doorPhase * doorPhase * (3.f - 2.f * doorPhase);
        Box &box = scene.collision[scene.doorColliders[i]];
        box.lo.y = floorY + lift[i];
        box.hi.y = box.lo.y + gateHeight;
    }
}

void Station::step_player(Scene &scene, Player &player, Movement move, float dt, Vec3 aim) {
    const Vec3 feet = player.position();
    const int room = room_at(feet);
    const CameraView camera = player.view(1);
    const Vec3 forward = normalize(Vec3{camera.forward.x, 0, camera.forward.z});
    const Vec3 drive = normalize(forward * move.advance + normalize(camera.right) * move.strafe) *
                       (move.run ? Player::kRunSpeed : Player::kWalkSpeed);
    // An actor under the feet carries the player along with whatever it moves by in this step.
    int support = -1;
    Vec3 lastSupport{};
    if (!move.jump)
        for (std::size_t i = 0; i < actorSpecs().size(); ++i) {
            const ActorSpec &spec = actorSpecs()[i];
            if (wing.poses[i].room != room || int(i) == wing.held)
                continue;
            const Vec3 pos = wing.poses[i].p;
            const Vec3 delta = feet - pos;
            if (std::abs(delta.y - spec.half.y) < .035f && std::abs(delta.x) < spec.half.x + .20f &&
                std::abs(delta.z) < spec.half.z + .20f) {
                support = int(i);
                lastSupport = pos;
                break;
            }
        }
    // A lift carries the player the same way.
    bool riding = false;
    float oldTop = 0;
    const auto platform = has_lift(room)              ? scene.elevators[room - mainRooms]
                          : room == mirrorPool::room ? scene.mirrorFloatBox
                                                     : scene.pontoonBox;
    if ((has_lift(room) || room == transferPump::dock_room || room == mirrorPool::room) && !move.jump) {
        const Box &b = scene.collision[platform];
        oldTop = b.hi.y;
        riding = std::abs(feet.y - oldTop) < .045f && feet.x > b.lo.x - .12f && feet.x < b.hi.x + .12f &&
                 feet.z > b.lo.z - .12f && feet.z < b.hi.z + .12f;
    }
    tick(scene, feet, dt, drive, aim);
    if (riding)
        player.ride({0, scene.collision[platform].hi.y - oldTop, 0});
    if (support >= 0)
        player.ride(wing.poses[support].p - lastSupport);
    player.move(scene, move, dt);
}

void Station::reset(Scene &scene) {
    // The revision keeps counting, so the renderer notices that everything went back to its place.
    const unsigned revision = wing.revision;
    *this = Station{};
    wing.revision = revision + 1;
    for (int r = 0; r < totalRooms; ++r)
        wing.resetCell(scene, r);
    scene.ripples = {};
    scene.rippleHead = 0;
    scene.fabric = {};
    scene.previousFabric = {};
    tick(scene, {}, 0);
}
