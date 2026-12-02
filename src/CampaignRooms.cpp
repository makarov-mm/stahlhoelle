#include "CampaignRooms.h"
#include "Items.h"

namespace {
void freightLift(Builder &b, Vec3 base, float slide = 0) {
    const auto index = static_cast<unsigned>(b.scene.lifts.size());
    b.scene.lifts.push_back({b.scene.collision.size(), base.y, 0, 0, slide, base.x, 0, 0});
    b.group(b.room, Motion::Lift, -1, index);
    b.box(Walkway, base + Vec3{0, .10f, 0}, {2.8f, .2f, 2.8f}, true);
    b.box(Stripe, base + Vec3{0, .19f, 1.34f}, {2.8f, .04f, .1f});
    b.group(b.room);
}
void inspectionGlass(Builder &b, const Frame &wall) {
    const float along = sectors[b.room].compound() ? -8.f : currentLayout != LayoutVersion::Wings ? 8.f : 5.f;
    b.box(Iron, wall.at(along, 3.8f, .12f), wall.size(4.5f, 2.4f, .18f));
    b.box(Silver, wall.at(along, 3.8f, .24f), wall.size(4.26f, 2.16f, .055f));
    for (float end : {along - 2, along + 2})
        b.box(Black, wall.at(end, 2.8f, .3f), wall.size(.13f, .13f, .035f));
}
} // namespace
void buildChamber(Builder &b, int room, Chamber type, const Palette &p) {
    b.group(room);
    const Sector &s = sectors[room];
    const Vec3 c = s.centre() + Vec3{0, floorY, 0};
    if (type == Chamber::Pool) {
        enclosure(b, room, false, {p.wall, p.wall, p.trim});
        floorAround(b, room, p.floor, c.x - 7, c.x + 2, c.z - 7, c.z + 1);
        basin(b, c.x - 7, c.x + 2, c.z - 7, c.z + 1, floorY - 1.05f, floorY - .22f);
        for (int i = 0; i < 3; ++i)
            b.box(p.trim, c + Vec3{-5.f + float(i), -.88f + .31f * i, .37f}, {1, .35f, 1}, true);
    } else
        shell(b, room, p.floor, false, {p.wall, p.wall, p.trim});
    const Side intactSide = s.compound() && s.bay.x0 == s.x0 ? Side::xHi : Side::xLo;
    if (s.compound()) {
        const auto bay = s.bay.centre();
        hangingLamp(b, {bay.x, s.roof - 2, bay.z}, s.roof, true, p.lamp, p.light * .55f);
    }
    const Frame back = wallFrame(room, Side::zHi);
    plaque(b, s.name, back, 0, s.roof - 1, .095f);
    hangingLamp(b, c + Vec3{-3, 4.7f, 0}, s.roof, true, p.lamp, p.light);
    wallLamp(b, wallFrame(room, intactSide), currentLayout != LayoutVersion::Wings ? 8.f : 5.f, 4, p.lamp,
             p.light * .55f);
    looseCrate(b, c + Vec3{6, 0, -5}, .8f, .72f);
    barrel(b, c + Vec3{7, 0, 6}, room % 4 == 0 ? Crimson : Olive);
    switch (type) {
    case Chamber::Workshop:
        desk(b, facing(c + Vec3{4, 0, 6}, {0, 0, -1}), Jade);
        rack(b, facing(c + Vec3{-6, 0, 7}, {0, 0, -1}));
        inspectionGlass(b, wallFrame(room, s.compound() ? intactSide : Side::xHi));
        break;
    case Chamber::Gallery:
        for (float x : {-6.f, 6.f}) {
            b.box(p.trim, c + Vec3{x, 2.6f, -4}, {.65f, 5.2f, .65f}, true);
            b.box(p.trim, c + Vec3{x, 2.6f, 4}, {.65f, 5.2f, .65f}, true);
        }
        deck(b, c.x - 6.5f, c.x + 6.5f, c.z - 5, c.z - 3, floorY + 3.15f, floorY);
        ladder(b, c + Vec3{4, 0, -2.52f});
        break;
    case Chamber::Loft:
        deck(b, c.x - 8, c.x - 3, c.z - 8, c.z - 4, floorY + 3.15f, floorY);
        freightLift(b, c + Vec3{-1.58f, 0, -6});
        break;
    case Chamber::Ferry:
        deck(b, c.x - 9, c.x - 5, c.z - 8, c.z - 4, floorY + 3.15f, floorY);
        ladder(b, c + Vec3{-7, 0, -3.52f});
        deck(b, c.x + 5, c.x + 9, c.z - 8, c.z - 4, floorY + 3.15f, floorY);
        freightLift(b, c + Vec3{-3.58f, 2.95f, -6}, 7.16f);
        break;
    case Chamber::Pool:
        break;
    case Chamber::Machinery:
        blower(b, c + Vec3{5, 3.5f, 8.9f}, 1.7f);
        pipes(b, wallFrame(room, intactSide), -7, 7, currentLayout != LayoutVersion::Wings ? 5.4f : 3.3f, 3);
        break;
    case Chamber::Vault:
        b.scene.props.push_back(
            {s.level == 3 ? Prop::Kind::Crystal : Prop::Kind::Relic, c + Vec3{5, 0, -4}, .7f, 1.55f});
        desk(b, facing(c + Vec3{-6, 0, 4}, {1, 0, 0}), Amber);
        inspectionGlass(b, s.compound() ? wallFrame(room, intactSide) : back);
        break;
    case Chamber::Tanks:
        for (float side : {-6.f, 6.f}) {
            const Vec3 foot = c + Vec3{side, 0, 3};
            b.tube(p.trim, foot, foot + Vec3{0, 3.5f, 0}, 1.45f, 18);
            b.block(foot - Vec3{1.4f, 0, 1.4f}, foot + Vec3{1.4f, 3.5f, 1.4f});
            b.tube(Copper, foot + Vec3{0, 3.5f, 0}, foot + Vec3{0, 6, 0}, .26f);
        }
        break;
    case Chamber::Stacks:
        for (float x : {-6.f, 6.f})
            for (float z : {-4.f, 1.f, 6.f})
                rack(b, facing(c + Vec3{x, 0, z}, {x < 0 ? 1.f : -1.f, 0, 0}));
        break;
    case Chamber::Arena:
        for (float x : {-5.f, 5.f})
            barrier(b, c + Vec3{x, 0, -4}, true, 2.8f);
        break;
    case Chamber::Portal:
        riftGate(b, {c.x, gpu::kPortalY, c.z});
        b.light(c + Vec3{0, 2, -2.5f}, {7, 3, 13}, .6f);
        break;
    }
}
