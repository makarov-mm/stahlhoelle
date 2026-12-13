// The three sealed observation bays between the piers of the west intake gallery.
#include "levels/authored/Rooms.h"
#include "levels/authored/SceneryMotion.h"
#include "world/DetailFrame.h"

#include <cmath>

namespace {
constexpr float kWallFace = -10.825f;
constexpr float kBayDepth = 2.8f;
constexpr float kBayHalfWidth = 2.36f;
constexpr float kBayHeight = 4.5f;
constexpr float kPierSpacing = 6.f;
constexpr float kFront = kBayDepth / 2;
// Emit just inside the gallery, so the bay's sealed collision plane does not muffle its own sound.
constexpr float kSoundFace = kFront + .08f;

using Bay = DetailFrame;

void enclosure(const Bay &bay, std::string_view name, Finish accent) {
    bay.box(Gunmetal, {0, kBayHeight / 2, -kFront}, {4.8f, kBayHeight, .16f});
    for (float y : {0.f, kBayHeight})
        bay.box(Iron, {0, y, 0}, {4.8f, .16f, kBayDepth});
    for (float side : {-1.f, 1.f}) {
        const float x = side * kBayHalfWidth;
        bay.box(Slate, {x, kBayHeight / 2, 0}, {.12f, kBayHeight, kBayDepth});
        bay.box(Iron, {x, kBayHeight / 2, kFront}, {.28f, kBayHeight, .32f});
        bay.box(Black, {x, 2.2f, kFront + .17f}, {.16f, 3.8f, .06f});
        for (float y : {.65f, 3.75f})
            bay.box(accent, {x, y, kFront + .21f}, {.07f, .54f, .04f});
        for (float y : {.23f, 3.98f})
            bay.box(Stripe, {side * 1.94f, y, kFront + .12f}, {.54f, .14f, .04f});
        for (int i = 0; i < 3; ++i) {
            const float px = side * (1.76f + i * .2f);
            bay.rod(i == 1 ? Copper : Iron, {px, 0, -1}, {px, kBayHeight, -1}, .081f);
        }
    }
    bay.box(Gunmetal, {0, .13f, kFront}, {4.6f, .26f, .22f});
    bay.box(Black, {0, 4.18f, kFront}, {4.6f, .59f, .22f});
    bay.text(accent, name, {0, 4.18f, kFront + .12f}, .043f);
    bay.box(accent, {0, 3.89f, kFront}, {3.2f, .027f, .28f});
}

void specimen(const Bay &pod, bool mature) {
    const Finish shell = mature ? Pearl : Flesh;
    const Finish eyes = mature ? Red : Amber;
    const float head = mature ? 2.64f : 2.46f;
    pod.animate(scenery::specimen, {0, 2, 0}, mature ? 0.f : .43f);
    pod.oval(Flesh, {0, 1.94f, -.06f}, {.29f, .56f, .23f});
    pod.oval(Blood, {0, 2.17f, .02f}, {.39f, .36f, .26f});
    pod.oval(shell, {0, head, .19f}, {.27f, mature ? .32f : .385f, .32f}, 20);
    pod.oval(Black, {0, head - .12f, .43f}, {.17f, .135f, .092f});
    for (float s : {-1.f, 1.f}) {
        // Exposed ribs, curled legs and long grasping hands.
        for (int i = 0; i < 5; ++i) {
            const float y = 2.34f - .11f * i;
            pod.bend(shell, {s * (.37f - .025f * i), y, 0}, {s * .28f, y - .1f, .35f},
                     {s * .032f, y - .04f, .29f - .017f * i}, .06f, .026f);
        }
        const float knee = mature ? 1.19f + s * .12f : 1.66f + s * .11f;
        pod.bend(Flesh, {s * .12f, 1.59f, -.08f}, {s * .32f, 1.49f, .12f}, {s * .27f, knee, .34f}, .17f, .12f);
        pod.oval(shell, {s * .27f, knee, .34f}, {.12f, .15f, .14f});
        pod.bend(shell, {s * .27f, knee, .34f}, {s * .21f, knee - .38f, .16f}, {s * .14f, knee - .48f, -.23f}, .105f,
                 .055f);
        pod.bend(Flesh, {s * .14f, knee - .48f, -.23f}, {s * .13f, knee - .6f, -.14f}, {s * .23f, knee - .62f, .06f},
                 .078f, .009f);
        const float hand = mature ? 1.5f + .14f * s : 2.19f;
        const float wrist = mature ? .48f : .24f;
        pod.oval(shell, {s * .4f, 2.32f, 0}, {.183f, .193f, .2f});
        pod.bend(Flesh, {s * .38f, 2.3f, 0}, {s * .57f, 2.14f, -.17f}, {s * .56f, 1.89f, -.06f}, .145f, .084f);
        pod.bend(shell, {s * .56f, 1.89f, -.06f}, {s * .64f, 1.78f, .18f}, {s * wrist, hand, .39f}, .124f, .061f);
        pod.oval(Flesh, {s * wrist, hand, .39f}, {.11f, .12f, .075f});
        for (int i = -1; i <= 1; ++i) {
            const float x = s * wrist + i * .067f;
            pod.bend(Pearl, {x, hand, .42f}, {x + i * .04f, hand - .18f, .53f}, {x - s * .098f, hand - .26f, .53f},
                     .034f, .004f);
            const float tooth = s * (.027f + (i + 1) * .047f);
            pod.bend(Pearl, {tooth, head - .054f, .502f}, {tooth, head - .103f, .55f},
                     {tooth, head - .154f - .016f * i, .52f}, .024f, .003f);
        }
        pod.oval(Black, {s * .125f, head + .026f, .461f}, {.115f, .091f, .048f});
        pod.oval(eyes, {s * .126f, head + .026f, .501f}, {.051f, .028f, .022f});
        if (mature)
            pod.bend(Pearl, {s * .19f, head + .14f, .18f}, {s * .56f, 2.98f, .1f}, {s * .35f, 3.28f, -.15f}, .125f,
                     .008f);
        pod.bend(Black, {s * .16f, head, .02f}, {s * .74f, 2.72f, -.54f}, {s * .27f, 3.52f, -.18f}, .055f, .07f);
    }
    pod.bend(Crimson, {0, 1.68f, .15f}, {-.79f, 1.46f, .3f}, {-.39f, .37f, -.13f}, .064f, .048f);
    pod.still();
}

void incubator(const Bay &pod, bool mature) {
    const unsigned id = mature ? 0 : 1;
    auto &scene = pod.b.scene;
    scene.pods[id] = pod.point({0, 0, kFront + 1.6f});
    const auto first = scene.decorations.size();
    pod.sound(mature ? SceneLoop::IncubatorA : SceneLoop::IncubatorB, {0, 1.76f, kSoundFace}, 3.2f);
    constexpr float radius = .84f;
    const Finish glow = mature ? Jade : Violet;
    const auto drum = [&](Finish m, float y, float top, float r) { pod.rod(m, {0, y, 0}, {0, top, 0}, r, 40); };
    drum(Gunmetal, 0, .47f, .98f);
    drum(Gunmetal, 3.44f, 3.81f, .98f);
    drum(Iron, 3.8f, kBayHeight, .5f);
    pod.b.group(pod.b.room, Motion::Capsule, -1, id);
    drum(Glass, .46f, 3.45f, radius);
    drum(Water, 3.31f, 3.33f, radius - .008f);
    pod.still();
    for (float y : {.36f, 3.4f}) {
        drum(Copper, y, y + .09f, .94f);
        drum(glow, y + .09f, y + .13f, .88f);
    }
    for (float s : {-1.f, 1.f}) {
        pod.rod(Iron, {s * radius, .43f, 0}, {s * radius, 3.49f, 0}, .082f);
        pod.rod(glow, {s * .56f, .44f, -.67f}, {s * .56f, 3.45f, -.67f}, .047f);
        pod.bend(Copper, {s * .64f, 3.75f, 0}, {s * .83f, 4.23f, -.68f}, {s * .4f, 4.5f, -.72f}, .081f, .081f);
        // Uneven trails of gas under the meniscus. These are highlights, not extra refracting shells.
        constexpr int bubbles = 21;
        for (int i = 0; i < bubbles; ++i) {
            const float a = i * 2.4f + s;
            const float r = .009f + .014f * (.5f + .5f * std::sin(i * 3.7f + s));
            const Vec3 start{s * .53f + .095f * std::sin(a), .49f, .44f + .057f * std::cos(a)};
            pod.animate(scenery::bubble, start, float(i) / bubbles + s * .13f + (mature ? 0.f : .37f));
            pod.oval(i % 4 ? Enamel : glow, start, {r, r, r}, 6);
        }
        pod.still();
    }
    for (int i = -4; i <= 4; ++i) {
        const float a = i * .32f;
        const Vec3 out{std::sin(a), 0, std::cos(a)};
        const Vec3 bolt{0, 3.645f, 0};
        pod.rod(Iron, bolt + out * .96f, bolt + out * 1.03f, .067f);
        pod.rod(Black, bolt + out * 1.03f, bolt + out * 1.04f, .032f);
    }
    pod.box(Black, {0, .25f, .99f}, {.93f, .29f, .06f});
    pod.text(glow, mature ? "A-07" : "A-08", {0, .25f, 1.03f}, .029f);
    pod.light({0, 2.95f, .66f}, mature ? Vec3{.74f, 3.8f, 3.2f} : Vec3{2.8f, 1.3f, 4.8f}, .18f);
    pod.light({0, .61f, -.34f}, mature ? Vec3{.1f, 5, 4} : Vec3{2, .4f, 6}, .21f);
    specimen(pod, mature);
    for (auto i = first; i < scene.decorations.size(); ++i)
        scene.decorations[i].podMask = 1u << id;
}

// A recovery suit left on the slab. The head is still sealed in its helmet.
void remains(const Bay &table) {
    table.oval(Blood, {-.21f, 1.21f, .22f}, {.87f, .013f, .32f});
    table.oval(Blood, {.68f, 1.21f, .39f}, {.49f, .012f, .25f});
    for (int i = 0; i < 13; ++i) {
        const float x = -.7f + .115f * i;
        table.oval(Blood, {x, 1.211f, .46f + .14f * std::sin(i * 2.4f)}, {.027f, .012f, .023f}, 8);
    }
    table.oval(Olive, {-.3f, 1.39f, -.06f}, {.44f, .19f, .28f}, 20);
    table.oval(Black, {.11f, 1.35f, -.06f}, {.21f, .147f, .25f});
    table.oval(Olive, {.26f, 1.36f, -.06f}, {.21f, .158f, .26f});
    table.rod(Iron, {-.74f, 1.42f, -.06f}, {-.65f, 1.42f, -.06f}, .167f);
    table.oval(Pearl, {-.9f, 1.4f, -.06f}, {.216f, .21f, .207f}, 20);
    table.oval(Gunmetal, {-.88f, 1.49f, .009f}, {.17f, .15f, .16f}, 20);
    table.rod(Iron, {-.92f, 1.39f, .087f}, {-.92f, 1.39f, .18f}, .082f);
    table.rod(Amber, {-.92f, 1.39f, .181f}, {-.92f, 1.39f, .188f}, .039f);
    table.bend(Black, {-.82f, 1.5f, .13f}, {-.95f, 1.19f, .46f}, {-.62f, 1.22f, .55f}, .033f, .032f);
    for (int i = 0; i < 5; ++i)
        table.box(Iron, {-.775f, 1.539f + .012f * i, .084f - .022f * i}, {.092f, .01f, .014f});
    // Belt, cuff seals, knee pad and segmented overboots.
    table.rod(Black, {.056f, 1.368f, -.06f}, {.17f, 1.368f, -.06f}, .207f);
    table.box(Iron, {.12f, 1.568f, -.06f}, {.097f, .032f, .15f});
    table.box(Gunmetal, {.11f, 1.394f, .171f}, {.154f, .164f, .122f});
    table.box(Copper, {.11f, 1.429f, .233f}, {.049f, .047f, .015f});
    table.rod(Gunmetal, {.202f, 1.289f, .469f}, {.303f, 1.285f, .482f}, .092f);
    table.rod(Copper, {.234f, 1.289f, .472f}, {.257f, 1.287f, .476f}, .096f);
    table.oval(Iron, {.65f, 1.41f, -.206f}, {.104f, .084f, .117f});
    for (int i = 0; i < 3; ++i) {
        const float x = .93f + i * .051f;
        table.rod(Iron, {x, 1.31f, -.22f}, {x + .017f, 1.31f, -.22f}, .123f);
        table.rod(Black, {x, 1.31f, .4f}, {x + .031f, 1.31f, .4f}, .106f);
    }
    table.box(Gunmetal, {1.214f, 1.399f, -.22f}, {.046f, .376f, .198f});
    table.box(Gunmetal, {1.297f, 1.32f, .35f}, {.044f, .188f, .341f});
    for (float s : {-1.f, 1.f}) {
        table.oval(Iron, {-.56f, 1.41f, -.06f + s * .293f}, {.15f, .13f, .126f});
        table.box(Copper, {-.46f, 1.524f, -.06f + s * .192f}, {.31f, .036f, .05f});
    }
    table.oval(Blood, {-.305f, 1.536f, -.056f}, {.264f, .065f, .156f});
    table.oval(Flesh, {-.28f, 1.576f, -.057f}, {.124f, .054f, .095f});
    for (int i = 0; i < 5; ++i) {
        const float x = -.51f + i * .078f;
        for (float s : {-1.f, 1.f})
            table.bend(Pearl, {x, 1.52f, -.06f + .174f * s}, {x, 1.68f, -.06f + .142f * s},
                       {x + .026f, 1.65f, -.06f + .077f * s}, .019f, .014f);
    }
    table.rod(Olive, {-.56f, 1.37f, -.37f}, {-.17f, 1.3f, -.48f}, .092f);
    table.rod(Black, {-.17f, 1.3f, -.48f}, {.21f, 1.28f, -.48f}, .075f);
    table.rod(Olive, {-.53f, 1.37f, .275f}, {-.33f, 1.304f, .36f}, .092f);
    table.oval(Blood, {-.325f, 1.304f, .36f}, {.058f, .094f, .097f});
    table.rod(Olive, {-.02f, 1.295f, .44f}, {.325f, 1.284f, .485f}, .081f);
    table.oval(Blood, {-.02f, 1.295f, .44f}, {.056f, .081f, .083f});
    table.oval(Black, {.395f, 1.28f, .49f}, {.115f, .072f, .085f});
    for (int i = 0; i < 4; ++i)
        table.rod(Black, {.44f, 1.27f, .43f + .036f * i}, {.55f, 1.239f, .45f + .038f * i}, .018f);
    table.rod(Olive, {.28f, 1.35f, -.194f}, {1.03f, 1.303f, -.22f}, .109f);
    table.rod(Black, {.888f, 1.31f, -.22f}, {1.16f, 1.31f, -.22f}, .115f);
    table.oval(Black, {1.132f, 1.412f, -.22f}, {.092f, .2f, .114f});
    table.rod(Olive, {.28f, 1.35f, .082f}, {.58f, 1.343f, .115f}, .123f);
    table.oval(Blood, {.58f, 1.343f, .115f}, {.061f, .122f, .122f});
    table.rod(Pearl, {.6f, 1.34f, .117f}, {.699f, 1.333f, .122f}, .033f);
    table.rod(Olive, {.8f, 1.308f, .36f}, {1.15f, 1.31f, .41f}, .092f);
    table.oval(Blood, {.8f, 1.308f, .36f}, {.046f, .099f, .098f});
    table.oval(Black, {1.21f, 1.32f, .35f}, {.1f, .104f, .189f});
}

void autopsy(const Bay &bay) {
    bay.sound(SceneLoop::Monitor, {.45f, 2.32f, kSoundFace}, 2.8f);
    bay.box(Gunmetal, {0, .56f, .22f}, {1.38f, 1.12f, .82f});
    bay.box(Iron, {0, 1.07f, .22f}, {2.89f, .19f, 1.48f});
    bay.box(Pearl, {0, 1.16f, .22f}, {2.85f, .092f, 1.46f});
    bay.box(Red, {0, .977f, .947f}, {2.4f, .035f, .04f});
    bay.text(Mark, "B-14", {0, .67f, .642f}, .036f);
    remains(bay.at({0, 0, .22f}));
    for (float x : {-.33f, -.26f, .79f, .835f, .94f}) {
        const float h = .18f + .136f * std::sin(x * 37);
        bay.box(Blood, {x, 1.21f - h / 2, .962f}, {.024f, h, .018f});
        bay.box(Blood, {x, 1.21f, .846f}, {.03f, .009f, .24f});
    }
    // Suspended surgical luminaire with a ring of cold lenses.
    bay.rod(Iron, {-.27f, 2.98f, .28f}, {-.27f, kBayHeight, .28f}, .083f);
    bay.rod(Pearl, {-.27f, 2.9f, .28f}, {-.27f, 3.08f, .28f}, .48f, 32);
    bay.rod(Black, {-.27f, 2.88f, .28f}, {-.27f, 2.92f, .28f}, .427f, 32);
    for (int i = 0; i < 8; ++i) {
        const float a = tau * i / 8;
        bay.oval(Ivory, {-.27f + .302f * std::cos(a), 2.879f, .28f + .302f * std::sin(a)}, {.09f, .038f, .09f});
    }
    bay.light({-.27f, 2.7f, .45f}, {2.3f, 3.6f, 4.1f}, .31f);
    for (float s : {-1.f, 1.f}) {
        bay.box(Iron, {s * 1.88f, 1.34f, -.51f}, {.64f, 2.58f, .55f});
        for (int i = 0; i < 7; ++i) {
            const float y = .37f + .34f * i;
            bay.box(Pearl, {s * 1.88f, y, -.21f}, {.57f, .29f, .08f});
            bay.box(Black, {s * 1.88f, y + .04f, -.15f}, {.26f, .05f, .05f});
        }
        bay.bend(Black, {s * 1.15f, 4.2f, -.84f}, {s * 1.9f, 3.1f, 0}, {s * 1.72f, 2.63f, -.45f}, .04f, .04f);
    }
    // Wall-mounted perfusion unit with two reservoirs and a line running to the table.
    for (float x : {-1.25f, -.94f}) {
        bay.rod(Iron, {x, 2.89f, -.72f}, {x, 3.52f, -.72f}, .038f);
        bay.rod(Pearl, {x, 2.65f, -.72f}, {x, 2.92f, -.72f}, .107f);
        bay.rod(Crimson, {x, 2.29f, -.72f}, {x, 2.66f, -.72f}, .107f);
        bay.rod(Black, {x, 2.23f, -.72f}, {x, 2.3f, -.72f}, .068f);
        bay.bend(Crimson, {x, 2.24f, -.72f}, {x - .1f, 1.23f, -.56f}, {-.37f, 1.31f, -.16f}, .017f, .015f);
    }
    bay.box(Iron, {-1.1f, 3.52f, -.97f}, {.7f, .07f, .72f});
    bay.box(Black, {.45f, 2.32f, -1.14f}, {2.37f, 1.12f, .23f});
    bay.text(Red, "NO PULSE", {.35f, 2.56f, -1.01f}, .035f);
    using scenery::signal;
    for (int i = 1; i < std::ssize(signal); ++i)
        bay.rod(Red, signal[i - 1], signal[i], .014f);
    const auto cursor = signal[0] + Vec3{0, 0, .026f};
    bay.animate(scenery::trace, cursor);
    bay.oval(Ivory, cursor, {.048f, .036f, .022f});
    bay.still();
    bay.light({.58f, 2.21f, -.81f}, {5.4f, .15f, .04f}, .35f);
}

void observer(const Bay &bay) {
    bay.sound(SceneLoop::Observer, {0, 2.08f, kSoundFace}, 3.4f);
    constexpr Vec3 hub{0, 2.08f, -.16f};
    const auto polar = [hub](float angle, float radius, float depth) {
        return hub + Vec3{radius * std::cos(angle), radius * std::sin(angle), depth};
    };
    const auto disk = [&](Finish m, float r, float front) {
        bay.rod(m, hub + Vec3{0, 0, front - .16f}, hub + Vec3{0, 0, front}, r, 56);
    };
    disk(Iron, 1.76f, -.51f);
    disk(Copper, 1.68f, -.47f);
    disk(Amber, 1.57f, -.43f);
    disk(Black, 1.51f, -.41f);
    disk(Flesh, 1.17f, -.32f);
    for (float s : {-1.f, 1.f})
        for (float y : {-.85f, .85f}) {
            bay.bend(Black, {s * 1.32f, hub.y + y, hub.z - .53f}, {s * 2.21f, hub.y + y, .21f},
                     {s * 2.04f, hub.y + 2.6f * y, -.2f}, .082f, .105f);
            bay.bend(Copper, {s * 1.46f, hub.y + y, hub.z - .59f}, {s * 2.43f, hub.y + y, .14f},
                     {s * 2.18f, hub.y + 2.6f * y, -.29f}, .041f, .047f);
        }
    for (int i = 0; i < 32; ++i) {
        const float a = tau * i / 32;
        bay.rod(Gunmetal, polar(a, 1.63f, -.49f), polar(a, 1.63f, -.33f), .076f);
        if (i % 4 == 0)
            bay.rod(Ivory, polar(a, 1.63f, -.332f), polar(a, 1.63f, -.315f), .032f);
        const float spread = .22f + .11f * std::sin(i * 5.f);
        bay.bend(i % 3 ? Crimson : Flesh, polar(a, 1.4f, -.37f), polar(a + spread, 1.11f, .34f),
                 polar(a + .1f, .64f, .49f), .102f, .047f);
        if (i % 4 == 2) {
            bay.rod(Iron, polar(a, 1.45f, -.43f), polar(a, 1.45f, .14f), .157f);
            bay.bend(Pearl, polar(a, 1.45f, .12f), polar(a, 1.12f, .66f), polar(a, .8f, .54f), .147f, .042f);
            bay.rod(Amber, polar(a, 1.45f, .14f), polar(a, 1.45f, .17f), .095f);
        }
    }
    bay.animate(scenery::watch, hub);
    bay.oval(Pearl, hub, {1, .91f, .85f}, 40);
    for (int i = 0; i < 23; ++i) {
        const float a = tau * i / 23;
        bay.bend(Blood, polar(a, .94f, .25f), polar(a + .19f, .81f, .6f), polar(a + .04f, .54f, .682f), .033f, .005f);
    }
    bay.oval(Black, hub + Vec3{0, 0, .66f}, {.65f, .65f, .244f}, 36);
    bay.oval(Copper, hub + Vec3{0, 0, .71f}, {.591f, .591f, .237f}, 36);
    for (int i = 0; i < 80; ++i) {
        const float a = tau * i / 80;
        bay.bend(i % 3 ? Amber : Red, polar(a, .56f, .79f), polar(a + .026f, .47f, .928f),
                 polar(a, .255f + .064f * std::sin(i * 7.f), .974f), .014f, .004f);
    }
    bay.oval(Amber, hub + Vec3{0, 0, .91f}, {.237f, .514f, .082f}, 28);
    bay.oval(Black, hub + Vec3{0, 0, .958f}, {.159f, .478f, .09f}, 32);
    bay.oval(Ivory, hub + Vec3{-.082f, .188f, 1.036f}, {.046f, .046f, .018f});
    bay.oval(Ivory, hub + Vec3{-.158f, .117f, 1.009f}, {.021f, .021f, .009f});
    bay.still();
    bay.light({-.83f, 2.86f, 1.09f}, {3.8f, 2.3f, 1.2f}, .27f);
    bay.light({1, 1.44f, .76f}, {4.7f, .3f, .09f}, .31f);
}

} // namespace

