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
              kBindingDeck=9u;
CONSTANT uint kVertexStride=6u;
CONSTANT uint kConcrete=0u, kSteel=1u, kDeck=2u, kOxide=3u, kHazard=4u, kWater=5u,
              kEmitter=6u, kPaint=7u, kRelayA=8u, kRelayB=9u, kCore=10u, kCeramic=11u,
              kGlass=12u, kMirror=13u, kGateLamp=14u, kCoilLamp=18u, kReceiver=21u, kSkyWindow=22u,
              kPressureLamp=23u, kRadioLamp=27u, kOuterGate=31u, kCoolant=34u, kResonator=35u,
              kDockPlate=36u, kDawn=37u, kWingGate=38u, kWingTrim=39u, kWingSensor=40u, kBasinTile=41u,kInterlock=42u,kFilament=43u,kViewport=44u,kPulseLamp=45u,kDeckPlate=46u,kWoven=47u,kLabPanel=48u,kSpectrum=49u,kCircuitLamp=50u,kBeatLamp=51u,kCargoLamp=52u;
CONSTANT float kGlassIor=1.52f;
CONSTANT uint kReceiverLit=1u<<21;
CONSTANT uint kWaveX=144u, kWaveZ=416u;
CONSTANT float kPoolHalfX=6.0f, kPoolHalfZ=17.333333f, kWaterY=0.26f;
struct FrameConstants {
    vec4 eye, forward, right, up;
    vec4 effects;   // time, first visible lamp, current room, feedback / ending timer
    vec4 splash;    // x, z, strength, resonance phase
    uvec4 counters; // previous accumulated frames, frame index, simulation tick, end of visible lamp range
    uvec4 state;    // flags: PT / help / HUD off, puzzle bits, nearby terminal + 1, chart / workshop progress
};
CONSTANT uint kTextRowWords=18u; // a HUD text row holds 72 characters, four per uvec4
CONSTANT float kShaftSpot=-2.f; // moving light at the optical well strike point
struct DeckPacket {         // local map, ripples and HUD text; rewritten every frame
    vec4 nodes[16];         // map position, room number, 0 unseen / 1 visited / 2 solved / 3 current
    vec4 roomAxes[16];      // the two half-diagonals of each room outline
    vec4 links[16];         // door position, 0 locked / 1 unlocked / 2 open
    vec4 ripples[8];        // x, z, age, strength
    vec4 navigation;        // player position and heading on the map
    uvec4 route;            // unlocked doors (64 bits), rooms on the map, doors on the map
    uvec4 telemetry;        // beat, pressed floor plate + 1, spectral mixer filters
    uvec4 cargo;            // optical scan, accepted sample, left/right pan loads in kg
    vec4 shaftSpot;         // world-space beam strike and its active intensity
    uvec4 textLines[90];    // five rows of kTextRowWords
};
struct Lamp { vec4 position; vec4 energy; }; // centre/radius, linear RGB intensity
struct InstanceData { vec4 albedo; uvec4 geometry; };
#ifdef __cplusplus
}
#endif
#undef CONSTANT
#endif
