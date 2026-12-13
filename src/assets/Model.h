#pragma once
// Vertex-animated models in the Quake MDL format (version 6), as LibreQuake ships them.

#include "world/Scene.h"

#include <filesystem>
#include <vector>

struct Model {
    // One mesh per key frame, in metres: X forward, Y up. Every frame has the same triangles in the same order.
    std::vector<Mesh> frames;
    // The first skin, row by row from the top: see refineSkin for the layout of a texel.
    std::vector<std::uint32_t> texels;
    std::uint32_t width{}, height{};
    float gain = 1.5f;
    float reflectivity = .04f;
};

// Where the origin of a model lies: a monster's 24 units above its feet, a weapon's in the eye of its bearer.
enum class Stance { Standing, Held };

// Reads `file`; its skin is coloured through the 256-colour `palette` (768 bytes of RGB). A standing model is
// moved up to put its feet on Y = 0. The skin is made `detail` times finer than in the file (see Skin.h), and
// each triangle is subdivided `subdivisions` times (`4^subdivisions` curved PN-triangles, watertight across seams);
// a model of 550 triangles or more gets one pass at most.
[[nodiscard]] Model loadModel(const std::filesystem::path &file, const std::filesystem::path &palette, Stance stance,
                              unsigned detail, unsigned frameLimit, int shirt = -1, unsigned subdivisions = 1);
