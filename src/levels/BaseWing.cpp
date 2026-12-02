#include "../CampaignRooms.h"

void buildBaseWing(Builder &b) {
    constexpr Palette palette{Walkway, Wall, Copper, Jade, {14, 20, 19}};
    buildChamber(b, sector::signalRelay, Chamber::Workshop, palette);
    buildChamber(b, sector::switchyard, Chamber::Machinery, palette);
    buildChamber(b, sector::cableGallery, Chamber::Loft, palette);
    buildChamber(b, sector::batteryVault, Chamber::Tanks, palette);
    buildChamber(b, sector::dispatch, Chamber::Vault, palette);
}
