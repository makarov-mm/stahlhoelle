#include "levels/rooms/CampaignRooms.h"

void buildBaseWing(Builder &b) {
    constexpr Palette palette {
        .floor = Walkway, 
        .wall = Wall, 
        .trim = Copper, 
        .lamp = Jade, 
        .light = {
            .x = 14, 
            .y = 20, 
            .z = 19
        }
    };

    buildChamber(b, sector::signalRelay, Chamber::Workshop, palette);
    buildChamber(b, sector::switchyard, Chamber::Machinery, palette);
    buildChamber(b, sector::cableGallery, Chamber::Loft, palette);
    buildChamber(b, sector::batteryVault, Chamber::Tanks, palette);
    buildChamber(b, sector::dispatch, Chamber::Vault, palette);
}
