// Parts shared by the sectors: shells, doors, cover, stairs, lamps and machinery.
#include "world/Builder.h"
#include "levels/Terminal.h"

#include <algorithm>
#include <vector>

Frame wallFrame(int room, Side side) {
    const Sector &s = sectors[room];
    if (s.mainSection.x1 > s.mainSection.x0) {
        const bool alongX = side == Side::zLo || side == Side::zHi;
        const float inward = side == Side::zLo || side == Side::xLo ? 1.f : -1.f;
        Frame result{};
        float longest = 0;
        s.perimeter([&](bool axis, float plane, float lo, float hi, float normal) {
            if (axis != alongX || normal != inward || hi - lo <= longest)
                return;
            longest = hi - lo;
            const float edge = plane + inward * wallThickness, middle = (hi + lo) * .5f;
            result = alongX ? facing({middle, 0, edge}, {0, 0, inward}) : facing({edge, 0, middle}, {inward, 0, 0});
        });
        return result;
    }
    const Vec3 c = s.centre();
    switch (side) {
    case Side::xLo:
        return facing({s.x0 + wallThickness, 0, c.z}, {1, 0, 0});
    case Side::xHi:
        return facing({s.x1 - wallThickness, 0, c.z}, {-1, 0, 0});
    case Side::zLo:
        return facing({c.x, 0, s.z0 + wallThickness}, {0, 0, 1});
    default:
        return facing({c.x, 0, s.z1 - wallThickness}, {0, 0, -1});
    }
}

namespace {
    void wall_span(Builder &b, int room, const Frame &f, bool alongX, float half, float base, Finish finish) {
        const Sector &s = sectors[room];

        struct Opening {
            float u, y0, y1;
        };

        std::vector<Opening> openings;

        for (const Door &d : doors) {
            if ((d.a != room && d.b != room) || d.alongX != alongX || d.base < s.base - .05f || d.base >= s.roof)
                continue;

            const Vec3 delta = Vec3{d.x, 0, d.z} - f.origin;

            if (std::abs(dot(delta, f.n) + wallThickness) < .01f && std::abs(dot(delta, f.u)) < half)
                openings.push_back({
                    .u = dot(delta, f.u), 
                    .y0 = d.base, 
                    .y1 = d.base + doorHeight
                });
        }

        const auto slab = [&](float from, float to, float y0, float y1) {
            if (to - from > .001f && y1 - y0 > .001f) {
                b.scene.walls.push_back(b.scene.collision.size());
                b.box(finish, f.at((from + to) * .5f, (y0 + y1) * .5f, -wallThickness * .5f),
                      f.size(to - from, y1 - y0, wallThickness), true);
            }
        };

        if (currentLayout < LayoutVersion::Storeys) {
            std::ranges::sort(openings, {}, &Opening::u);
            float from = -half;

            for (const auto &op : openings) {
                slab(from, op.u - doorHalfWidth, base, s.roof);
                slab(op.u - doorHalfWidth, op.u + doorHalfWidth, op.y1, s.roof);
                from = op.u + doorHalfWidth;
            }

            slab(from, half, base, s.roof);
            return;
        }

        std::vector cuts{-half, half};

        for (const auto &op : openings) {
            cuts.push_back(std::clamp(op.u - doorHalfWidth, -half, half));
            cuts.push_back(std::clamp(op.u + doorHalfWidth, -half, half));
        }

        std::ranges::sort(cuts);

        for (std::size_t i = 0; i + 1 < cuts.size(); ++i) {
            const float u0 = cuts[i], u1 = cuts[i + 1];
            if (u1 - u0 <= .001f)
                continue;
            const float mid = (u0 + u1) * .5f;
            std::vector<std::pair<float, float>> holes;
            for (const auto &op : openings)
                if (mid > op.u - doorHalfWidth && mid < op.u + doorHalfWidth)
                    holes.emplace_back(op.y0, op.y1);
            std::ranges::sort(holes);
            float y = base;
            for (const auto &[h0, h1] : holes) {
                if (h0 > y)
                    slab(u0, u1, y, h0);
                y = std::max(y, h1);
            }
            slab(u0, u1, y, s.roof);
        }
    }

