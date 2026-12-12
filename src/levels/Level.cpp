#include "levels/Level.h"

#include <algorithm>
#include <cmath>
#include <limits>

float Door::distance(Vec3 p) const {
    const float along = std::max(0.f, std::abs(alongX ? p.x - x : p.z - z) - doorHalfWidth);
    return std::hypot(alongX ? p.z - z : p.x - x, along);
}

int sectorAt(Vec3 p) {
    int nearest = 0;
    float best = std::numeric_limits<float>::max();
    for (int i = 0; i < std::ssize(sectors); ++i) {
        const Sector &s = sectors[i];
        if (s.contains(p.x, p.z))
            return i;
        const auto distance = [&](RoomRect rect) {
            const float dx = std::max({rect.x0 - p.x, 0.f, p.x - rect.x1}),
                        dz = std::max({rect.z0 - p.z, 0.f, p.z - rect.z1});
            return dx * dx + dz * dz;
        };
        const float d = s.compound() ? std::min(distance(s.hall()), distance(s.bay)) : distance(s.hall());
        if (d < best) {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

bool adjoining(int from, int to) { return from == to || neighbours[from].test(to); }
