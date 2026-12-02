#include "Level.h"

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
    for (int i = 0; i < sector::count; ++i) {
        const Sector &s = sectors[i];
        const float dx = std::max({s.x0 - p.x, 0.f, p.x - s.x1}), dz = std::max({s.z0 - p.z, 0.f, p.z - s.z1});
        if (dx == 0 && dz == 0)
            return i;
        if (const float d = dx * dx + dz * dz; d < best) {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

bool adjoining(int from, int to) {
    return from == to || std::ranges::any_of(doors, [&](const Door &d) {
               return (d.a == from && d.b == to) || (d.a == to && d.b == from);
           });
}
