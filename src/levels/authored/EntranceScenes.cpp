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

void chain(const DetailFrame &f, Vec3 start, Vec3 end, int links) {
    const Vec3 delta = end - start;
    for (int i = 0; i <= links; ++i) {
        const auto p = start + delta * (float(i) / links);
        if (i % 2)
            f.rod(Iron, p - delta * (.75f / links), p + delta * (.75f / links), .038f);
        else
            f.ring(Gunmetal, p, .136f, .046f, 14);
    }
}

// A suspended casting ladle has tipped towards the mould. Sparks follow the splash in the trough.
void foundry(const DetailFrame &f) {
    f.sound(SceneLoop::Foundry, {.52f, .85f, kSoundFace}, 5.f);
    const Vec3 lip{-.78f, 2.71f, 0}, base{-1.97f, 3.61f, 0}, axis = base - lip;
    f.rod(Rust, lip, base, .91f, 32);
    for (float t : {0.f, .18f, .77f, .96f})
        f.rod(Gunmetal, lip + axis * t, lip + axis * (t + .08f), 1.01f, 32);
    f.rod(Ember, lip, lip - axis * .035f, .84f, 32);
    f.rod(Iron, {-1.34f, 3.12f, .72f}, {-1.34f, 3.12f, 1.09f}, .35f, 20);
    f.ring(Copper, {-1.34f, 3.12f, 1.1f}, .295f, .08f);
    for (int i = 0; i < 8; ++i) {
        const float a = tau * i / 8;
        const Vec3 p{-1.34f + .258f * std::cos(a), 3.12f + .258f * std::sin(a), 1.1f};
        f.rod(Black, p, p + Vec3{0, 0, .048f}, .041f);
    }
    chain(f, {-1.34f, 3.22f, 1.08f}, {-1.76f, 4.65f, .89f}, 10);
    chain(f, {-.81f, 3.38f, -.75f}, {-.12f, 4.65f, -.79f}, 8);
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
    for (int i = 0; i < scenery::sparkCount; ++i) {
        f.animate(scenery::spark, impact, float(i) / scenery::sparkCount);
        f.rod(i % 3 ? Amber : Ivory, impact, impact + Vec3{0, .081f, 0}, .011f);
    }
    f.still();
    chain(f, {-3.07f, .52f, 1.27f}, {-2.93f, 4.57f, 1.22f}, 26);
    chain(f, {3.04f, .51f, 1.28f}, {2.68f, 4.47f, 1.31f}, 26);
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
    f.oval(Basalt, {0, 3.56f, -.44f}, {.79f, .93f, .63f}, 24);
    f.oval(Basalt, {0, 3.27f, .06f}, {.45f, .36f, .82f}, 20);
    f.oval(Gold, {0, 3.3f, .78f}, {.205f, .119f, .122f});
    f.rod(Gold, {0, .1f, .61f}, {0, 2.88f, .61f}, .093f);
    f.animate(scenery::balance, {0, 2.48f, .61f});
    f.rod(Gold, {-2.6f, 2.14f, .61f}, {2.6f, 2.82f, .61f}, .067f);
    f.still();
    f.rod(Gold, {0, 2.48f, .43f}, {0, 2.48f, .81f}, .31f, 24);
    f.rod(Jade, {0, 2.48f, .81f}, {0, 2.48f, .85f}, .17f, 24);
    for (float s : kSides) {
        f.bend(Basalt, {s * .56f, 4, -.52f}, {s * .87f, 4.68f, -.6f}, {s * .99f, 5.18f, -.35f}, .31f, .015f);
        f.bend(Gold, {s * .53f, 4.08f, -.245f}, {s * .79f, 4.46f, -.35f}, {s * .96f, 5.08f, -.32f}, .128f, .01f);
        f.oval(Jade, {s * .366f, 3.71f, .126f}, {.17f, .061f, .055f});
        f.bend(Gold, {s * .16f, 3.77f, .21f}, {s * .4f, 3.99f, .19f}, {s * .72f, 3.88f, -.1f}, .048f, .077f);
        for (int i = 0; i < 11; ++i) {
            const float x = s * (.58f + .231f * i);
            f.bend(i % 2 ? Gold : Jade, {s * .48f, 2.97f, -.59f}, {x, 2.72f + i * .06f, -.59f},
                   {x + s * .4f, 2.09f + i * .21f, -.66f}, .151f, .024f);
        }
        const float x = s * scenery::panHook.x, y = 1.05f + s * scenery::panHook.y;
        f.animate(scenery::pan, {}, s);
        f.oval(Gold, {x, y, .61f}, {.72f, .145f, .67f}, 20);
        for (float a : kSides)
            f.rod(Gold, {x, y + 1.43f, .61f}, {x + a * .64f, y + .02f, .61f}, .018f);
        f.still();
        f.rod(Marble, {s * 3.69f, 0, .2f}, {s * 3.69f, 5.3f, .2f}, .36f, 20);
        for (float h : {.12f, .54f, 4.61f, 4.95f})
            f.rod(Gold, {s * 3.69f, h, .2f}, {s * 3.69f, h + .14f, .2f}, .458f, 20);
    }
    f.animate(scenery::pan, {}, -1);
    f.oval(Crimson, {-2.36f, 1.15f, .65f}, {.265f, .326f, .24f});
    f.bend(Blood, {-2.35f, 1.29f, .64f}, {-2.37f, 1.69f, .56f}, {-2.19f, 1.59f, .58f}, .093f, .061f);
    f.animate(scenery::pan, {}, 1);
    for (int i = 0; i < 9; ++i)
        for (float s : kSides)
            f.rod(Ivory, {2.22f + .03f * i, 1.5f + .081f * i, .61f},
                  {2.23f + .03f * i + .139f * s, 1.69f + .081f * i, .61f}, .032f);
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
        f.oval(Snow, {x, -.1f, 1.07f}, {.77f, .21f + .26f * height, .57f});
    }
    for (float s : kSides) {
        for (int i = 0; i < 4; ++i) {
            const float dx = .86f + i * .56f;
            f.bend(Mark, {s * dx, 3.2f - i * .32f, -.7f}, {s * (dx + 1.67f), 3.1f, -.34f},
                   {s * (dx + 1.04f), .22f, -.07f}, .148f, .035f);
        }
        f.oval(Mark, {s * .85f, 2.71f, -.16f}, {.64f, .72f, .56f}, 20);
        f.oval(Basalt, {s * .837f, 2.7f, .284f}, {.352f, .312f, .131f}, 20);
        f.bend(Mark, {s * .39f, 2.87f, .392f}, {s * .94f, 3.43f, .58f}, {s * 1.48f, 2.87f, .069f}, .174f, .094f);
        f.bend(Mark, {s * .53f, 2.49f, .402f}, {s * .94f, 2.21f, .478f}, {s * 1.27f, 2.65f, .187f}, .111f, .066f);
        for (int j = 0; j < 4; ++j)
            f.bend(Ice, {s * (.45f + j * .27f), 2.49f, .494f}, {s * (.48f + j * .27f), 2.16f, .54f},
                   {s * (.44f + j * .27f), 1.97f - .24f * (j % 2), .527f}, .073f, .006f);
        f.bend(Mark, {s * .94f, 2.21f, .03f}, {s * .83f, 1.34f, .63f}, {s * .44f, 1.26f, .61f}, .314f, .205f);
        f.bend(Pearl, {s * .57f, 1.84f, .56f}, {s * 1.2f, .48f, 1.07f}, {s * 2.02f, .91f, 1.17f}, .232f, .158f);
        f.bend(Pearl, {s * 2.02f, .91f, 1.17f}, {s * 2.94f, 1.37f, 1.27f}, {s * 2.67f, 2.54f, 1.19f}, .16f, .012f);
        for (int i = 0; i < 4; ++i) {
            const float x = s * (3.29f + i * .4f);
            f.bend(Ice, {x, 0, .35f}, {x - .37f * s, .83f, .61f}, {x - .26f * s, 1.7f + .72f * i, .6f}, .62f, .02f);
        }
        f.light({s * 2.84f, 1.18f, .52f}, {.54f, 7.9f, 16}, .39f);
    }
    f.oval(Mark, {0, 3.02f, -.41f}, {1.19f, 1.21f, .89f}, 24);
    f.oval(Mark, {0, 2.19f, .1f}, {.6f, .93f, .55f}, 18);
    f.oval(Basalt, {0, 2.05f, .506f}, {.27f, .56f, .205f});
    f.oval(Snow, {0, 4.04f, -.35f}, {.87f, .272f, .62f});
    constexpr int flakes = 36;
    for (int i = 0; i < flakes; ++i) {
        const float r = .012f + .005f * (i % 4);
        const Vec3 p{3.64f * std::sin(i * 2.4f), 5, 1 + .42f * std::cos(i * 5.f)};
        f.animate(scenery::snow, p, float(i) / flakes);
        f.oval(i % 4 ? Snow : Ivory, p, {r, r, r}, 6);
    }
    f.still();
    f.light({-.88f, 4.07f, 1.56f}, {2.4f, 4.8f, 6.7f}, .6f);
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
    a.rod(Panel, {-.12f, .37f, 0}, {.43f, -.36f, 0}, .358f, 18);
    a.rod(Gunmetal, {-.23f, .49f, 0}, {-.12f, .34f, 0}, .334f, 18);
    a.oval(Pearl, {-.417f, .704f, 0}, {.417f, .408f, .41f}, 24);
    a.oval(Black, {-.437f, .711f, .19f}, {.368f, .31f, .295f}, 24);
    a.bend(Arc, {-.694f, .84f, .35f}, {-.55f, .99f, .47f}, {-.41f, .945f, .374f}, .027f, .012f);
    a.rod(Amber, {-.829f, .687f, 0}, {-.763f, .687f, 0}, .106f);
    a.box(Gunmetal, {.14f, .094f, .345f}, {.402f, .25f, .09f});
    a.box(Jade, {.14f, .119f, .398f}, {.29f, .051f, .02f});
    for (int i = -1; i <= 1; ++i)
        a.box(i ? Amber : Black, {.14f + i * .092f, .038f, .398f}, {.064f, .041f, .02f});
    a.rod(Iron, {-.27f, .46f, -.34f}, {.51f, -.52f, -.34f}, .284f);
    a.bend(Black, {-.78f, .68f, -.01f}, {-.82f, .11f, .32f}, {-.048f, -.32f, .13f}, .047f, .038f);
    a.rod(Crimson, {.32f, -.24f, 0}, {.39f, -.335f, 0}, .366f, 18);
    const auto limb = [&](Vec3 joint, Vec3 elbow, Vec3 wrist, Vec3 hand, float r) {
        a.oval(Panel, joint, {r, r, r});
        a.rod(Pearl, joint, elbow, r);
        a.oval(Black, elbow, {r, r, r});
        a.rod(Panel, elbow, wrist, r * .88f);
        for (float t : {.14f, .28f, .42f})
            a.rod(Iron, elbow * (1 - t) + wrist * t, elbow * (.956f - t) + wrist * (t + .044f), r * .924f);
        a.rod(Crimson, wrist * .8f + elbow * .2f, wrist, r * .94f);
        a.rod(Black, wrist, hand, r * .84f);
        a.oval(Black, hand, {r * .76f, r * .76f, r * .76f});
    };
    limb({-.32f, .04f, 0}, {-.85f, -.19f, .19f}, {-1.18f, .24f, .32f}, {-1.33f, .34f, .45f}, .156f);
    limb({.25f, .41f, 0}, {.74f, .76f, -.02f}, {.95f, 1.22f, -.23f}, {1.13f, 1.34f, -.27f}, .157f);
    limb({.26f, -.428f, 0}, {.65f, -1.01f, .35f}, {1.34f, -1.13f, .25f}, {1.45f, -.92f, .42f}, .184f);
    limb({.58f, -.23f, 0}, {1.23f, -.45f, -.15f}, {1.95f, -.38f, -.39f}, {2.01f, -.16f, -.32f}, .181f);
    a.bend(Pearl, {.12f, -.3f, -.22f}, {-1.55f, -1.94f, .2f}, {-2.15f, -.97f, .37f}, .038f, .037f);
    a.still();
    a.bend(Pearl, {-2.53f, -.78f, .5f}, {-3.13f, -.38f, .7f}, {-3.46f, -1.59f, 1.15f}, .046f, .05f);
    for (int i = 0; i < 19; ++i) {
        const float t = i * 2.4f, r = .02f + .013f * (i % 5);
        const Vec3 p{3.24f * std::cos(t), 2.39f + 1.78f * std::sin(t), -.88f + .44f * std::cos(2 * t)};
        f.rod(i % 3 ? Iron : Pearl, p, p + Vec3{r, r * .61f, r}, r);
    }
    f.light({-2.47f, 3.69f, 1.18f}, {3, 5, 9}, .26f);
    f.light({1.34f, 1.48f, -.34f}, {9, 3, 1}, .43f);
}

