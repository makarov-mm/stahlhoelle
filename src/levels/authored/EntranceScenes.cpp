// Sight lines through the closed outer walls of the eight arrival halls.
#include "levels/authored/SceneryMotion.h"
#include "levels/rooms/CampaignRooms.h"
#include "world/DetailFrame.h"

#include <cmath>
#include <stdexcept>

namespace {
constexpr float kFront = 1.65f;
constexpr float kSoundFace = kFront + .08f; // on the listener's side of the recess
constexpr float kBack = -2.f;
constexpr float kSides[]{-1.f, 1.f};

// A suspended casting ladle has tipped towards the mould. Sparks follow the splash in the trough.
void foundry(const DetailFrame &f) {
    f.sound(SceneLoop::Foundry, {.52f, .85f, kSoundFace}, 5.f);
    f.model("foundry_ladle", {}, {1.15f, 1.15f, 1.15f});
    for (float s : kSides) {
        f.box(Soot, {s * 3.63f, 2.15f, -.4f}, {.78f, 4.5f, 2.22f});
        for (int i = 0; i < 9; ++i)
            f.box(Rust, {s * 3.61f, .3f + i * .48f, .75f}, {.91f, .14f, .21f});
        f.box(Iron, {0, .39f, s * .75f}, {6.85f, .73f, .22f});
        for (float x = -3; x <= 3; x += .75f)
            f.box(Black, {x, .4f, s * .88f}, {.11f, .81f, .16f});
    }
    for (float x : {1.19f, 2.54f}) {
        f.box(Amber, {x, 2.48f, -1.84f}, {1.04f, 2.36f, .1f});
        f.rod(Amber, {x, 3.65f, -1.9f}, {x, 3.65f, -1.79f}, .52f, 24);
        for (int i = -2; i <= 2; ++i)
            f.box(Black, {x + i * .218f, 2.7f, -1.7f}, {.079f, 3.f, .1f});
    }
    f.box(Lava, {0, .61f, 0}, {6.83f, .12f, 1.34f});
    for (int i = -2; i <= 2; ++i) {
        const float z = .09f * i;
        f.bend(i % 2 ? Amber : Ember, {-.75f, 2.73f, z}, {.38f, 2.11f, z}, {.52f, .63f, z}, .17f, .073f);
    }
    constexpr Vec3 impact{.52f, .69f, 0};
    f.b.scene.hearths.push_back({f.b.room, f.point(impact)});
    for (int i = 0; i < scenery::sparkCount; ++i) {
        f.animate(scenery::spark, impact, float(i) / scenery::sparkCount);
        f.rod(i % 3 ? Amber : Ivory, impact, impact + Vec3{0, .081f, 0}, .011f);
    }
    f.still();
    f.light({.56f, 1.42f, .68f}, {17, 3.1f, .34f}, .43f);
    f.light({-2.27f, 3.1f, 1.54f}, {3, 5, 6}, .35f);
}

// A jackal guards the original silver mirror. The heart weighs more than the feather.
void judgment(const DetailFrame &f) {
    f.sound(SceneLoop::Scales, {0, 2.48f, kSoundFace}, 4.5f);
    f.box(Gold, {0, 2.6f, -1.87f}, {6.4f, 4.89f, .14f});
    f.box(Silver, {0, 2.6f, -1.79f}, {6.1f, 4.58f, .05f});
    f.ring(Amber, {0, 3.53f, -.93f}, 1.46f, .064f, 64);
    f.ring(Gold, {0, 3.53f, -.95f}, 1.35f, .17f, 64);
    f.model("judgment_anubis", {}, {1.15f, 1.15f, 1.15f});
    f.animate(scenery::balance, {0, 2.48f, .61f});
    f.model("judgment_beam", {}, {1.15f, 1.15f, 1.15f});
    f.still();
    for (float s : kSides) {
        f.rod(Marble, {s * 3.69f, 0, .2f}, {s * 3.69f, 5.3f, .2f}, .36f, 20);
        for (float h : {.12f, .54f, 4.61f, 4.95f})
            f.rod(Gold, {s * 3.69f, h, .2f}, {s * 3.69f, h + .14f, .2f}, .458f, 20);
    }
    f.animate(scenery::pan, {}, -1);
    f.model("judgment_heart", {}, {1.2f, 1.2f, 1.2f});
    f.animate(scenery::pan, {}, 1);
    f.model("judgment_feather", {}, {1.15f, 1.15f, 1.15f});
    f.still();
    f.light({0, 3.87f, 1.6f}, {14, 8, 2}, .55f);
    f.light({-2.36f, 1.62f, 1.39f}, {2.6f, .9f, .24f}, .26f);
}

// A dig site opened through blue ice. Only the skull and first ribs have been uncovered.
void permafrost(const DetailFrame &f) {
    f.sound(SceneLoop::Ice, {0, 2.9f, kSoundFace}, 5.f);
    for (int i = -10; i <= 10; ++i) {
        const float x = i * .45f, height = .93f + .78f * std::sin(i * 5.f);
        f.rod(Ice, {x, 0, -1.45f}, {x + .4f, 5.3f, -1.57f}, .35f, 10);
        f.bend(Ice, {x, 5.26f, .85f}, {x - .04f, 4.93f, .87f}, {x, 5.1f - height, .82f}, .186f, .005f);
    }
    for (float s : kSides) {
        for (int j = 0; j < 4; ++j)
            f.bend(Ice, {s * (.45f + j * .27f), 2.49f, .494f}, {s * (.48f + j * .27f), 2.16f, .54f},
                   {s * (.44f + j * .27f), 1.97f - .24f * (j % 2), .527f}, .073f, .006f);
        for (int i = 0; i < 4; ++i) {
            const float x = s * (3.29f + i * .4f);
            f.bend(Ice, {x, 0, .35f}, {x - .37f * s, .83f, .61f}, {x - .26f * s, 1.7f + .72f * i, .6f}, .62f, .02f);
        }
        f.light({s * 2.84f, 1.18f, .52f}, {.54f, 7.9f, 16}, .39f);
    }
    f.model("permafrost_leviathan", {}, {1.15f, 1.15f, 1.15f});
    constexpr int flakes = 36;
    for (int i = 0; i < flakes; ++i) {
        const float r = .012f + .005f * (i % 4);
        const Vec3 p{3.64f * std::sin(i * 2.4f), 5, 1 + .42f * std::cos(i * 5.f)};
        f.animate(scenery::snow, p, float(i) / flakes);
        f.oval(i % 4 ? Snow : Ivory, p, {r, r, r}, 6);
    }
    f.still();
    f.light({-.88f, 4.07f, 1.56f}, {2.4f, 4.8f, 6.7f}, .6f);
    f.box(Glass, {0, 2.62f, 1.425f}, {9.34f, 5.02f, .041f});
}

void adrift(const DetailFrame &f) {
    f.sound(SceneLoop::Orbit, {-.87f, 2.5f, kSoundFace}, 4.f);
    // The sky uses the window centre as its parallax origin, independently of the drifting crew member.
    const Vec3 sky{0, 2.58f, kBack + .12f};
    f.b.group(f.b.room, Motion::Fixed, -1, 0, f.point(sky));
    f.box(Planet, sky, {10.1f, 4.8f, .08f});
    f.b.group(f.b.room);
    for (float s : kSides) {
        for (float x : {3.85f, 4.66f})
            f.box(Gunmetal, {s * x, 2.33f, 1.48f}, {.21f, 4.7f, .41f});
        f.box(Arc, {s * 4.66f, 2.3f, 1.698f}, {.046f, 3.15f, .05f});
        for (float y : {.14f, 4.48f})
            f.rod(Panel, {s * 3.16f, y, 1.56f}, {s * 3.85f, y < 1 ? .85f : 3.74f, 1.56f}, .116f);
    }
    const auto a = f.at({-.87f, 2.5f, .05f});
    a.animate(scenery::drift, {});
    a.model("adrift_astronaut", {}, {1.15f, 1.15f, 1.15f});
    a.still();
    a.bend(Pearl, {-2.53f, -.78f, .5f}, {-3.13f, -.38f, .7f}, {-3.46f, -1.59f, 1.15f}, .046f, .05f);
    for (int i = 0; i < 19; ++i) {
        const float t = i * 2.4f, r = .02f + .013f * (i % 5);
        const Vec3 p{3.24f * std::cos(t), 2.39f + 1.78f * std::sin(t), -.88f + .44f * std::cos(2 * t)};
        f.rod(i % 3 ? Iron : Pearl, p, p + Vec3{r, r * .61f, r}, r);
    }
    f.light({-2.47f, 3.69f, 1.18f}, {3, 5, 9}, .26f);
    f.light({1.34f, 1.48f, -.34f}, {9, 3, 1}, .43f);
    f.box(Glass, {0, 2.32f, 1.425f}, {9.74f, 4.42f, .041f});
}

// A heart hanging between the ribs of something far too big for this hall.
void heart(const DetailFrame &f) {
    f.sound(SceneLoop::Heart, {0, 3.04f, kSoundFace}, 6.f);
    f.sound(SceneLoop::Chains, {-1.85f, 3.4f, kSoundFace}, 4.f);
    f.box(Lava, {0, .04f, 0}, {10.5f, .22f, 3.64f});
    f.model("heart_chamber", {}, {1.15f, 1.15f, 1.15f});
    f.animate(scenery::beat, {0, 3.04f, 0});
    f.model("heart_organ", {}, {1.2f, 1.2f, 1.2f});
    f.still();
    constexpr int cinders = 25;
    for (int i = 0; i < cinders; ++i) {
        const float a = i * 2.4f, r = .012f + .007f * (i % 3);
        const Vec3 p{3.8f * std::sin(a), .18f, 1.15f * std::cos(a)};
        f.animate(scenery::cinder, p, float(i) / cinders);
        f.oval(Ember, p, {r, 1.55f * r, r}, 6);
    }
    f.still();
    f.light({.28f, 1.03f, 1.28f}, {21, 2, .17f}, .45f);
    f.light({-1.6f, 4.5f, 1.32f}, {12, 4.2f, 2.84f}, .33f);
}

// A deep-water animal filling the maintenance hatch. The floodlit suckers face the glass.
void floodgate(const DetailFrame &f) {
    f.sound(SceneLoop::Reservoir, {0, 2.18f, kSoundFace}, 5.f);
    const Vec3 centre{0, 2.18f, 1.47f};
    f.box(Black, {0, 2.17f, -1.85f}, {7.2f, 4.4f, .1f});
    f.ring(Iron, centre, 2.17f, .29f, 64);
    f.ring(Jade, centre + Vec3{0, 0, .034f}, 1.92f, .039f, 64);
    for (int i = 0; i < 32; ++i) {
        const float a = tau * i / 32;
        const Vec3 p = centre + Vec3{2.047f * std::cos(a), 2.047f * std::sin(a), 0};
        f.rod(i % 4 ? Gunmetal : Copper, p, p + Vec3{0, 0, .098f}, .07f);
    }
    f.model("floodgate_cephalopod", {}, {1.2f, 1.2f, 1.2f});
    for (float s : kSides) {
        for (int i = 0; i < 4; ++i) {
            const Vec3 a{s * (.14f + i * .26f), 2.08f, .59f - .16f * i};
            const float roll = s * (.26f * i - .22f);
            const float scale = .88f + .08f * i;
            f.animate(scenery::tentacle, a, i * .21f + s * .13f, roll, scale);
            f.model(s < 0 ? "floodgate_tentacle_l" : "floodgate_tentacle_r", {}, {1.2f, 1.2f, 1.2f});
        }
        constexpr int bubbles = 18;
        for (int i = 0; i < bubbles; ++i) {
            const float r = .014f + .008f * (i % 4);
            const Vec3 start{s * (1.39f + .285f * std::sin(7.f * i)), .14f, 1.1f};
            f.animate(scenery::foam, start, float(i) / bubbles + s * .17f);
            f.oval(i % 3 ? Enamel : Jade, start, {r, r, r}, 8);
        }
        f.still();
        f.light({s * 1.29f, 3.48f, 1.28f}, {.38f, 8, 11}, .24f);
    }
    f.box(Glass, {0, 2.16f, 1.425f}, {7.1f, 4.32f, .041f});
}

// Memory is catalogued on paper and in the nervous system of the last librarian.
void memory(const DetailFrame &f) {
    f.sound(SceneLoop::Archive, {0, 1.65f, kSoundFace}, 3.8f);
    for (float s : kSides) {
        for (int j = 0; j < 6; ++j) {
            const float y = .19f + .686f * j;
            f.box(Planks, {s * 2.46f, y, -.77f}, {1.86f, .09f, 1.08f});
            for (int k = 0; k < 10; ++k) {
                constexpr Finish covers[]{Crimson, Olive, Timber, Rust, Slate};
                const float x = s * (1.71f + .172f * k);
                const float h = .46f + .104f * std::sin(k + j * 7.f);
                f.box(covers[(k * 3 + j) % 5], {x, y + h / 2 + .05f, -.61f}, {.157f, h, .67f});
                for (float line : {.14f, h - .016f})
                    f.box(Gold, {x, y + line, -.267f}, {.149f, .024f, .027f});
            }
        }
        f.box(Timber, {s * 1.49f, 2.17f, -.74f}, {.17f, 4.38f, 1.08f});
        f.box(Gold, {s * 1.49f, 2.17f, -.18f}, {.065f, 4.24f, .064f});
    }
    f.ring(Gold, {0, 2.5f, -.55f}, 1.33f, .1f);
    f.ring(Jade, {0, 2.5f, -.51f}, 1.16f, .026f);
    f.animate(scenery::skull, {0, 2.52f, 0});
    f.model("memory_librarian", {}, {1.15f, 1.15f, 1.15f});
    f.still();
    f.model("memory_lectern", {}, {1.15f, 1.15f, 1.15f});
    f.box(Planks, {0, .85f, .7f}, {2.68f, .15f, 1.57f});
    f.text(Amber, "INDEX  0001", {0, .849f, 1.487f}, .017f);
    f.light({.15f, 1.37f, 1.07f}, {.45f, 5, 4.1f}, .21f);
    f.light({-1.42f, 3.32f, 1.07f}, {7.4f, 3.08f, .7f}, .38f);
    f.light({2.27f, 2.26f, .84f}, {5, 1.99f, .41f}, .34f);
    f.box(Glass, {0, 2.17f, 1.425f}, {6.74f, 4.12f, .041f});
}

// A vacant throne. The suspended crown and two points of light are all that remains of its occupant.
void throne(const DetailFrame &f) {
    f.sound(SceneLoop::Crown, {0, 2.84f, kSoundFace}, 5.f);
    for (int i = 0; i < 3; ++i)
        f.box(Basalt, {0, .1f + .198f * i, -.33f}, {5.62f - .79f * i, .2f, 3.71f - i * .44f});
    f.model("throne_seat", {}, {1.15f, 1.15f, 1.15f});
    for (float s : kSides) {
        const float x = s * 1.72f;
        f.box(Violet, {x, 1.89f, -1.83f}, {.71f, 2.84f, .08f});
        for (float a : kSides) {
            f.rod(Basalt, {x + a * .38f, .1f, -1.68f}, {x + a * .38f, 3.29f, -1.68f}, .085f);
            f.rod(Basalt, {x + a * .38f, 3.29f, -1.68f}, {x, 4.01f, -1.68f}, .085f);
            f.b.triangle(Violet, f.point({x + a * .36f, 3.28f, -1.8f}), f.point({x, 3.99f, -1.8f}),
                         f.point({x, 3.28f, -1.8f}));
            f.rod(Black, {x + a * .31f, 2.82f, -1.71f}, {x, 2.34f, -1.71f}, .045f);
        }
        f.rod(Black, {x, .4f, -1.7f}, {x, 3.92f, -1.7f}, .042f);
        f.box(Crimson, {s * 2.74f, 2.95f, -.14f}, {.93f, 2.8f, .13f});
        for (float a : kSides) {
            f.box(Gold, {s * 2.74f + a * .402f, 2.95f, -.061f}, {.04f, 2.8f, .021f});
            f.rod(Gold, {s * 2.74f + a * .28f, 3.13f, -.045f}, {s * 2.74f, 2.31f, -.045f}, .044f);
        }
        f.ring(Gold, {s * 2.74f, 3.23f, -.035f}, .225f, .055f);
        for (int i = 0; i < 4; ++i) {
            const float px = s * (1.51f + i * .35f), h = 1.34f - .18f * i;
            f.rod(Mark, {px, .19f, .94f}, {px, h, .94f}, .066f);
            f.animate(scenery::flame, {px, h, .94f}, i * .37f + s * .1f);
            f.oval(Ember, {px, h + .088f, .94f}, {.043f, .106f, .043f});
            f.still();
        }
        f.light({s * 2.01f, 1.44f, 1.07f}, {6.1f, 2.31f, .49f}, .31f);
    }
    f.animate(scenery::crown, {0, 2.84f, -.1f});
    f.model("throne_crown", {}, {1.15f, 1.15f, 1.15f});
    f.still();
    f.light({-.42f, 3.37f, 1.16f}, {2.8f, 1.1f, 4}, .28f);
}

struct Entrance {
    WallRecess opening;
    Finish lining;
    void (*build)(const DetailFrame &);
};

Entrance entrance(int room) {
    switch (room) {
    case sector::cellar:
        return {{Side::xLo, 8.6f, 4.36f}, Brick, foundry};
    case sector::antechamber:
        return {{Side::zLo, 8.6f, 5.29f}, Sandstone, judgment};
    case sector::landing:
        return {{Side::zLo, 9.6f, 5.25f}, Ice, permafrost};
    case sector::airlock:
        return {{Side::zLo, 10, 4.65f}, Gunmetal, adrift};
    case sector::threshold:
        return {{Side::zLo, 10.4f, 6}, Basalt, heart};
    case sector::spillway:
        return {{Side::zLo, 7, 4.35f}, Iron, floodgate};
    case sector::receiving:
        return {{Side::zLo, 7, 4.35f}, Timber, memory};
    case sector::breach:
        return {{Side::xLo, 7, 4.35f}, Basalt, throne};
    default:
        throw std::logic_error("No entrance scene for this sector");
    }
}
} // namespace

void entranceShell(Builder &b, int room, Finish floor, bool pilasters, Trim trim) {
    const auto [opening, lining, build] = entrance(room);
    trim.recess = opening;
    shell(b, room, floor, pilasters, trim);
    const auto wall = wallFrame(room, opening.side);
    const DetailFrame f{b, facing(wall.at(0, floorY, -kFront), wall.n)};
    const float w = opening.width, h = opening.height;
    const float depth = kFront - kBack, mid = (kFront + kBack) / 2;
    f.box(lining, {0, h / 2, kBack}, {w, h, .12f});
    for (float s : kSides) {
        f.box(lining, {s * w / 2, h / 2, mid}, {.12f, h, depth});
        f.box(trim.beam, {s * w / 2, h / 2, kFront}, {.27f, h, .28f});
    }
    for (float y : {0.f, h}) {
        f.box(lining, {0, y, mid}, {w, .12f, depth});
        f.box(trim.beam, {0, y, kFront}, {w, .21f, .27f});
    }
    build(f);
}
