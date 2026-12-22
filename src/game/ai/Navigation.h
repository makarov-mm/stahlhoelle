#pragma once
// Where the garrison can walk: a grid over the base with the heights at which somebody can stand in every cell,
// and the shortest way across it.

#include "core/Vec3.h"

#include <array>
#include <cstdint>
#include <vector>

struct Scene;

class Navigation {
  public:
    // Reads the static obstacles of `scene`. Doors count as open: they open for whoever walks up to them.
    explicit Navigation(const Scene &scene);

    // Way points for the feet from `from` to `to`, the start left out; empty if there is no way.
    [[nodiscard]] std::vector<Vec3> route(Vec3 from, Vec3 to, float radius = 0) const;
    // True if the straight line from `a` to `b` can be walked.
    [[nodiscard]] bool walkable(Vec3 a, Vec3 b, float radius = 0) const;
    // The standing height nearest to `feet` in its cell, or `feet.y` if nobody can stand there.
    [[nodiscard]] float ground(Vec3 feet) const;

  private:
    static constexpr float kCell = .4f;   // metres
    static constexpr float kStep = .45f;  // height that can be climbed from one cell to the next
    static constexpr int kLayers = 10;    // floors above one another in one cell
    static constexpr float kNone = -1e9f; // no floor in this layer

    using Node = std::int32_t; // cell * kLayers + layer, or negative for none
    static unsigned nextId();
    // The grid and the ways, once in C++ and once by the Rattle worker.
    void build(const Scene &scene);
    void survey(const Scene &scene);
    [[nodiscard]] std::vector<Vec3> search(Vec3 from, Vec3 to, float radius) const;
    [[nodiscard]] std::vector<Vec3> ask(Vec3 from, Vec3 to, float radius) const;
    void send() const; // gives the worker this grid again if it has another one by now
    [[nodiscard]] int cellAt(float x, float z) const;
    [[nodiscard]] Node nodeAt(Vec3 feet, float reach, float radius = 0) const;
    // The node of the cell `dx`, `dz` away that can be stepped onto from `from`.
    [[nodiscard]] Node neighbour(Node from, int dx, int dz, float radius) const;
    [[nodiscard]] Vec3 centre(Node node) const;

    unsigned id_ = nextId(); // Copies share it, since a grid never changes.
    float x0_{}, z0_{};
    int nx_{}, nz_{};
    std::vector<std::array<float, kLayers>> heights_; // per cell, ascending
    // Horizontal clearance around each standing cell, in centimetres.
    std::vector<std::array<std::uint8_t, kLayers>> clearance_;
    // Scratch of the search; a mark equal to the current search number says the entry is in use.
    mutable std::vector<float> cost_;
    mutable std::vector<Node> parent_;
    mutable std::vector<std::uint32_t> mark_;
    mutable std::uint32_t search_{};
};
