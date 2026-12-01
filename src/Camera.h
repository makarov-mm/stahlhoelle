#pragma once
#include "Vec3.h"

// `right` and `up` are scaled by the tangent of the half field of view, so a
// primary ray is forward + right * u + up * v for u, v in [-1, 1].
struct CameraView {
    Vec3 eye, forward, right, up;
};

inline constexpr float k_eye_height = 1.54f;   // above the feet
inline constexpr float k_tan_half_fov = .665f; // vertical