// A heart hanging between the ribs of something far too big for this hall.
void heart(const DetailFrame &f) {
    f.sound(SceneLoop::Heart, {0, 3.04f, kSoundFace}, 6.f);
    f.sound(SceneLoop::Chains, {-1.85f, 3.4f, kSoundFace}, 4.f);
    f.box(Lava, {0, .04f, 0}, {10.5f, .22f, 3.64f});
    for (float s : kSides) {
        for (int i = 0; i < 5; ++i) {
            const float x = 4.68f - i * .61f, h = 5.79f - i * .63f;
            f.bend(Mark, {s * x, -.02f, -.98f}, {s * (x + .49f), h * .94f, -.33f}, {s * (x - 1.21f), h, .35f}, .323f,
                   .016f);
            f.bend(Blood, {s * .56f, 3.02f, -.75f}, {s * (x - .35f), 1.61f, -1.32f}, {s * x, .1f, -1.19f}, .087f, .17f);
        }
        chain(f, {s * .75f, 3.46f, .27f}, {s * 2.85f, 6.28f, .36f}, 22);
        chain(f, {s * .77f, 2.44f, .31f}, {s * 2.44f, .05f, .78f}, 18);
    }
    f.animate(scenery::beat, {0, 3.04f, 0});
    f.bend(Crimson, {-.44f, 3.67f, -.26f}, {-.34f, 5.46f, -.5f}, {.99f, 4.38f, -.39f}, .37f, .25f);
    f.bend(Blood, {.86f, 4.55f, -.4f}, {1.38f, 4.18f, -.33f}, {.39f, 3.49f, -.09f}, .29f, .33f);
    for (int i = -1; i <= 1; ++i)
        f.bend(Flesh, {.12f + i * .26f, 4.61f, -.32f}, {.15f + i * .29f, 5.21f, -.35f},
               {.35f + i * .44f, 5.49f - .11f * i, -.39f}, .136f, .086f);
    f.oval(Blood, {-.51f, 3.17f, 0}, {.897f, 1.03f, .74f}, 24);
    f.oval(Flesh, {.47f, 3.09f, 0}, {.86f, .94f, .78f}, 24);
    f.bend(Crimson, {-.12f, 3.25f, -.12f}, {0, 2.03f, .01f}, {.51f, 1.38f, .09f}, 1.19f, .112f);
    f.bend(Blood, {.68f, 3.97f, .38f}, {-.49f, 3.2f, 1.53f}, {.43f, 1.66f, .43f}, .124f, .024f);
    for (int i = 0; i < 6; ++i) {
        const float h = 3.61f - .25f * i;
        for (float s : kSides)
            f.bend(i % 2 ? Blood : Red, {.15f, h, .92f - .06f * i}, {s * .53f, h - .11f, 1.01f - .065f * i},
                   {s * (1.22f - .097f * i), h - .37f, .27f}, .045f, .008f);
    }
    f.still();
    f.rod(Blood, {.51f, 1.43f, .08f}, {.51f, .12f, .08f}, .031f);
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
    f.oval(Slate, {0, 2.7f, -.32f}, {1.25f, 1.39f, .938f}, 24);
    f.oval(Gunmetal, {0, 2.27f, .11f}, {1.22f, .77f, .69f}, 20);
    for (float s : kSides) {
        f.oval(Amber, {s * .66f, 2.53f, .66f}, {.301f, .287f, .147f}, 20);
        f.oval(Black, {s * .66f, 2.53f, .784f}, {.217f, .066f, .037f});
        f.bend(Slate, {s * .29f, 2.68f, .81f}, {s * .58f, 3.08f, .7f}, {s * 1.07f, 2.83f, .29f}, .11f, .15f);
        for (int j = 0; j < 7; ++j) {
            const float x = .22f + .112f * j, h = .46f + .45f * std::sin(j * .46f);
            const float z = -.32f + .938f * std::sqrt(1 - x * x / (1.25f * 1.25f) - h * h / (1.39f * 1.39f));
            f.oval(Jade, {s * x, 2.7f + h, z}, {.048f, .036f, .032f}, 8);
        }
        for (int i = 0; i < 4; ++i) {
            const float x = .46f + i * .77f, h = .46f + i * .64f + s * .16f;
            const Vec3 a{s * (.14f + i * .26f), 2.08f, .59f - .16f * i};
            const Vec3 control{s * (x - .4f), -.1f + i * .33f, 1.39f}, end{s * x, h, .91f};
            f.animate(scenery::tentacle, a, i * .21f + s * .13f);
            f.bend(Slate, a, control, end, .248f, .126f);
            f.bend(Slate, end, {s * (x + .4f), h + .72f, .91f}, {s * (x - .1f), h + .83f, .56f}, .13f, .012f);
            for (int j = 1; j <= 7; ++j) {
                const float t = float(j) / 8, u = 1 - t;
                const Vec3 p = a * (u * u) + control * (2 * t * u) + end * (t * t);
                f.ring(i % 2 ? Pearl : Jade, p + Vec3{0, 0, .269f - .12f * t}, .087f - .036f * t, .027f, 12);
            }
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
        for (int i = 0; i < 6; ++i) {
            const float x = .22f + i * .13f;
            f.bend(i % 2 ? Black : Copper, {s * x, 2.57f, -.21f}, {s * (1.4f + .35f * i), 3.2f, .62f},
                   {s * (x + .41f), 4.52f, .11f}, .049f, .06f);
        }
    }
    f.ring(Gold, {0, 2.5f, -.55f}, 1.33f, .1f);
    f.ring(Jade, {0, 2.5f, -.51f}, 1.16f, .026f);
    f.animate(scenery::skull, {0, 2.52f, 0});
    f.oval(Pearl, {0, 2.52f, .01f}, {.798f, .829f, .664f}, 26);
    f.oval(Mark, {0, 2.05f, .15f}, {.55f, .52f, .53f}, 18);
    f.oval(Black, {0, 2.03f, .653f}, {.103f, .158f, .078f});
    for (float s : kSides) {
        f.rod(Copper, {s * .68f, 2.52f, 0}, {s * .969f, 2.52f, 0}, .34f, 24);
        f.oval(Black, {s * .314f, 2.39f, .575f}, {.27f, .238f, .132f}, 18);
        f.oval(Jade, {s * .301f, 2.39f, .697f}, {.058f, .06f, .052f});
    }
    for (int i = -3; i <= 3; ++i)
        f.box(Marble, {i * .104f, 1.789f, .604f - i * i * .012f}, {.086f, .226f, .139f});
    f.still();
    for (float s : kSides) {
        f.box(Timber, {s * .6f, .48f, .53f}, {.22f, .96f, .96f});
        f.rod(Gold, {s * .68f, .92f, .23f}, {s * .68f, .92f, 1.25f}, .14f);
        f.bend(Mark, {s * .015f, .985f, .69f}, {s * .33f, 1.36f, .69f}, {s * 1.08f, 1.12f, .69f}, .08f, .067f);
        for (int i = 0; i < 13; ++i) {
            const float u = i * .088f;
            const float y = 1.015f + .216f * std::sin(u * 2.36f);
            f.box(Pearl, {s * u, y, .81f}, {.094f, .125f, 1.21f});
            if (i > 1 && i < 12)
                for (int j = 0; j < 7; ++j)
                    f.box(Timber, {s * u, y + .064f, .35f + j * .139f}, {.071f, .006f, .024f});
        }
    }
    f.box(Planks, {0, .85f, .7f}, {2.68f, .15f, 1.57f});
    f.text(Amber, "INDEX  0001", {0, .849f, 1.487f}, .017f);
    f.light({.15f, 1.37f, 1.07f}, {.45f, 5, 4.1f}, .21f);
    f.light({-1.42f, 3.32f, 1.07f}, {7.4f, 3.08f, .7f}, .38f);
    f.light({2.27f, 2.26f, .84f}, {5, 1.99f, .41f}, .34f);
}

// A vacant throne. The suspended crown and two points of light are all that remains of its occupant.
void throne(const DetailFrame &f) {
    f.sound(SceneLoop::Crown, {0, 2.84f, kSoundFace}, 5.f);
    for (int i = 0; i < 3; ++i)
        f.box(Basalt, {0, .1f + .198f * i, -.33f}, {5.62f - .79f * i, .2f, 3.71f - i * .44f});
    f.box(Gunmetal, {0, .89f, -.2f}, {1.97f, .61f, 1.54f});
    f.box(Crimson, {0, 1.23f, -.2f}, {1.84f, .16f, 1.53f});
    f.box(Crimson, {0, 2.21f, -.95f}, {1.72f, 2.53f, .24f});
    for (int i = -4; i <= 4; ++i) {
        const float h = 4.29f - .214f * std::abs(i);
        f.rod(Iron, {i * .24f, .65f, -1.13f}, {i * .24f, h - .2f, -1.13f}, .126f);
        f.oval(Gold, {i * .24f, h - .19f, -1.13f}, {.12f, .21f, .12f});
    }
    for (float s : kSides) {
        f.box(Gunmetal, {s * .941f, 1.14f, -.18f}, {.253f, 1.16f, 1.67f});
        f.rod(Gold, {s * .941f, 1.71f, -.95f}, {s * .941f, 1.71f, .62f}, .113f);
        f.oval(Gold, {s * .941f, 1.71f, .62f}, {.17f, .17f, .17f});
        f.oval(Violet, {s * .168f, 2.41f, -.12f}, {.083f, .023f, .029f});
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
    f.rod(Gold, {0, 2.74f, -.1f}, {0, 2.89f, -.1f}, .563f, 24);
    for (int i = 0; i < 12; ++i) {
        const float a = tau * i / 12;
        const Vec3 out{std::cos(a), 0, std::sin(a)};
        f.bend(Gold, Vec3{0, 2.84f, -.1f} + out * .51f, Vec3{0, 3.08f, -.1f} + out * .48f,
               Vec3{0, i % 2 ? 3.51f : 3.29f, -.1f} + out * .69f, .123f, .011f);
        f.oval(i % 2 ? Violet : Red, Vec3{0, 2.826f, -.1f} + out * .56f, {.055f, .065f, .055f}, 10);
    }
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
