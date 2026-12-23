#pragma once
// Rooms and set pieces that are the same in every campaign. The Rattle worker plans the rest.
#include "world/DetailFrame.h"

#include <string_view>

void buildIntake(Builder &);
void buildIntakeLaboratory(Builder &);
// The first rooms of the second to the sixth level.
void buildEntrances(Builder &);
// The shell of the first room of a level, with the exhibit behind one of its walls.
void entranceShell(Builder &, int room, Finish floor, bool pilasters, Trim trim);
void buildCastingFloor(Builder &, int room);
void buildPumpHall(Builder &, int room, bool arena);
void buildSidePump(Builder &, int room);
// A lamp and a steaming pipe hung over the entrance of each level.
void buildServiceRigs(Builder &);

void buildIncubatorPod(const DetailFrame &pod, bool mature, std::string_view code, float landingOffset,
                       bool solidBody, float soundZ = 1.48f);
// The level-specific gate surrounds the rift in the XY plane.
void riftGate(Builder &, Vec3 hub);
void buildSpikeRotor(Builder &, Vec3 floor, bool stone);
