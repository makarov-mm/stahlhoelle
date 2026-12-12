#include "levels/rooms/CampaignRooms.h"

void buildInfernoWing(Builder &b) {
    constexpr Palette palette{Basalt, Brick, Rust, Ember, {25, 13, 9}};
    buildChamber(b, sector::ashGallery, Chamber::Gallery, palette);
    buildChamber(b, sector::chainMill, Chamber::Machinery, palette);
    buildChamber(b, sector::cinderVault, Chamber::Loft, palette);
    buildChamber(b, sector::bonePress, Chamber::Tanks, palette);
    buildChamber(b, sector::brandingHall, Chamber::Arena, palette);
}
