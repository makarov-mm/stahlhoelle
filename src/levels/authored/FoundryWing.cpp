#include "levels/rooms/CampaignRooms.h"

void buildCastingFloor(Builder &b, int room) {
    auto &casting = b.scene.casting;
    casting.room = room;
    const auto &s = sectors[room];
    const Vec3 c = s.centre() + Vec3{0, s.base, 0};
    const auto &entrance = doors[roomDoors[room].front()];
    const float hand = entrance.x > c.x ? -1.f : 1.f;
    const float side = entrance.z > c.z ? -1.f : 1.f;
    casting.ascent = {0,0,side};
    const auto at = [&](float x, float y, float z) { return c + Vec3{x * hand, y, z * side}; };
    const float halfZ = (s.z1 - s.z0) * .5f, galleryZ = halfZ - 2.1f;
    b.group(room);
    shell(b, room, Cobble, false, {Brick, Rust, Copper});
    riftGate(b, {c.x, s.base + (gpu::kPortalY - floorY), c.z});
    // A raised service gallery links the two banks of the casting bed.
    for (float x : {0.f, 10.4f}) {
        steps(b, at(x, 0, galleryZ - 4.62f), casting.ascent, 11, 2.1f);
        b.box(Walkway, at(x, 2.05f, galleryZ), {2.1f, .30f, 2.2f}, true);
        b.box(Rust, at(x, 1, galleryZ + .72f), {.54f, 2, .48f}, true);
    }
    casting.nearStair = at(0, 0, galleryZ - 5.22f);
    casting.farStair = at(10.4f, 0, galleryZ - 5.22f);
    casting.across = {-hand, 0, 0};
    b.box(Walkway, at(5.2f, 2.05f, galleryZ), {8.3f, .30f, 2.2f}, true);
    railing(b, at(-.95f, 2.2f, galleryZ + 1), at(11.35f, 2.2f, galleryZ + 1));
    railing(b, at(1.13f, 2.2f, galleryZ - 1), at(9.27f, 2.2f, galleryZ - 1));
    casting.control = at(10.4f, 1.3f, -2.8f);
    b.box(Rust, casting.control - Vec3{0, .56f, 0}, {.9f, 1.48f, .65f}, true);
    b.box(Amber, casting.control, {.74f, .46f, .72f});
    label(b, "POUR", casting.control + Vec3{0, .52f, 0}, {0, 0, 1}, .07f, Amber);
    // The lip and feed spout make the dry bed legible before the ladle opens.
    for (float edge : {1.8f, 8.6f})
        b.box(Rust, at(edge, .035f, 0), {.16f, .07f, 2 * halfZ - .65f});
    b.tube(Gunmetal, at(5.2f, 4, -halfZ + .5f), at(5.2f, 4, -halfZ + 2.7f), .58f, 14);
    b.tube(Copper, at(5.2f, 4, -halfZ + 2.7f), at(5.2f, 2.1f, -halfZ + 2.7f), .52f, 14);
    hangingLamp(b, at(5.2f, 4.5f, 0), s.roof, true, Amber, {46, 23, 9});
    const float span = 2 * halfZ - .55f;
    casting.channel = {at(5.2f, -.5f, 0) - Vec3{3.4f, 0, span / 2}, at(5.2f, .4f, 0) + Vec3{3.4f, 0, span / 2}};
    b.group(room, Motion::PourSurface);
    b.box(Lava, at(5.2f, -.22f, 0), {6.8f, .12f, span});
    b.group(room, Motion::PourStream, -1, 0, at(5.2f, 2.1f, -halfZ + 2.7f));
    b.tube(Lava, at(5.2f, .15f, -halfZ + 2.7f), at(5.2f, 2.1f, -halfZ + 2.7f), .31f, 12);
    b.group(room, Motion::PourBarrier);
    casting.barrier = b.scene.collision.size();
    b.box(Stripe, at(5.2f, -1.05f, 0), {.36f, 2, span}, true);
    casting.closed = b.scene.collision[casting.barrier];
    b.group(room);
}

void Scene::setPour(float amount) {
    if (casting.room < 0 || amount == casting.depth)
        return;
    casting.depth = amount;
    auto &box = collision[casting.barrier];
    box = casting.closed;
    box.lo.y += 1.88f * amount;
    box.hi.y += 1.88f * amount;
    ++revision;
}

void buildFoundryWing(Builder &b) {
    constexpr Palette palette{Cobble, Brick, Rust, Amber, {23, 14, 9}};
    buildChamber(b, sector::oreSorter, Chamber::Tanks, palette);
    buildChamber(b, sector::crusherHall, Chamber::Machinery, palette);
    buildChamber(b, sector::castingBay, Chamber::Loft, palette);
    buildChamber(b, sector::dieStorage, Chamber::Stacks, palette);
    buildChamber(b, sector::assayOffice, Chamber::Vault, palette);
}
