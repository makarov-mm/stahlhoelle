#include "levels/rooms/CampaignRooms.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace {

std::string floorLabel(int storey) {
    return std::format("FLOOR {}", storey);
}

void glassBalustrade(Builder &b, Vec3 a, Vec3 z, Finish rail, Finish accent) {
    const Vec3 mid = (a + z) * .5f;
    const Vec3 d = z - a;
    const float len = std::hypot(d.x, d.z);
    if (len < .15f)
        return;
    const bool alongX = std::abs(d.x) >= std::abs(d.z);
    const Vec3 boxSize = alongX ? Vec3{len, 1.08f, .16f} : Vec3{.16f, 1.08f, len};
    // Invisible solid collider keeps players and patrols safely on the gallery while glass stays transparent to rays.
    b.block(mid - boxSize * .5f, mid + Vec3{boxSize.x * .5f, boxSize.y, boxSize.z * .5f});
    b.box(Iron, mid + Vec3{0, .06f, 0}, alongX ? Vec3{len, .12f, .18f} : Vec3{.18f, .12f, len});
    b.box(Glass, mid + Vec3{0, .54f, 0}, alongX ? Vec3{std::max(.08f, len - .12f), .80f, .045f}
                                                : Vec3{.045f, .80f, std::max(.08f, len - .12f)});
    b.tube(rail, a + Vec3{0, 1.04f, 0}, z + Vec3{0, 1.04f, 0}, .048f, 12);
    b.tube(accent, a + Vec3{0, .94f, 0}, z + Vec3{0, .94f, 0}, .024f, 10);
    const int posts = std::max(1, static_cast<int>(std::round(len / 2.2f)));
    for (int i = 0; i <= posts; ++i) {
        const Vec3 p = a + d * (float(i) / float(posts));
        b.box(Gunmetal, p + Vec3{0, .53f, 0}, {.09f, 1.06f, .09f});
    }
}

void inclinedRail(Builder &b, Vec3 foot, Vec3 head, Finish rail, Finish accent) {
    b.tube(rail, foot + Vec3{0, 1.02f, 0}, head + Vec3{0, 1.02f, 0}, .046f, 12);
    b.tube(accent, foot + Vec3{0, .62f, 0}, head + Vec3{0, .62f, 0}, .028f, 10);
    b.tube(Gunmetal, foot - Vec3{0, .14f, 0}, head - Vec3{0, .14f, 0}, .085f, 10);
    for (int i = 0; i <= 5; ++i) {
        const Vec3 p = foot + (head - foot) * (float(i) / 5.f);
        b.tube(Gunmetal, p - Vec3{0, .08f, 0}, p + Vec3{0, 1.02f, 0}, .038f, 8);
    }
}

} // namespace