    void compoundShell(Builder &b, int room, Finish floor, const Trim &trim) {
        const Sector &s = sectors[room];
        const auto hall = s.hall(), bay = s.bay;

        for (const RoomRect &part : {hall, bay}) {
            const auto c = part.centre();
            b.box(floor, {c.x, s.base - .34f, c.z}, {part.x1 - part.x0, .68f, part.z1 - part.z0}, true);
            b.box(trim.ceiling, {c.x, s.roof + .22f, c.z}, {part.x1 - part.x0, .44f, part.z1 - part.z0}, true);
        }

        const auto edge = [&](bool alongX, float plane, float from, float to, float inward) {
            if (to <= from)
                return;
            const float mid = (from + to) * .5f, inner = plane + wallThickness * inward;
            const auto face = alongX ? facing({mid, 0, inner}, {0, 0, inward}) : facing({inner, 0, mid}, {inward, 0, 0});
            wall_span(b, room, face, alongX, (to - from) * .5f, s.base - .68f, trim.wall);
        };

        s.perimeter(edge);
    }
}

void wall(Builder &b, int room, Side side, float base, Finish finish) {
    const Sector &s = sectors[room];
    const bool alongX = side == Side::zLo || side == Side::zHi;
    const float half = (alongX ? s.x1 - s.x0 : s.z1 - s.z0) * .5f;
    wall_span(b, room, wallFrame(room, side), alongX, half, base, finish);
}

void enclosure(Builder &b, int room, bool pilasters, const Trim &trim) {
    const Sector &s = sectors[room];
    const Vec3 c = s.centre();
    const float w = s.x1 - s.x0, d = s.z1 - s.z0;
    b.box(trim.ceiling, {c.x, s.roof + .22f, c.z}, {w, .44f, d}, true);
    const WallRecess &cut = trim.recess;
    const float base = s.base - .68f;

    for (const Side side : {Side::xLo, Side::xHi, Side::zLo, Side::zHi}) {
        if (!cut.width || side != cut.side) {
            wall(b, room, side, base, trim.wall);
            continue;
        }

        // Retain the single original collider and its index for navigation and saved games.
        const Frame f = wallFrame(room, side);
        const float span = side == Side::zLo || side == Side::zHi ? w : d;
        b.scene.walls.push_back(b.scene.collision.size());
        b.block(f.at(-span / 2, base, -wallThickness), f.at(span / 2, s.roof, 0));

        const auto panel = [&](float x, float width, float bottom, float top) {
            b.box(trim.wall, f.at(x, (bottom + top) / 2, -wallThickness / 2), f.size(width, top - bottom, wallThickness));
        };

        for (const float sign : {-1.f, 1.f})
            panel(sign * (span + cut.width) / 4, (span - cut.width) / 2, base, s.roof);

        panel(0, cut.width, base, s.base);
        panel(0, cut.width, s.base + cut.height, s.roof);
    }

    if (!trim.beams)
        return;

    // Roof beams across the shorter span rest on pilasters, except above a door.
    const bool alongX = w < d;
    const float span = alongX ? w : d, length = alongX ? d : w;
    const int bays = std::max(2, static_cast<int>(std::round(length / 4.5f)));

    for (int i = 1; i < bays; ++i) {
        const float t = length * (static_cast<float>(i) / static_cast<float>(bays) - .5f);
        const Vec3 p = alongX ? Vec3{c.x, 0, c.z + t} : Vec3{c.x + t, 0, c.z};
        b.box(trim.beam, p + Vec3{0, s.roof - .18f, 0}, alongX ? Vec3{span, .36f, .34f} : Vec3{.34f, .36f, span});
        if (!pilasters)
            continue;
        for (const float end : {-1.f, 1.f}) {
            const float reach = end * (span * .5f - wallThickness - .16f);
            const Vec3 foot = p + (alongX ? Vec3{reach, s.base, 0} : Vec3{0, s.base, reach});
            if (cut.width) {
                const auto f = wallFrame(room, cut.side);
                if (std::abs(dot(foot - f.origin, f.n)) < .4f && std::abs(dot(foot - f.origin, f.u)) < cut.width / 2)
                    continue;
            }
            if (std::ranges::any_of(doors, [&](const Door &door) {
                    return (door.a == room || door.b == room) && door.distance(foot) < 1.2f;
                }))
                continue;
            const float height = s.roof - s.base;
            b.box(trim.beam, foot + Vec3{0, height * .5f, 0},
                  alongX ? Vec3{.32f, height, .34f} : Vec3{.34f, height, .32f});
        }
    }
}

