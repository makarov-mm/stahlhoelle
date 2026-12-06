#include "../CampaignRooms.h"

void build_temple_wing(Builder &b) {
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

    build_chamber(b, sector::processional, Chamber::Gallery, palette);
    build_chamber(b, sector::offeringHall, Chamber::Arena, palette);
    build_chamber(b, sector::reliquary, Chamber::Loft, palette);
    build_chamber(b, sector::scribesGallery, Chamber::Stacks, palette);
    build_chamber(b, sector::oracle, Chamber::Vault, palette);
}
