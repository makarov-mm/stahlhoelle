// The three sealed observation bays between the piers of the west intake gallery.
#include "levels/authored/Rooms.h"
#include "game/ai/Garrison.h"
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

void specimen(const Bay &pod, bool mature, float phaseShift = 0.f) {
    const auto variant = specimenProfile(pod.b.room, mature).variant;
    pod.animate(scenery::specimen, {0, 2, 0}, (mature ? 0.f : .43f) + phaseShift);
    pod.model(variant == 1          ? "specimen_a07"
              : variant == kCrawler ? "specimen_a09"
                                    : "specimen_a08",
              {}, {.8f, .8f, .8f}); // the lamps of the capsule are strong
    pod.still();
}

} // namespace

void buildIncubatorPod(const DetailFrame &pod, bool mature, std::string_view code, float landingOffset, bool solidBody,
                       float soundZ) {
    auto &scene = pod.b.scene;
    if (scene.pods.size() >= Scene::kMaxPods)
        return;
    const auto id = static_cast<unsigned>(scene.pods.size());
    const Vec3 baseCentre = pod.point({});
    scene.pods.push_back({.room = pod.b.room,
                          .centre = baseCentre,
                          .forward = pod.f.n,
                          .landing = pod.point({0, 0, landingOffset}),
                          .mature = mature,
                          .behindWall = !solidBody});
    if (solidBody)
        pod.b.block(baseCentre - Vec3{.58f, 0, .58f}, baseCentre + Vec3{.58f, 3.78f, .58f});

    const auto first = scene.decorations.size();
    pod.sound(mature ? SceneLoop::IncubatorA : SceneLoop::IncubatorB, {0, 1.76f, soundZ}, 3.2f, static_cast<int>(id));
    constexpr float radius = .84f;
    const Finish glow = mature ? Jade : Violet;
    const auto drum = [&](Finish m, float y, float top, float r) { pod.rod(m, {0, y, 0}, {0, top, 0}, r, 40); };
    const float roofLift = std::max(4.5f, sectors[pod.b.room].roof - baseCentre.y);
    drum(Gunmetal, 0, .47f, .98f);
    drum(Gunmetal, 3.44f, 3.81f, .98f);
    drum(Iron, 3.8f, std::min(roofLift, 6.2f), solidBody ? .28f : .5f);
    pod.b.group(pod.b.room, Motion::Capsule, -1, id);
    drum(Glass, .46f, 3.45f, radius);
    drum(Water, 3.31f, 3.33f, radius - .008f);
    pod.still();
    pod.b.group(pod.b.room, Motion::BreachedCapsule, -1, id);
    // Shattered glass crowns, severed life-support lines, and spilled bio-fluid left after containment breach.
    constexpr int kRimTeeth = 20;
    for (int t = 0; t < kRimTeeth; ++t) {
        const float a0 = tau * float(t) / kRimTeeth;
        const float a1 = tau * float(t + 1) / kRimTeeth;
        const float am = .5f * (a0 + a1);
        const float frontExposure = std::max(0.f, std::cos(am)); // +Z faces the room breach
        const float lowH = .47f + (.16f + .44f * (1.f - .72f * frontExposure)) *
                                      (.45f + .55f * std::abs(std::sin(t * 2.7f + (mature ? .4f : 1.9f))));
        const float flare = radius + .045f * frontExposure;
        const Vec3 b0 = pod.point({std::sin(a0) * radius, .47f, std::cos(a0) * radius});
        const Vec3 b1 = pod.point({std::sin(a1) * radius, .47f, std::cos(a1) * radius});
        const Vec3 bTip = pod.point({std::sin(am) * flare, lowH, std::cos(am) * flare});
        pod.b.triangle(Glass, b0, b1, bTip);
        pod.b.triangle(Glass, b1, b0, bTip);

        const float hiDrop = .18f + .46f * (1.f - .65f * frontExposure) *
                                        (.4f + .6f * std::abs(std::cos(t * 3.1f + (mature ? 1.1f : .2f))));
        const Vec3 t0 = pod.point({std::sin(a0) * radius, 3.44f, std::cos(a0) * radius});
        const Vec3 t1 = pod.point({std::sin(a1) * radius, 3.44f, std::cos(a1) * radius});
        const Vec3 tTip = pod.point({std::sin(am) * (radius + .03f * frontExposure), 3.44f - hiDrop,
                                     std::cos(am) * (radius + .03f * frontExposure)});
        pod.b.triangle(Glass, t0, tTip, t1);
        pod.b.triangle(Glass, t1, tTip, t0);
    }
    for (float s : {-1.f, 1.f})
        pod.bend(Black, {s * .22f, 3.44f, -.18f}, {s * .32f, 2.65f, .08f}, {s * .16f, 1.92f + .18f * s, .24f}, .032f,
                 .022f);
    pod.bend(Blood, {-.24f, .47f, -.12f}, {-.34f, .86f, .22f}, {-.14f, .54f, .64f}, .034f, .020f);
    const float puddleZ = solidBody ? 1.45f : (kFront + 1.05f);
    drum(glow, .472f, .484f, radius - .03f);
    if (!solidBody)
        pod.oval(glow, {.04f, .263f, kFront + .02f}, {.52f, .008f, .16f}, 18);
    pod.oval(Water, {-.06f, .005f, puddleZ}, {.92f, .005f, .74f}, 24);
    pod.oval(glow, {.05f, .007f, puddleZ - .09f}, {.62f, .006f, .48f}, 20);
    pod.oval(glow, {-.42f, .007f, puddleZ + .43f}, {.26f, .005f, .21f}, 14);
    pod.oval(glow, {.48f, .007f, puddleZ + .27f}, {.22f, .005f, .18f}, 14);
    for (int g = 0; g < 9; ++g) {
        const float gx = -.74f + .185f * g + .06f * std::sin(g * 4.1f);
        const float gz = (puddleZ - .55f) + .16f * (g % 5) + .08f * std::cos(g * 2.9f);
        const Vec3 s0 = pod.point({gx, .006f, gz});
        const Vec3 s1 = pod.point({gx + .11f, .006f, gz + .04f});
        const Vec3 s2 = pod.point({gx + .03f, .034f, gz + .12f});
        pod.b.triangle(Glass, s0, s1, s2);
        pod.b.triangle(Glass, s1, s0, s2);
    }
    pod.still();
    for (float y : {.36f, 3.4f}) {
        drum(Copper, y, y + .09f, .94f);
        drum(glow, y + .09f, y + .13f, .88f);
    }
    for (float s : {-1.f, 1.f}) {
        pod.rod(Iron, {s * radius, .43f, 0}, {s * radius, 3.49f, 0}, .082f);
        pod.rod(glow, {s * .56f, .44f, -.67f}, {s * .56f, 3.45f, -.67f}, .047f);
        if (!solidBody)
            pod.bend(Copper, {s * .64f, 3.75f, 0}, {s * .83f, 4.23f, -.68f}, {s * .4f, 4.5f, -.72f}, .081f, .081f);
        constexpr int bubbles = 15;
        for (int i = 0; i < bubbles; ++i) {
            const float a = i * 2.4f + s + float(id);
            const float r = .009f + .014f * (.5f + .5f * std::sin(i * 3.7f + s));
            const Vec3 start{s * .53f + .095f * std::sin(a), .49f, .44f + .057f * std::cos(a)};
            pod.animate(scenery::bubble, start, float(i) / bubbles + s * .13f + (mature ? 0.f : .37f) + id * .19f);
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
    pod.text(glow, code, {0, .25f, 1.03f}, .029f);
    pod.light({0, 2.95f, .66f}, mature ? Vec3{.74f, 3.8f, 3.2f} : Vec3{2.8f, 1.3f, 4.8f}, .18f);
    pod.light({0, .61f, -.34f}, mature ? Vec3{.1f, 5, 4} : Vec3{2, .4f, 6}, .21f);
    specimen(pod, mature, float(id) * .31f);
    for (auto i = first; i < scene.decorations.size(); ++i)
        scene.decorations[i].podMask = 1ull << id;
}

namespace {

void incubator(const Bay &pod, bool mature) {
    buildIncubatorPod(pod, mature, mature ? "A-07" : "A-08", kFront + 1.6f, false, kSoundFace);
}

// A recovery suit left on the slab. The head is still sealed in its helmet.
void remains(const Bay &table) {
    table.model("autopsy_remains", {}, {1.2f, 1.2f, 1.2f});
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
    bay.at(hub).model("observer_housing", {}, {1.15f, 1.15f, 1.15f});
    bay.animate(scenery::watch, hub);
    bay.model("observer_eye", {}, {1.15f, 1.15f, 1.15f});
    bay.still();
    bay.light({-.83f, 2.86f, 1.09f}, {3.8f, 2.3f, 1.2f}, .27f);
    bay.light({1, 1.44f, .76f}, {4.7f, .3f, .09f}, .31f);
}

} // namespace

void buildIntakeLaboratory(Builder &b) {
    // Keep the original continuous wall collider. The observation bays sit behind it,
    // outside the navigable floor, without adding any actors or changing the patrol graph.
    b.scene.walls.push_back(b.scene.collision.size());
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
    surgery.box(Glass, {0, 2.07f, kFront}, {4.44f, 3.64f, .042f});
    const Bay optics = bayAt(0);
    enclosure(optics, "03  OBSERVER", Amber);
    observer(optics);
    optics.box(Glass, {0, 2.07f, kFront}, {4.44f, 3.64f, .042f});
}
