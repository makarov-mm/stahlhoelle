#include "../CampaignRooms.h"

void buildTempleWing(Builder &b) {
    constexpr Palette palette{Sandstone, Mossy, Marble, Ivory, {20, 18, 13}};
    buildChamber(b, sector::processional, Chamber::Gallery, palette);
    buildChamber(b, sector::offeringHall, Chamber::Arena, palette);
    buildChamber(b, sector::reliquary, Chamber::Loft, palette);
    buildChamber(b, sector::scribesGallery, Chamber::Stacks, palette);
    buildChamber(b, sector::oracle, Chamber::Vault, palette);
}
