#include "world/Scene.h"
#include <span>

#include <algorithm>
#include <cmath>
#include <ranges>

StepSurface Scene::footSurface(Vec3 feet) const {
    const int room = sectorAt(feet);
    const bool wet =
        (std::abs(feet.x) < gpu::kPoolHalfX && std::abs(feet.z) < gpu::kPoolHalfZ && feet.y < gpu::kWaterY) ||
        std::ranges::any_of(pools, [&](const PoolSurface &p) {
            return p.room == room && std::abs(feet.x - p.center.x) < p.w && std::abs(feet.z - p.center.z) < p.d &&
                   feet.y < p.center.y;
        });
    if (wet)
        return StepSurface::Water;
    float closest = .19f;
    auto surface = StepSurface::Air;
    for (auto i : solids[room]) {
        const auto &box = collision[i];
        const float gap = std::abs(feet.y - box.hi.y);
        if (gap >= closest || feet.x < box.lo.x - .06f || feet.x > box.hi.x + .06f || feet.z < box.lo.z - .06f ||
            feet.z > box.hi.z + .06f)
            continue;
        closest = gap;
        surface = std::ranges::binary_search(metalDecks, i) ? StepSurface::Metal : StepSurface::Concrete;
    }
    return surface;
}

void Scene::disturb(Vec3 point, float strength) {
    ripples[rippleHead++ % ripples.size()] = {point.x, point.z, rippleClock, strength};
}

void Scene::place(unsigned slot, const Placement &placement) {
    if (placements[slot] == placement)
        return;
    placements[slot] = placement;
    ++revision;
}

void Placement::stand(Vec3 at, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    origin = at;
    x = {c, 0, s};
    y = {0, 1, 0};
    z = {-s, 0, c};
}

void Placement::aim(Vec3 at, Vec3 direction) {
    origin = at;
    x = normalize(direction);
    z = normalize(cross(x, std::abs(x.y) > .95f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}));
    y = cross(z, x);
}

float Box::enteredBy(Vec3 origin, Vec3 direction, float limit) const {
    float enter = 0, leave = limit;
    const auto slab = [&](float o, float d, float a, float b) {
        if (std::abs(d) < 1e-6f)
            return o >= a && o <= b;
        const float t1 = (a - o) / d, t2 = (b - o) / d;
        enter = std::max(enter, std::min(t1, t2));
        leave = std::min(leave, std::max(t1, t2));
        return enter < leave;
    };
    return slab(origin.x, direction.x, lo.x, hi.x) && slab(origin.y, direction.y, lo.y, hi.y) &&
                   slab(origin.z, direction.z, lo.z, hi.z)
               ? enter
               : limit;
}

namespace {
// Short particle flights, footsteps and nearby sight lines stay inside one convex sector.
template <class Visit> void rayObstacles(const Scene &scene, Vec3 origin, Vec3 direction, float reach, Visit visit) {
    const int room = sectorAt(origin);
    const Vec3 end = origin + direction * reach;
    const Sector &s = sectors[room];
    if (s.contains(origin.x, origin.z) && s.contains(end.x, end.z) && origin.y >= s.base - 2.f &&
        origin.y <= s.roof + 1.f && end.y >= s.base - 2.f && end.y <= s.roof + 1.f) {
        for (const auto i : scene.solids[room])
            if (i < scene.firstMovingBox)
                visit(i);
    } else {
        for (std::size_t i = 0; i < scene.firstMovingBox; ++i)
            visit(i);
    }
}
} // namespace
float Scene::castRay(Vec3 origin, Vec3 direction, float limit) const {
    rayObstacles(*this, origin, direction, limit,
                 [&](std::size_t i) { limit = collision[i].enteredBy(origin, direction, limit); });
    return limit;
}

Scene::Hit Scene::strike(Vec3 origin, Vec3 direction, float limit) const {
    Hit hit{limit, {}, 0};
    const Box *struck = nullptr;
    rayObstacles(*this, origin, direction, limit, [&](std::size_t i) {
        if (const float distance = collision[i].enteredBy(origin, direction, hit.distance); distance < hit.distance) {
            hit.distance = distance;
            hit.box = i;
            struck = &collision[i];
        }
    });
    if (!struck)
        return hit;
    // The face that was hit is the one the point of impact lies on.
    const Vec3 p = origin + direction * hit.distance;
    const std::array<float, 6> gaps{p.x - struck->lo.x, struck->hi.x - p.x, p.y - struck->lo.y,
                                    struck->hi.y - p.y, p.z - struck->lo.z, struck->hi.z - p.z};
    constexpr std::array<Vec3, 6> normals{{{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}}};
    hit.normal = normals[static_cast<std::size_t>(
        std::ranges::min_element(gaps, {}, [](float g) { return std::abs(g); }) - gaps.begin())];
    return hit;
}

// Keep a small sample per visited level. All other slots still rotate in FIFO order.
unsigned Scene::decalSlot(unsigned base, unsigned capacity, unsigned &cursor, Vec3 at) const {
    const unsigned start = cursor++ % capacity;
    const auto pool = std::span(placements).subspan(base, capacity);
    const auto level = sectors[sectorAt(at)].level;
    auto owner = [](const Placement &p) { return sectors[p.room].level; };
    if (!pool[start].shown || pool[start].room < 0 || owner(pool[start]) == level)
        return start;
    std::array<unsigned, kLevels> count{};
    for (const auto &p : pool)
        if (p.shown && p.room >= 0)
            ++count[owner(p)];
    for (unsigned n = 0; n < capacity; ++n) {
        const unsigned i = (start + n) % capacity;
        const auto &p = pool[i];
        if (!p.shown || p.room < 0 || owner(p) == level || count[owner(p)] > capacity / (2 * kLevels)) {
            cursor += n;
            return i;
        }
    }
    return start;
}
