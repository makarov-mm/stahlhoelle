#include "../CampaignRooms.h"

void buildOrbitalWing(Builder &b) {
    constexpr Palette palette{Slate, Panel, Gunmetal, Jade, {15, 22, 25}};
    build_chamber(b, sector::relayBridge, Chamber::Gallery, palette);
    build_chamber(b, sector::commsArray, Chamber::Machinery, palette);
    build_chamber(b, sector::serverAisle, Chamber::Loft, palette);
    build_chamber(b, sector::beaconLab, Chamber::Tanks, palette);
    build_chamber(b, sector::flightControl, Chamber::Vault, palette);
}
