#include "levels/generation/RattleCampaign.h"
#include "game/Items.h"
#include "game/ai/Garrison.h"
#include "levels/Objectives.h"
#include "levels/generation/CampaignPlan.h"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

namespace rattle {
    using namespace campaign;

    namespace {
        constexpr std::uint32_t kAuthoredName = 100, kStairwellName = 200;

        // rattle/stahl/src/model.rs repeats these numbers.
        static_assert(kLevels == 9 && sector::authoredCount == 118 && sector::extraPerLevel == 8);
        static_assert(sector::stairsPerLevel == 3 && extraLoopsPerLevel == 5 && doorCapacity == 381);
        static_assert(LayoutVersion::Storeys == LayoutVersion{21} && kLatestLayout == LayoutVersion{22});
        static_assert(levels::Foundry == 1 && levels::Glacier == 3 && levels::Reservoir == 6);
        static_assert(int(Chamber::Gallery) == 1 && int(Chamber::Loft) == 2 && int(Chamber::Machinery) == 3 &&
                      int(Chamber::Arena) == 7 && int(Chamber::Portal) == 8 && int(Chamber::Pool) == 9 &&
                      int(Chamber::Ferry) == 10);
        static_assert(int(Kind::Dog) == 1 && int(Kind::Rotfish) == 12 && int(Kind::Chthon) == 13 &&
                      int(Kind::OldOne) == 14 && int(Kind::Count) == 15);
        static_assert(int(Item::Shotgun) == 0 && int(Item::Health) == 1 && int(Item::Shells) == 2 &&
                      int(Item::Nails) == 3 && int(Item::Rockets) == 4 && int(Item::Cells) == 5 &&
                      int(Item::Armour) == 6 && int(Item::SuperShotgun) == 7 && int(Item::Nailgun) == 8 &&
                      int(Item::SuperNailgun) == 9 && int(Item::GrenadeLauncher) == 10 &&
                      int(Item::RocketLauncher) == 11 && int(Item::Thunderbolt) == 12 && int(Item::Ward) == 13 &&
                      int(Item::Keycard) == 14);

        RoomRect readRect(Reader &from) {
            const float x0 = from.real(), x1 = from.real(), z0 = from.real(), z1 = from.real();
            return {x0, x1, z0, z1};
        }

        int levelAt(Vec3 at) {
            const auto room =
                std::ranges::find_if(authoredSectors, [&](const Sector &s) { return s.contains(at.x, at.z); });
            if (room == authoredSectors.end())
                throw std::logic_error("Original encounter outside the campaign");
            return room->level;
        }

        Bytes request(unsigned seed, std::span<const unsigned> savedRolls) {
            Writer to(Request::Campaign);
            to.word(seed);
            to.number(currentLayout);
            to.number(savedRolls.size());
            for (const unsigned roll : savedRolls)
                to.word(roll);

            to.number(authoredSectors.size());
            for (const Sector &room : authoredSectors) {
                to.number(room.level);
                for (const float value : {room.x0, room.x1, room.z0, room.z1, room.roof})
                    to.real(value);
            }
            for (int stage = 0; stage < kLevels; ++stage) {
                const int start = starts[stage];
                const Door &door =
                    *std::ranges::find_if(authoredDoors, [&](const Door &d) { return d.a == start || d.b == start; });
                to.number(start);
                to.number(encounters[stage].approach);
                to.number(encounters[stage].chamber);
                to.real(door.x);
                to.real(door.z);
                to.number(door.alongX);
            }

            const auto shotgun = std::ranges::find_if(authoredPickups, [](const Pickup &p) {
                return p.item == Item::Shotgun && authoredSectors[starts[levels::Base]].contains(p.at.x, p.at.z);
            });
            if (shotgun == authoredPickups.end())
                throw std::logic_error("The first level has no shotgun at its entrance");
            to.vector(shotgun->at);

            for (const Breed &breed : breeds)
                to.number(breed.strike == Strike::Bite);
            to.number(authoredSpawns.size());
            for (const Spawn &spawn : authoredSpawns) {
                to.number(levelAt(spawn.post));
                to.number(spawn.kind);
                to.number(spawn.portalGuard);
                to.vector(spawn.post);
                to.vector(spawn.beat);
            }
            return std::move(to.bytes);
        }