void shell(Builder &b, int room, Finish floor, bool pilasters, const Trim &trim) {
    const Sector &s = sectors[room];
    if (s.compound()) {
        compoundShell(b, room, floor, trim);
        return;
    }
    const Vec3 c = s.centre();
    b.box(floor, {c.x, s.base - .34f, c.z}, {s.x1 - s.x0, .68f, s.z1 - s.z0}, true);
    enclosure(b, room, pilasters, trim);
}

void floorAround(Builder &b, int room, Finish floor, float x0, float x1, float z0, float z1) {
    const Sector &s = sectors[room];
    const auto slab = [&](float ax, float bx, float az, float bz) {
        b.box(floor, {(ax + bx) * .5f, s.base - .34f, (az + bz) * .5f}, {bx - ax, .68f, bz - az}, true);
    };
    slab(s.x0, s.x1, s.z0, z0);
    slab(s.x0, s.x1, z1, s.z1);
    slab(s.x0, x0, z0, z1);
    slab(x1, s.x1, z0, z1);
}

void label(Builder &b, std::string_view text, Vec3 centre, Vec3 n, float pixel, Finish f) {
    const Vec3 right{n.z, 0, -n.x};
    const float width = pixel * float(text.size() * 6 - 1);
    b.sign(f, text, centre - right * (width * .5f) + Vec3{0, pixel * 3.5f, 0}, pixel, right);
}

void plaque(Builder &b, std::string_view text, const Frame &face, float along, float y, float pixel) {
    const float width = pixel * float(text.size() * 6 - 1), height = pixel * 7;
    b.box(Black, face.at(along, y, .36f), face.size(width + pixel * 6, height + pixel * 5, .06f));
    label(b, text, face.at(along, y, .40f), face.n, pixel);
}

void portal(Builder &b, int id) {
    const Door &door = doors[static_cast<std::size_t>(id)];
    // `n` crosses the wall, `u` runs along it.
    const Vec3 n = door.alongX ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, u = door.alongX ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
    const Vec3 origin{door.x, door.base - floorY, door.z};
    const auto at = [&](float across, float y, float along) { return origin + n * across + u * along + Vec3{0, y, 0}; };
    const auto size = [&](float across, float height, float along) {
        return door.alongX ? Vec3{along, height, across} : Vec3{across, height, along};
    };
    const float w = doorHalfWidth;
    const auto slot = static_cast<unsigned>(id);

    b.group(door.a, Motion::Fixed, door.b, slot);
    // The sill stands a few millimetres proud of both floors.
    b.box(Walkway, at(0, floorY - .084f, 0), size(1.15f, .18f, w * 2), true);
    for (const float side : {-1.f, 1.f}) {
        const float face = side * .36f;
        for (const float edge : {-1.f, 1.f}) {
            b.box(Iron, at(face, 2.97f, edge * (w + .13f)), size(.25f, 3.56f, .23f), true);
            b.box(Copper, at(face + side * .13f, 2.96f, edge * (w + .13f)), size(.055f, 3.35f, .067f));
        }
        b.box(Iron, at(face, 4.88f, 0), size(.42f, .35f, 4.42f));
        b.box(Black, at(face, 3.05f, -2.45f), size(.20f, 1.16f, .42f));
        b.box(Interlock, at(face + side * .13f, 3.05f, -2.45f), size(.075f, .78f, .22f));
        // Each face names the sector behind the door.
        const bool aOnThisSide = (dot(sectors[door.a].centre() - origin, n) > 0) == (side > 0);
        label(b, sectors[aOnThisSide ? door.b : door.a].name, at(side * (wallThickness + .02f), 5.42f, 0), n * side,
              .05f);
    }

    b.group(door.a, Motion::Door, door.b, slot);
    b.scene.doorColliders[slot] = b.scene.collision.size();
    b.box(Gunmetal, at(0, floorY + doorHeight * .5f, 0), size(.42f, doorHeight, w * 2), true);
    for (const float side : {-1.f, 1.f}) {
        const float face = side * .224f;
        for (const float e : {-1.f, 1.f}) {
            b.box(Iron, at(face, 3.08f, e * .91f), size(.075f, 2.95f, 1.63f));
            b.tube(Copper, at(face + side * .055f, 3.99f, e * 1.66f), at(face + side * .055f, 3.30f, e * .36f), .052f,
                   6);
            for (int j = 0; j < 3; ++j)
                b.box(Black, at(face + side * .064f, 2.24f + float(j) * .16f, e * .96f), size(.026f, .047f, 1.13f));
        }
        b.box(Stripe, at(face + side * .04f, 1.36f, 0), size(.05f, .23f, 3.72f));
    }
    b.group(door.a);
}

