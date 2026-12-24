#pragma once
// Where the garrison can walk: a grid over the base with the heights at which somebody can stand in every cell,
// and the shortest way across it.

#include "core/Vec3.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

struct Scene;

class Navigation {
  public:
    // Reads the static obstacles of `scene`. Doors count as open: they open for whoever walks up to them.
    explicit Navigation(const Scene &scene);

    // Way points for the feet from `from` to `to`, the start left out; empty if there is no way.
    [[nodiscard]] std::vector<Vec3> route(Vec3 from, Vec3 to, float radius = 0) const;
    // Patrols share a fixed amount of search work per physics tick. Retry an unfinished route next tick.
    void beginTick() const;
    [[nodiscard]] std::optional<std::vector<Vec3>> pursue(std::size_t id, Vec3 from, Vec3 to, float radius) const;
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
    [[nodiscard]] int cellAt(float x, float z) const;
    [[nodiscard]] Node nodeAt(Vec3 feet, float reach, float radius = 0) const;
    // The node of the cell `dx`, `dz` away that can be stepped onto from `from`.
    [[nodiscard]] Node neighbour(Node from, int dx, int dz, float radius) const;
    [[nodiscard]] Vec3 centre(Node node) const;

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
    using Entry = std::pair<float, Node>;
    mutable std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open_;
    mutable Node start_{}, goal_{};
    mutable float radius_{};
    mutable std::optional<std::size_t> pursuing_;
    mutable bool requested_{};
    mutable int budget_{};

    bool beginSearch(Vec3 from, Vec3 to, float radius) const;
    [[nodiscard]] std::optional<std::vector<Vec3>> advanceSearch(int &budget) const;
};
