#pragma once
#include "Vec3.h"
#include <array>
#include <cstdint>
#include <string_view>
struct Scene;
constexpr int mainRooms = 18, annexCount = 32, totalRooms = 50, portalCount = 49;
constexpr std::array<int, 4> junctions{3, 6, 11, 15};
struct DeckRoom {
    int id, parent, side, slot;
    Vec3 center, entrance;
    float base;
};
DeckRoom deckRoom(int id);
int roomAt(Vec3 p);
int parentRoom(int room);
int edgeFor(int child);
int branchIndex(int room);
Vec3 roomCenter(int room);
int graphDistance(int a, int b);
struct Instrument {
    std::string_view name, clue, labels[3];
};
const Instrument &instrument(int room);
struct Reading {
    int a{}, b{}, c{};
    bool operator==(const Reading &) const = default;
};
bool operate(int index, Reading &v, int key, int phase);
struct Decks {
    std::uint32_t solved{};
    std::uint64_t visited{1};
    std::array<Reading, annexCount> meters{};
    std::array<float, annexCount> doors{}, drive{};
    std::array<bool, annexCount> ascending{};
    float clock{};
    int plate = -1;
    bool complete(int room) const { return (solved & (1u << (room - mainRooms))) != 0; }
    bool wingsDone(int room) const;
    void use(int room, int key);
};
Vec3 devicePosition(int room, int key);
Vec3 elevatorPosition(int room);
bool hasElevator(int room);
bool floorInput(int room, int key);
int nearDevice(int room, Vec3 feet);
int pulsePhase(float clock);
