#pragma once
// Where the garrison can walk: a grid over the base with the heights at which somebody can stand in every cell,
// and the shortest way across it. The Rattle worker keeps the level that this belongs to.

#include "core/Vec3.h"

#include <array>
#include <cstdint>
#include <vector>

namespace rattle {
class Reader;
}

class Navigation {
  public:
    // Reads the grid of a level that the worker has built under this number. Doors count as open: they open for
    // whoever walks up to them.
    Navigation(unsigned id, rattle::Reader &from);
    // Lets the worker forget the level.
    ~Navigation();
    Navigation(const Navigation &) = delete;
    Navigation &operator=(const Navigation &) = delete;
    // A number for the next level.
    [[nodiscard]] static unsigned nextId();
    [[nodiscard]] unsigned id() const { return id_; }

    // Way points for the feet from `from` to `to`, the start left out; empty if there is no way.
    [[nodiscard]] std::vector<Vec3> route(Vec3 from, Vec3 to, float radius = 0) const;
    // True if the straight line from `a` to `b` can be walked.
    [[nodiscard]] bool walkable(Vec3 a, Vec3 b, float radius = 0) const;
    // The standing height nearest to `feet` in its cell, or `feet.y` if nobody can stand there.
    [[nodiscard]] float ground(Vec3 feet) const;

    // Which state of a level's enemies the worker has from its last reply. See Garrison::dispatch.
    struct Memory {
        unsigned state{};
        int level = -1;
    };
    mutable Memory memory;

  private:
    static constexpr float kCell = .4f;   // metres
    static constexpr float kStep = .45f;  // height that can be climbed from one cell to the next
    static constexpr int kLayers = 10;    // floors above one another in one cell
    static constexpr float kNone = -1e9f; // no floor in this layer

    using Node = std::int32_t; // cell * kLayers + layer, or negative for none
    [[nodiscard]] int cellAt(float x, float z) const;
    [[nodiscard]] Node nodeAt(Vec3 feet, float reach, float radius = 0) const;
    // The node of the cell `dx`, `dz` away that can be stepped onto from `from`.
    [[nodiscard]] Node neighbour(Node from, int dx, int dz, float radius) const;
    [[nodiscard]] Vec3 centre(Node node) const;

    unsigned id_;
    float x0_{}, z0_{};
    int nx_{}, nz_{};
    std::vector<std::array<float, kLayers>> heights_; // per cell, ascending
    // Horizontal clearance around each standing cell, in centimetres.
    std::vector<std::array<std::uint8_t, kLayers>> clearance_;
};
