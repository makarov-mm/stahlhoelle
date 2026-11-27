#include "Player.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace {
constexpr float radius = .26f, height = 1.65f, stepHeight = .25f, tolerance = .0002f;
bool footprint(const Scene &scene, Vec3 p, const Box &b) {
    if (p.x + radius <= b.lo.x || p.x - radius >= b.hi.x || p.z + radius <= b.lo.z || p.z - radius >= b.hi.z)
        return false;
    size_t index = &b - scene.collision.data();
    if (index < scene.firstActorBox)
        return true;
    const auto i = index - scene.firstActorBox;
    const auto &pose = scene.actorPoses[i];
    const auto &spec = actorSpecs()[i];
    Promzona::Vec2 delta{p.x - pose.p.x, p.z - pose.p.z};
    if (spec.ball)
        return delta.length2() < (radius + spec.half.x) * (radius + spec.half.x);
    auto local = Promzona::rotate(delta, -pose.yaw);
    auto dx = std::max(0., std::abs(local.x) - spec.half.x), dz = std::max(0., std::abs(local.z) - spec.half.z);
    return dx * dx + dz * dz < radius * radius;
}
bool inside(const Scene &scene, Vec3 p, const Box &b) {
    return footprint(scene, p, b) && p.y + height > b.lo.y + tolerance && p.y < b.hi.y - tolerance;
}
} // namespace
void Player::look(float dx, float dy) {
    yaw_ = std::remainder(yaw_ + dx * .00205f, 2.f * std::numbers::pi_v<float>);
    pitch_ = std::clamp(pitch_ - dy * .00205f, -1.48f, 1.48f);
}
bool Player::wading() const {
    return feet_.y < gpu::kWaterY - .03f && std::abs(feet_.x) < gpu::kPoolHalfX && std::abs(feet_.z) < gpu::kPoolHalfZ;
}
void Player::move(const Scene &scene, Movement input, float dt) {
    previousEyeBase_ = feet_ + Vec3{0, stairOffset_, 0};
    float startY = feet_.y;
    bool startedGrounded = grounded_;
    const Vec3 forward{std::sin(yaw_), 0, -std::cos(yaw_)}, right{std::cos(yaw_), 0, std::sin(yaw_)};
    Vec3 wish = normalize(forward * input.advance + right * input.strafe);
    Vec3 travel = wish * ((wading() ? 2.8f : input.run ? 7.3f : 4.45f) * dt);
    auto slide = [&](Vec3 delta) {
        Vec3 next = feet_ + delta;
        float top = next.y;
        for (const Box &b : scene.collision)
            if (inside(scene, next, b))
                top = std::max(top, b.hi.y);
        if (top > next.y && (!grounded_ || top - next.y > stepHeight))
            return;
        next.y = top;
        for (const Box &b : scene.collision)
            if (inside(scene, next, b))
                return;
        feet_ = next;
    };
    slide({travel.x, 0, 0});
    slide({0, 0, travel.z});
    float stepped = feet_.y - startY;
    if (input.jump && grounded_) {
        vertical_ = wading() ? 6.0f : 6.8f;
        grounded_ = false;
    }
    vertical_ = std::max(vertical_ - 18.f * dt, -20.f);
    float y = feet_.y + vertical_ * dt;
    grounded_ = false;
    for (const Box &b : scene.collision) {
        if (!footprint(scene, feet_, b))
            continue;
        if (vertical_ <= 0 && feet_.y >= b.hi.y - tolerance && y <= b.hi.y + tolerance) {
            y = b.hi.y;
            grounded_ = true;
        } else if (vertical_ > 0 && feet_.y + height <= b.lo.y + tolerance && y + height >= b.lo.y) {
            y = b.lo.y - height;
            vertical_ = 0;
        }
    }
    if (startedGrounded && !input.jump && !grounded_ && vertical_ <= 0) {
        float support = feet_.y - stepHeight - tolerance;
        for (const Box &b : scene.collision)
            if (footprint(scene, feet_, b) && b.hi.y <= feet_.y + tolerance && b.hi.y >= support) {
                support = b.hi.y;
                grounded_ = true;
            }
        if (grounded_) {
            stepped += support - feet_.y;
            y = support;
        }
    }
    // Only step corrections are eased; gravity and the collision hull stay authoritative.
    stairOffset_ = std::clamp((stairOffset_ - stepped) * std::exp(-dt * 13.f), -.55f, .55f);
    if (std::abs(stairOffset_) < .0001f)
        stairOffset_ = 0;
    feet_.y = y;
    if (grounded_)
        vertical_ = 0;
}
CameraView Player::view(float aspect, float alpha) const {
    Vec3 f{std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_), -std::cos(yaw_) * std::cos(pitch_)};
    Vec3 r = normalize(cross(f, {0, 1, 0}));
    constexpr float tanHalf = .665f;
    Vec3 eyeBase =
        previousEyeBase_ + (feet_ + Vec3{0, stairOffset_, 0} - previousEyeBase_) * std::clamp(alpha, 0.f, 1.f);
    return {eyeBase + Vec3{0, 1.54f, 0}, f, r * (tanHalf * aspect), cross(r, f) * tanHalf};
}
