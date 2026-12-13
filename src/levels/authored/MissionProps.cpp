#include "world/Builder.h"
#include <cmath>

void buildExhibit(Builder &b, Exhibit kind) {
    switch (kind) {
    case Exhibit::Shop:
        b.box(Black, {0, .1f, 0}, {1.25f, .2f, .86f});
        b.box(Gunmetal, {0, .9f, 0}, {1, 1.65f, .68f});
        b.box(Panel, {0, 1.4f, 0}, {1.2f, .86f, .78f});
        for (float side : {-1.f, 1.f}) {
            b.box(Jade, {0, 1.48f, side * .4f}, {.88f, .48f, .03f});
            b.box(Black, {0, 1.48f, side * .42f}, {.70f, .35f, .02f});
            b.sign(Jade, "SHOP", {-side * .32f, 1.59f, side * .44f}, .027f, {side, 0, 0});
            b.box(Amber, {0, .99f, side * .4f}, {1.04f, .05f, .24f});
            for (int i = 0; i < 5; ++i)
                b.box(Black, {0, .28f + i * .09f, side * .35f}, {.72f, .04f, .02f});
        }
        break;
    case Exhibit::Generator:
        b.box(Iron, {0, .14f, 0}, {1.38f, .28f, .8f});
        b.tube(Gunmetal, {-.6f, .74f, 0}, {.6f, .74f, 0}, .47f);
        for (int i = -4; i <= 4; ++i) {
            const float x = i * .14f;
            b.tube(i % 2 ? Copper : Amber, {x - .036f, .74f, 0}, {x + .036f, .74f, 0}, .5f);
        }
        for (float x : {-.45f, .45f}) {
            b.tube(Black, {x, .76f, 0}, {x, 1.49f, 0}, .11f);
            b.tube(Arc, {x, 1.49f, 0}, {x, 1.59f, 0}, .095f);
        }
        b.box(Stripe, {0, 1.28f, 0}, {1.36f, .1f, .77f});
        break;
    case Exhibit::Container:
        b.box(Olive, {0, .43f, 0}, {1.28f, .82f, .83f});
        for (float x : {-.54f, .54f})
            b.box(Gunmetal, {x, .43f, 0}, {.11f, .86f, .9f});
        b.box(Black, {0, .69f, 0}, {1.36f, .16f, .92f});
        b.box(Jade, {0, .7f, 0}, {.62f, .064f, .96f});
        b.box(Stripe, {0, .86f, 0}, {1.38f, .07f, .93f});
        break;
    case Exhibit::Ring:
        for (int i = 0; i < 32; ++i) {
            const auto point = [](int n) {
                const float a = n * .19634954f;
                return Vec3{std::cos(a), .045f, std::sin(a)};
            };
            b.tube(Ember, point(i), point(i + 1), .027f, 10);
        }
        break;
    case Exhibit::Column:
        b.tube(Gunmetal, {0, 0, 0}, {0, 1, 0}, .27f);
        for (int i = 0; i < 6; ++i)
            b.tube(i % 2 ? Red : Amber, {0, .02f + .16f * i, 0}, {0, .09f + .16f * i, 0}, .31f);
        break;
    case Exhibit::Spark:
        b.tube(Arc, {0, 0, 0}, {.04f, .14f, .02f}, .016f);
        break;
    case Exhibit::Debris:
        b.box(Rust, {}, {.3f, .21f, .54f});
        b.box(Gunmetal, {0, .12f, 0}, {.1f, .08f, .62f});
        break;
    default:
        break;
    }
}
