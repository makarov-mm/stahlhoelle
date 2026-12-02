#include "../CampaignRooms.h"

void buildFoundryWing(Builder &b) {
    constexpr Palette palette{Cobble, Brick, Rust, Amber, {23, 14, 9}};
    buildChamber(b, sector::oreSorter, Chamber::Tanks, palette);
    buildChamber(b, sector::crusherHall, Chamber::Machinery, palette);
    buildChamber(b, sector::castingBay, Chamber::Loft, palette);
    buildChamber(b, sector::dieStorage, Chamber::Stacks, palette);
    buildChamber(b, sector::assayOffice, Chamber::Vault, palette);
}
