#pragma once
// Vertex-animated models in the Quake MDL format (version 6), as LibreQuake ships them.

#include "Scene.h"

#include <filesystem>
#include <vector>

struct Model {
    // One mesh per key frame, in metres: X forward, Y up. Every frame has the same triangles in the same order.
    std::vector<Mesh> frames;
    // The first skin, row by row from the top, 0xAABBGGRR in sRGB.
    std::vector<std::uint32_t> texels;
    std::uint32_t width{}, height{};
};

// Where the origin of a model lies: a monster's 24 units above its feet, a weapon's in the eye of its bearer.
enum class Stance { Standing, Held };

// Reads `file`; its skin is coloured through the 256-colour `palette` (768 bytes of RGB). A standing model is
// moved up to put its feet on Y = 0.
[[nodiscard]] Model loadModel(const std::filesystem::path &file, const std::filesystem::path &palette, Stance stance);
