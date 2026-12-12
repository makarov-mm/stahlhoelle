#include "levels/rooms/CampaignRooms.h"

void buildGlacierWing(Builder &b) {
    constexpr Palette palette{Snow, Ice, Iron, Arc, {15, 20, 25}};
    buildChamber(b, sector::surveyCamp, Chamber::Workshop, palette);
    buildChamber(b, sector::meltwaterLab, Chamber::Tanks, palette);
    buildChamber(b, sector::pumpGallery, Chamber::Loft, palette);
    buildChamber(b, sector::coreSamples, Chamber::Stacks, palette);
    buildChamber(b, sector::weatherWatch, Chamber::Machinery, palette);
}
