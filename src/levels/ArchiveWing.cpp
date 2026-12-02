#include "../CampaignRooms.h"

void buildArchiveWing(Builder &b) {
    constexpr Palette palette{Planks, Plaster, Timber, Amber, {23, 19, 14}};
    buildChamber(b, sector::receiving, Chamber::Workshop, palette);
    buildChamber(b, sector::catalogHall, Chamber::Gallery, palette);
    buildChamber(b, sector::coldStacks, Chamber::Loft, palette);
    buildChamber(b, sector::scriptorium, Chamber::Workshop, palette);
    buildChamber(b, sector::readingRoom, Chamber::Stacks, palette);
    buildChamber(b, sector::indexVault, Chamber::Vault, palette);
    buildChamber(b, sector::bindery, Chamber::Machinery, palette);
    buildChamber(b, sector::cipherLab, Chamber::Vault, palette);
    buildChamber(b, sector::records, Chamber::Stacks, palette);
    buildChamber(b, sector::stacksBridge, Chamber::Gallery, palette);
    buildChamber(b, sector::custodians, Chamber::Arena, palette);
    buildChamber(b, sector::memoryGate, Chamber::Portal, palette);
    // The upper reading galleries overlook banks of stacked folios.
    for (const int room : {sector::readingRoom, sector::indexVault, sector::records, sector::stacksBridge}) {
        b.group(room);
        const auto c = sectors[room].centre() + Vec3{0, floorY, 0};
        for (float x : {-8.f, 8.f})
            for (float z : {-5.f, 5.f}) {
                const Vec3 foot = c + Vec3{x, 0, z};
                for (float y : {.14f, 1.f, 1.86f, 2.72f}) {
                    b.box(Timber, foot + Vec3{0, y, 0}, {1.15f, .12f, 3.8f});
                    for (int j = 0; j < 8; ++j)
                        b.box(j % 3 == 0   ? Olive
                              : j % 3 == 1 ? Crimson
                                           : Copper,
                              foot + Vec3{0, y + .36f, -1.55f + float(j) * .42f},
                              {.72f, .55f + .06f * float(j % 3), .30f});
                }
                b.block(foot - Vec3{.58f, 0, 1.9f}, foot + Vec3{.58f, 3.5f, 1.9f});
            }
    }
}
