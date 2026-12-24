// Wall reliefs and suspended structures. All coordinates are local to the finished deck.
// This pass has no collision, RNG draws, actor slots or persistent state.
#include "levels/Objectives.h"
#include "levels/rooms/RoomArchitecture.h"
#include "world/DetailFrame.h"

#include <cmath>

namespace {
constexpr float kBayWidth = 6.f;
constexpr float kJambMargin = 1.1f;
constexpr std::array kSides{-1.f, 1.f};

void duct(const DetailFrame &f, float h, bool wet, int variant) {
    const Finish pipe = wet ? Copper : Iron;
    f.box(Gunmetal, {0, 1.02f, .036f}, {5.8f, 2.04f, .08f});
    for (float y : {.18f, 1.96f})
        f.box(Iron, {0, y, .09f}, {5.84f, .085f, .085f});
    for (float x : kSides) {
        f.box(Black, {x * 2.62f, h / 2, .064f}, {.38f, h, .14f});
        f.box(Iron, {x * 2.62f, h / 2, .15f}, {.16f, h, .06f});
        for (float y : {1.87f, h - .66f})
            f.box(Stripe, {x * 2.62f, y, .18f}, {.41f, .25f, .06f});
    }
    const float y = h - .63f;
    f.rod(pipe, {-2.94f, y, .38f}, {2.94f, y, .38f}, .27f, 14);
    for (float x : {-2.6f, -1.2f, 1.2f, 2.6f})
        f.rod(Gunmetal, {x - .074f, y, .38f}, {x + .074f, y, .38f}, .325f, 14);
    if (wet) {
        f.box(Black, {0, 2.03f, .085f}, {4.56f, 3.69f, .06f});
        for (int j = -4; j <= 4; ++j) {
            const float x = .46f * j;
            f.box(Tile, {x, 2, .135f}, {.39f, 3.52f, .062f});
            f.box(Jade, {x, 2.9f + .07f * j, .18f}, {.035f, 1.18f, .024f});
        }
        f.ring(Iron, {0, 2.1f, .22f}, 1.58f, .23f);
        f.ring(Copper, {0, 2.1f, .224f}, 1.46f, .04f);
    } else {
        for (int i = 0; i < 7; ++i)
            f.box(Black, {0, .48f + i * .18f, .09f}, {3.75f, .085f, .075f});
        if (variant % 2 == 0) {
            f.box(Black, {0, y - .59f, .25f}, {3.1f, .41f, .5f});
            f.box(Ivory, {0, y - .65f, .505f}, {2.8f, .095f, .04f});
        }
    }
}

void furnace(const DetailFrame &f, float h, int variant) {
    f.box(Soot, {0, h * .5f, .03f}, {5.72f, h, .07f});
    for (float side : kSides) {
        const float x = side * 2.57f;
        f.box(Rust, {x, h * .5f, .085f}, {.46f, h, .18f});
        for (int j = 0; j < 5; ++j)
            f.box(Gunmetal, {x, .35f + j * .9f, .18f}, {.52f, .14f, .08f});
    }
    f.box(Black, {0, 2.46f, .082f}, {4.18f, 3.7f, .11f});
    f.box(variant % 3 ? Lava : Rust, {0, 2.5f, .15f}, {3.73f, 3.22f, .04f});
    for (int j = -5; j <= 5; ++j)
        f.box(Gunmetal, {j * .35f, 2.47f, .185f}, {.235f, 3.37f, .095f});
    for (float y : {1.04f, 2.6f, 4.f})
        f.box(Rust, {0, y, .23f}, {4.12f, .21f, .065f});
    f.box(Black, {0, h - .15f, .43f}, {5.8f, .28f, .9f});
}

void colonnade(const DetailFrame &f, float h, int variant) {
    for (float side : kSides) {
        const float x = side * 2.42f;
        f.box(Marble, {x, h * .5f, .07f}, {.74f, h, .16f});
        for (int i = -2; i <= 2; ++i)
            f.rod(Sandstone, {x + i * .136f, .47f, .153f}, {x + i * .136f, h - .51f, .153f}, .068f);
        for (float y : {.27f, h - .32f}) {
            f.box(Marble, {x, y, .13f}, {1.08f, .44f, .28f});
            f.box(Gold, {x, y + .14f, .27f}, {1.11f, .069f, .08f});
        }
    }
    f.box(Mossy, {0, 2.26f, .026f}, {3.88f, 4.52f, .06f});
    f.box(Gold, {0, h - .19f, .29f}, {5.91f, .28f, .62f});
    for (int j = 0; j < 3; ++j)
        f.ring(j == 1 ? Marble : Gold, {0, 3.03f, .082f}, 1.38f - j * .27f, .12f, 24);
    for (int i = 0; i < 8; ++i) {
        const float a = tau * (i + .5f * (variant % 2)) / 8;
        f.rod(Gold, {0, 3.03f, .13f}, {1.66f * std::cos(a), 3.03f + 1.66f * std::sin(a), .13f}, .046f);
    }
    f.ring(Amber, {0, 3.03f, .19f}, .45f, .068f);
}

void iceShelf(const DetailFrame &f, float h, int variant) {
    // Uneven fractured faces with a snow cornice and tapered, faceted icicles.
    const auto world = [&](float x, float y, float z) { return f.point({x, y, z}); };
    const auto ledge = [&](int i) {
        return world(-2.95f + i * .59f, h - .43f + .32f * std::sin(7.5f * i + variant),
                     .94f + .39f * std::cos(2.f * i + variant));
    };
    for (int i = 0; i < 10; ++i) {
        const Vec3 left = ledge(i), right = ledge(i + 1);
        const float x = -2.95f + i * .59f;
        const Vec3 foot = world(x, 0, .1f), next = world(x + .59f, 0, .1f);
        f.b.triangle(Ice, foot, next, right);
        f.b.triangle(i % 4 ? Ice : Snow, foot, right, left);
        f.b.quad(Snow, left, right, world(x + .59f, h + 1.5f, .22f), world(x, h + 1.5f, .22f));
        const Vec3 tip = left - Vec3{.07f, .42f + .79f * std::abs(std::sin(i * 2.8f + variant)), -.09f};
        for (int j = 0; j < 5; ++j) {
            auto rim = [&](float a) { return left + f.direction({.15f * std::cos(a), .09f, .15f * std::sin(a)}); };
            f.b.triangle(Ice, rim(j * tau / 5), rim((j + 1) * tau / 5), tip);
        }
    }
}

void viewport(const DetailFrame &f, float h, int variant) {
    const Vec3 centre{0, h * .54f, .041f};
    f.b.group(f.b.room, Motion::Fixed, -1, 0, f.point(centre));
    f.box(variant % 3 == 0 ? Planet : Dawn, centre, {5.55f, h * .79f, .039f});
    f.still();
    for (float s : kSides) {
        f.box(Gunmetal, {s * 2.85f, h * .5f, .098f}, {.3f, h, .2f});
        f.box(Pearl, {s * 2.66f, h * .54f, .09f}, {.16f, h * .82f, .15f});
        const float y = h * (.54f + .4f * s);
        f.box(Black, {0, y, .115f}, {5.54f, .21f, .23f});
        f.box(Arc, {0, y, .236f}, {2.7f, .032f, .021f});
        for (float edge : kSides)
            f.rod(Iron, {edge * 2.7f, y - s * .72f, .127f}, {edge * 2.f, y, .127f}, .129f);
    }
}

void stacks(const DetailFrame &f, float h, int variant) {
    constexpr std::array bindings{Crimson, Olive, Timber, Slate, Soot, Planks, Black};
    f.box(Timber, {0, h * .5f, .068f}, {5.84f, h, .17f});
    // A continuous shelf backing hides the pages. Draw only the leather spines and
    // gilt bands instead of constructing six faces for every book in the level.
    const auto spineFace = [&](Finish finish, float x, float y, float w, float height, float z) {
        const float left = x - w * .5f, right = x + w * .5f;
        f.b.quad(finish, f.point({left, y, z}), f.point({right, y, z}),
                 f.point({right, y + height, z}), f.point({left, y + height, z}));
    };
    for (int row = 0; row * .54f < h - .57f; ++row) {
        const float y = row * .54f + .12f;
        f.box(Planks, {0, y, .1f}, {5.75f, .09f, .22f});
        for (int i = 0; i < 23; ++i) {
            const unsigned id = (variant + 71 * row + 31 * i + 13 * i * row) % 101;
            const float height = .29f + .032f * (id % 6);
            const float x = (i - 11) * .241f;
            spineFace(bindings[id % bindings.size()], x, y + .045f, .226f, height, .16f);
            if (id % 3 == 0)
                spineFace(Gold, x, y + .1275f, .174f, .025f, .164f);
        }
    }
    for (float s : kSides)
        f.box(Timber, {s * 2.84f, h * .5f, .16f}, {.18f, h, .22f});
    f.box(Timber, {0, h - .15f, .51f}, {5.89f, .3f, 1.04f});
    for (int i = -5; i <= 5; ++i)
        f.box(Iron, {i * .56f, h + .42f, .98f}, {.047f, .88f, .047f});
    f.box(Gold, {0, h + .86f, .98f}, {5.9f, .064f, .084f});
}

void lancet(const DetailFrame &f, float h, bool infernal) {
    const Finish frame = infernal ? Pearl : Gunmetal;
    const Finish light = infernal ? Lava : Violet;
    const float peak = h + .25f;
    for (float s : kSides) {
        for (int i = 0; i < 3; ++i) {
            const float x = s * (.27f + i * .54f);
            const float top = peak - std::abs(x) * 1.35f;
            f.box(Black, {x, top * .5f, .033f}, {.54f, top, .08f});
            f.box(light, {x, top * .5f + .3f, .082f}, {infernal ? .14f : .32f, top - .8f, .026f});
        }
        const float r = s * 1.93f;
        f.rod(Basalt, {r, .12f, .12f}, {r, peak - 2.4f, .12f}, .174f);
        f.rod(frame, {r, peak - 2.4f, .15f}, {s * 1.36f, peak - 1.21f, .15f}, .145f);
        f.rod(frame, {s * 1.36f, peak - 1.21f, .15f}, {0, peak, .15f}, .145f);
        for (float y : {1.f, 2.35f})
            f.rod(frame, {0, y, .146f}, {s * 1.64f, y + .96f, .146f}, .067f);
    }
    f.ring(infernal ? Crimson : Gold, {0, peak - 1.55f, .24f}, .78f, .125f, 24);
    f.ring(Black, {0, peak - 1.55f, .25f}, .48f, .14f, 24);
}

void wallBay(const DetailFrame &f, float h, int stage, int variant) {
    switch (stage) {
    case levels::Base:
        duct(f, h, false, variant);
        break;
    case levels::Foundry:
        furnace(f, h, variant);
        break;
    case levels::Temple:
        colonnade(f, h, variant);
        break;
    case levels::Glacier:
        iceShelf(f, h, variant);
        break;
    case levels::Orbital:
        viewport(f, h, variant);
        break;
    case levels::Inferno:
        lancet(f, h, true);
        break;
    case levels::Reservoir:
        duct(f, h, true, variant);
        break;
    case levels::Archive:
        stacks(f, h, variant);
        break;
    case levels::Citadel:
        lancet(f, h, false);
        break;
    }
}

// Floor detailing is flush with the deck, never crossing a pool or a casting channel.
void floorInsets(Builder &b, RoomRect plot, int stage) {
    if (b.room == b.scene.casting.room || b.room == b.scene.pump.room ||
        std::ranges::any_of(b.scene.pools, [&](const PoolSurface &pool) { return pool.room == b.room; }))
        return;
    const Vec3 origin = plot.centre() + Vec3{0, sectors[b.room].base, 0};
    const bool across = (b.room % 2) != 0;
    const DetailFrame f{b, facing(origin, across ? Vec3{1, 0, 0} : Vec3{0, 0, 1})};
    const float run = .5f * (across ? plot.x1 - plot.x0 : plot.z1 - plot.z0) - 1.2f;
    if (run < 5 || std::min(plot.x1 - plot.x0, plot.z1 - plot.z0) < 10)
        return;
    const bool sanctuary = levels::usesMasonry(stage);
    const bool archive = stage == levels::Archive;
    const bool foundry = stage == levels::Foundry;
    if (sanctuary || archive) {
        const Finish border = stage == levels::Inferno ? Soot : archive ? Timber : Iron;
        const Finish metal = stage == levels::Inferno ? Copper : Gold;
        for (float side : kSides) {
            f.box(border, {side * 2.58f, .002f, 0}, {.54f, .007f, run * 2});
            for (float d : kSides)
                f.box(metal, {side * 2.58f + d * .194f, .006f, 0}, {.044f, .004f, run * 2});
            for (float z = -run + .44f; z < run - .22f; z += .84f) {
                f.box(metal, {side * 2.58f, .006f, z}, {.21f, .004f, .21f});
                f.box(border, {side * 2.58f, .009f, z}, {.112f, .003f, .112f});
            }
        }
        return;
    }
    if (stage == levels::Glacier)
        return;
    const float gauge = foundry ? .91f : 2.44f;
    for (float side : kSides) {
        const float x = side * gauge;
        f.box(Black, {x, .001f, 0}, {.45f, .009f, run * 2});
        for (float d : kSides)
            f.box(Iron, {x + d * .209f, .006f, 0}, {.048f, .009f, run * 2});
        if (foundry) {
            f.box(Rust, {x, .009f, 0}, {.154f, .024f, run * 2});
            f.box(Iron, {x, .023f, 0}, {.097f, .008f, run * 2});
            continue;
        }
        const int slots = int(run * 10);
        for (int j = 0; j < slots; ++j) {
            const float z = run * (2.f * (j + .5f) / slots - 1.f);
            f.box(Gunmetal, {x, .008f, z}, {.363f, .008f, .108f});
            if (j % 16 == 4) {
                f.box(Iron, {x - side * .37f, .002f, z}, {.198f, .009f, .94f});
                f.box(stage == levels::Orbital ? Ivory : Jade, {x - side * .37f, .007f, z}, {.056f, .006f, .68f});
            }
        }
    }
    if (foundry)
        for (float z = -run + .35f; z < run; z += .93f)
            f.box(Timber, {0, .003f, z}, {2.51f, .01f, .27f});
}

void spine(Builder &b, RoomRect plot, int stage, float roof) {
    const auto c = plot.centre();
    const float d = (plot.z1 - plot.z0) * .5f - 1.6f;
    if (d < 3 || roof < sectors[b.room].base + 5.65f)
        return;
    const DetailFrame f{b, facing({c.x, roof, c.z}, {0, 0, 1})};
    const bool stone = levels::usesMasonry(stage);
    const Finish body = stone                      ? (stage == levels::Temple ? Sandstone : Basalt)
                        : stage == levels::Archive ? Timber
                                                   : Gunmetal;
    const Finish edge = stone ? Gold : stage == levels::Foundry ? Rust : Iron;
    for (float s : kSides) {
        f.box(body, {s * 1.28f, -.3f, 0}, {.27f, .62f, 2 * d});
        f.box(edge, {s * 1.28f, -.63f, 0}, {.42f, .09f, 2 * d});
        if (!stone && stage != levels::Archive)
            f.rod(stage == levels::Reservoir ? Copper : Iron, {s * .85f, -.32f, -d}, {s * .85f, -.32f, d}, .17f);
    }
    const int count = int(d / 1.7f);
    for (int i = 0; i <= count; ++i) {
        const float z = d * (2.f * i / count - 1);
        f.box(body, {0, -.34f, z}, {2.35f, .41f, .23f});
        if (stone) {
            for (float s : kSides)
                f.rod(edge, {s * 1.23f, -.14f, z}, {0, -.97f, z}, .08f);
        } else {
            f.box(edge, {0, -.67f, z}, {3.15f, .12f, .095f});
        }
    }
}
} // namespace

