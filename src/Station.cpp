#include "Station.h"

#include "Scene.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kOpenWithin = 3.4f, kStayOpenWithin = 4.6f; // metres; the gap between them prevents chatter
constexpr float kOpenRate = 1.36f, kCloseRate = 1.04f;      // of the full travel per second
constexpr float kStorey = 3.f;                              // a door ignores somebody on a deck above it

} // namespace

unsigned Station::openDoors() const {
    unsigned mask = 0;
    for (std::size_t i = 0; i < phase_.size(); ++i)
        mask |= unsigned(phase_[i] > 0) << i;
    return mask;
}

void Station::tick(Scene &scene, Vec3 feet, float dt) {
    visited |= 1u << sectorAt(feet);
    if (!scene.freezeFx)
        scene.rippleClock = std::fmod(scene.rippleClock + dt, 7200.f);
    for (std::size_t i = 0; i < doors.size(); ++i) {
        opening_[i] = std::abs(feet.y - floorY) < kStorey &&
                      doors[i].distance(feet) < (opening_[i] ? kStayOpenWithin : kOpenWithin);
        const float t = phase_[i] = std::clamp(phase_[i] + (opening_[i] ? kOpenRate : -kCloseRate) * dt, 0.f, 1.f);
        lift[i] = doorTravel * t * t * (3.f - 2.f * t);
        Box &panel = scene.collision[scene.doorColliders[i]];
        panel.lo.y = floorY + lift[i];
        panel.hi.y = panel.lo.y + doorHeight;
    }
}