        struct Campaign {
            std::vector<Sector> sectors;
            std::vector<Chamber> styles;
            std::vector<Door> doors;
            std::array<std::size_t, kLevels> locks{};
            std::array<Vec3, kLevels> goals{};
            std::vector<Spawn> spawns;
            std::vector<Pickup> pickups;
            std::vector<unsigned> rolls;
        };

        std::string_view roomName(std::uint32_t label, std::size_t id) {
            if (label == kStairwellName)
                return "STAIRWELL";
            if (label == kAuthoredName && id < authoredSectors.size())
                return authoredSectors[id].name;
            if (label < names.size())
                return names[label];
            throw std::runtime_error("Unknown room name in a Rattle campaign");
        }

        Sector readSector(Reader &from, std::size_t id, Chamber &style) {
            Sector room{};
            room.name = roomName(from.word(), id);
            style = static_cast<Chamber>(from.below(names.size()));
            const RoomRect outline = readRect(from);
            room.x0 = outline.x0;
            room.x1 = outline.x1;
            room.z0 = outline.z0;
            room.z1 = outline.z1;
            room.roof = from.real();
            room.level = static_cast<int>(from.below(kLevels));
            room.bay = readRect(from);
            room.plots = static_cast<int>(from.below(room.hallPlots.size() + 1));
            room.mainSection = readRect(from);
            for (RoomRect &plot : room.hallPlots)
                plot = readRect(from);
            room.base = from.real();
            room.storey = static_cast<int>(from.word());
            room.stairwell = from.flag();
            return room;
        }

        Campaign decode(std::span<const std::uint8_t> reply) {
            Reader from(reply);
            Campaign made;
            made.sectors.resize(from.count(40));
            made.styles.resize(made.sectors.size());
            for (std::size_t id = 0; id < made.sectors.size(); ++id)
                made.sectors[id] = readSector(from, id, made.styles[id]);

            made.doors.resize(from.count(6));
            for (Door &door : made.doors) {
                door.a = static_cast<int>(from.below(made.sectors.size()));
                door.b = static_cast<int>(from.below(made.sectors.size()));
                door.x = from.real();
                door.z = from.real();
                door.alongX = from.flag();
                door.base = from.real();
            }
            for (int stage = 0; stage < kLevels; ++stage) {
                made.locks[stage] = from.below(made.doors.size());
                made.goals[stage] = from.vector();
            }

            made.spawns.resize(from.count(9));
            for (Spawn &spawn : made.spawns) {
                spawn.kind = static_cast<Kind>(from.below(static_cast<std::size_t>(Kind::Count)));
                spawn.post = from.vector();
                spawn.beat = from.vector();
                spawn.portalGuard = from.flag();
                spawn.crawler = from.flag();
            }
            made.pickups.resize(from.count(4));
            for (Pickup &pickup : made.pickups) {
                pickup.item = static_cast<Item>(from.below(static_cast<std::size_t>(Item::Count)));
                pickup.at = from.vector();
            }
            made.rolls.resize(from.count());
            for (unsigned &roll : made.rolls)
                roll = from.word();
            from.finish();
            if (made.sectors.size() != sector::count || made.doors.size() != doorCapacity ||
                made.spawns.size() != rosterSize(currentLayout) || made.pickups.size() > pickupCapacity)
                throw std::runtime_error("Rattle campaign has the wrong size");
            return made;
        }

        bool isStart(int id) { return std::ranges::find(starts, id) != starts.end(); }

        using rattle::same;

