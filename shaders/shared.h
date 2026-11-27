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
              kBindingIndices=4u, kBindingInstances=5u, kBindingWaves=6u, kBindingLamps=7u, kBindingGuide=8u;
CONSTANT uint kVertexStride=6u;
CONSTANT uint kConcrete=0u, kSteel=1u, kDeck=2u, kOxide=3u, kHazard=4u, kWater=5u,
              kEmitter=6u, kPaint=7u, kRelayA=8u, kRelayB=9u, kCore=10u, kCeramic=11u,
              kGlass=12u, kMirror=13u, kGateLamp=14u, kCoilLamp=18u, kReceiver=21u, kSkyWindow=22u,
              kPressureLamp=23u, kRadioLamp=27u, kOuterGate=31u, kCoolant=34u, kResonator=35u,
              kDockPlate=36u, kDawn=37u, kWingGate=38u, kWingTrim=39u, kWingSensor=40u, kBasinTile=41u,kInterlock=42u,kFilament=43u,kViewport=44u,kPulseLamp=45u,kDeckPlate=46u,kWoven=47u,kLabPanel=48u,kSpectrum=49u;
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
struct DeckPacket {
    vec4 nodes[16], roomAxes[16], links[16], ripples[8], navigation;
    uvec4 route;
    uvec4 telemetry;
    uvec4 textLines[72];
};
struct Lamp { vec4 position; vec4 energy; }; // centre/radius, linear RGB intensity
struct InstanceData { vec4 albedo; uvec4 geometry; };
#ifdef __cplusplus
}
#endif
#undef CONSTANT
#endif
