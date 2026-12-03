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

// Bits of FrameState::flags; the shaders read them as FrameConstants::state.x.
inline constexpr std::uint32_t kPathTraced = 1u << 0, kHelpShown = 1u << 1, kHudHidden = 1u << 2,
                               kMapOverview = 1u << 3;

enum class Screen { Game, Menu, About, Ending }; // the shader lays the last two out alike

// Everything about the game that one frame depends on.
struct FrameState {
    float time{};       // animation clock, seconds; stands still while a path-traced image converges
    float rotorAngle{}; // turbine
    int room{};         // sector of the camera
    std::array<float, doorCapacity> lift{};
    DoorSet openDoors{};         // Station::openDoors
    SectorSet visited{};         // Station::visited
    DoorSet lockedDoors{};       // Station::lockedDoors
    unsigned revision{};         // Scene::revision
    int framesPerSecond{};       // shown beside the mode; 0 to leave it out
    float hurt{};                // 1 right after a hit, fading to 0
    int health{}, armour{}, ammunition{};
    // Each weapon: 0 not owned, 1 out of rounds, 2 ready, 3 in hand; and the rounds left for it.
    std::array<int, gpu::kWeapons> arsenal{}, rounds{};
    bool portalReady{};
    bool dead{}; // the picture goes dark because the player has died
    std::string ammoName, weaponName;
    std::string matchStatus;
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
    std::uint32_t waveSteps{}; // water simulation steps to run before this frame
};

[[nodiscard]] gpu::HudPacket hudPacket(const CameraView &view, const FrameState &state, const Scene &scene);
