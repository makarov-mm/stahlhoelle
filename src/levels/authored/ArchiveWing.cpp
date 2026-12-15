#include "levels/rooms/CampaignRooms.h"

void dressArchiveRoom(Builder &b, int room) {
    // The upper reading galleries overlook banks of stacked folios.
    b.group(room);

    const Vec3 c = sectors[room].centre() + Vec3{
        .x = 0, 
        .y = sectors[room].base, 
        .z = 0
    };

    for (const float x : {-8.f, 8.f})
        for (const float z : {-5.f, 5.f}) {
            const Vec3 foot = c + Vec3{
                .x = x, 
                .y = 0,
                .z = z
            };

            if (!fitsChamberFeature(room, foot, .65f, 2.f))
                continue;

            for (const float y : {.14f, 1.f, 1.86f, 2.72f}) {
                b.box(Timber, foot + Vec3{.x = 0, .y = y, .z = 0}, {.x = 1.15f, .y = .12f, .z = 3.8f});

                for (int j = 0; j < 8; ++j)
                    b.box(j % 3 == 0 ? Olive : j % 3 == 1 ? Crimson : Copper, foot + Vec3 {.x = 0, .y = y + .36f, .z = -1.55f + static_cast<float>(j) * .42f }, {.x = .72f, .y = .55f + .06f * static_cast<float>(j % 3), .z = .30f});
            }

            b.block(foot - Vec3{
                .x = .58f, 
                .y = 0, 
                .z = 1.9f
            }, foot + Vec3{
                .x = .58f, 
                .y = 3.5f, 
                .z = 1.9f
            });
        }
}

void buildArchiveWing(Builder &b) {
    constexpr Palette palette {
        .floor = Planks, 
        .wall = Plaster, 
        .trim = Timber, 
        .lamp = Amber, 
        .light = {
            .x = 23, 
            .y = 19, 
            .z = 14
        }
    };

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

    for (const int room : {sector::readingRoom, sector::indexVault, sector::records, sector::stacksBridge}) {
        dressArchiveRoom(b, room);
    }
}
