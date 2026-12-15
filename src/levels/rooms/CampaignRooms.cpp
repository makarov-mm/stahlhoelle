#include "levels/rooms/CampaignRooms.h"
#include "levels/authored/Rooms.h"
#include "world/DetailFrame.h"
#include "game/Items.h"
#include <format>

namespace {
    void freightLift(Builder &b, const Vec3& base, float slide = 0) {
        const auto index = static_cast<unsigned>(b.scene.lifts.size());
        b.scene.lifts.push_back({b.scene.collision.size(), base.y, 0, 0, slide, base.x, 0, 0});
        b.group(b.room, Motion::Lift, -1, index);
        b.box(Walkway, base + Vec3{0, .10f, 0}, {2.8f, .2f, 2.8f}, true);
        b.box(Stripe, base + Vec3{0, .19f, 1.34f}, {2.8f, .04f, .1f});
        b.group(b.room);
    }

    void inspectionGlass(Builder &b, const Frame &wall) {
        float along = sectors[b.room].compound() ? -8.f : currentLayout != LayoutVersion::Wings ? 8.f : 5.f;
        const float F = sectors[b.room].base;
        if (currentLayout >= LayoutVersion::CastHouse) {
            // Pick a clear span along this wall that stays inside the room and away from doorways.
            const Sector &s = sectors[b.room];
            const bool alongX = std::abs(wall.u.x) > .5f;
            float halfSpan = .5f * (alongX ? (s.x1 - s.x0) : (s.z1 - s.z0)) - 2.9f;
            if (s.mainSection.x1 > s.mainSection.x0) {
                float longest = 0.f;
                s.perimeter([&](bool axis, float, float lo, float hi, float normal) {
                    if (axis == alongX && std::abs((alongX ? wall.n.z : wall.n.x) - normal) < .1f && hi - lo > longest)
                        longest = hi - lo;
                });
                if (longest > 6.f)
                    halfSpan = .5f * longest - 2.9f;
            }
            const auto clearOfDoors = [&](float candidate) {
                if (std::abs(candidate) > std::max(0.f, halfSpan))
                    return false;
                const Vec3 pos = wall.at(candidate, F, 0);
                if (!s.contains(pos.x + wall.n.x * .6f, pos.z + wall.n.z * .6f, -.4f))
                    return false;
                for (const auto index : roomDoors[b.room]) {
                    const Door &d = doors[index];
                    if (std::hypot(pos.x - d.x, pos.z - d.z) < doorHalfWidth + 2.65f)
                        return false;
                }
                return true;
            };
            bool found = false;
            for (const float candidate : {along, -along, 0.f, 4.8f, -4.8f, 11.f, -11.f}) {
                if (clearOfDoors(candidate)) {
                    along = candidate;
                    found = true;
                    break;
                }
            }
            if (!found)
                return;
            // Reserve a shallow 0.34 m strip in front of the mirror so wall furniture never blocks it.
            b.block(wall.at(along - 2.28f, F + .05f, .02f), wall.at(along + 2.28f, F + 2.58f, .34f));
        }

        // Full-body / eye-level mounting: F + 0.34 m .. F + 2.54 m (player eyes are at F + 1.50 m).
        const float centerY = F + 1.44f;
        b.box(Iron, wall.at(along, centerY, .11f), wall.size(4.52f, 2.44f, .18f));
        b.box(Silver, wall.at(along, centerY, .22f), wall.size(4.28f, 2.20f, .05f));
        b.box(Gunmetal, wall.at(along, F + .24f, .25f), wall.size(4.56f, .12f, .26f));

        for (const float end : {along - 2.02f, along + 2.02f}) {
            b.box(Black, wall.at(end, F + .48f, .27f), wall.size(.13f, .13f, .035f));
            b.box(Black, wall.at(end, F + 2.40f, .27f), wall.size(.13f, .13f, .035f));
        }
        if (currentLayout >= LayoutVersion::CastHouse) {
            b.box(Gunmetal, wall.at(along, F + 2.66f, .26f), wall.size(3.4f, .11f, .28f));
            b.box(Ivory, wall.at(along, F + 2.59f, .31f), wall.size(3.1f, .045f, .11f));
        }
    }
}

