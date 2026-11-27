#pragma once
// The side circuits: 32 instrument rooms on the decks above and below the four junction halls.
//
// Every junction has two branches, one up and one down. A branch is a stair gallery, a distributor
// hall behind it and two dead-end labs off the distributor. Rooms 0..17 are the main deck.

#include "Vec3.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

struct Scene;

inline constexpr int mainRooms = 18, annexCount = 32, totalRooms = mainRooms + annexCount;
inline constexpr int portalCount = totalRooms - 1; // every room but the first has one door towards the start
// Main-deck rooms with side doors: induction grid, resonance chamber, wind tunnel, spring span.
inline constexpr std::array<int, 4> junctions{3, 6, 11, 15};
inline constexpr int roomsPerBranch = 4, roomsPerJunction = 2 * roomsPerBranch;

// Annex rooms in order; room number = mainRooms + index.
namespace sideRoom {
enum : int {
    dynamoBrake,
    spectralMixer,
    differential,
    zenithReader,
    saltSeparator,
    echoVault,
    relayLoom,
    bellowsLoft,
    binaryIndex,
    clockEscapement,
    cryostat,
    lensTower,
    airManifold,
    siphon,
    trackScale,
    kilnGallery,
    polarizer,
    ratchet,
    lensMemory,
    vacuumLock,
    sedimentPress,
    carrierWave,
    fluxInverter,
    aerialMast,
    orrery,
    footfallCipher,
    gasChromatograph,
    beaconLens,
    loomTension,
    capillaryRack,
    tidalAbacus,
    flightRecorder,
    count
};
} // namespace sideRoom
static_assert(sideRoom::count == annexCount);

// Every annex room has three inputs (keys 0..2); rooms with a balcony also have a lift call.
inline constexpr int deviceKeys = 3, liftKey = 3, devicesPerRoom = 4;

struct DeckRoom {
    int id, parent;
    int side; // +1: upper deck, north of the main deck; -1: lower deck, south of it
    int slot; // 0: stair gallery, 1: distributor hall, 2 and 3: the labs west and east of it
    Vec3 center, entrance;
    float base; // floor height
};
[[nodiscard]] DeckRoom deckRoom(int id);

// The rooms form a tree rooted at room 0.
[[nodiscard]] int parentRoom(int room);
// Index of the door between `child` and its parent: 0..16 are the gates of the main deck.
[[nodiscard]] constexpr int edgeFor(int child) { return child - 1; }
// Number of doors between two rooms.
[[nodiscard]] int graphDistance(int a, int b);
// Index of a junction room in `junctions`, or -1.
[[nodiscard]] int branchIndex(int room);
[[nodiscard]] int roomAt(Vec3 p);
[[nodiscard]] Vec3 roomCenter(int room);

struct Instrument {
    std::string_view name, clue, labels[deviceKeys];
};
[[nodiscard]] const Instrument &instrument(int room);

// The three registers of an instrument; their meaning depends on the instrument.
struct Reading {
    int a{}, b{}, c{};
    bool operator==(const Reading &) const = default;
};
enum class DeviceResult { adjusted, rejected, solved, idle };
[[nodiscard]] bool rhythmic(int room);
[[nodiscard]] std::string instrumentReadout(int room, Reading value, int beat);
[[nodiscard]] std::string_view instrumentGoal(int room);
// Applies input `key` to instrument `index` (sideRoom::*) and tells what came of it: `rejected`
// is a mistake the player should hear, `idle` a press that changed nothing.
// `phase` is the beat of the station clock, 0..3.
[[nodiscard]] DeviceResult operate(int index, Reading &v, int key, int phase);
// The station clock beats 1.5 times a second in bars of four.
[[nodiscard]] constexpr int pulsePhase(float clock) { return int(clock * 1.5f) % 4; }

struct Decks {
    std::uint32_t solved{};   // one bit per annex room
    std::uint64_t visited{1}; // one bit per room of the station
    std::array<Reading, annexCount> meters{};
    std::array<float, annexCount> doors{}; // how far each side door has risen
    std::array<float, annexCount> drive{}; // height of each lift above its floor
    std::array<bool, annexCount> ascending{};
    float clock{};
    int plate = -1; // floor plate under the player: annex index * devicesPerRoom + key, or -1

    [[nodiscard]] bool complete(int room) const { return (solved & (1u << (room - mainRooms))) != 0; }
    // True unless `room` is a junction with an unsolved room in one of its branches.
    [[nodiscard]] bool wingsDone(int room) const;
    DeviceResult use(int room, int key);
};

[[nodiscard]] Vec3 devicePosition(int room, int key);
namespace transferPump {
inline constexpr int liftRoom = mainRooms + sideRoom::saltSeparator, storeRoom = mainRooms + sideRoom::echoVault,
                     dockRoom = mainRooms + sideRoom::relayLoom;
inline constexpr float travel = 5.4f, head = 2.48f, sill = 2.80f, galleryEnd = 14.5f;
[[nodiscard]] inline Vec3 socket() { return deckRoom(liftRoom).center + Vec3{3.55f, 1.17f, -3.45f}; }
[[nodiscard]] inline Vec3 floatBase() { return deckRoom(dockRoom).center + Vec3{0, .32f, -5.91f}; }
[[nodiscard]] inline Vec3 spout() { return deckRoom(dockRoom).center + Vec3{-1.36f, 3.34f, -6.6f}; }
[[nodiscard]] inline Vec3 bypass() { return deckRoom(dockRoom).center + Vec3{0, sill, -12.95f}; }
} // namespace transferPump
[[nodiscard]] Vec3 elevatorPosition(int room);
// The last lab of every branch has a balcony with a lift; its third input stands up there.
[[nodiscard]] constexpr bool hasElevator(int room) {
    return room >= mainRooms && (room - mainRooms) % roomsPerBranch == roomsPerBranch - 1;
}
[[nodiscard]] constexpr bool hasLift(int room) { return hasElevator(room) || room == transferPump::liftRoom; }
// True if the input is a plate that is stepped on instead of a console.
[[nodiscard]] bool floorInput(int room, int key);
// Device within reach of the player: a key, liftKey, or -1.
[[nodiscard]] int nearDevice(int room, Vec3 feet);
