#include "levels/rooms/CampaignRooms.h"

void buildOrbitalWing(Builder &b) {
    constexpr Palette palette{Slate, Panel, Gunmetal, Jade, {15, 22, 25}};
    buildChamber(b, sector::relayBridge, Chamber::Gallery, palette);
    buildChamber(b, sector::commsArray, Chamber::Machinery, palette);
    buildChamber(b, sector::serverAisle, Chamber::Loft, palette);
    buildChamber(b, sector::beaconLab, Chamber::Tanks, palette);
    buildChamber(b, sector::flightControl, Chamber::Vault, palette);
}
