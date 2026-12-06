#pragma once
// Player preferences persisted to settings.cfg in the save folder, separate from campaign checkpoints.

#include "Camera.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <numbers>
#include <string>
#include <vector>

enum class Crosshair : std::uint32_t { Cross = 0, Dot = 1, Off = 2 };

struct Settings {
    int mouseSensitivity = 100; // 10 .. 300 (%)
    bool invertY = false;
    int fov = 100;              // 80 .. 120 (horizontal degrees on 16:9)
    int soundVolume = 100;      // 0 .. 100 (%)
    int musicVolume = 100;      // 0 .. 100 (%)
    bool fullscreen = true;
    bool vsync = true;
    bool pathTraced = false;
    int brightness = 100;       // 50 .. 150 (%)
    Crosshair crosshair = Crosshair::Cross;
    bool showFps = true;

    static constexpr int kRowCount = 13;
    static constexpr int kResetRow = 11;
    static constexpr int kBackRow = 12;

    void clamp();

    [[nodiscard]] float mouseScale() const { return static_cast<float>(mouseSensitivity) * .01f; }
    [[nodiscard]] float sfxGain() const { return static_cast<float>(soundVolume) * .01f; }
    [[nodiscard]] float musicGain() const { return static_cast<float>(musicVolume) * .01f; }

    // Preserves the exact default frustum at 100 degrees while scaling smoothly across 80 .. 120.
    [[nodiscard]] float tanHalfVerticalFov() const {
        if (fov == 100)
            return k_tan_half_fov;
        constexpr float degToHalfRad = std::numbers::pi_v<float> / 360.f;
        return k_tan_half_fov * std::tan(static_cast<float>(fov) * degToHalfRad) / std::tan(100.f * degToHalfRad);
    }

    // Adjusts row `row` by `delta` (-1 left, +1 right); `toggle` handles Enter on boolean/enum rows.
    // Returns true if any setting value changed.
    bool change(int row, int delta, bool toggle = false);

    // Formatted menu rows for the HUD shader, with `< VALUE >` framing on the active row.
    [[nodiscard]] std::vector<std::string> menuLines(int chosen) const;

    [[nodiscard]] static std::filesystem::path filePath(const std::filesystem::path &directory);
    bool load(const std::filesystem::path &directory);
    bool save(const std::filesystem::path &directory) const;

    bool operator==(const Settings &) const = default;
};
