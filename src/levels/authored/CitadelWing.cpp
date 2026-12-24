#include "levels/rooms/CampaignRooms.h"

void dressCitadelRoom(Builder &b, int room) {
    // Buttresses carry a vaulted crown over the fighting floor.
    b.group(room);
    const auto c = sectors[room].centre() + Vec3{0, sectors[room].base, 0};
    for (float z : {-7.f, 7.f})
        for (float side : {-1.f, 1.f}) {
            const Vec3 foot = c + Vec3{10.f * side, 0, z};
            if (!fitsChamberFeature(room, foot, .8f, .8f))
                continue;
            b.box(Basalt, foot + Vec3{0, 2.5f, 0}, {1.6f, 5.f, 1.6f}, true);
            b.tube(Rust, foot + Vec3{0, 4.6f, 0}, c + Vec3{0, 6.6f, z}, .44f, 8);
            b.box(Ember, foot + Vec3{-side * .81f, 2.5f, 0}, {.04f, 3.9f, .16f});
            b.light(foot + Vec3{-side * 1.1f, 2.8f, 0}, {5, 1.3f, .6f}, .23f, true);
        }
}

void buildCitadelWing(Builder &b) {
    constexpr Palette palette{Cobble, Basalt, Gunmetal, Violet, {21, 14, 23}};
    buildChamber(b, sector::breach, Chamber::Arena, palette);
    buildChamber(b, sector::outerWard, Chamber::Gallery, palette);
    buildChamber(b, sector::shieldWorks, Chamber::Loft, palette);
    buildChamber(b, sector::bellTower, Chamber::Machinery, palette);
    buildChamber(b, sector::drumHall, Chamber::Tanks, palette);
    buildChamber(b, sector::ironChapel, Chamber::Gallery, palette);
    buildChamber(b, sector::warCouncil, Chamber::Workshop, palette);
    buildChamber(b, sector::crownVault, Chamber::Vault, palette);
    buildChamber(b, sector::arsenalWalk, Chamber::Stacks, palette);
    buildChamber(b, sector::innerWard, Chamber::Arena, palette);
    buildChamber(b, sector::praetorians, Chamber::Arena, palette);
    buildChamber(b, sector::lastGate, Chamber::Portal, palette);
    for (const int room : {sector::outerWard, sector::ironChapel, sector::innerWard, sector::praetorians})
        dressCitadelRoom(b, room);
}
