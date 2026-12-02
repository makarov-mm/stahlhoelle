#include "../CampaignRooms.h"

void dressReservoirRoom(Builder &b, int room) {
    // Valve manifolds flank the service aisle. The return pipes stay above the door heads.
    b.group(room);
    const auto c = sectors[room].centre() + Vec3{0, floorY, 0};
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