        // Exact on purpose: a saved game has to resume on the same layout with either generator.
        bool same(const RoomRect &a, const RoomRect &b) {
            return same(a.x0, b.x0) && same(a.x1, b.x1) && same(a.z0, b.z0) && same(a.z1, b.z1);
        }
        bool same(const Sector &a, const Sector &b) {
            return a.name == b.name && same(RoomRect{a.x0, a.x1, a.z0, a.z1}, RoomRect{b.x0, b.x1, b.z0, b.z1}) &&
                   same(a.roof, b.roof) && a.level == b.level && same(a.bay, b.bay) && a.plots == b.plots &&
                   same(a.mainSection, b.mainSection) &&
                   std::ranges::equal(a.hallPlots, b.hallPlots,
                                      [](const RoomRect &p, const RoomRect &q) { return same(p, q); }) &&
                   same(a.base, b.base) && a.storey == b.storey && a.stairwell == b.stairwell;
        }
        bool same(const Door &a, const Door &b) {
            return a.a == b.a && a.b == b.b && same(a.x, b.x) && same(a.z, b.z) && a.alongX == b.alongX &&
                   same(a.base, b.base);
        }
        bool same(const Spawn &a, const Spawn &b) {
            return a.kind == b.kind && same(a.post, b.post) && same(a.beat, b.beat) &&
                   a.portalGuard == b.portalGuard && a.crawler == b.crawler;
        }
        bool same(const Pickup &a, const Pickup &b) { return a.item == b.item && same(a.at, b.at); }
        bool same(unsigned a, unsigned b) { return a == b; }

        template <class List> void match(const char *what, const List &made, const List &native) {
            for (std::size_t i = 0; i < std::min(made.size(), native.size()); ++i)
                if (!same(made[i], native[i]))
                    throw std::logic_error(
                        std::format("Seed {}: {} {} differs between Rattle and C++", campaignSeed, what, i));
            if (made.size() != native.size())
                throw std::logic_error(std::format("Seed {}: Rattle made {} of {} entries, C++ made {}", campaignSeed,
                                                   made.size(), what, native.size()));
        }
    } // namespace

    std::optional<Bytes> generateCampaign(unsigned seed, std::span<const unsigned> savedRolls) {
        if (!enabled() || currentLayout < LayoutVersion::Storeys)
            return std::nullopt;
        return exchange(request(seed, savedRolls));
    }

    void applyCampaign(std::span<const std::uint8_t> reply) {
        Campaign made = decode(reply);
        for (int id = 0; id < sector::count; ++id)
            if (!isStart(id))
                styles[id] = made.styles[id];
        for (int stage = 0; stage < kLevels; ++stage) {
            kLocks[stage].doors.reset();
            kLocks[stage].doors.set(made.locks[stage]);
            kLocks[stage].found = "KEY ACCEPTED - GUARD HALL UNLOCKED";
        }
        kGoals = made.goals;
        sectors = std::move(made.sectors);
        doors = std::move(made.doors);
        spawns = std::move(made.spawns);
        pickups = std::move(made.pickups);
        campaignRolls = std::move(made.rolls);
    }

    void compareCampaign(std::span<const std::uint8_t> reply) {
        const Campaign made = decode(reply);
        match("room", made.sectors, sectors);
        for (int id = 0; id < sector::count; ++id)
            if (!isStart(id) && made.styles[id] != styles[id])
                throw std::logic_error(std::format("Seed {}: style of room {} differs", campaignSeed, id));
        match("door", made.doors, doors);
        for (int stage = 0; stage < kLevels; ++stage)
            if (kLocks[stage].doors != DoorSet{}.set(made.locks[stage]))
                throw std::logic_error(std::format("Seed {}: lock of level {} differs", campaignSeed, stage + 1));
        match("goal", made.goals, kGoals);
        match("enemy", made.spawns, spawns);
        match("pickup", made.pickups, pickups);
        match("random draw", made.rolls, campaignRolls);
        campaignAgreed();
    }
} // namespace rattle
