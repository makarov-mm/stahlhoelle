#pragma once
#include "levels/rooms/CampaignRooms.h"

// The upper deck and its stair are planned before patrols so ranged defenders can start upstairs.
struct UpperDeck {
    Vec3 origin; // bottom of the first tread
    float hand, length, inward;
    static constexpr int steps = 14;
    static constexpr float tread = .54f, rise = .22f;
    Vec3 at(float along, float height, float across = 0) const { return origin + Vec3{hand * along, height, across}; }
};
[[nodiscard]] UpperDeck upperDeck(int room, RoomRect plot, int index);
bool hasUpperDeck(int room, int plot);
void buildUpperDeck(Builder &, const UpperDeck &, const Palette &, bool stone);
void dressArchitecture(Builder &, int room, bool entrance);
void buildVault(Builder &, RoomRect plot, const Palette &, int style);
void buildSpikeRotor(Builder &, Vec3 floor, bool stone);
void slopeWall(Builder &, const Frame &, float span, float roof, const Palette &, int style);
