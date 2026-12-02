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
    hit.reflectivity = instance.albedo.a;
    hit.glow = 0.0;
    hit.lift = vec3(0.0);
    hit.materialOffset = instance.geometry.w != 0u ? gl_ObjectToWorldEXT[3] : vec3(0.0);
    if (instance.skin.y != 0u) {
        // A model has few triangles and is meant to look round. Light and shadow are worked out from a point
        // lifted off the flat triangle towards the surface that its vertex normals describe; otherwise every
        // triangle that the smooth normal calls lit but that faces away from the lamp shades itself, and the
        // edge of the shadow shows the polygons.
        vec3 onFace = p0 * w.x + p1 * w.y + p2 * w.z;
        vec3 lift = vec3(0.0);
        for (int k = 0; k < 3; k++) {
            vec3 normal = normalize(vertexVector(triangle[k], 3u));
            vec3 from = onFace - (k == 0 ? p0 : k == 1 ? p1 : p2);
            lift += w[k] * (from - min(0.0, dot(from, normal)) * normal);
        }
        hit.lift = mat3(gl_ObjectToWorldEXT) * lift;
        // The rim catches a little light of its own, so that a dark figure stands out from a dark wall.
        float rim = 1.0 - abs(dot(n, dir));
        hit.glow = kRimGlow * rim * rim * rim;
        vec2 corner[3];
        vec2 uv = vec2(0.0);
        for (int k = 0; k < 3; k++) {
            uint i = triangle[k] * kVertexStride + 6u;
            corner[k] = vec2(vertexData[i], vertexData[i + 1u]);
            uv += w[k] * corner[k];
        }
        // The skin was refined when the model was loaded (Skin.cpp): blend the four texels around the point.
        // The top byte of a texel holds a height in seven bits and, in the eighth, whether the paint glows.
        vec2 size = vec2(instance.skin.yz);
        vec2 at = clamp(uv, 0.0, 1.0) * size - 0.5;
        ivec2 base = ivec2(floor(at));
        vec2 f = at - vec2(base);
        vec3 colour = vec3(0.0);
        float height[4];
        for (int k = 0; k < 4; k++) {
            ivec2 q = clamp(base + ivec2(k & 1, k >> 1), ivec2(0), ivec2(instance.skin.yz) - 1);
            uint texel = texels[instance.skin.x + uint(q.y) * instance.skin.y + uint(q.x)];
            float share = ((k & 1) != 0 ? f.x : 1.0 - f.x) * ((k >> 1) != 0 ? f.y : 1.0 - f.y);
            colour += share * pow(vec3(texel & 255u, (texel >> 8) & 255u, (texel >> 16) & 255u) / 255.0, vec3(2.2));
            height[k] = float((texel >> 24) & 127u) / 127.0;
            hit.glow += share * float(texel >> 31);
        }
        hit.albedo *= colour;
        // Brighter paint is smoother: a little more of a highlight on metal and wet skin than on cloth.
        hit.reflectivity = 0.02 + 0.055 * smoothstep(0.02, 0.5, dot(colour, vec3(0.2126, 0.7152, 0.0722)));

        // Relief: tilt the normal against the slope of the height, which needs to know how the skin lies
        // on the triangle.
        vec2 d1 = corner[1] - corner[0], d2 = corner[2] - corner[0];
        float det = d1.x * d2.y - d1.y * d2.x;
        if (abs(det) > 1e-10) {
            mat3 world = mat3(gl_ObjectToWorldEXT);
            vec3 along = world * ((p1 - p0) * d2.y - (p2 - p0) * d1.y) / det;  // metres per unit of u
            vec3 across = world * ((p2 - p0) * d1.x - (p1 - p0) * d2.x) / det; // metres per unit of v
            vec2 slope = vec2(mix(height[1] - height[0], height[3] - height[2], f.y),
                              mix(height[2] - height[0], height[3] - height[1], f.x)) * size;
            const float relief = 0.012; // metres between the darkest and the brightest paint
            vec3 gradient = relief * (along * slope.x / max(dot(along, along), 1e-8) +
                                      across * slope.y / max(dot(across, across), 1e-8));
            gradient *= min(1.0, 1.3 / max(length(gradient), 1e-6));
            vec3 tilted = normalize(hit.normal - gradient);
            if (dot(tilted, dir) < 0.0) hit.normal = tilted;
        }
    }
    hit.material = instance.geometry.x;
    hit.frontFace = front ? 1u : 0u;
}