void buildStairwell(Builder &b, int room, const Palette &p) {
    b.group(room);
    const Sector &s = sectors[room];
    const float y0 = s.base;
    const float y1 = y0 + storeyPitch;
    const float yMid = y0 + storeyPitch * .5f;
    const Vec3 c = s.centre();

    shell(b, room, p.floor, false, {p.wall, p.wall, p.trim});

    constexpr float wellX = 4.6f;
    constexpr float wellZ0 = -4.6f;
    constexpr float wellZ1 = 6.6f;
    constexpr float slab = .36f;

    // Upper storey ring deck around the open escalator/stair atrium well.
    const auto upperSlab = [&](float ax, float bx, float az, float bz) {
        if (bx - ax > .05f && bz - az > .05f)
            b.box(p.floor, {(ax + bx) * .5f, y1 - slab * .5f, (az + bz) * .5f}, {bx - ax, slab, bz - az}, true);
    };
    upperSlab(s.x0, c.x - wellX, s.z0, s.z1);
    upperSlab(c.x + wellX, s.x1, s.z0, s.z1);
    upperSlab(c.x - wellX, c.x + wellX, s.z0, c.z + wellZ0);
    upperSlab(c.x - wellX, c.x + wellX, c.z + wellZ1, s.z1);

    // Metallic fascia and luminous cove strip framing the upper floor opening.
    b.box(Gunmetal, {c.x, y1 - slab * .5f, c.z + wellZ0 - .06f}, {wellX * 2 + .24f, slab + .04f, .14f});
    b.box(Gunmetal, {c.x, y1 - slab * .5f, c.z + wellZ1 + .06f}, {wellX * 2 + .24f, slab + .04f, .14f});
    for (const float side : {-1.f, 1.f}) {
        b.box(Gunmetal, {c.x + side * (wellX + .06f), y1 - slab * .5f, c.z + (wellZ0 + wellZ1) * .5f},
              {.14f, slab + .04f, wellZ1 - wellZ0 + .24f});
        b.box(p.lamp, {c.x + side * (wellX - .02f), y1 - slab - .03f, c.z + (wellZ0 + wellZ1) * .5f},
              {.05f, .04f, wellZ1 - wellZ0 - .2f});
    }

    // Twin-flight switchback staircase (26 + 26 steps, 0.20 m rise, 0.30 m tread, 3.70 m wide lanes).
    constexpr int kSteps = 26;
    constexpr float stepTread = .30f;
    constexpr float run = kSteps * stepTread; // 7.80 m: wellZ0 (-4.60) -> +3.20
    const float stepRise = (storeyPitch * .5f) / float(kSteps);
    constexpr float laneOffset = 2.45f;
    constexpr float laneWidth = 3.70f;
    const float turnZ = c.z + wellZ0 + run; // c.z + 3.20f

    // Panoramic half-landing at yMid (+5.20 m above y0, 4.88 m clear headroom underneath).
    const float midDepth = (c.z + wellZ1) - turnZ;
    b.box(p.floor, {c.x, yMid - .16f, turnZ + midDepth * .5f}, {wellX * 2, .32f, midDepth}, true);
    b.box(Gunmetal, {c.x, yMid - .16f, turnZ - .05f}, {wellX * 2, .34f, .12f});
    for (const float side : {-1.f, 1.f}) {
        const Vec3 col{c.x + side * (wellX - .22f), y0, c.z + wellZ1 - .22f};
        const float colH = yMid - .32f - y0;
        b.tube(Gunmetal, col, col + Vec3{0, colH, 0}, .18f, 16);
        b.tube(Copper, col + Vec3{0, .12f, 0}, col + Vec3{0, .28f, 0}, .22f, 16);
        b.block(col - Vec3{.20f, 0, .20f}, col + Vec3{.20f, colH, .20f});
    }

    // Flight 1 (West lane): solid monumental flight y0 -> yMid along +Z (zero low-headroom pocket underneath).
    const float xWest = c.x - laneOffset;
    for (int i = 0; i < kSteps; ++i) {
        const float top = y0 + float(i + 1) * stepRise;
        const float z = c.z + wellZ0 + (float(i) + .5f) * stepTread;
        b.box(p.trim, {xWest, (y0 + top) * .5f, z}, {laneWidth, top - y0, stepTread}, true);
        b.box(Walkway, {xWest, top - .022f, z}, {laneWidth + .02f, .045f, stepTread + .015f});
    }
    inclinedRail(b, {xWest - laneWidth * .5f - .06f, y0, c.z + wellZ0},
                 {xWest - laneWidth * .5f - .06f, yMid, turnZ}, Copper, p.lamp);
    inclinedRail(b, {xWest + laneWidth * .5f + .06f, y0, c.z + wellZ0},
                 {xWest + laneWidth * .5f + .06f, yMid, turnZ}, Copper, p.lamp);

    // Flight 2 (East lane): yMid -> y1 along -Z (nearly 5 m clear headroom above y0 everywhere).
    const float xEast = c.x + laneOffset;
    for (int i = 0; i < kSteps; ++i) {
        const float top = yMid + float(i + 1) * stepRise;
        const float bot = top - .48f;
        const float z = turnZ - (float(i) + .5f) * stepTread;
        b.box(p.trim, {xEast, (bot + top) * .5f, z}, {laneWidth, top - bot, stepTread}, true);
        b.box(Walkway, {xEast, top - .022f, z}, {laneWidth + .02f, .045f, stepTread + .015f});
    }
    inclinedRail(b, {xEast - laneWidth * .5f - .06f, yMid, turnZ},
                 {xEast - laneWidth * .5f - .06f, y1, c.z + wellZ0}, Copper, p.lamp);
    inclinedRail(b, {xEast + laneWidth * .5f + .06f, yMid, turnZ},
                 {xEast + laneWidth * .5f + .06f, y1, c.z + wellZ0}, Copper, p.lamp);
    // Solid divider barrier in the 1.20 m gap between Flight 1 and Flight 2.
    b.block({c.x - .54f, y0 + .4f, c.z + wellZ0 + .2f}, {c.x + .54f, y1 + 1.05f, turnZ - .1f});

    // Glass balustrades around the Mid-Landing (yMid).
    glassBalustrade(b, {c.x - wellX, yMid, c.z + wellZ1 - .08f}, {c.x + wellX, yMid, c.z + wellZ1 - .08f}, Copper, p.lamp);
    glassBalustrade(b, {c.x - wellX + .08f, yMid, turnZ}, {c.x - wellX + .08f, yMid, c.z + wellZ1 - .08f}, Copper, p.lamp);
    glassBalustrade(b, {c.x + wellX - .08f, yMid, turnZ}, {c.x + wellX - .08f, yMid, c.z + wellZ1 - .08f}, Copper, p.lamp);

    // Glass balustrades around the Upper Floor gallery opening (y1), leaving Flight 2's 3.7 m landing mouth open.
    glassBalustrade(b, {c.x - wellX - .10f, y1, c.z + wellZ0 - .10f}, {c.x - wellX - .10f, y1, c.z + wellZ1 + .10f},
                    Copper, p.lamp);
    glassBalustrade(b, {c.x + wellX + .10f, y1, c.z + wellZ0 - .10f}, {c.x + wellX + .10f, y1, c.z + wellZ1 + .10f},
                    Copper, p.lamp);
    glassBalustrade(b, {c.x - wellX - .10f, y1, c.z + wellZ1 + .10f}, {c.x + wellX + .10f, y1, c.z + wellZ1 + .10f},
                    Copper, p.lamp);
    glassBalustrade(b, {c.x - wellX - .10f, y1, c.z + wellZ0 - .10f}, {c.x + .55f, y1, c.z + wellZ0 - .10f}, Copper,
                    p.lamp);

    // Clear floor-level directory plaques on both storeys + lighting on lower, mid, and upper levels.
    const std::string lowText = floorLabel(s.storey);
    const std::string highText = floorLabel(s.storey + 1);
    const Frame south = wallFrame(room, Side::zHi);
    const Frame north = wallFrame(room, Side::zLo);
    plaque(b, lowText, south, 0, y0 + 4.8f, .12f);
    plaque(b, highText, south, 0, y1 + 4.8f, .12f);
    plaque(b, s.name, north, 0, y1 + 5.2f, .095f);

    b.light({c.x, y0 + 4.1f, c.z - 7.5f}, p.light * .95f, .48f);
    b.light({c.x, yMid + 3.4f, c.z + 4.8f}, p.light * .85f, .45f);
    hangingLamp(b, {c.x, y1 + 4.6f, c.z + 1.0f}, s.roof, true, p.lamp, p.light * 1.15f);
}
