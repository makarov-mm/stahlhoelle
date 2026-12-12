#include "levels/rooms/CampaignRooms.h"

void buildTempleWing(Builder &b) {
    constexpr Palette palette {
        .floor = Sandstone, 
        .wall = Mossy, 
        .trim = Marble, 
        .lamp = Ivory, 
        .light = {
            .x = 20,
            .y = 18,
            .z = 13
        }
    };

    buildChamber(b, sector::processional, Chamber::Gallery, palette);
    buildChamber(b, sector::offeringHall, Chamber::Arena, palette);
    buildChamber(b, sector::reliquary, Chamber::Loft, palette);
    buildChamber(b, sector::scribesGallery, Chamber::Stacks, palette);
    buildChamber(b, sector::oracle, Chamber::Vault, palette);
}