void dressArchitecture(Builder &b, int room, bool entrance) {
    if (room == sector::intake)
        return;
    b.group(room);
    const Sector &s = sectors[room];
    const float height = s.roof - s.base;
    if (height < 4.65f)
        return;
    const float h = std::clamp(height - 1.85f, 4.f, 6.7f);
    // At most two pools of light, separated across the room. Keep every level's lamp
    // list stable even while only its neighbour's geometry is resident.
    constexpr std::array<Vec3, kLevels> accent{{{8, 4.1f, 1.7f},
                                                {15, 3.4f, .6f},
                                                {11, 6.4f, 2.4f},
                                                {2.1f, 6.7f, 11},
                                                {2.9f, 5.3f, 10},
                                                {14, 2.1f, .52f},
                                                {1.8f, 7.3f, 6.8f},
                                                {10, 4.8f, 1.9f},
                                                {6.1f, 2.5f, 10}}};
    int index = room;
    int lights = 0;
    Vec3 previous{};
    s.perimeter([&](bool alongX, float plane, float from, float to, float inward) {
        // Preserve the full recessed exhibit wall, including the side lighting.
        const bool west = s.level == levels::Foundry || s.level == levels::Citadel;
        if (entrance && alongX != west && inward > 0)
            return;
        const Vec3 normal = alongX ? Vec3{0, 0, inward} : Vec3{inward, 0, 0};
        const float face = plane + wallThickness * inward;
        const int bays = int((to - from - .65f) / kBayWidth);
        for (int i = 0; i < bays; ++i) {
            const float u = from + (i + .5f) * (to - from) / bays;
            const auto overlapsDoor = [&](std::size_t id) {
                const Door &door = doors[id];
                return door.alongX == alongX && std::abs((alongX ? door.z : door.x) - plane) < .02f &&
                       std::abs((alongX ? door.x : door.z) - u) < kBayWidth * .5f + doorHalfWidth + kJambMargin;
            };
            if (std::ranges::any_of(roomDoors[room], overlapsDoor))
                continue;
            const Vec3 at = alongX ? Vec3{u, s.base, face} : Vec3{face, s.base, u};
            if (s.level != levels::Glacier && s.level != levels::Archive && (i + room) % 3 == 2 && bays > 2)
                continue;
            const DetailFrame bay{b, facing(at, normal)};
            if (b.scene.includes(room))
                wallBay(bay, h, s.level, index);
            if (lights < 2 && (lights == 0 || length(at - previous) > 12.f) &&
                (s.level != levels::Foundry || index % 3)) {
                bay.light({0, 3.1f, 1.02f}, accent[s.level], .58f);
                previous = at;
                ++lights;
            }
            ++index;
        }
    });
    if (!b.scene.includes(room))
        return;
    for (int i = 0; i < s.plots; ++i) {
        const RoomRect plot = s.plots > 1 ? s.hallPlots[i] : s.hall();
        spine(b, plot, s.level, s.roof);
        if (!entrance && s.plots == 1)
            floorInsets(b, plot, s.level);
    }
}
