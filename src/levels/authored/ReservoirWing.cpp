#include "levels/rooms/CampaignRooms.h"

// The two banks form a dry circuit. Stairs on both banks meet the bridge,
// while broad treads at both ends of the race lead to the lower route.
void buildPumpHall(Builder &b, int room, bool arena) {
    auto &hall = b.scene.pump;
    hall.room = room;
    const auto &s = sectors[room];
    const Vec3 c = s.centre() + Vec3{0, s.base, 0};
    hall.centre = c;
    const float hand = campaignSeed & 1u ? 1.f : -1.f;
    const float bridgeX = hand * 1.8f;
    const auto at = [&](float x, float y, float z) { return c + Vec3{x, y, z}; };
    b.group(room);
    enclosure(b, room, false, {Panel, Gunmetal, Copper});
    floorAround(b, room, BasinTile, c.x - 9, c.x + 9, c.z - 2.5f, c.z + 2.5f);
    b.box(BasinTile, at(0, -1.34f, 0), {18, .28f, 5}, true);
    for (float end : {-1.f, 1.f}) {
        b.box(BasinTile, at(0, -.61f, end * 2.59f), {18, 1.22f, .18f}, true);
        for (int step = 0; step < 6; ++step) {
            const float height = (step + 1) * .2f;
            b.box(Walkway, at(end * (5.7f + step * .6f), -1.2f + height * .5f, 0), {.61f, height, 4.96f}, true);
        }
        steps(b, at(bridgeX, 0, end * 6.38f), {0, 0, -end}, 9, 2.4f);
        for (int i = 0; i < 2; ++i) {
            const float z = end * (5.5f + i * .65f);
            b.tube(i ? Copper : Gunmetal, at(-8, 1.35f, z), at(-4, 1.35f, z), .22f, 12);
            b.block(at(-8.2f, 0, z - .21f), at(-3.8f, 1.56f, z + .21f));
            for (float x : {-8.f, -4.f})
                b.tube(Iron, at(x, 0, z), at(x, 1.35f, z), .19f, 10);
        }
    }
    b.box(Walkway, at(bridgeX, 1.65f, 0), {2.4f, .30f, 7}, true);
    for (float edge : {-1.12f, 1.12f}) {
        railing(b, at(bridgeX + edge, 1.8f, -3.3f), at(bridgeX + edge, 1.8f, 3.3f));
        for (float end : {-3.25f, 3.25f})
            b.box(Iron, at(bridgeX + edge, .8f, end), {.20f, 1.6f, .2f}, true);
    }
    if (arena) {
        // A switchgear cabinet on the dry bank leaves space to pass on either side.
        b.box(Gunmetal, at(6, 1.12f, 5), {1.8f, 2.24f, 1.5f}, true);
        b.box(Iron, at(6, 2.27f, 5), {1.88f, .08f, 1.58f});
        b.box(Panel, at(6, 1.16f, 5.77f), {1.54f, 1.82f, .05f});
        b.box(Jade, at(6.51f, 1.78f, 5.81f), {.14f, .13f, .04f});
    }
    hall.channelExits = {at(-9, 0, 0), at(9, 0, 0)};
    hall.overlook = at(bridgeX, 1.8f, 0);
    hall.firstLanding = at(bridgeX, 0, 6.8f);
    hall.secondLanding = at(bridgeX, 0, -6.8f);
    hall.lowerCache = at(-hand * 3.5f, -1.2f, 0);
    hall.control = at(-7, 1.25f, -3.2f);
    b.box(Iron, hall.control - Vec3{0, .55f, 0}, {.95f, 1.4f, .56f}, true);
    b.box(Jade, hall.control, {.72f, .42f, .63f});
    plaque(b, "PUMP HALL", wallFrame(room, Side::zHi), 0, s.roof - 1, .095f);
    hangingLamp(b, at(bridgeX, 5, 0), s.roof, true, Jade, {21, 35, 28});
    hangingLamp(b, at(-7, 4.5f, -4), s.roof, false, Amber, {32, 18, 8});
    hall.pool = b.scene.pools.size();
    b.scene.pools.push_back({room, at(0, -.35f, 0), 9, 2.5f});
    b.group(room, arena ? Motion::Fixed : Motion::PumpWater);
    b.quad(Water, at(-9, -.35f, -2.5f), at(-9, -.35f, 2.5f), at(9, -.35f, 2.5f), at(9, -.35f, -2.5f));
    if (!arena) {
        b.group(room, Motion::PumpGate);
        hall.gate = b.scene.collision.size();
        b.box(Stripe, at(bridgeX, .12f, 0), {.30f, 2.64f, 5}, true);
        hall.closed = b.scene.collision[hall.gate];
    }
    b.group(room);
}

