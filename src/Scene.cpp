#include "Scene.h"

#include "Builder.h"

Scene buildBase() {
    Builder base;
    buildIntake(base);
    buildLoadingBay(base);
    buildReactor(base);
    buildCommandDeck(base);
    buildArmory(base);
    buildHangar(base);
    for (int i = 0; i < static_cast<int>(doors.size()); ++i)
        portal(base, i);
    return base.finish();
}

void Scene::disturb(Vec3 point, float strength) {
    ripples[rippleHead++ % ripples.size()] = {point.x, point.z, rippleClock, strength};
}
