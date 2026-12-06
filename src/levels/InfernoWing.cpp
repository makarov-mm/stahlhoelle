#include "../CampaignRooms.h"

void buildInfernoWing(Builder &b) {
    constexpr Palette palette{Basalt, Brick, Rust, Ember, {25, 13, 9}};
    build_chamber(b, sector::ashGallery, Chamber::Gallery, palette);
    build_chamber(b, sector::chainMill, Chamber::Machinery, palette);
    build_chamber(b, sector::cinderVault, Chamber::Loft, palette);
    build_chamber(b, sector::bonePress, Chamber::Tanks, palette);
    build_chamber(b, sector::brandingHall, Chamber::Arena, palette);
}