void crate(Builder &b, Vec3 base, Vec3 size, Finish body) {
    const Vec3 c = base + Vec3{0, size.y * .5f, 0};
    b.box(body, c, size, true);
    constexpr float t = .09f, edge = t + .03f; // the frame stands slightly proud of the panels
    for (const float sx : {-1.f, 1.f})
        for (const float sz : {-1.f, 1.f})
            b.box(Iron, c + Vec3{sx * (size.x - t) * .5f, 0, sz * (size.z - t) * .5f}, {edge, size.y + .03f, edge});
    for (const float sy : {-1.f, 1.f}) {
        const float y = sy * (size.y - t) * .5f;
        for (const float s : {-1.f, 1.f}) {
            b.box(Iron, c + Vec3{0, y, s * (size.z - t) * .5f}, {size.x, edge, edge});
            b.box(Iron, c + Vec3{s * (size.x - t) * .5f, y, 0}, {edge, edge, size.z});
        }
    }
}

void barrelParts(Builder &b, Vec3 base, Finish body) {
    b.tube(body, base, base + Vec3{0, kBarrelHeight, 0}, .42f, 28);
    for (const float y : {.14f, .575f, 1.01f})
        b.tube(Iron, base + Vec3{0, y - .035f, 0}, base + Vec3{0, y + .035f, 0}, .445f, 28);
    b.tube(Black, base + Vec3{0, kBarrelHeight, 0}, base + Vec3{0, kBarrelHeight + .012f, 0}, .33f, 28);
}

void barrel(Builder &b, Vec3 base, Finish body) {
    b.scene.props.push_back({body == Crimson ? Prop::Kind::Fuel : Prop::Kind::Drum, base, .42f, kBarrelHeight});
}

void looseCrate(Builder &b, Vec3 base, float side, float height) {
    b.scene.props.push_back({Prop::Kind::Crate, base, side * .5f, height});
}

void ball(Builder &b, Finish f, Vec3 centre, float r) {
    constexpr int rings = 18, sides = 28;
    const auto dirAt = [&](int j, int k) -> Vec3 {
        const float p = std::numbers::pi_v<float> * (float(j) / rings - .5f), a = tau * float(k % sides) / sides;
        return {std::cos(p) * std::cos(a), std::sin(p), std::cos(p) * std::sin(a)};
    };
    for (int j = 0; j < rings; ++j)
        for (int k = 0; k < sides; ++k) {
            const Vec3 na = dirAt(j, k), nb = dirAt(j, k + 1), nc = dirAt(j + 1, k + 1), nd = dirAt(j + 1, k);
            const Vec3 a = centre + na * r, c = centre + nc * r;
            if (j > 0)
                b.triangle(f, a, c, centre + nb * r, na, nc, nb);
            if (j + 1 < rings)
                b.triangle(f, a, centre + nd * r, c, na, nd, nc);
        }
}

void pillar(Builder &b, Vec3 base, float width, float top, Vec3 face, Finish strip, Vec3 glow) {
    const float height = top - base.y;
    b.box(Wall, base + Vec3{0, height * .5f, 0}, {width, height, width}, true);
    b.box(Iron, base + Vec3{0, .3f, 0}, {width + .16f, .6f, width + .16f});
    b.box(Iron, base + Vec3{0, height - .25f, 0}, {width + .2f, .5f, width + .2f});
    wallLamp(b, facing(base + face * (width * .5f), face), 0, 3.f, strip, glow);
}

