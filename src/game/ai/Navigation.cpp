#include "game/ai/Navigation.h"

#include "world/Scene.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kClearanceRange = 1.f;
constexpr float kRadius = .25f;                 // of the walker
constexpr float kHeadroom = 1.7f, kKnee = .55f; // obstacles between these heights above the floor block the way
constexpr float kLowest = floorY - storeyPitch - 2.5f, kHighest = floorY + 2 * storeyPitch + 9.5f;
constexpr int kMaxExpansions = 600000;
constexpr int kExpansionsPerTick = 3000;

} // namespace

Navigation::Navigation(const Scene &scene) {
    float x1 = sectors[0].x1, z1 = sectors[0].z1;
    x0_ = sectors[0].x0;
    z0_ = sectors[0].z0;
    for (const Sector &s : sectors) {
        x0_ = std::min(x0_, s.x0);
        z0_ = std::min(z0_, s.z0);
        x1 = std::max(x1, s.x1);
        z1 = std::max(z1, s.z1);
    }
    if (scene.loadedLevel >= 0) {
        // Crop on the original cell lattice so an old checkpoint still samples the same floor.
        float left = x1, nearZ = z1, right = x0_, farZ = z0_;
        for (const auto &room : sectors) {
            if (room.level != scene.loadedLevel)
                continue;
            left = std::min(left, room.x0);
            right = std::max(right, room.x1);
            nearZ = std::min(nearZ, room.z0);
            farZ = std::max(farZ, room.z1);
        }
        constexpr float margin = 2.f;
        x0_ += kCell * std::floor(std::max(0.f, left - margin - x0_) / kCell);
        z0_ += kCell * std::floor(std::max(0.f, nearZ - margin - z0_) / kCell);
        x1 = std::min(x1, right + margin);
        z1 = std::min(z1, farZ + margin);
    }
    nx_ = static_cast<int>(std::ceil((x1 - x0_) / kCell));
    nz_ = static_cast<int>(std::ceil((z1 - z0_) / kCell));
    const auto cells = static_cast<std::size_t>(nx_) * static_cast<std::size_t>(nz_);
    std::array<float, kLayers> none;
    none.fill(kNone);
    heights_.assign(cells, none);
    clearance_.resize(cells);

    // Every cell gets the list of the boxes near it.
    std::vector<std::vector<std::uint32_t>> near(cells);
    for (std::size_t i = 0; i < scene.firstMovingBox; ++i) {
        if (std::ranges::find(scene.doorColliders, i) != scene.doorColliders.end())
            continue;
        const Box &b = scene.collision[i];
        const int ax = std::max(0, static_cast<int>((b.lo.x - kClearanceRange - x0_) / kCell)),
                  bx = std::min(nx_ - 1, static_cast<int>((b.hi.x + kClearanceRange - x0_) / kCell));
        const int az = std::max(0, static_cast<int>((b.lo.z - kClearanceRange - z0_) / kCell)),
                  bz = std::min(nz_ - 1, static_cast<int>((b.hi.z + kClearanceRange - z0_) / kCell));
        for (int z = az; z <= bz; ++z)
            for (int x = ax; x <= bx; ++x)
                near[static_cast<std::size_t>(z * nx_ + x)].push_back(static_cast<std::uint32_t>(i));
    }

    std::vector<float> floors;
    for (int z = 0; z < nz_; ++z)
        for (int x = 0; x < nx_; ++x) {
            const auto cell = static_cast<std::size_t>(z * nx_ + x);
            const float cx = x0_ + (float(x) + .5f) * kCell, cz = z0_ + (float(z) + .5f) * kCell;
            floors.clear();
            for (const std::uint32_t id : near[cell]) {
                // The top of a box under the middle of the cell is a floor if nothing stands on it.
                const Box &b = scene.collision[id];
                const float h = b.hi.y;
                if (cx < b.lo.x || cx > b.hi.x || cz < b.lo.z || cz > b.hi.z || h < kLowest || h > kHighest)
                    continue;
                if (currentLayout >= LayoutVersion::Storeys) {
                    const int r = sectorAt({cx, h + .25f, cz});
                    if (!sectors[r].contains(cx, cz) || h > sectors[r].roof - 1.f || h < sectors[r].base - 2.6f)
                        continue;
                }
                const bool blocked = std::ranges::any_of(near[cell], [&](std::uint32_t other) {
                    const Box &o = scene.collision[other];
                    return o.lo.x < cx + kRadius && o.hi.x > cx - kRadius && o.lo.z < cz + kRadius &&
                           o.hi.z > cz - kRadius && o.lo.y < h + kHeadroom && o.hi.y > h + kKnee;
                });
                if (!blocked && std::ranges::none_of(floors, [&](float f) { return std::abs(f - h) < .05f; }))
                    floors.push_back(h);
            }
            // Of floors within knee height of one another only the top one counts: the others lie under a low step.
            std::ranges::sort(floors);
            std::size_t layers = 0;
            for (std::size_t i = 0; i < floors.size() && layers < kLayers; ++i)
                if (i + 1 == floors.size() || floors[i + 1] > floors[i] + kKnee) {
                    const float h = floors[i];
                    float space = kClearanceRange;
                    for (auto id : near[cell]) {
                        const Box &box = scene.collision[id];
                        if (box.lo.y < h + kHeadroom && box.hi.y > h + kKnee)
                            space = std::min(space, std::max({box.lo.x - cx, cx - box.hi.x,
                                                            box.lo.z - cz, cz - box.hi.z, 0.f}));
                    }
                    clearance_[cell][layers] = static_cast<std::uint8_t>(space * 100);
                    heights_[cell][layers++] = h;
                }
        }
    cost_.resize(cells * kLayers);
    parent_.resize(cells * kLayers);
    mark_.assign(cells * kLayers, 0);
}