// Keep full-size set pieces out of door landings and the passage between a hall and its bay.
bool fitsChamberFeature(int room, const Vec3& centre, float halfX, float halfZ) {
    if (currentLayout < LayoutVersion::Compact)
        return true;

    const Sector &s = sectors[room];

    const auto touches = [&](float x, float z, float dx, float dz) {
        return std::abs(centre.x - x) < halfX + dx && std::abs(centre.z - z) < halfZ + dz;
    };

    for (const float dx : {-halfX, halfX})
        for (const float dz : {-halfZ, halfZ})
            if (!s.contains(centre.x + dx, centre.z + dz, -.3f))
                return false;

    for (const unsigned long long index : roomDoors[room]) {
        const Door &d = doors[index];

        if (constexpr float jamb = doorHalfWidth + .55f; touches(d.x, d.z, d.alongX ? jamb : 3.2f, d.alongX ? 3.2f : jamb))
            return false;
    }

    if (!s.compound())
        return true;

    const RoomJoin join = s.join();
    const Vec3 mid = join.centre();
    return !touches(mid.x, mid.z, join.alongX ? 1.f : 1.65f, join.alongX ? 1.65f : 1.f);
}

void buildChamber(Builder &b, const int room, const Chamber& type, const Palette &p) {
    b.group(room);
    const Sector &s = sectors[room];
    const Vec3 c = s.centre() + Vec3 { .x = 0, .y = s.base, .z = 0 };

    if (type == Chamber::Pool) {
        enclosure(b, room, false, {p.wall, p.wall, p.trim});
        floorAround(b, room, p.floor, c.x - 7, c.x + 2, c.z - 7, c.z + 1);
        basin(b, c.x - 7, c.x + 2, c.z - 7, c.z + 1, s.base - 1.05f, s.base - .22f);
        for (int i = 0; i < 3; ++i)
            b.box(p.trim, c + Vec3{-5.f + float(i), -.88f + .31f * i, .37f}, {1, .35f, 1}, true);
    } else if (room == sector::spillway || room == sector::receiving || room == sector::breach)
        entranceShell(b, room, p.floor, false, {p.wall, p.wall, p.trim});
    else
        shell(b, room, p.floor, false, {p.wall, p.wall, p.trim});

    const Side intactSide = s.compound() && s.bay.x0 == s.x0 ? Side::xHi : Side::xLo;

    if (s.compound()) {
        const auto bay = s.bay.centre();
        hangingLamp(b, {bay.x, s.roof - 2, bay.z}, s.roof, true, p.lamp, p.light * .55f);
    }

    const Frame back = wallFrame(room, Side::zHi);
    const bool furnished = currentLayout >= LayoutVersion::Furnished;
    const Frame signFace = furnished ? facing(back.at(0, 0, .23f), back.n) : back;

    plaque(b, s.name, signFace, 0, s.roof - 1, .095f);
    hangingLamp(b, c + Vec3{-3, 4.7f, 0}, s.roof, true, p.lamp, p.light);
    wallLamp(b, wallFrame(room, intactSide), currentLayout != LayoutVersion::Wings ? 8.f : 5.f, s.base + (4.f - floorY),
             p.lamp, p.light * .55f);
    if (!furnished || type == Chamber::Loft || type == Chamber::Ferry || type == Chamber::Tanks) {
        looseCrate(b, c + Vec3{6, 0, -5}, .8f, .72f);
        barrel(b, c + Vec3{7, 0, 6}, room % 4 == 0 ? Crimson : Olive);
    }

    switch (type) {
    case Chamber::Workshop:
        if (!furnished) {
            desk(b, facing(c + Vec3{4, 0, 6}, {0, 0, -1}), Jade);
            rack(b, facing(c + Vec3{-6, 0, 7}, {0, 0, -1}));
        }
        inspectionGlass(b, wallFrame(room, s.compound() ? intactSide : Side::xHi));
        break;

    case Chamber::Gallery:
        if (currentLayout >= LayoutVersion::CastHouse && s.plots == 1)
            inspectionGlass(b, wallFrame(room, s.compound() ? intactSide : Side::xLo));
        if ((s.plots > 1 && currentLayout >= LayoutVersion::HallInteriors) ||
            (currentLayout >= LayoutVersion::Strongholds && !s.compound() && s.x1-s.x0 >= 21.f))
            break; // The merged hall has its own set pieces distributed across the original plots.
        for (float x : {-6.f, 6.f}) {
            b.box(p.trim, c + Vec3{x, 2.6f, -4}, {.65f, 5.2f, .65f}, true);
            b.box(p.trim, c + Vec3{x, 2.6f, 4}, {.65f, 5.2f, .65f}, true);
            if (currentLayout >= LayoutVersion::CastHouse) {
                for (float z : {-4.f, 4.f}) {
                    const float face = x < 0 ? .335f : -.335f;
                    b.box(Silver, c + Vec3{x + face, 1.44f, z}, {.025f, 2.15f, .44f});
                }
            }
        }
        deck(b, c.x - 6.5f, c.x + 6.5f, c.z - 5, c.z - 3, s.base + 3.15f, s.base);
        ladder(b, c + Vec3{4, 0, -2.52f});
        break;

    case Chamber::Loft: {
        // Keep the landing and its feet inside the main hall, clear of the bay entrance.
        const Vec3 origin = currentLayout >= LayoutVersion::Shaped && s.compound() ? c + Vec3{2.5f, 0, 1.5f} : c;
        deck(b, origin.x - 8, origin.x - 3, origin.z - 8, origin.z - 4, s.base + 3.15f, s.base);
        freightLift(b, origin + Vec3{-1.58f, 0, -6});
        if (currentLayout >= LayoutVersion::CastHouse)
            inspectionGlass(b, wallFrame(room, s.compound() ? intactSide : Side::xHi));
        break;
    }

    case Chamber::Ferry:
        deck(b, c.x - 9, c.x - 5, c.z - 8, c.z - 4, s.base + 3.15f, s.base);
        ladder(b, c + Vec3{-7, 0, -3.52f});
        deck(b, c.x + 5, c.x + 9, c.z - 8, c.z - 4, s.base + 3.15f, s.base);
        freightLift(b, c + Vec3{-3.58f, 2.95f, -6}, 7.16f);
        break;

    case Chamber::Pool:
        break;

    case Chamber::Machinery:
        if (furnished) {
            const auto backWall = wallFrame(room, Side::zHi);
            // High-mounted exhaust clears the door head even on a short wall.
            blower(b, backWall.at(0, s.roof - 1.48f, .4f), 1.08f);
        } else {
            blower(b, c + Vec3{5, 3.5f, 8.9f}, 1.7f);
        }
        pipes(b, wallFrame(room, intactSide), -7, 7, s.base + ((currentLayout != LayoutVersion::Wings ? 5.4f : 3.3f) - floorY),
              3);
        break;

    case Chamber::Vault:
        if (currentLayout < LayoutVersion::Compact)
            b.scene.props.push_back(
                {s.level == levels::Glacier ? Prop::Kind::Crystal : Prop::Kind::Relic, c + Vec3{5, 0, -4}, .7f, 1.55f});
        if (currentLayout >= LayoutVersion::Branched && !fitsChamberFeature(room, c + Vec3{-6, 0, 4}, 2.4f, 2.4f)) {
            inspectionGlass(b, s.compound() ? wallFrame(room, intactSide) : back);
            break;
        }
        if (furnished && (s.level == levels::Temple || s.level == levels::Citadel))
            templeMonument(b, facing(c + Vec3{-6, 0, 4}, {1, 0, 0}), 0);
        else if (furnished && s.level == levels::Archive)
            archiveIsland(b, c + Vec3{-6, 0, 4}, 1);
        else
            desk(b, facing(c + Vec3{-6, 0, 4}, {1, 0, 0}), Amber);
        inspectionGlass(b, s.compound() ? wallFrame(room, intactSide) : back);
        break;

    case Chamber::Tanks:
        if (currentLayout >= LayoutVersion::CastHouse)
            inspectionGlass(b, wallFrame(room, s.compound() ? intactSide : Side::xLo));
        for (float side : {-6.f, 6.f}) {
            const Vec3 foot = c + Vec3{side, 0, 3};
            if (!fitsChamberFeature(room, foot, 1.45f, 1.45f))
                continue;
            if (currentLayout >= LayoutVersion::CastHouse && b.scene.pods.size() < Scene::kMaxPods - 8) {
                const auto code = std::format("T-{:02}", b.scene.pods.size() + 1);
                buildIncubatorPod(DetailFrame{b, facing(foot, {0, 0, -1})}, (room + (side > 0)) % 2 == 0, code, 2.25f,
                                  true);
            } else {
                b.tube(p.trim, foot, foot + Vec3{0, 3.5f, 0}, 1.45f, 18);
                b.block(foot - Vec3{1.4f, 0, 1.4f}, foot + Vec3{1.4f, 3.5f, 1.4f});
                b.tube(Copper, foot + Vec3{0, 3.5f, 0}, foot + Vec3{0, 6, 0}, .26f);
            }
        }
        break;

    case Chamber::Stacks:
        if (furnished) {
            if (s.level == levels::Archive)
                archiveReadingRoom(b, c);
            break;
        }
        for (float x : {-6.f, 6.f})
            for (float z : {-4.f, 1.f, 6.f})
                rack(b, facing(c + Vec3{x, 0, z}, {x < 0 ? 1.f : -1.f, 0, 0}));
        break;

    case Chamber::Arena:
        for (const float x : {-5.f, 5.f})
            barrier(b, c + Vec3{x, 0, -4}, true, 2.8f);
        if (currentLayout >= LayoutVersion::CastHouse)
            inspectionGlass(b, wallFrame(room, s.compound() ? intactSide : Side::xHi));
        break;

    case Chamber::Portal:
        riftGate(b, {c.x, s.base + (gpu::kPortalY - floorY), c.z});
        break;
    }
}
