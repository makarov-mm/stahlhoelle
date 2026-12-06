#pragma once
#include "Builder.h"

enum class Chamber {
    Workshop, 
    Gallery, 
    Loft,
    Machinery,
    Vault,
    Tanks, 
    Stacks,
    Arena, 
    Portal,
    Pool,
    Ferry
};

struct Palette {
    Finish floor, wall, trim, lamp;
    Vec3 light;
};

bool fits_chamber_feature(int room, const Vec3& centre, float halfX, float halfZ);
void build_chamber(Builder &, int room, const Chamber&, const Palette &);
void furnishChamber(Builder &, int room, Chamber, const Palette &, std::size_t firstCollider);
void foundryFixture(Builder &, const Frame &, unsigned variant);
void templeMonument(Builder &, const Frame &, unsigned variant);
void archiveIsland(Builder &, Vec3 centre, unsigned variant);
void archiveReadingRoom(Builder &, Vec3 centre);
void templeFixture(Builder &, const Frame &, unsigned variant);
void glacierFixture(Builder &, const Frame &, unsigned variant);
void orbitalFixture(Builder &, const Frame &, unsigned variant);
void infernoFixture(Builder &, const Frame &, unsigned variant);
void buildBaseWing(Builder &);
void buildFoundryWing(Builder &);
void build_temple_wing(Builder &);
void buildGlacierWing(Builder &);
void buildOrbitalWing(Builder &);
void buildInfernoWing(Builder &);
void buildCastingFloor(Builder &, int room);
void buildPumpHall(Builder &, int room, bool arena);
void buildReservoirWing(Builder &);
void build_archive_wing(Builder &);
void buildCitadelWing(Builder &);

void dressFoundryRoom(Builder &, int room);
void dressTempleRoom(Builder &, int room);
void dressGlacierRoom(Builder &, int room);
void dressOrbitalRoom(Builder &, int room);
void dressInfernoRoom(Builder &, int room);
void dressReservoirRoom(Builder &, int room);
void dress_archive_room(Builder &, int room);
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