int Navigation::cellAt(float x, float z) const {
    const int ix = static_cast<int>(std::floor((x - x0_) / kCell)),
              iz = static_cast<int>(std::floor((z - z0_) / kCell));
    return ix < 0 || iz < 0 || ix >= nx_ || iz >= nz_ ? -1 : iz * nx_ + ix;
}

Vec3 Navigation::centre(Node node) const {
    const int cell = node / kLayers;
    return {x0_ + (float(cell % nx_) + .5f) * kCell, heights_[static_cast<std::size_t>(cell)][node % kLayers],
            z0_ + (float(cell / nx_) + .5f) * kCell};
}

Navigation::Node Navigation::nodeAt(Vec3 feet, float reach, float radius) const {
    // The floor nearest in height, in the cell of `feet` or, failing that, in one of the cells around it.
    Node best = -1;
    float bestGap = reach;
    for (const float dz : {0.f, -kCell, kCell})
        for (const float dx : {0.f, -kCell, kCell}) {
            const int cell = cellAt(feet.x + dx, feet.z + dz);
            if (cell < 0)
                continue;
            for (int layer = 0; layer < kLayers; ++layer) {
                const float h = heights_[static_cast<std::size_t>(cell)][layer];
                if (const float gap = std::abs(h - feet.y) + std::hypot(dx, dz); h != kNone && gap < bestGap &&
                    clearance_[cell][layer] >= radius * 100.f) {
                    bestGap = gap;
                    best = cell * kLayers + layer;
                }
            }
        }
    return best;
}

Navigation::Node Navigation::neighbour(Node from, int dx, int dz, float radius) const {
    const int cell = from / kLayers, x = cell % nx_ + dx, z = cell / nx_ + dz;
    if (x < 0 || z < 0 || x >= nx_ || z >= nz_)
        return -1;
    const float h = heights_[static_cast<std::size_t>(cell)][from % kLayers];
    const int next = z * nx_ + x;
    Node best = -1;
    float gap = kStep;
    for (int layer = 0; layer < kLayers; ++layer)
        if (const float other = heights_[static_cast<std::size_t>(next)][layer];
            other != kNone && std::abs(other - h) <= gap && clearance_[next][layer] >= radius * 100.f) {
            gap = std::abs(other - h);
            best = next * kLayers + layer;
        }
    return best;
}

float Navigation::ground(Vec3 feet) const {
    const Node node = nodeAt(feet, 1.f);
    return node < 0 ? feet.y : centre(node).y;
}

