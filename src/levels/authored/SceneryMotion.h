#pragma once
#include "world/Scene.h"

namespace scenery {
inline constexpr Vec3 signal[]{{-.69f, 2.07f, -1}, {-.43f, 2.07f, -1}, {-.36f, 2.23f, -1},
                               {-.29f, 1.97f, -1}, {-.22f, 2.07f, -1}, {1.4f, 2.07f, -1}};
inline constexpr int sparkCount = 64;
inline constexpr Vec3 panHook{2.36f, .308f, 0};

Placement specimen(float t, Vec3, float phase);
Placement bubble(float t, Vec3, float phase);
Placement trace(float t, Vec3, float);
Placement watch(float, Vec3 viewer, float);
Placement spark(float t, Vec3, float phase);
Placement balance(float t, Vec3, float);
Placement pan(float t, Vec3, float side);
Placement snow(float t, Vec3, float phase);
Placement drift(float t, Vec3, float);
Placement beat(float t, Vec3, float);
Placement cinder(float t, Vec3, float phase);
Placement tentacle(float t, Vec3, float phase);
Placement foam(float t, Vec3, float phase);
Placement skull(float t, Vec3, float);
Placement flame(float t, Vec3, float phase);
Placement crown(float t, Vec3, float);
} // namespace scenery
