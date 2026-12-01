#version 460
#extension GL_EXT_ray_tracing : require
#extension GL_GOOGLE_include_directive : require

#include "common.glsl"

layout(location = 0) rayPayloadInEXT HitPayload hit;
hitAttributeEXT vec2 barycentrics;

layout(set = 0, binding = kBindingVertices, std430) readonly buffer Vertices { float vertexData[]; };
layout(set = 0, binding = kBindingIndices, std430) readonly buffer Indices { uint indexData[]; };
layout(set = 0, binding = kBindingInstances, std430) readonly buffer Instances { InstanceData instances[]; };
layout(set = 0, binding = kBindingSkins, std430) readonly buffer Skins { uint texels[]; };

// Three consecutive floats of a vertex: offset 0 = position, 3 = normal. The skin coordinates follow at 6.
vec3 vertexVector(uint vertex, uint offset) {
    uint i = vertex * kVertexStride + offset;
    return vec3(vertexData[i], vertexData[i + 1u], vertexData[i + 2u]);
}

void main() {
    InstanceData instance = instances[gl_InstanceCustomIndexEXT];
    uint first = instance.geometry.y + 3u * uint(gl_PrimitiveID);
    uvec3 triangle = uvec3(indexData[first], indexData[first + 1u], indexData[first + 2u]) + instance.geometry.z;
    vec3 w = vec3(1.0 - barycentrics.x - barycentrics.y, barycentrics);

    vec3 p0 = vertexVector(triangle.x, 0u);
    vec3 p1 = vertexVector(triangle.y, 0u);
    vec3 p2 = vertexVector(triangle.z, 0u);
    vec3 shading = vertexVector(triangle.x, 3u) * w.x + vertexVector(triangle.y, 3u) * w.y + vertexVector(triangle.z, 3u) * w.z;

    // Fans and the turbine are rotated instances; the inverse transpose also covers a scaled one.
    mat3 toWorld = transpose(mat3(gl_WorldToObjectEXT));
    shading = normalize(toWorld * shading);
    vec3 geometric = normalize(toWorld * cross(p1 - p0, p2 - p0));
    if (dot(geometric, shading) < 0.0) geometric = -geometric;  // outward, like the shading normal

    // Inside/outside comes from the flat triangle: near silhouettes the
    // interpolated normal can point the wrong way.
    vec3 dir = gl_WorldRayDirectionEXT;
    bool front = dot(geometric, dir) < 0.0;
    vec3 n = front ? shading : -shading;
    if (dot(n, dir) > 0.0) n = front ? geometric : -geometric;

    hit.normal = n;
    hit.t = gl_HitTEXT;
    hit.albedo = instance.albedo.rgb;
    if (instance.skin.y != 0u) {
        // The nearest texel, unfiltered, as the software renderers of the time drew it.
        vec2 uv = vec2(0.0);
        for (int k = 0; k < 3; k++) {
            uint i = triangle[k] * kVertexStride + 6u;
            uv += w[k] * vec2(vertexData[i], vertexData[i + 1u]);
        }
        uvec2 size = instance.skin.yz;
        uvec2 at = min(uvec2(clamp(uv, 0.0, 1.0) * vec2(size)), size - 1u);
        uint texel = texels[instance.skin.x + at.y * size.x + at.x];
        hit.albedo *= pow(vec3(texel & 255u, (texel >> 8) & 255u, (texel >> 16) & 255u) / 255.0, vec3(2.2));
    }
    hit.reflectivity = instance.albedo.a;
    hit.material = instance.geometry.x;
    hit.frontFace = front ? 1u : 0u;
}
