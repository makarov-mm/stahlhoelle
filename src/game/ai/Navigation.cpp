// The Rattle worker builds the grid and finds the ways. The game has a copy for the short checks along a straight line.
#include "game/ai/Navigation.h"
#include "platform/RattleLink.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <stdexcept>

unsigned Navigation::nextId() {
    static std::atomic<unsigned> last{};
    return ++last;
}

Navigation::Navigation(unsigned id, rattle::Reader &from) : id_(id) {
    from(x0_, z0_);
    nx_ = static_cast<int>(from.below(1 << 15));
    nz_ = static_cast<int>(from.below(1 << 15));
    const std::size_t floors = from.count();
    const auto cells = static_cast<std::size_t>(nx_) * static_cast<std::size_t>(nz_);
    std::vector<std::uint8_t> layers(cells);
    std::size_t sum{};
    for (auto &count : layers) {
        count = from.byte();
        sum += count;
        if (count > kLayers)
            throw std::runtime_error("Too many floors in a grid from the Rattle worker");
    }
    if (sum != floors)
        throw std::runtime_error("Wrong number of floors in a grid from the Rattle worker");
    std::array<float, kLayers> none;
    none.fill(kNone);
    heights_.assign(cells, none);
    clearance_.assign(cells, {});
    for (std::size_t cell = 0; cell < cells; ++cell)
        for (int layer = 0; layer < layers[cell]; ++layer)
            heights_[cell][layer] = from.real();
    for (std::size_t cell = 0; cell < cells; ++cell)
        for (int layer = 0; layer < layers[cell]; ++layer)
            clearance_[cell][layer] = from.byte();
}

Navigation::~Navigation() {
    try {
        rattle::Writer request(rattle::Request::Forget);
        request(id_);
        rattle::Reader(rattle::exchange(request.bytes)).finish();
    } catch (const std::exception &) {
        // The worker has stopped, and the level is gone anyway.
    }
}

std::vector<Vec3> Navigation::route(Vec3 from, Vec3 to, float radius) const {
    rattle::Writer query(rattle::Request::Route);
    query(id_, from, to, radius);
    const auto reply = rattle::exchange(query.bytes);
    rattle::Reader answer(reply);
    std::vector<Vec3> way(answer.count(3));
    for (Vec3 &point : way)
        point = answer.vector();
    answer.finish();
    return way;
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
