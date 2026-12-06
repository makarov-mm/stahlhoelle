#pragma once

// One-shot actions and relative mouse motion since the previous frame.
struct Input {
    float dx{}, dy{};
    bool audio{}, jump{}, path{}, help{}, hud{}, rate{}, reset{}, fire{}, use{};
    int weapon{};          // 1 to 8 if that key was pressed
    int step{};            // -1 for the up arrow, 1 for the down arrow
    int adjust{};          // -1 for the left arrow, 1 for the right arrow
    bool accept{}, back{}; // Enter; Esc
};

enum class HeldKey { Forward, Backward, Left, Right, Map, Fire, Walk };
struct PixelSize {
    unsigned width{}, height{};
};
