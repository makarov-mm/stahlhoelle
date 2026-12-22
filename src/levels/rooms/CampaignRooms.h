#pragma once
#include "levels/authored/Rooms.h"
#include "world/Builder.h"

enum class Chamber { Workshop, Gallery, Loft, Machinery, Vault, Tanks, Stacks, Arena, Portal, Pool, Ferry };

struct Palette {
    Finish floor, wall, trim, lamp;
    Vec3 light;
};

bool fitsChamberFeature(int room, const Vec3 &centre, float halfX, float halfZ);
void entranceShell(Builder &, int room, Finish floor, bool pilasters, Trim trim);
// A platform that goes up, or `slide` metres along X.
void freightLift(Builder &, const Vec3 &base, float slide = 0);
void buildChamber(Builder &, int room, const Chamber &, const Palette &);
void furnishChamber(Builder &, int room, Chamber, const Palette &, std::size_t firstCollider);
void foundryFixture(Builder &, const Frame &, unsigned variant);
void templeMonument(Builder &, const Frame &, unsigned variant);
void archiveIsland(Builder &, Vec3 centre, unsigned variant);
void archiveReadingRoom(Builder &, Vec3 centre);
void templeFixture(Builder &, const Frame &, unsigned variant);
void glacierFixture(Builder &, const Frame &, unsigned variant);
void orbitalFixture(Builder &, const Frame &, unsigned variant);
void infernoFixture(Builder &, const Frame &, unsigned variant);
void buildCastingFloor(Builder &, int room);
void buildPumpHall(Builder &, int room, bool arena);

void dressFoundryRoom(Builder &, int room);
void dressTempleRoom(Builder &, int room);
void dressGlacierRoom(Builder &, int room);
void dressOrbitalRoom(Builder &, int room);
void dressInfernoRoom(Builder &, int room);
void dressReservoirRoom(Builder &, int room);
void dressArchiveRoom(Builder &, int room);
void dressCitadelRoom(Builder &, int room);

void buildStairwell(Builder &, int room, const Palette &);
void furnishStairwell(Builder &, int room, const Palette &, std::size_t firstCollider);
void buildWholeCampaign(Builder &);
void generateWholeCampaign(unsigned, Difficulty, std::span<const unsigned>);
void indexCampaign(Difficulty);
const Palette &levelPalette(int stage);
void buildGeneratedRooms(Builder &);
