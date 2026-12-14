#pragma once
#include "core/Vec3.h"

#include <string_view>

class Builder;
struct DetailFrame;

void buildIncubatorPod(const DetailFrame &pod, bool mature, std::string_view code, float landingOffset,
                       bool solidBody, float soundZ = 1.48f);
void buildIntake(Builder &);
void buildIntakeLaboratory(Builder &);
void buildLoadingBay(Builder &);
void buildReactor(Builder &);
void buildCommandDeck(Builder &);
void buildArmory(Builder &);
void buildHangar(Builder &);
void buildBarracks(Builder &);
void buildGenerator(Builder &);
void buildDepot(Builder &);
void buildLaboratory(Builder &);
void buildPumps(Builder &);
void buildGateway(Builder &);
void buildFoundry(Builder &); // the ten sectors of the second level
void buildTemple(Builder &);  // the nine sectors of the third level
void buildGlacier(Builder &); // the fourth level, a polar outpost
void buildOrbital(Builder &); // the fifth, a station in orbit
void buildInferno(Builder &); // the sixth level
// The ring of iron blocks around a rift whose middle is `hub`; it stands across Z.
void riftGate(Builder &, Vec3 hub);

void buildBaseWing(Builder &);
void buildFoundryWing(Builder &);
void buildTempleWing(Builder &);
void buildGlacierWing(Builder &);
void buildOrbitalWing(Builder &);
void buildInfernoWing(Builder &);
void buildReservoirWing(Builder &);
void buildArchiveWing(Builder &);
void buildCitadelWing(Builder &);
void buildFoundryEntrance(Builder &);
void buildTempleEntrance(Builder &);
void buildGlacierEntrance(Builder &);
void buildOrbitalEntrance(Builder &);
void buildInfernoEntrance(Builder &);