void barrier(Builder &b, Vec3 base, bool alongX, float length) {
    const auto size = [&](float width, float height) {
        return alongX ? Vec3{length, height, width} : Vec3{width, height, length};
    };
    b.box(Wall, base + Vec3{0, .225f, 0}, size(.62f, .45f), true);
    b.box(Wall, base + Vec3{0, .725f, 0}, size(.32f, .55f), true);
    b.box(Stripe, base + Vec3{0, 1.02f, 0}, size(.34f, .04f));
}

void steps(Builder &b, Vec3 foot, Vec3 dir, int count, float width, Finish f) {
    constexpr float rise = .2f, run = .32f;
    for (int i = 0; i < count; ++i) {
        const float top = rise * float(i + 1);
        b.box(f, foot + dir * (run * (float(i) + .5f)) + Vec3{0, top * .5f, 0},
              dir.x != 0 ? Vec3{run, top, width} : Vec3{width, top, run}, true);
    }
}

void railing(Builder &b, Vec3 a, Vec3 c) {
    const float span = length(c - a);
    const int posts = std::max(2, static_cast<int>(span / 1.8f) + 1);
    for (int i = 0; i < posts; ++i)
        b.box(Iron, a + (c - a) * (float(i) / float(posts - 1)) + Vec3{0, .5f, 0}, {.08f, 1.f, .08f});
    b.tube(Copper, a + Vec3{0, 1.f, 0}, c + Vec3{0, 1.f, 0}, .05f, 8);
    b.tube(Iron, a + Vec3{0, .52f, 0}, c + Vec3{0, .52f, 0}, .03f, 6);
    b.block({std::min(a.x, c.x) - .05f, a.y, std::min(a.z, c.z) - .05f},
            {std::max(a.x, c.x) + .05f, a.y + 1.f, std::max(a.z, c.z) + .05f});
}

void deck(Builder &b, float x0, float x1, float z0, float z1, float top, float ground) {
    const Vec3 c{(x0 + x1) * .5f, top - .15f, (z0 + z1) * .5f};
    b.box(Walkway, c, {x1 - x0, .3f, z1 - z0}, true);
    b.box(Iron, c - Vec3{0, .23f, 0}, {x1 - x0 - .1f, .16f, z1 - z0 - .1f});
    // Posts around the edge, at most five metres apart.
    const int nx = std::max(2, static_cast<int>(std::ceil((x1 - x0) / 5.f)) + 1);
    const int nz = std::max(2, static_cast<int>(std::ceil((z1 - z0) / 5.f)) + 1);
    // std::lerp would round differently from the Rattle worker in some standard libraries.
    const auto between = [](float a, float c, int i, int count) { return a + (c - a) * (float(i) / float(count - 1)); };
    for (int i = 0; i < nx; ++i)
        for (int j = 0; j < nz; ++j) {
            if (i > 0 && i < nx - 1 && j > 0 && j < nz - 1)
                continue;
            const Vec3 p{between(x0 + .3f, x1 - .3f, i, nx), ground, between(z0 + .3f, z1 - .3f, j, nz)};
            b.box(Iron, p + Vec3{0, (top - .3f - ground) * .5f, 0}, {.2f, top - .3f - ground, .2f}, true);
        }
}

void ladder(Builder &b, Vec3 foot) {
    b.scene.ladders.push_back(foot);
    for (const float dx : {-.40f, .40f})
        b.tube(Copper, foot + Vec3{dx, 0, -.33f}, foot + Vec3{dx, 4.f, -.33f}, .061f);
    for (int j = 0; j <= 11; ++j) {
        const float y = .20f + float(j) * .29f;
        b.tube(Pearl, foot + Vec3{-.40f, y, -.32f}, foot + Vec3{.40f, y, -.32f}, .045f);
    }
}

