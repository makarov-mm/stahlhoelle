#include "Station.h"

#include "Player.h"
#include "Scene.h"

#include <algorithm>
#include <cmath>

namespace {

using namespace stationBits;

constexpr float kMirrorTurnTime = .26f, kCrystalTurnTime = .32f; // seconds per eighth of a turn
constexpr int kCrystalAxis = 2;                                  // index into OpticsPose
constexpr unsigned kFullTankA = 5, kFullTankB = 3, kTargetTankA = 4;
constexpr unsigned kMaxPressure = 9, kTargetPressure = 4, kUplinkChannel = 2, kLatchCount = 3;
constexpr float kLatchPhase = .25f, kLatchTolerance = .09f;

constexpr float smoothstep(float t) { return t * t * (3 - 2 * t); }

} // namespace

int roomAt(float x) {
    int room = 0;
    while (room < int(gates.size()) && x > gates[room].x)
        ++room;
    return room;
}

int nearbyTerminal(Vec3 feet, Vec3 facing) {
    const int room = roomAt(feet.x);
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

void Station::turnOptic(int axis) {
    startPose[axis] = pose[axis];
    if (axis == kCrystalAxis) {
        state = detent.set(state, detent.get(state) + 1);
        targetPose[axis] += eighthTurn;
    } else {
        const unsigned turned = 1u << (mirrors.shift + axis);
        state ^= turned;
        targetPose[axis] = (state & turned) ? eighthTurn : -eighthTurn;
    }
    turnTime[axis] = 0;
}

void Station::advanceOptics(float dt) {
    const auto settled = [&] { return std::ranges::all_of(turnTime, [](float t) { return t >= 1; }); };
    if (settled())
        return;
    for (int i = 0; i < 3; ++i) {
        if (turnTime[i] >= 1)
            continue;
        const float t = turnTime[i] =
            std::min(1.f, turnTime[i] + dt / (i == kCrystalAxis ? kCrystalTurnTime : kMirrorTurnTime));
        pose[i] = std::lerp(startPose[i], targetPose[i], smoothstep(t));
        // The crystal keeps turning the same way; snapping to its detent keeps the angle bounded.
        if (i == kCrystalAxis && t == 1.f)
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
    if (id < 0 || id >= int(terminals.size()))
        return;
    const int room = terminals[id].room;
    if (room > 0 && !gateOpen(room - 1))
        return;
    // A solved room of the old station is locked in; the optical bench and the wing stay live.
    if (room < wingFirst && room != rooms::optics && gateOpen(room))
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
    case rooms::pressureTrim: {
        const int trimmed = int(pressure.get(state)) + (id == terminal::pressureUp ? 3 : -2);
        if (trimmed < 0 || trimmed > int(kMaxPressure)) {
            errorTime = 1.7f;
            return;
        }
        state = pressure.set(state, unsigned(trimmed));
        if (unsigned(trimmed) == kTargetPressure)
            state |= gates[rooms::pressureTrim].unlock;
        break;
    }
    case rooms::optics:
        turnOptic(id == terminal::crystal ? kCrystalAxis : id - terminal::mirror1);
        break;
    case rooms::inductionGrid: {
        // Each console also flips a neighbouring coil: L -> L+C, C -> all, R -> C+R.
        constexpr unsigned toggles[]{3, 7, 6};
        state ^= toggles[id - terminal::coilLeft] << coils.shift;
        if (coils.get(state) == 7)
            state |= gates[rooms::inductionGrid].unlock;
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

void Station::tick(Scene &scene, Vec3 p, float dt, Vec3 drive, Vec3 aim) {
    errorTime = std::max(0.f, errorTime - dt);
    const int room = roomAt(p.x);
    // The sweep speeds up with every latch that has been set.
    if (room == rooms::resonance && !gateOpen(rooms::resonance))
        phase = std::fmod(phase + dt * (.38f + .12f * latches.get(state)), 1.f);
    wing.tick(scene, room, p, drive, aim, dt, room < wingFirst || gateOpen(room - 1));

    // Star chart: the plates of the route have to be stepped on in order.
    int plate = -1;
    if (room == rooms::launchDock && gateOpen(rooms::resonance) && !(state & flightPathAccepted) &&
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

    // Unlocked gates rise as the player approaches and close behind; the wider release distance prevents chatter.
    for (std::size_t i = 0; i < gates.size(); i++) {
        const Gate &g = gates[i];
        const float dx = std::abs(p.x - g.x), dz = std::max(0.f, std::abs(p.z - g.z) - gateHalfWidth);
        const float distance = std::hypot(dx, dz);
        approaching[i] = gateOpen(int(i)) && distance < (approaching[i] ? 4.6f : 3.4f);
        const float speed = approaching[i] ? 1.36f : -1.04f;
        const float doorPhase = motorPhase[i] = std::clamp(motorPhase[i] + speed * dt, 0.f, 1.f);
        lift[i] = gateTravel * doorPhase * doorPhase * (3.f - 2.f * doorPhase);
        Box &box = scene.collision[scene.doorColliders[i]];
        box.lo.y = floorY + lift[i];
        box.hi.y = box.lo.y + gateHeight;
    }
}

void Station::stepPlayer(Scene &scene, Player &player, Movement move, float dt, Vec3 aim) {
    const Vec3 feet = player.position();
    const int room = roomAt(feet.x);
    const CameraView camera = player.view(1);
    const Vec3 forward = normalize(Vec3{camera.forward.x, 0, camera.forward.z});
    const Vec3 drive = normalize(forward * move.advance + normalize(camera.right) * move.strafe) *
                       (move.run ? Player::kRunSpeed : Player::kWalkSpeed);
    // An actor under the feet carries the player along with whatever it moves by in this step.
    int support = -1;
    Vec3 lastSupport{};
    if (!move.jump && room >= wingFirst)
        for (std::size_t i = 0; i < actorSpecs().size(); ++i) {
            const ActorSpec &spec = actorSpecs()[i];
            if (spec.room != room || int(i) == wing.held)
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
    tick(scene, feet, dt, drive, aim);
    if (support >= 0)
        player.ride(wing.poses[support].p - lastSupport);
    player.move(scene, move, dt);
}

void Station::reset(Scene &scene) {
    // The revision keeps counting, so the renderer notices that everything went back to its place.
    const unsigned revision = wing.revision;
    *this = Station{};
    wing.revision = revision + 1;
    for (int r = 1; r < roomCount; ++r)
        wing.resetCell(scene, r);
    tick(scene, {}, 0);
}
