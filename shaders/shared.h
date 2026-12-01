#ifndef UNDERTOW_SHARED_H
#define UNDERTOW_SHARED_H
#ifdef __cplusplus
#include <cstdint>
namespace gpu {
using uint = std::uint32_t;
struct vec4 { float x,y,z,w; };
struct uvec4 { uint x,y,z,w; };
#define CONSTANT inline constexpr
#else
#define CONSTANT const
#endif
CONSTANT uint kBindingScene=0u, kBindingOutput=1u, kBindingAccumulation=2u, kBindingVertices=3u,
              kBindingIndices=4u, kBindingInstances=5u, kBindingWaves=6u, kBindingLamps=7u, kBindingGuide=8u,
              kBindingHud=9u, kBindingSkins=10u;
CONSTANT uint kVertexStride=8u; // position, normal, skin coordinates
CONSTANT uint kConcrete=0u, kSteel=1u, kDeck=2u, kOxide=3u, kHazard=4u, kWater=5u, kEmitter=6u, kPaint=7u,
              kCeramic=8u, kGlass=9u, kMirror=10u, kInterlock=11u, kPlanet=12u, kDawn=13u, kStarfield=14u,
              kCoolant=15u, kBasinTile=16u, kPanel=17u;
CONSTANT float kGlassIor=1.52f;
CONSTANT uint kWaveX=144u, kWaveZ=416u;
CONSTANT float kPoolHalfX=6.0f, kPoolHalfZ=17.333333f, kWaterY=0.26f;
struct FrameConstants {
    vec4 eye, forward, right, up;
    vec4 effects;   // time, first visible lamp, current room, 1 right after the player was hit fading to 0
    vec4 splash;    // x, z and strength of a new ripple in the intake pool
    uvec4 counters; // previous accumulated frames, frame index, simulation tick, end of visible lamp range
    uvec4 state;    // flags: PT / help / HUD off, doors in motion or open, doors locked (one bit each), unused
};
CONSTANT uint kMapRooms=12u, kMapDoors=12u;
CONSTANT uint kTextRows=15u, kTextRowWords=12u; // a HUD text row holds 48 characters, four per uvec4
CONSTANT uint kStatusRow=12u, kMessageRow=13u, kBannerRow=14u;
CONSTANT uint kFlashes=8u;
struct Lamp { vec4 position; vec4 energy; }; // centre/radius, linear RGB intensity and a flicker seed (0: steady)
struct HudPacket {              // local map, ripples and HUD text; rewritten every frame
    vec4 nodes[kMapRooms];      // centre and half extents on the map, in HUD pixels
    vec4 visits[kMapRooms];     // x: 0 unseen / 1 visited / 2 current
    vec4 links[kMapDoors];      // door position, 0 closed / 1 open
    vec4 ripples[8];            // x, z, age, strength
    vec4 navigation;            // player position and heading on the map
    uvec4 counts;               // rooms on the map, doors on the map, flashes, characters of the message
    Lamp flashes[kFlashes];     // short-lived lights
    uvec4 text[kTextRows*kTextRowWords];
};
struct InstanceData {
    vec4 albedo;
    uvec4 geometry; // material, first index, first vertex
    uvec4 skin;     // first texel, width, height; no skin if the width is zero
};
#ifdef __cplusplus
}
#endif
#undef CONSTANT
#endif
