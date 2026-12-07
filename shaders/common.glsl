// Declarations shared by all ray-tracing stages.

#ifndef COMMON_GLSL
#define COMMON_GLSL

#include "shared.h"

// Payload of the primary/bounce rays (location 0).
struct HitPayload {
    vec3 normal;        // shading normal, facing the incoming ray
    float t;            // hit distance; negative on a miss
    vec3 albedo;
    float reflectivity;
    uint material;      // kMaterial*
    uint frontFace;     // 1 if the ray hit the outer surface, 0 from inside
    float glow;         // share of the albedo that the surface gives off by itself (skins only)
    vec3 materialOffset; // translation since the moving deck was built
    vec3 lift;          // from the flat triangle to the rounded surface it stands for (skins only)
    uint motionTag;     // 0 static world, 1 camera-locked weapon, 2 dynamic actor/door/lift
};

#endif // COMMON_GLSL