void hangingLamp(Builder &b, Vec3 p, float roof, bool alongX, Finish tube, Vec3 rgb, bool flicker) {
    const auto size = [&](float length, float height, float width) {
        return alongX ? Vec3{length, height, width} : Vec3{width, height, length};
    };
    b.box(Black, p + Vec3{0, .14f, 0}, size(2.4f, .2f, .5f));
    b.box(tube, p, size(2.1f, .07f, .26f));
    for (const float end : {-1.f, 1.f}) {
        const Vec3 top = p + (alongX ? Vec3{end, .24f, 0} : Vec3{0, .24f, end});
        b.tube(Iron, top, {top.x, roof, top.z}, .03f, 6);
    }
    b.light(p - Vec3{0, .34f, 0}, rgb, .4f, flicker);
}

void wallLamp(Builder &b, const Frame &face, float along, float y, Finish tube, Vec3 rgb) {
    b.box(Gunmetal, face.at(along, y, .06f), face.size(.42f, 1.9f, .12f));
    b.box(tube, face.at(along, y, .14f), face.size(.2f, 1.6f, .06f));
    b.light(face.at(along, y, .62f), rgb, .35f);
}

void rack(Builder &b, const Frame &front) {
    b.box(Black, front.at(0, 1.15f, 0), front.size(1.f, 2.3f, .8f), true);
    b.box(Gunmetal, front.at(0, 2.33f, 0), front.size(1.06f, .06f, .86f));
    for (int i = 0; i < 5; ++i) {
        const float y = .42f + float(i) * .4f;
        b.box(Gunmetal, front.at(0, y, .405f), front.size(.86f, .3f, .012f));
        b.box(i % 3 == 1 ? Amber : Jade, front.at(-.24f, y + .08f, .415f), front.size(.3f, .04f, .012f));
    }
}

void desk(Builder &b, const Frame &front, Finish display) {
    b.box(Gunmetal, front.at(0, .425f, 0), front.size(2.2f, .85f, .9f), true);
    b.box(Black, front.at(0, .88f, 0), front.size(2.3f, .06f, 1.f));
    for (float side : {-.9f, .9f})
        b.box(Iron, front.at(side, 1.24f, -.25f), front.size(.065f, .64f, .045f));
    b.box(Iron, front.at(0, .965f, -.25f), front.size(1.85f, .07f, .06f));
    const Vec3 screen = front.at(0, 1.24f, -.25f);
    b.scene.terminals.push_back(screen);
    // Fixed monitors use the group slot for their text offset. Store both pages with the level's
    // immutable textures, so switching pages needs only the selected screen in the HUD packet.
    const auto offset = static_cast<unsigned>(b.scene.texels.size());
    if (b.scene.includes(b.room)) {
        const auto report = terminal::report(b.room, b.terminalCounts[b.room]++);
        const std::array lines{sectors[b.room].name, report.status, report.detail, report.heading, report.note, report.end};
        static_assert(lines.size() == 2 * gpu::kTerminalRows && gpu::kTerminalColumns % 4 == 0);
        for (auto line : lines) {
            for (unsigned x = 0; x < gpu::kTerminalColumns; x += 4) {
                unsigned word = 0;
                for (unsigned i = 0; i < 4; ++i) {
                    const unsigned ch = x + i < line.size() ? line[x + i] : ' ';
                    word |= ch << (8 * i);
                }
                b.scene.texels.push_back(word);
            }
        }
    }
    b.group(b.room, Motion::Fixed, -1, offset, screen);
    const Vec3 right = front.u * .85f, up{0, .24f, 0};
    b.quad(Terminal, screen - right - up, screen + right - up, screen + right + up, screen - right + up);
    b.group(b.room);
    b.box(display, front.at(.9f, 1.00f, -.245f), front.size(.035f, .025f, .02f));
    b.box(Pearl, front.at(0, .92f, .2f), front.size(1.2f, .03f, .3f));
}

void pipes(Builder &b, const Frame &wall, float from, float to, float y, int count) {
    for (int i = 0; i < count; ++i) {
        const float height = y + float(i) * .52f;
        b.tube(i % 2 ? Copper : Iron, wall.at(from, height, .24f), wall.at(to, height, .24f), .16f);
        for (float t = from + 1.2f; t < to; t += 3.2f)
            b.tube(Iron, wall.at(t, height, .24f), wall.at(t + .14f, height, .24f), .22f);
    }
}

