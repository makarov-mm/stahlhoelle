#pragma once
#include "Vec3.h"

// `right` and `up` are scaled by the tangent of the half field of view, so a
// primary ray is forward + right * u + up * v for u, v in [-1, 1].
struct CameraView {
    Vec3 eye, forward, right, up;
};

inline constexpr float kEyeHeight = 1.54f;  // above the feet
inline constexpr float kTanHalfFov = .665f; // vertical
