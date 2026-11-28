#include "Player.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

constexpr float radius = .26f, height = 1.65f, stepHeight = .25f, tolerance = .0002f;
constexpr float kMouseSensitivity = .00205f, kMaxPitch = 1.48f; // radians per count, radians
constexpr float kGravity = 18.f, kTerminalSpeed = 20.f, kJumpSpeed = 6.8f, kWetJumpSpeed = 6.0f;

// True if the player's cylinder at `p` overlaps `b` in plan. Actor boxes are tested against the
// actual shape of the actor: a ball, or a box turned about the vertical axis.
bool footprint(const Scene &scene, Vec3 p, const Box &b) {
    if (p.x + radius <= b.lo.x || p.x - radius >= b.hi.x || p.z + radius <= b.lo.z || p.z - radius >= b.hi.z)
        return false;
    const auto index = static_cast<std::size_t>(&b - scene.collision.data());
    if (index < scene.firstActorBox)
        return true;
    const std::size_t actor = index - scene.firstActorBox;
    const ActorPose &pose = scene.actorPoses[actor];
    const ActorSpec &spec = actorSpecs()[actor];
    const Promzona::Vec2 delta{p.x - pose.p.x, p.z - pose.p.z};
    if (spec.ball)
        return delta.length2() < (radius + spec.half.x) * (radius + spec.half.x);
    const Promzona::Vec2 local = Promzona::rotate(delta, -pose.yaw);
    const double dx = std::max(0., std::abs(local.x) - spec.half.x), dz = std::max(0., std::abs(local.z) - spec.half.z);
    return dx * dx + dz * dz < radius * radius;
}

bool inside(const Scene &scene, Vec3 p, const Box &b) {
    return footprint(scene, p, b) && p.y + height > b.lo.y + tolerance && p.y < b.hi.y - tolerance;
}

} // namespace

void Player::look(float dx, float dy) {
    yaw_ = std::remainder(yaw_ + dx * kMouseSensitivity, 2.f * std::numbers::pi_v<float>);
    pitch_ = std::clamp(pitch_ - dy * kMouseSensitivity, -kMaxPitch, kMaxPitch);
}

bool Player::wading() const {
    return feet_.y < gpu::kWaterY - .03f && std::abs(feet_.x) < gpu::kPoolHalfX && std::abs(feet_.z) < gpu::kPoolHalfZ;
}

void Player::move(const Scene &scene, Movement input, float dt) {
    previousEyeBase_ = feet_ + Vec3{0, stairOffset_, 0};
    const float startY = feet_.y;
    const bool startedGrounded = grounded_;
    const Vec3 forward{std::sin(yaw_), 0, -std::cos(yaw_)}, right{std::cos(yaw_), 0, std::sin(yaw_)};
    const Vec3 wish = normalize(forward * input.advance + right * input.strafe);
    const Vec3 travel = wish * ((wading() ? kWadeSpeed : input.run ? kRunSpeed : kWalkSpeed) * dt);

    // Only the boxes around the current room are tested.
    const auto &nearby = scene.solids[room_at(feet_)];
    // Attach by walking into the foot or walking over the lip. Once attached, looking around
    // and releasing the keys leave the player on the rung; reversing the key retraces the climb.
    for (const Vec3 bottom : scene.ladderFeet) {
        constexpr float climbSpeed = 2.8f, heightAboveFloor = 3.16f;
        auto d = feet_ - bottom;
        if (std::abs(d.x) > .52f || std::abs(d.z) > .91f || d.y < -.08f || d.y > heightAboveFloor + .09f)
            continue;
        if (!ladderDirection_) {
            if (input.advance == 0)
                continue;
            bool enterBelow = d.y < .32f && std::abs(d.z) < .64f && wish.z < -.25f;
            bool enterAbove = d.y > heightAboveFloor - .26f && wish.z > .25f;
            if (!enterBelow && !enterAbove)
                continue;
            ladderDirection_ = (input.advance > 0 ? 1 : -1) * (enterAbove ? -1 : 1);
        }
        float climb = float((input.advance > 0) - (input.advance < 0)) * ladderDirection_;
        feet_.z = bottom.z + .10f;
        feet_.y = std::clamp(feet_.y + climb * dt * climbSpeed, bottom.y, bottom.y + heightAboveFloor);
        if (climb > 0 && feet_.y >= bottom.y + heightAboveFloor - .01f) {
            feet_.z = bottom.z - .79f;
            ladderDirection_ = 0;
        }
        if (climb < 0 && feet_.y <= bottom.y + .02f) {
            feet_.z = bottom.z + .92f;
            ladderDirection_ = 0;
        }
        vertical_ = 0;
        grounded_ = true;
        return;
    }
    ladderDirection_ = 0;

    // Moves along one axis unless something is in the way; low obstacles are stepped onto.
    const auto slide = [&](const Vec3 delta) {
        Vec3 next = feet_ + delta;
        float top = next.y;

        for (const unsigned long long i : nearby) {
            if (const auto &b = scene.collision[i]; inside(scene, next, b)) {
                top = std::max(top, b.hi.y);
            }
        }

        if (top > next.y && (!grounded_ || top - next.y > stepHeight))
            return;
        next.y = top;

        for (const unsigned long long i : nearby) {
            if (inside(scene, next, scene.collision[i])) {
                return;
            }
        }

        feet_ = next;
    };

    slide({travel.x, 0, 0});
    slide({0, 0, travel.z});
    float stepped = feet_.y - startY;

    if (input.jump && grounded_) {
        vertical_ = wading() ? kWetJumpSpeed : kJumpSpeed;
        grounded_ = false;
    }

    vertical_ = std::max(vertical_ - kGravity * dt, -kTerminalSpeed);
    float y = feet_.y + vertical_ * dt;
    grounded_ = false;

    for (const unsigned long long i : nearby) {
        const Box &b = scene.collision[i];

        if (!footprint(scene, feet_, b))
            continue;

        if (vertical_ <= 0 && feet_.y >= b.hi.y - tolerance && y <= b.hi.y + tolerance) 
        {
            y = b.hi.y; // landed
            grounded_ = true;
        } 
        else if (vertical_ > 0 && feet_.y + height <= b.lo.y + tolerance && y + height >= b.lo.y)
        {
            y = b.lo.y - height; // bumped the head
            vertical_ = 0;
        }
    }

    // Walking off a low edge keeps the feet on the ground instead of starting a fall.
    if (startedGrounded && !input.jump && !grounded_ && vertical_ <= 0) {
        float support = feet_.y - stepHeight - tolerance;
        for (auto i : nearby) {
            const auto &b = scene.collision[i];
            if (footprint(scene, feet_, b) && b.hi.y <= feet_.y + tolerance && b.hi.y >= support) {
                support = b.hi.y;
                grounded_ = true;
            }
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
    const Vec3 f {
        .x = std::sin(yaw_) * std::cos(pitch_), 
        .y = std::sin(pitch_), 
        .z = -std::cos(yaw_) * std::cos(pitch_)
    };

    const Vec3 r = normalize(cross(f, {
        .x = 0, 
        .y = 1, 
        .z = 0
    }));

    const Vec3 eye_base = previousEyeBase_ + (feet_ + Vec3{
        .x = 0, 
        .y = stairOffset_, 
        .z = 0
    } - previousEyeBase_) * std::clamp(alpha, 0.f, 1.f);

    return {
        .eye = eye_base + Vec3{
            .x = 0, 
            .y = k_eye_height,
            .z = 0
        }, 
        .forward = f, 
        .right = r * (k_tan_half_fov * aspect), 
        .up = cross(r, f) * k_tan_half_fov
    };
}
