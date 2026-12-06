#include "../CampaignRooms.h"

void buildGlacierWing(Builder &b) {
    constexpr Palette palette{Snow, Ice, Iron, Arc, {15, 20, 25}};
    build_chamber(b, sector::surveyCamp, Chamber::Workshop, palette);
    build_chamber(b, sector::meltwaterLab, Chamber::Tanks, palette);
    build_chamber(b, sector::pumpGallery, Chamber::Loft, palette);
    build_chamber(b, sector::coreSamples, Chamber::Stacks, palette);
    build_chamber(b, sector::weatherWatch, Chamber::Machinery, palette);
}
