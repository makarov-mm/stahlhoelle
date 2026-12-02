#pragma once
#include "Builder.h"

enum class Chamber { Workshop, Gallery, Loft, Machinery, Vault, Tanks, Stacks, Arena, Portal };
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