void Scene::setPumpDepth(float depth) {
    if (pump.room < 0 || arenaLevel >= 0 || depth == pump.depth)
        return;
    ++revision;
    pump.depth = depth;
    pools[pump.pool].center.y = sectors[pump.room].base - .35f - depth;
    auto &gate = collision[pump.gate];
    gate = pump.closed;
    gate.lo.y -= depth * 3.3f;
    gate.hi.y -= depth * 3.3f;
}

void dressReservoirRoom(Builder &b, int room) {
    // Valve manifolds flank the service aisle. The return pipes stay above the door heads.
    b.group(room);
    const auto c = sectors[room].centre() + Vec3{0, sectors[room].base, 0};
    for (float side : {-1.f, 1.f}) {
        const Vec3 foot = c + Vec3{9.f * side, 0, 5};
        if (!fitsChamberFeature(room, foot, 1.6f, 1.6f))
            continue;
        b.tube(Gunmetal, foot, foot + Vec3{0, .32f, 0}, 1.6f, 20);
        b.tube(Coolant, foot + Vec3{0, .33f, 0}, foot + Vec3{0, 2.4f, 0}, 1.17f, 20);
        for (float y : {.4f, 1.4f, 2.4f})
            b.tube(Copper, foot + Vec3{0, y, 0}, foot + Vec3{0, y + .11f, 0}, 1.25f, 18);
        b.block(foot - Vec3{1.25f, 0, 1.25f}, foot + Vec3{1.25f, 2.5f, 1.25f});
        b.tube(Iron, foot + Vec3{0, 2.5f, 0}, foot + Vec3{0, 5, 0}, .36f);
        b.tube(Copper, foot + Vec3{0, 5, 0}, c + Vec3{0, 5, 5}, .33f);
    }
}

void buildReservoirWing(Builder &b) {
    constexpr Palette palette{BasinTile, Panel, Copper, Jade, {12, 23, 20}};
    buildChamber(b, sector::spillway, Chamber::Gallery, palette);
    buildChamber(b, sector::valveGallery, Chamber::Machinery, palette);
    buildChamber(b, sector::filterBeds, Chamber::Loft, palette);
    buildChamber(b, sector::siltTrap, Chamber::Tanks, palette);
    buildChamber(b, sector::turbineShop, Chamber::Workshop, palette);
    buildChamber(b, sector::pressureWell, Chamber::Tanks, palette);
    buildChamber(b, sector::gaugeHouse, Chamber::Gallery, palette);
    buildChamber(b, sector::floodControl, Chamber::Vault, palette);
    buildChamber(b, sector::surgeTank, Chamber::Tanks, palette);
    buildChamber(b, sector::overflow, Chamber::Machinery, palette);
    buildChamber(b, sector::penstock, Chamber::Arena, palette);
    buildChamber(b, sector::outfall, Chamber::Portal, palette);
    for (const int room : {sector::valveGallery, sector::filterBeds, sector::pressureWell, sector::penstock})
        dressReservoirRoom(b, room);
}