bool Navigation::walkable(Vec3 a, Vec3 b, float radius) const {
    Node at = nodeAt(a, 1.f, radius);
    const float span = std::hypot(b.x - a.x, b.z - a.z);
    const int samples = static_cast<int>(span / (kCell * .5f)) + 1;
    for (int i = 1; i <= samples && at >= 0; ++i) {
        const Vec3 p = a + (b - a) * (float(i) / float(samples));
        const int cell = cellAt(p.x, p.z), here = at / kLayers;
        if (cell == here)
            continue;
        if (cell < 0)
            return false;
        // Diagonal steps must not cut the corner of an obstacle.
        const int dx = cell % nx_ - here % nx_, dz = cell / nx_ - here / nx_;
        if (std::abs(dx) > 1 || std::abs(dz) > 1 ||
            (dx && dz && (neighbour(at, dx, 0, radius) < 0 || neighbour(at, 0, dz, radius) < 0)))
            return false;
        at = neighbour(at, dx, dz, radius);
    }
    return at >= 0 && at / kLayers == cellAt(b.x, b.z) && std::abs(centre(at).y - b.y) <= kStep + .05f;
}

std::vector<Vec3> Navigation::route(Vec3 from, Vec3 to, float radius) const {
    pursuing_.reset();
    if (!beginSearch(from, to, radius))
        return {};
    int budget = kMaxExpansions;
    return advanceSearch(budget).value_or(std::vector<Vec3>{});
}

void Navigation::beginTick() const {
    budget_ = kExpansionsPerTick;
    if (!std::exchange(requested_, false))
        pursuing_.reset();
}

std::optional<std::vector<Vec3>> Navigation::pursue(std::size_t id, Vec3 from, Vec3 to, float radius) const {
    if (pursuing_ && *pursuing_ != id)
        return std::nullopt;
    if (!pursuing_ && !beginSearch(from, to, radius))
        return std::vector<Vec3>{};
    auto path = advanceSearch(budget_);
    requested_ = !path;
    if (path)
        pursuing_.reset();
    else
        pursuing_ = id;
    return path;
}

bool Navigation::beginSearch(Vec3 from, Vec3 to, float radius) const {
    start_ = nodeAt(from, 1.5f, radius);
    goal_ = nodeAt(to, 1.5f, radius);
    if (start_ < 0 || goal_ < 0)
        return false;
    radius_ = radius;
    if (++search_ == 0) {
        std::ranges::fill(mark_, 0u);
        ++search_;
    }
    open_ = {};
    mark_[start_] = search_;
    cost_[start_] = 0;
    open_.emplace(0.f, start_);
    return true;
}

std::optional<std::vector<Vec3>> Navigation::advanceSearch(int &budget) const {
    const auto start = start_, goal = goal_;
    const float radius = radius_;
    const Vec3 target = centre(goal);
    const auto estimate = [&](Node node) {
        const Vec3 d = centre(node) - target;
        const float ax = std::abs(d.x), az = std::abs(d.z);
        return std::max(ax, az) + .41421f * std::min(ax, az);
    };
    const auto visit = [&](Node node, Node parent, float cost) {
        const auto i = static_cast<std::size_t>(node);
        if (mark_[i] == search_ && cost_[i] <= cost)
            return;
        mark_[i] = search_;
        cost_[i] = cost;
        parent_[i] = parent;
        open_.emplace(cost + estimate(node), node);
    };
    while (!open_.empty() && budget > 0) {
        --budget;
        const auto [priority, node] = open_.top();
        open_.pop();
        const float cost = cost_[static_cast<std::size_t>(node)];
        if (priority > cost + estimate(node) + .001f)
            continue; // a cheaper way to this node was found after it was queued
        if (node == goal) {
            std::vector<Vec3> way;
            for (Node at = goal; at != start; at = parent_[static_cast<std::size_t>(at)])
                way.push_back(centre(at));
            std::ranges::reverse(way);
            return way;
        }
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) {
                if (!dx && !dz)
                    continue;
                if (dx && dz && (neighbour(node, dx, 0, radius) < 0 || neighbour(node, 0, dz, radius) < 0))
                    continue;
                if (const Node next = neighbour(node, dx, dz, radius); next >= 0)
                    visit(next, node, cost + kCell * (dx && dz ? 1.41421f : 1.f));
            }
    }
    if (!open_.empty())
        return std::nullopt;
    return std::vector<Vec3>{};
}
