#include "../CampaignRooms.h"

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

    build_chamber(b, sector::signalRelay, Chamber::Workshop, palette);
    build_chamber(b, sector::switchyard, Chamber::Machinery, palette);
    build_chamber(b, sector::cableGallery, Chamber::Loft, palette);
    build_chamber(b, sector::batteryVault, Chamber::Tanks, palette);
    build_chamber(b, sector::dispatch, Chamber::Vault, palette);
}
