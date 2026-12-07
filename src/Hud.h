#pragma once
// What the overlay shows in one frame, and how it is packed for the display shader.

#include "../shaders/shared.h"
#include "Camera.h"
#include "Level.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct Scene;

// Bits of FrameState::flags; the shaders read them as FrameConstants::state.x. kComputeBvh is read by the host only:
// it selects the software BVH compute tracer even where hardware ray tracing is available.
inline constexpr std::uint32_t kPathTraced = 1u << 0, kHelpShown = 1u << 1, kHudHidden = 1u << 2, kMapOverview = 1u << 3,
                               kComputeBvh = 1u << 4, kPhotoBodyShown = 1u << 5, kPhotoHideSelf = 1u << 6,
                               kPhotoHud = 1u << 7;

enum class Screen { Game, Menu, About, Ending, Settings };

// Everything about the game that one frame depends on.
struct FrameState {
    float time{}; // animation clock, seconds; stands still while a path-traced image converges
    float rotor_angle{}; // turbine
    int room{}; // sector of the camera
    std::array<float, doorCapacity> lift{};
    DoorSet open_doors{}; // Station::openDoors
    SectorSet visited{}; // Station::visited
    DoorSet locked_doors{}; // Station::lockedDoors
    unsigned revision{}; // Scene::revision
    int frames_per_second{}; // shown beside the mode; 0 to leave it out
    float hurt{}; // 1 right after a hit, fading to 0
    float hurt_x{}, hurt_y{}; // screen-space direction toward damage origin; (0,0) when nondirectional
    float dof_aperture{}; // thin-lens aperture radius in metres; 0 disables depth of field
    float dof_focus = 5.f; // focal plane distance in metres
    std::uint32_t photo_samples{}; // accumulated samples per pixel shown in Photo Mode
    std::string photo_lens; // FOV, aperture and focus readout in Photo Mode
    int health{}, armour{}, ammunition{};
    // Each weapon: 0 not owned, 1 out of rounds, 2 ready, 3 in hand; and the rounds left for it.
    std::array<int, gpu::kWeapons> arsenal{}, rounds{};
    bool portal_ready{};
    bool dead{}; // the picture goes dark because the player has died
    std::string ammo_name, weapon_name;
    std::string match_status;
    std::string message; // a notice below the top of the picture
    // The end of the level: how dark the picture has gone (0 .. 1) and what is written across it.
    float fade{};
    std::string banner, summary, prompt;
    // The menu, or the page about the game: its lines, and the one that is chosen.
    Screen screen = Screen::Game;
    std::vector<std::string> lines;
    int chosen{};
    gpu::vec4 splash{}; // x, z and strength of a new ripple in the intake channel
    std::uint32_t flags{};
    std::uint32_t brightness = 100;  // exposure percentage (50 .. 150)
    std::uint32_t crosshair = 0;     // 0 cross, 1 dot, 2 off
    std::uint32_t aa_mode = 2;       // 0 off, 1 fxaa, 2 taa / temporal upscaling
    std::uint32_t render_scale = 100; // 50, 58, 67 or 100 (%)
    std::uint32_t wave_steps{}; // water simulation steps to run before this frame
};

[[nodiscard]] gpu::HudPacket hud_packet(const CameraView &view, const FrameState &state, const Scene &scene);
