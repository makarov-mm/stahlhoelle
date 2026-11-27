#include "Station.h"
#include "Scene.h"
#include "Player.h"
#include <algorithm>
#include <cmath>
int roomAt(float x) {
    int room = 0;
    while (room < int(gates.size()) && x > gates[room].x)
        ++room;
    return room;
}
int nearbyTerminal(Vec3 feet, Vec3 facing) {
    int best = -1;
    float distance = 4.f;
    for (int i = 0; i < int(terminals.size()); ++i) {
        float d = length(feet - terminals[i].position);
        Vec3 to = terminals[i].position - feet;
        to.y = 0;
        float priority = d - .55f * dot(normalize(to), facing);
        if (terminals[i].room == roomAt(feet.x) && d < 2.65f && priority < distance) {
            best = i;
            distance = priority;
        }
    }
    return best;
}
unsigned coilLights(unsigned state) { return (state >> 11) & 7u; }
void Station::turnOptic(int axis) {
    startPose[axis] = pose[axis];
    if (axis == 2) {
        state = (state & ~crystalDetentMask) | ((state + (1u << 18)) & crystalDetentMask);
        targetPose[2] += eighthTurn;
    } else {
        state ^= 1u << (8 + axis);
        targetPose[axis] = (state & (1u << (8 + axis))) ? eighthTurn : -eighthTurn;
    }
    turnTime[axis] = 0;
}
void Station::advanceOptics(float dt) {
    if (turnTime[0] >= 1 && turnTime[1] >= 1 && turnTime[2] >= 1)
        return;
    for (int i = 0; i < 3; ++i) {
        if (turnTime[i] >= 1)
            continue;
        float t = turnTime[i] = std::min(1.f, turnTime[i] + dt / (i == 2 ? .32f : .26f));
        pose[i] = std::lerp(startPose[i], targetPose[i], t * t * (3 - 2 * t));
        if (i == 2 && t == 1.f) {
            pose[i] = targetPose[i] = float((state & crystalDetentMask) >> 18) * eighthTurn;
        }
    }
    beam = traceBench(pose);
    if (beam.received)
        state |= gpu::kReceiverLit;
    else
        state &= ~gpu::kReceiverLit;
    if (beam.received && turnTime[0] >= 1 && turnTime[1] >= 1 && turnTime[2] >= 1)
        state |= gates[2].unlock;
}
void Station::use(int id) {
    if (id < 0 || id >= int(terminals.size()))
        return;
    int room = terminals[id].room;
    if (room > 0 && !gateOpen(room - 1))
        return;
    if (room < int(gates.size()) && room != 2 && room < 8 && gateOpen(room))
        return;
    errorTime = 0;
    if (room >= wingFirst) {
        wing.control(room, id == 19 || id == 23 ? 1 : 0);
        return;
    }
    if (room == 0) {
        unsigned armed = state & 3u;
        if (id == 1 && armed == 0)
            state |= 2;
        else if (id == 0 && armed == 2)
            state |= 1;
        else if (id == 2 && armed == 3)
            state |= 4;
        else {
            state &= ~3u;
            errorTime = 1.7f;
        }
    } else if (room == 1) {
        int pressure = int((state >> 3) & 15u) + (id == 3 ? 3 : -2);
        if (pressure < 0 || pressure > 9) {
            errorTime = 1.7f;
            return;
        }
        state = (state & ~(15u << 3)) | (unsigned(pressure) << 3);
        if (pressure == 4)
            state |= gates[1].unlock;
    } else if (room == 2) {
        turnOptic(id == crystalControl ? 2 : id - 5);
    } else if (room == 3) {
        constexpr unsigned toggles[]{3, 7, 6};
        state ^= toggles[id - 7] << 11;
        if (coilLights(state) == 7)
            state |= gates[3].unlock;
    } else if (room == 4) {
        unsigned ch = (state >> 15) & 3u;
        if (id == 10)
            state = (state & ~(3u << 15)) | (((ch + 1u) & 3u) << 15);
        else if (ch == 2u)
            state |= 1u << 17;
        else
            errorTime = 1.7f;
    } else if (room == 5) {
        unsigned a = (state >> 22) & 7u, b = (state >> 25) & 3u, original = a + 8 * b;
        if (id == 13)
            a = 5;
        else if (id == 14) {
            auto amount = std::min(a, 3u - b);
            a -= amount;
            b += amount;
        } else
            b = 0;
        state = (state & ~(31u << 22)) | (a << 22) | (b << 25);
        if (original == a + 8 * b)
            errorTime = 1.2f;
        if (a == 4)
            state |= gates[5].unlock;
    } else if (room == 6) {
        if (std::abs(phase - .25f) > .09f) {
            errorTime = 1.f;
            return;
        }
        unsigned locks = ((state >> 28) & 3) + 1;
        state = (state & ~(3u << 28)) | (locks << 28);
        phase = 0;
        if (locks == 3)
            state |= gates[6].unlock;
    }
}
void Station::tick(Scene &scene, Vec3 p, float dt, Vec3 drive, Vec3 aim) {
    errorTime = std::max(0.f, errorTime - dt);
    int room = roomAt(p.x);
    if (room == 6 && !(state & gates[6].unlock))
        phase = std::fmod(phase + dt * (.38f + .12f * ((state >> 28) & 3u)), 1.f);
    wing.tick(scene, room, p, drive, aim, dt, room < 8 || gateOpen(room - 1));
    int plate = -1;
    if (room == 7 && (state & gates[6].unlock) && !(state & flightPathAccepted) && std::abs(p.y - floorY) < .075f) {
        for (int i = 0; i < 9; ++i) {
            auto delta = p - starPlate(i);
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
    for (unsigned i = 0; i < gates.size(); i++) {
        const auto &g = gates[i];
        float dx = std::abs(p.x - g.x), dz = std::max(0.f, std::abs(p.z - g.z) - gateHalfWidth);
        float distance = std::hypot(dx, dz);
        approaching[i] = gateOpen(i) && distance < (approaching[i] ? 4.6f : 3.4f);
        float speed = approaching[i] ? 1.36f : -1.04f;
        float doorPhase = motorPhase[i] = std::clamp(motorPhase[i] + speed * dt, 0.f, 1.f);
        lift[i] = gateTravel * doorPhase * doorPhase * (3.f - 2.f * doorPhase);
        auto &box = scene.collision[scene.doorColliders[i]];
        box.lo.y = floorY + lift[i];
        box.hi.y = box.lo.y + gateHeight;
    }
}
void Station::stepPlayer(Scene &scene, Player &player, Movement move, float dt, Vec3 aim) {
    auto feet = player.position();
    int room = roomAt(feet.x);
    auto camera = player.view(1);
    auto forward = normalize(Vec3{camera.forward.x, 0, camera.forward.z});
    Vec3 drive = normalize(forward * move.advance + normalize(camera.right) * move.strafe) * (move.run ? 7.3f : 4.45f);
    int support = -1;
    Vec3 lastSupport{};
    if (!move.jump && room >= wingFirst)
        for (unsigned i = 0; i < actorSpecs().size(); ++i) {
            const auto &spec = actorSpecs()[i];
            if (spec.room != room || int(i) == wing.held)
                continue;
            auto pos = wing.poses[i].p;
            auto delta = feet - pos;
            if (std::abs(delta.y - spec.half.y) < .035f && std::abs(delta.x) < spec.half.x + .20f &&
                std::abs(delta.z) < spec.half.z + .20f) {
                support = i;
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
    *this = Station{};
    for (int r = 1; r < roomCount; ++r)
        wing.resetCell(scene, r);
    tick(scene, {}, 0);
}
