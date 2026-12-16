// The intake hall: a flooded channel between two galleries, with the turbine at its north end.
#include "levels/authored/Rooms.h"
#include "world/Builder.h"

namespace {

using namespace gpu;

void turbine(Builder &b) {
    constexpr Vec3 hub = kTurbineHub;
    b.scene.collision.push_back({{-4.55f, .32f, -18.40f}, {4.55f, 9.65f, -16.19f}});
    auto polar = [&](float angle, float radius, float z) {
        return hub + Vec3{std::cos(angle) * radius, std::sin(angle) * radius, z};
    };
    auto ring = [&](Finish f, float outer, float inner, float z, float depth, int count) {
        for (int i = 0; i < count; ++i) {
            float a = tau * i / count, c = tau * (i + 1) / count;
            Vec3 p = polar(a, outer, z), q = polar(c, outer, z), r = polar(c, inner, z), s = polar(a, inner, z);
            Vec3 back{0, 0, -depth};
            b.quad(f, p, q, r, s);
            b.quad(f, p, p + back, q + back, q);
            b.quad(f, r, r + back, s + back, s);
        }
    };
    b.tube(Black, hub + Vec3{0, 0, -.94f}, hub + Vec3{0, 0, -.68f}, 4.35f, 80);
    ring(Iron, 4.7f, 4.23f, .05f, .85f, 80);
    ring(Copper, 4.43f, 4.19f, .16f, .12f, 80);
    ring(Amber, 4.20f, 4.12f, .11f, .08f, 96);
    ring(Gunmetal, 4.10f, 3.68f, .07f, .78f, 80);
    ring(Jade, 3.71f, 3.59f, -.38f, .1f, 80);
    ring(Iron, 1.15f, .82f, .50f, .56f, 48);
    for (int i = 0; i < 24; ++i) {
        float a = tau * i / 24.f;
        b.tube(Gunmetal, polar(a, 4.52f, .06f), polar(a, 4.52f, .23f), .105f, 6);
        if (i % 3 == 0)
            b.tube(Amber, polar(a, 4.51f, .232f), polar(a, 4.51f, .245f), .047f, 8);
    }
    b.group(b.room, Motion::Rotor);
    for (int i = 0; i < 15; ++i) {
        float a = tau * i / 15.f;
        b.quad(i % 3 == 0 ? RotorCopper : RotorSteel, polar(a, .88f, .22f), polar(a + .28f, 3.54f, -.34f),
               polar(a + .52f, 3.58f, -.56f), polar(a + .48f, 1.04f, -.12f));
        b.tube(RotorSteel, polar(a, .94f, .23f), polar(a + .28f, 3.54f, -.32f), .055f, 6);
    }
    b.group(b.room);
    b.tube(Copper, hub + Vec3{0, 0, .12f}, hub + Vec3{0, 0, .68f}, .85f, 32);
    b.tube(Amber, hub + Vec3{0, 0, .69f}, hub + Vec3{0, 0, .73f}, .61f, 32);
    b.tube(Black, hub + Vec3{0, 0, .74f}, hub + Vec3{0, 0, .76f}, .40f, 32);
    b.sign(Mark, "07", hub + Vec3{-.31f, .20f, .77f}, .053f);
    b.light({0, 6.9f, -13.3f}, {41, 12, 2}, .65f);
    b.light({-2.8f, 2.4f, -14.2f}, {3, 19, 18}, .45f);
}
void galleries(Builder &b) {
    b.box(Tile, {0, -1.22f, 0}, {23, .5f, 38}, true);
    for (float z : {18.65f, -18.65f}) {
        b.scene.walls.push_back(b.scene.collision.size());
        b.box(Wall, {0, 5.5f, z}, {22.4f, 14, .65f}, true);
    }
    buildIntakeLaboratory(b);
    b.box(Gunmetal, {0, 11.75f, 0}, {22.5f, .45f, 38});
    for (float side : {-1.f, 1.f}) {
        float x = 8.55f * side;
        b.box(Walkway, {x, .55f, 0}, {5.1f, 1.3f, 37.4f}, true);
        b.box(Stripe, {6.12f * side, 1.206f, 0}, {.23f, .012f, 36.4f});
        b.box(Gunmetal, {side * 6.01f, .63f, 0}, {.12f, .21f, 36.5f});
        for (int j = 0; j < 6; j++) {
            float z = -15.f + 6.f * j;
            // Broken parapets leave frequent openings down to the water.
            b.box(Iron, {side * 6.12f, 1.56f, z}, {.14f, .72f, .14f}, true);
            b.box(Iron, {side * 6.12f, 1.56f, z + 2.35f}, {.14f, .72f, .14f}, true);
            b.tube(Copper, {side * 6.12f, 1.94f, z - .07f}, {side * 6.12f, 1.94f, z + 2.42f}, .062f);
            b.scene.collision.push_back(
                {{side * 6.12f - .065f, 1.88f, z - .07f}, {side * 6.12f + .065f, 2.f, z + 2.42f}});
            if (side > 0 && z > -10.f && z < -3.f)
                continue;
            float cx = side * 10.04f;
            b.box(Wall, {cx, 4.75f, z}, {1.42f, 11.7f, 1.0f}, true);
            b.box(Iron, {cx, 2.35f, z}, {1.58f, .25f, 1.15f});
            b.box(Iron, {cx, 7.7f, z}, {1.68f, .40f, 1.18f});
            b.tube(Iron, {cx, 7.8f, z}, {side * 6.1f, 11.25f, z}, .34f, 4);
            b.tube(Copper, {cx - side * .52f, 7.95f, z + .46f}, {side * 6.05f, 11.2f, z + .46f}, .08f, 8);
            b.box(Gunmetal, {cx - side * .76f, 4.6f, z}, {.2f, 2.2f, .53f});
            Finish strip = (j % 3 != 1) ? Amber : Jade;
            b.box(strip, {cx - side * .87f, 4.6f, z}, {.06f, 1.82f, .23f});
            b.light({cx - side * 1.35f, 4.55f, z}, strip == Amber ? Vec3{21, 5.6f, 1.2f} : Vec3{1.3f, 12, 10}, .35f);
        }
        for (int k = 0; k < 3; k++) {
            float y = 6.05f + k * .48f;
            b.tube(k == 0 ? Copper : Gunmetal, {side * 10.68f, y, -18.3f}, {side * 10.68f, y, 18.3f}, .18f + k * .025f);
            for (float z = -16; z < 18; z += 3)
                b.tube(Iron, {side * 10.68f, y, z}, {side * 10.68f, y, z + .12f}, .24f + k * .025f);
        }
    }
    for (float z : {-15.5f, 12.8f, -4.0f}) {
        float width = z == -4.f ? 1.65f : 2.9f;
        b.box(Walkway, {0, .98f, z}, {12, .44f, width}, true);
        for (float edge : {-1.f, 1.f}) {
            b.box(Stripe, {0, 1.205f, z + edge * (width * .5f - .13f)}, {11.96f, .01f, .22f});
            b.box(Iron, {0, .76f, z + edge * width * .48f}, {12, .28f, .11f});
        }
        for (float x = -5.5f; x < 6.f; x += 2.2f)
            b.box(Jade, {x, .74f, z + width * .5f}, {1.25f, .095f, .05f});
    }
    // Stairs connect both ends of the submerged channel to the decks.
    for (int i = 0; i < 10; i++) {
        float top = 1.2f - .215f * float(i + 1);
        for (float side : {-1.f, 1.f}) {
            float z = side > 0 ? 11.35f - .32f * (i + .5f) : -14.05f + .32f * (i + .5f);
            b.box(Tile, {side * 3.85f, (top - 1.01f) * .5f, z}, {2.45f, top + 1.01f, .322f}, true);
        }
    }
    b.quad(Water, {-kPoolHalfX, kWaterY, -kPoolHalfZ}, {-kPoolHalfX, kWaterY, kPoolHalfZ},
           {kPoolHalfX, kWaterY, kPoolHalfZ}, {kPoolHalfX, kWaterY, -kPoolHalfZ});
    for (float z = -15.f; z < 18.f; z += 6.f) {
        b.box(Gunmetal, {0, 10.84f, z}, {21, .58f, .48f});
        b.box(Iron, {0, 10.5f, z}, {18.7f, .12f, .78f});
        for (float x : {-5.f, 5.f}) {
            b.box(Black, {x, 10.33f, z}, {2.35f, .26f, .84f});
            bool warm = (x > 0) == (int(z + 15) % 12 == 0);
            b.box(warm ? Amber : Ivory, {x, 10.16f, z}, {2.02f, .08f, .26f});
            b.light({x, 9.97f, z}, warm ? Vec3{10.8f, 4.4f, 1.3f} : Vec3{4.4f, 7.8f, 8.5f}, .46f);
        }
        for (float x = -8.f; x <= 8.f; x += 2.f)
            b.tube(Iron, {x, 10.7f, z}, {x + 1.8f, 11.5f, z + 1.4f}, .075f, 6);
    }
    for (float x : {-3.0f, 3.0f}) {
        b.tube(Copper, {x, -.55f, -17.4f}, {x, -.55f, 17.4f}, .22f);
        for (float z = -16.f; z < 17; z += 2.8f)
            b.tube(Iron, {x, -.55f, z}, {x, -.55f, z + .17f}, .28f);
    }
    for (float z : {-10.f, 1.f, 8.f}) {
        b.box(Jade, {5.97f, -.17f, z}, {.11f, .12f, 2.8f});
        b.box(Jade, {-5.97f, -.17f, z}, {.11f, .12f, 2.8f});
        b.light({-4.9f, .58f, z}, {.35f, 3.4f, 2.8f}, .27f);
    }
    // High contrast painted wayfinding on the turbine bulkhead and gallery wall.
    b.sign(Mark, "INTAKE", {-3.3f, 10.73f, -18.30f}, .19f);
    b.sign(Mark, "07", {-9.85f, 9.83f, -18.30f}, .26f);
    b.sign(Mark, "B2", {6.70f, 9.83f, -18.30f}, .26f);
}
void mechanicalDetails(Builder &b) {
    for (float side : {-1.f, 1.f}) {
        // Recessed ventilation banks and eye-level decontamination mirrors fill the bays between piers.
        for (float z = -12.f; z < 17.f; z += 6.f) {
            if ((side > 0 && z == -6.f) || (side < 0 && z >= 0))
                continue;
            float x = side * 10.78f;
            if ((side > 0 && (z == 12.f || z == 0.f)) || (side < 0 && z == -12.f)) {
                // Full-body stainless inspection mirror mounted at standing height above the 1.20 m deck.
                constexpr float mirrorY = floorY + 1.44f;
                b.box(Iron, {x - side * .06f, mirrorY, z}, {.16f, 2.42f, 3.34f});
                b.box(Silver, {x - side * .15f, mirrorY, z}, {.045f, 2.18f, 3.08f});
                b.box(Gunmetal, {x - side * .18f, floorY + .25f, z}, {.22f, .12f, 3.42f});
                b.box(Gunmetal, {x - side * .19f, floorY + 2.66f, z}, {.24f, .11f, 2.76f});
                b.box(Ivory, {x - side * .23f, floorY + 2.59f, z}, {.09f, .045f, 2.48f});
                for (float edge : {-1.42f, 1.42f}) {
                    b.box(Black, {x - side * .19f, floorY + .48f, z + edge}, {.04f, .12f, .12f});
                    b.box(Black, {x - side * .19f, floorY + 2.40f, z + edge}, {.04f, .12f, .12f});
                }
                continue;
            }
            b.box(Black, {x, 3.92f, z}, {.20f, 1.96f, 2.68f});
            for (int i = 0; i < 9; i++)
                b.box(Gunmetal, {x - side * .14f, 3.12f + i * .195f, z}, {.125f, .09f, 2.40f});
            for (float edge : {-1.f, 1.f}) {
                b.box(Iron, {x - side * .14f, 3.92f, z + edge * 1.32f}, {.16f, 2.02f, .095f});
                b.box(Iron, {x - side * .14f, 3.92f + edge * .96f, z}, {.16f, .095f, 2.67f});
            }
            b.box(Copper, {x - side * .14f, 2.49f, z}, {.12f, .045f, 2.7f});
        }
        // Header tanks and flange bolts on either side of the intake.
        Vec3 foot{side * 5.48f, 1.22f, -17.22f};
        b.scene.collision.push_back({foot - Vec3{.56f, 0, .56f}, foot + Vec3{.56f, 6.4f, .56f}});
        b.tube(Gunmetal, foot, foot + Vec3{0, 6.4f, 0}, .67f, 28);
        for (float y : {.32f, 1.7f, 4.95f, 6.15f})
            b.tube(Copper, foot + Vec3{0, y, 0}, foot + Vec3{0, y + .19f, 0}, .75f, 24);
        b.tube(Iron, foot + Vec3{0, 5.42f, 0}, foot + Vec3{side * 2.47f, 5.42f, 0}, .38f, 16);
        b.tube(Iron, foot + Vec3{side * 2.47f, 5.42f, 0}, foot + Vec3{side * 2.47f, 8.52f, 0}, .38f, 16);
        // Three hanging cable bundles with an asymmetric catenary.
        for (int j = 0; j < 3; ++j) {
            Vec3 last{};
            for (int i = 0; i <= 16; i++) {
                float u = float(i) / 16.f;
                Vec3 q{side * (7.8f - 4.2f * u) + j * .11f, 10.65f - 2.13f * std::sin(u * std::numbers::pi_v<float>),
                       6.1f - 12.3f * u};
                if (i)
                    b.tube(Black, last, q, .038f, 6);
                last = q;
            }
        }
    }
    for (float x : {-7.85f, -7.2f})
        b.tube(Copper, {x, 1.2f, -18.02f}, {x, 10.90f, -18.02f}, .067f);
    for (float y = 1.52f; y < 10.9f; y += .37f)
        b.tube(Iron, {-7.85f, y, -18.0f}, {-7.2f, y, -18.0f}, .043f);
}

} // namespace

void buildIntake(Builder &b) {
    b.group(sector::intake);
    galleries(b);
    turbine(b);
    mechanicalDetails(b);
    // The other three walls are part of the galleries; the east one has the door to the loading bay.
    wall(b, sector::intake, Side::xHi, -1.f);
}
