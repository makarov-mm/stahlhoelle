// The Rattle worker's side of Navigation: it gets the grid once and then finds the ways.

#include "game/ai/Navigation.h"
#include "platform/RattleLink.h"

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

void Navigation::prepare() const {
    if (!rattle::enabled() || rattle::checking())
        return;
    const std::scoped_lock lock(gridAccess);
    send();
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
