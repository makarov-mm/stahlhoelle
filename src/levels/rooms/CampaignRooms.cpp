#include "levels/rooms/CampaignRooms.h"
#include "levels/Objectives.h"
#include "levels/authored/Rooms.h"
#include "levels/rooms/RoomPlans.h"

#include <vector>

namespace {
// Most rooms follow a plan of the Rattle worker. The others have a mechanism or an exhibit of their own.
enum class Author { Worker, Entrance, CastingFloor, SidePump, PumpHall };

Author authorOf(int room, int arenaLevel) {
    const int level = sectors[room].level;
    const int pumps = objectives[levels::Reservoir].start;
    if (level < levels::Reservoir && room == objectives[level].start)
        return Author::Entrance;
    if (room == objectives[levels::Foundry].portalRoom && arenaLevel < 0)
        return Author::CastingFloor;
    if (room == pumps && arenaLevel == levels::Reservoir)
        return Author::SidePump;
    return neighbours[pumps].test(room) ? Author::PumpHall : Author::Worker;
}
} // namespace

void buildCampaignRooms(Builder &b) {
    buildIntake(b);
    buildEntrances(b);
    const int arenaLevel = b.scene.arenaLevel;
    std::vector<int> planned, decorated;
    for (int room = 0; room < std::ssize(sectors); ++room) {
        if (authorOf(room, arenaLevel) == Author::Worker)
            planned.push_back(room);
        if (!sectors[room].stairwell && room != sector::intake)
            decorated.push_back(room);
    }
    const auto furniture = rattle::RoomPlans::furniture(b, planned);
    for (int room = 0; room < std::ssize(sectors); ++room) {
        switch (authorOf(room, arenaLevel)) {
        case Author::Worker:
            furniture.build(b, room);
            break;
        case Author::Entrance:
            break; // built above
        case Author::CastingFloor:
            buildCastingFloor(b, room);
            break;
        case Author::SidePump:
            buildSidePump(b, room);
            break;
        case Author::PumpHall:
            buildPumpHall(b, room, arenaLevel == levels::Reservoir);
            break;
        }
    }
    const auto reliefs = rattle::RoomPlans::reliefs(b, decorated);
    for (const int room : decorated)
        reliefs.build(b, room);
}