void buildIntakeLaboratory(Builder &b) {
    // Keep the original continuous wall collider. The observation bays sit behind it,
    // outside the navigable floor, without adding any actors or changing the patrol graph.
    b.block({-11.475f, -1.5f, -18.7f}, {kWallFace, 12.5f, 18.7f});
    const auto wallPanel = [&](float bottom, float top, float from, float to) {
        b.box(Wall, {-11.15f, (bottom + top) / 2, (from + to) / 2}, {.65f, top - bottom, to - from});
    };
    wallPanel(-1.5f, floorY, -18.7f, 18.7f);
    wallPanel(floorY + kBayHeight, 12.5f, -18.7f, 18.7f);
    float edge = -18.7f;
    for (float z : {0.f, kPierSpacing, 2 * kPierSpacing}) {
        wallPanel(floorY, floorY + kBayHeight, edge, z - kBayHalfWidth);
        edge = z + kBayHalfWidth;
    }
    wallPanel(floorY, floorY + kBayHeight, edge, 18.7f);
    const auto bayAt = [&](float z) { return Bay{b, facing({kWallFace - kFront, floorY, z}, {1, 0, 0})}; };
    const Bay nursery = bayAt(2 * kPierSpacing);
    enclosure(nursery, "01  INCUBATION", Jade);
    incubator(bayAt(2 * kPierSpacing + 1.05f), true);
    incubator(bayAt(2 * kPierSpacing - 1.05f), false);
    const Bay surgery = bayAt(kPierSpacing);
    enclosure(surgery, "02  AUTOPSY", Red);
    autopsy(surgery);
    const Bay optics = bayAt(0);
    enclosure(optics, "03  OBSERVER", Amber);
    observer(optics);
}