void blower(Builder &b, Vec3 c, float radius) {
    const int room = b.room;
    const auto ring = [&](Finish finish, Vec3 centre, float r, float width) {
        constexpr int n = 32;
        for (int j = 0; j < n; ++j) {
            const float a = tau * float(j) / n, e = tau * float(j + 1) / n;
            const Vec3 u{std::cos(a), std::sin(a), 0}, v{std::cos(e), std::sin(e), 0};
            b.quad(finish, centre + u * (r - width), centre + u * r, centre + v * r, centre + v * (r - width));
        }
    };
    b.box(Gunmetal, c + Vec3{0, 0, .19f}, {radius * 2.48f, radius * 2.48f, .40f});
    b.tube(Black, c + Vec3{0, 0, -.04f}, c + Vec3{0, 0, .12f}, radius * 1.07f, 40);
    ring(Copper, c + Vec3{0, 0, -.14f}, radius * 1.12f, radius * .11f);
    b.group(room, Motion::Fan, -1, 0, c);
    for (int i = 0; i < 7; ++i) {
        const float a = tau * float(i) / 7;
        const Vec3 u{std::cos(a), std::sin(a), 0}, v{-u.y, u.x, 0};
        b.quad(Pearl, u * (radius * .16f), u * (radius * .96f) + v * (radius * .07f),
               u * (radius * .79f) + v * (radius * .40f) + Vec3{0, 0, -.075f},
               u * (radius * .31f) + v * (radius * .18f));
    }
    b.tube(Copper, {0, 0, -.155f}, {0, 0, 0}, radius * .22f, 16);
    b.group(room);
    ring(Iron, c + Vec3{0, 0, -.23f}, radius * .71f, .021f);
    for (const float j : {-1.f, 1.f})
        b.tube(Black, c + Vec3{j * radius * .83f, -radius * .7f, -.24f},
               c + Vec3{-j * radius * .83f, radius * .7f, -.24f}, .027f, 6);
}

void container(Builder &b, Vec3 base, bool alongX, Finish body) {
    const Frame f = facing(base, alongX ? Vec3{0, 0, 1} : Vec3{1, 0, 0}); // `u` is the long axis
    b.box(body, f.at(0, 1.3f, 0), f.size(6.1f, 2.6f, 2.44f), true);
    for (const float side : {-1.f, 1.f}) {
        for (int k = -5; k <= 5; ++k)
            b.box(body, f.at(float(k) * .52f, 1.3f, side * 1.235f), f.size(.14f, 2.3f, .06f));
        for (const float y : {.08f, 2.52f})
            b.box(Iron, f.at(0, y, side * 1.2f), f.size(6.16f, .16f, .1f));
        for (const float y : {.3f, 2.3f})
            b.tube(Pearl, f.at(side * 3.08f, y, -.9f), f.at(side * 3.08f, y, .9f), .03f, 6);
        for (const float z : {-.35f, .35f})
            b.tube(Pearl, f.at(side * 3.08f, .15f, z), f.at(side * 3.08f, 2.45f, z), .03f, 6);
    }
}

void basin(Builder &b, float x0, float x1, float z0, float z1, float bottom, float surface) {
    const Vec3 c{(x0 + x1) * .5f, surface, (z0 + z1) * .5f};
    b.scene.pools.push_back({b.room, c, (x1 - x0) * .5f, (z1 - z0) * .5f});
    b.box(BasinTile, {c.x, bottom - .1f, c.z}, {x1 - x0, .2f, z1 - z0}, true);
    constexpr float lining = .1f;
    const float rim = sectors[b.room].base;
    const float height = rim - bottom, middle = (rim + bottom) * .5f;
    for (const float x : {x0 + lining * .5f, x1 - lining * .5f})
        b.box(BasinTile, {x, middle, c.z}, {lining, height, z1 - z0}, true);
    for (const float z : {z0 + lining * .5f, z1 - lining * .5f})
        b.box(BasinTile, {c.x, middle, z}, {x1 - x0, height, lining}, true);
    b.quad(Water, {x0, surface, z0}, {x0, surface, z1}, {x1, surface, z1}, {x1, surface, z0});
}
