#pragma once
#include "Builder.h"

enum class Chamber { Workshop, Gallery, Loft, Machinery, Vault, Tanks, Stacks, Arena, Portal, Pool, Ferry };
struct Palette {
    Finish floor, wall, trim, lamp;
    Vec3 light;
};
void buildChamber(Builder &, int room, Chamber, const Palette &);
void buildBaseWing(Builder &);
void buildFoundryWing(Builder &);
void buildTempleWing(Builder &);
void buildGlacierWing(Builder &);
void buildOrbitalWing(Builder &);
void buildInfernoWing(Builder &);
void buildReservoirWing(Builder &);
void buildArchiveWing(Builder &);
void buildCitadelWing(Builder &);

void dressFoundryRoom(Builder &, int room);
void dressTempleRoom(Builder &, int room);
void dressGlacierRoom(Builder &, int room);
void dressOrbitalRoom(Builder &, int room);
void dressInfernoRoom(Builder &, int room);
void dressReservoirRoom(Builder &, int room);
void dressArchiveRoom(Builder &, int room);
void dressCitadelRoom(Builder &, int room);

void buildWholeCampaign(Builder &);
void generateWholeCampaign(unsigned, Difficulty, std::span<const unsigned>);
void indexCampaign(Difficulty);
const Palette &levelPalette(int stage);
void buildFoundryEntrance(Builder &);
void buildTempleEntrance(Builder &);
void buildGlacierEntrance(Builder &);
void buildOrbitalEntrance(Builder &);
void buildInfernoEntrance(Builder &);
void buildGeneratedRooms(Builder &);
