#include "levels/Objectives.h"
#include "levels/authored/Rooms.h"

#include <cmath>

// Suspended assemblies have no collision boxes. The glowing tube is hit-tested separately.
void buildServiceRigs(Builder &b) {
    for (unsigned level = 0; level < kArrivals.size(); ++level) {
        const auto &entry = kArrivals[level];
        const int room = sectorAt(entry.feet);
        const auto &sector = sectors[room];
        const Vec3 front{std::sin(entry.yaw), 0, -std::cos(entry.yaw)};
        Vec3 at = entry.feet + front * 4.5f;
        if (!sector.contains(at.x, at.z, -2))
            at = entry.feet + front * 2.5f;
        at.y = std::min(sector.roof - .75f, sector.base + 3.85f);
        b.scene.rigs[level] = {room, at};
        b.group(room);
        b.box(Gunmetal, at + Vec3{0, .17f, 0}, {1.78f, .23f, .51f});
        for (float side : {-1.f, 1.f}) {
            Vec3 clamp = at + Vec3{side * .76f, .06f, 0};
            b.box(Iron, clamp, {.12f, .29f, .55f});
            b.tube(Black, clamp, {clamp.x, sector.roof, clamp.z}, .036f);
        }
        // Split pipe above the fitting, the near end vents down the right side.
        const Vec3 vent = at + Vec3{1.13f, .39f, 0};
        b.tube(Iron, vent, vent + Vec3{-2.45f, 0, 0}, .1f);
        b.tube(Copper, vent, vent + Vec3{-.1f, 0, 0}, .14f);
        b.tube(Black, vent, vent + Vec3{.012f, 0, 0}, .08f);
        b.group(room, Motion::Pendant, -1, level);
        b.box(Arc, at, {1.44f, .13f, .36f});
        const Vec3 hook = at + Vec3{-.86f, .1f, 0};
        b.group(room, Motion::Cable, -1, level, hook);
        b.tube(Black, {}, {-.09f, -1.45f, 0}, .032f);
        b.tube(Black, {-.09f, -1.45f, 0}, {.04f, -2.16f, 0}, .033f);
        b.tube(Copper, {.04f, -2.16f, 0}, {.05f, -2.25f, 0}, .016f);
    }
}
