#include "world/Builder.h"
#include <cmath>

void buildExhibit(Builder &b, Exhibit kind) {
    switch (kind) {
    case Exhibit::Ring:
        for (int i = 0; i < 32; ++i) {
            const auto point = [](int n) {
                const float a = n * .19634954f;
                return Vec3{std::cos(a), .045f, std::sin(a)};
            };
            b.tube(Ember, point(i), point(i + 1), .027f, 10);
        }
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
