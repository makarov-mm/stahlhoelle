#include "game/Station.h"
#include "world/Scene.h"
#include <algorithm>
#include <cmath>

void Station::updateRig(Scene &scene, Vec3 feet, Vec3 velocity, float dt) {
    scene.brokenLights = brokenLights_;
    scene.openPods = openPods_;
    const Vec3 delta = feet - scene.rigs[level()].lamp + Vec3{.86f, 0, 0};
    const float falloff = std::max(0.f, 1.f - std::hypot(delta.x, delta.z) / 2.f);
    const float impulse = falloff * std::clamp(velocity.x + .4f * velocity.z, -6.f, 6.f);
    const float step = std::min(dt, .05f);
    swingRate_ += (impulse * 2.f - 14.f * swing_ - 1.65f * swingRate_) * step;
    swing_ = std::clamp(swing_ + swingRate_ * step, -.72f, .72f);
    scene.cableAngle = swing_;
    if (level() != 0 || match || waves || fieldMission || dead || complete || dt <= 0 || openPods_ == 3)
        return;
    const unsigned index = openPods_ & 1u;
    const auto at = scene.pods[index];
    const auto distance = length(at - feet);
    if (at == Vec3{} || distance < 2.1f || distance > 11.f)
        return;
    constexpr float interval = 10.f;
    incubation_ += dt;
    if (incubation_ < interval)
        return;
    incubation_ = 0;
    if (!garrison_.releaseSpecimen(scene, index, at, combat))
        return;
    scene.openPods = openPods_ |= 1u << index;
    // Emit right in front of the sealed bay wall (-10.825) so shards fly across the gallery and audio isn't muffled.
    const auto breach = at + Vec3{-1.42f, 1.55f, 0};
    flash(breach, index == 0 ? Vec3{.8f, 9.5f, 7.8f} : Vec3{7.2f, 2.2f, 10.5f}, .55f);
    effects_.breachCapsule(scene, breach, {1, 0, 0}, index == 0);
    combat.heard.push_back({Noise::Breach, breach});
    notify("CONTAINMENT BREACH");
}
