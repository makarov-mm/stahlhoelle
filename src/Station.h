#pragma once
#include "Workshop.h"
#include <array>
#include <cstdint>
struct Scene;
class Player;
struct Movement;
struct Gate {
    float x, z;
    unsigned unlock;
};
inline constexpr std::array<Gate, 17> gates{{{11.15f, -7, 1u << 2},
                                             {18.6f, -7, 1u << 7},
                                             {35.8f, .4f, 1u << 10},
                                             {52.8f, -11.6f, 1u << 14},
                                             {69.f, .4f, 1u << 17},
                                             {85.6f, -10.f, 1u << 27},
                                             {102.4f, .4f, 1u << 30},
                                             {wingStart + 0 * cellWidth, 1.f, 1u << 31},
                                             {wingStart + 1 * cellWidth, -10.f, 0u},
                                             {wingStart + 2 * cellWidth, 1.f, 0u},
                                             {wingStart + 3 * cellWidth, -10.f, 0u},
                                             {wingStart + 4 * cellWidth, 1.f, 0u},
                                             {wingStart + 5 * cellWidth, -10.f, 0u},
                                             {wingStart + 6 * cellWidth, 1.f, 0u},
                                             {wingStart + 7 * cellWidth, -10.f, 0u},
                                             {wingStart + 8 * cellWidth, 1.f, 0u},
                                             {wingStart + 9 * cellWidth, -10.f, 0u}}};
inline constexpr int roomCount = int(gates.size()) + 1;
inline constexpr float floorY = 1.2f, gateHeight = 3.5f, gateHalfWidth = 1.9f, gateTravel = 3.82f;
struct Terminal {
    Vec3 position;
    int room;
    const char *name;
};
inline constexpr std::array<Terminal, 24> terminals{{{{-8.65f, 1.2f, 4.6f}, 0, "A"},
                                                     {{8.55f, 1.2f, -13.8f}, 0, "B"},
                                                     {{8.3f, 1.2f, -6.6f}, 0, "PUMP"},
                                                     {{14.8f, 1.2f, -10.4f}, 1, "+3"},
                                                     {{14.8f, 1.2f, -.2f}, 1, "-2"},
                                                     {{23.2f, 1.2f, -6.1f}, 2, "M1"},
                                                     {{26.4f, 1.2f, -10.75f}, 2, "M2"},
                                                     {{39.05f, 1.2f, -8.7f}, 3, "L"},
                                                     {{44.2f, 1.2f, -8.7f}, 3, "C"},
                                                     {{49.35f, 1.2f, -8.7f}, 3, "R"},
                                                     {{57.7f, 1.2f, -6.5f}, 4, "TUNE"},
                                                     {{64.3f, 1.2f, -6.5f}, 4, "SEND"},
                                                     {{30.2f, 1.2f, -7.1f}, 2, "CRYSTAL"},
                                                     {{72.03f, 1.2f, -7.2f}, 5, "FILL A"},
                                                     {{77.2f, 1.2f, -7.2f}, 5, "A TO B"},
                                                     {{82.37f, 1.2f, -7.2f}, 5, "DRAIN B"},
                                                     {{94.f, 1.2f, -7.3f}, 6, "LATCH"},
                                                     {{cellX(9) + -6.f, 1.2f, 0.f}, 9, "OUTLET"},
                                                     {{cellX(11) + -5.f, 1.2f, 0.f}, 11, "BLOWER"},
                                                     {{cellX(11) + 3.f, 1.2f, 0.f}, 11, "VANE"},
                                                     {{cellX(13) + -5.f, 1.2f, 0.f}, 13, "FLOOD"},
                                                     {{cellX(14) + -5.f, 1.2f, 0.f}, 14, "SWING"},
                                                     {{cellX(17) + -5.f, 1.2f, 0.f}, 17, "LIFT"},
                                                     {{cellX(17) + 3.f, 1.2f, 0.f}, 17, "TRAVEL"}}};
inline constexpr Vec3 beamSource{20.5f, 3.12f, -8.5f}, receiver{33.55f, 4.23f, -9.52f};
inline constexpr std::array<Vec3, 2> mirrorCenters{{{26.f, 3.12f, -8.5f}, {26.f, 3.12f, -13.f}}};
inline constexpr Vec3 crystalPivot{29.65f, 0, -12.34f};
inline constexpr int crystalControl = 12, crystalSides = 7, maxBeamSegments = 12;
inline constexpr unsigned crystalDetentMask = 7u << 18, opticsMask = crystalDetentMask | (3u << 8);
inline constexpr float receiverRadius = .22f;
struct CrystalFacet {
    Vec3 a, b, c;
};
const std::array<CrystalFacet, crystalSides * 10> &crystalFacets();
using OpticsPose = std::array<float, 3>;
inline constexpr float eighthTurn = .7853981633974483f;
inline constexpr OpticsPose homePose{-eighthTurn, -eighthTurn, 0};
inline constexpr unsigned flightPathAccepted = 1u << 31;
inline constexpr std::array<int, 5> starRoute{0, 3, 4, 7, 8};
inline constexpr Vec3 starPlate(int i) { return {107.4f + 3.25f * (i % 3), floorY, -3.0f - 3.25f * (i / 3)}; }
Vec3 mirrorNormal(const OpticsPose &pose, int mirror);
struct BeamSegment {
    Vec3 a, b;
    bool inGlass{};
};
struct BeamPath {
    std::array<BeamSegment, maxBeamSegments> segments{};
    int count{};
    Vec3 impactNormal{};
    bool received{};
};
int roomAt(float x);
int nearbyTerminal(Vec3 feet, Vec3 facing = {});
BeamPath traceBench(const OpticsPose &pose);
unsigned coilLights(unsigned state);
class Station {
  public:
    unsigned state = 2u << 11; // centre induction coil starts energised
    std::array<float, gates.size()> lift{};
    OpticsPose pose = homePose;
    BeamPath beam = traceBench(homePose);
    float errorTime{}, phase{};
    unsigned stars{};
    Workshop wing;
    bool finished() const { return (wing.cleared & (1u << 9)) != 0; }
    bool gateOpen(int i) const {
        return i < 8 ? (state & gates[i].unlock) != 0 : (wing.cleared & (1u << (i - 8))) != 0;
    }

    void use(int id);
    void advanceOptics(float dt);
    void tick(Scene &scene, Vec3 player, float dt, Vec3 drive = {}, Vec3 aim = {0, 0, -1});
    void stepPlayer(Scene &, Player &, Movement, float dt, Vec3 aim);
    void reset(Scene &scene);

  private:
    void turnOptic(int axis);
    OpticsPose startPose = homePose, targetPose = homePose, turnTime{1, 1, 1};
    int lastPlate = -1;
    std::array<bool, gates.size()> approaching{};
    std::array<float, gates.size()> motorPhase{};
};
