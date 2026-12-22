// The part of Navigation that chooses between C++ and the Rattle worker. The worker builds the grid and keeps
// it to find the ways. The game gets a copy for the short checks along a straight line.

#include "game/ai/Navigation.h"
#include "platform/RattleLink.h"
#include "world/Scene.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <format>
#include <mutex>
#include <stdexcept>

namespace {
std::mutex gridAccess;
unsigned sentGrid{}; // the one that the worker has, or 0
} // namespace

unsigned Navigation::nextId() {
    static std::atomic<unsigned> last{};
    return ++last;
}

void Navigation::send() const {
    if (sentGrid == id_)
        return;
    rattle::Writer to(rattle::Request::Grid);
    std::size_t floors{};
    for (const auto &cell : heights_)
        floors += static_cast<std::size_t>(std::ranges::count_if(cell, [](float h) { return h != kNone; }));
    to.bytes.reserve(64 + heights_.size() + 5 * floors);
    to.word(id_);
    to.real(x0_);
    to.real(z0_);
    to.number(nx_);
    to.number(nz_);
    to.real(std::hypot(kCell, kCell));
    to.number(floors);
    for (const auto &cell : heights_)
        to.byte(static_cast<std::uint8_t>(std::ranges::count_if(cell, [](float h) { return h != kNone; })));
    for (const auto &cell : heights_)
        for (const float h : cell)
            if (h != kNone)
                to.real(h);
    for (std::size_t cell = 0; cell < heights_.size(); ++cell)
        for (int layer = 0; layer < kLayers; ++layer)
            if (heights_[cell][layer] != kNone)
                to.byte(clearance_[cell][layer]);
    sentGrid = 0;
    rattle::Reader(rattle::exchange(to.bytes)).finish();
    sentGrid = id_;
}

void Navigation::survey(const Scene &scene) {
    const std::scoped_lock lock(gridAccess);
    rattle::Writer to(rattle::Request::Survey);
    to.word(id_);
    to.real(std::hypot(kCell, kCell));
    to.number(currentLayout >= LayoutVersion::Storeys);
    to.number(scene.loadedLevel + 1);
    to.number(sectors.size());
    const auto rect = [&](const RoomRect &r) {
        for (const float value : {r.x0, r.x1, r.z0, r.z1})
            to.real(value);
    };
    for (const Sector &room : sectors) {
        to.number(room.level);
        rect({room.x0, room.x1, room.z0, room.z1});
        to.real(room.roof);
        to.real(room.base);
        rect(room.bay);
        rect(room.mainSection);
    }
    std::vector<bool> open(scene.firstMovingBox); // the panels of doors
    for (const std::size_t door : scene.doorColliders)
        if (door < open.size())
            open[door] = true;
    to.number(std::ranges::count(open, false));
    for (std::size_t i = 0; i < open.size(); ++i)
        if (!open[i]) {
            to.vector(scene.collision[i].lo);
            to.vector(scene.collision[i].hi);
        }

    sentGrid = 0;
    const auto reply = rattle::exchange(to.bytes);
    rattle::Reader from(reply);
    if (from.word() != id_)
        throw std::runtime_error("The Rattle worker built another grid");
    x0_ = from.real();
    z0_ = from.real();
    nx_ = static_cast<int>(from.below(1 << 15));
    nz_ = static_cast<int>(from.below(1 << 15));
    from.real(); // the diagonal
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
    from.finish();
    sentGrid = id_;
}

Navigation::Navigation(const Scene &scene) {
    if (rattle::enabled())
        survey(scene);
    else
        build(scene);
    if (rattle::enabled() && rattle::checking()) {
        const auto made = *this;
        build(scene);
        if (!rattle::same(made.x0_, x0_) || !rattle::same(made.z0_, z0_) || made.nx_ != nx_ || made.nz_ != nz_ ||
            made.heights_ != heights_ || made.clearance_ != clearance_)
            throw std::logic_error(
                std::format("Navigation grid of level {} differs between Rattle and C++", scene.loadedLevel + 1));
        rattle::gridAgreed();
    }
    const auto nodes = heights_.size() * kLayers;
    cost_.resize(nodes);
    parent_.resize(nodes);
    mark_.assign(nodes, 0);
}

std::vector<Vec3> Navigation::ask(Vec3 from, Vec3 to, float radius) const {
    const std::scoped_lock lock(gridAccess);
    send();
    rattle::Writer query(rattle::Request::Route);
    query.word(id_);
    query.vector(from);
    query.vector(to);
    query.real(radius);
    const auto reply = rattle::exchange(query.bytes);
    rattle::Reader answer(reply);
    std::vector<Vec3> way(answer.count(3));
    for (Vec3 &point : way)
        point = answer.vector();
    answer.finish();
    return way;
}

std::vector<Vec3> Navigation::route(Vec3 from, Vec3 to, float radius) const {
    if (!rattle::enabled())
        return search(from, to, radius);
    auto way = ask(from, to, radius);
    if (rattle::checking()) {
        if (!std::ranges::equal(way, search(from, to, radius),
                                [](const Vec3 &a, const Vec3 &b) { return rattle::same(a, b); }))
            throw std::logic_error(std::format("Route from {} {} {} to {} {} {} differs between Rattle and C++", from.x,
                                               from.y, from.z, to.x, to.y, to.z));
        rattle::routeAgreed();
    }
    return way;
}
