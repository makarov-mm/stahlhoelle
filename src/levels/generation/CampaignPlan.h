#pragma once
#include "levels/authored/FloorPlan.h"
#include "levels/rooms/CampaignRooms.h"
#include <random>
#include <stdexcept>

namespace campaign {
    constexpr std::array starts{
        sector::intake,
        sector::cellar,
        sector::antechamber,
        sector::landing,
        sector::airlock,
        sector::threshold,
        sector::spillway,
        sector::receiving,
        sector::breach
    };

    constexpr std::array names{
        "WORKSHOP",
        "CROSS GALLERY",
        "FREIGHT LOFT",
        "VENTILATION",
        "STRONGROOM",
        "CISTERN",
        "STACKS",
        "WATCH HALL",
        "PORTAL",
        "WATER TREATMENT",
        "TRANSFER DOCK"
    };

    inline std::array<Chamber, sector::count> styles;

    class LayoutRandom {
        std::mt19937 engine_;
        std::span<const unsigned> saved_;

    public:
        std::vector<unsigned> rolls;
        LayoutRandom(unsigned seed, std::span<const unsigned> saved) : engine_(seed), saved_(saved) {}

        int draw(int count) {
            const auto generated = static_cast<unsigned>(engine_());
            const unsigned value = rolls.size() < saved_.size() ? saved_[rolls.size()] : generated;
            rolls.push_back(value);
            return static_cast<int>(value % count);
        }

        template <class Range> void shuffle(Range &range) {
            for (int end = static_cast<int>(range.size()); end > 1; --end)
                std::swap(range[end - 1], range[draw(end)]);
        }
    };

    struct Plan {
        int stage, start, foyer, guard, exit, key{}, pool{}, ferry{}, loft{};
        std::vector<int> interior{};
        std::vector<Door> links{};

        const Sector &place(int id, float x, float z, float w, float h, float roof, Chamber style,
                            int storey = 0, bool stairwell = false) const {
            styles[id] = style;
            const float base = floorY + float(storey) * storeyPitch;

            const std::string_view label = stairwell                       ? "STAIRWELL"
                                           : (id == exit || id == guard)   ? authoredSectors[id].name
                                                                           : names[static_cast<int>(style)];

            return sectors[id] = {
                .name = label, 
                .x0 = x - w / 2, 
                .x1 = x + w / 2, 
                .z0 = z - h / 2, 
                .z1 = z + h / 2, 
                .roof = roof, 
                .level = stage,
                .base = base,
                .storey = storey,
                .stairwell = stairwell
            };
        }

        void link(int a, int b, LayoutRandom &random) {
            const Sector &s = sectors[a], &t = sectors[b];
            const float offset = static_cast<float>(random.draw(7) - 3);

            const auto centreOfOpening = [&](float lo, float hi) {
                // Reserve both jambs on the common face, even when two offset arms meet.
                constexpr float jamb = doorHalfWidth + .8f;
                if (hi - lo < 2 * jamb)
                    throw std::logic_error("No shared wall wide enough for a door");
                return std::clamp((lo + hi) * .5f + offset, lo + jamb, hi - jamb);
            };

            if (std::abs(s.x1 - t.x0) < .01f || std::abs(t.x1 - s.x0) < .01f) {
                const float plane = std::min(s.x1, t.x1);
                const auto face = [&](const Sector &room) {
                    if (room.compound() && (std::abs(room.bay.x0 - plane) < .01f || std::abs(room.bay.x1 - plane) < .01f))
                        return room.bay;
                    return room.hall();
                };
                const auto left = face(s), right = face(t);
                const float z = centreOfOpening(std::max(left.z0, right.z0), std::min(left.z1, right.z1));
                links.push_back({a, b, plane, z, false});
            } else {
                const auto first = s.hall(), second = t.hall();
                const float x = centreOfOpening(std::max(first.x0, second.x0), std::min(first.x1, second.x1));
                links.push_back({a, b, x, std::min(s.z1, t.z1), true});
            }
        }

        auto distances(int from) const {
            std::array<int, sector::count> distance;
            distance.fill(-1);
            std::vector queue{from};
            distance[from] = 0;

            for (std::size_t i = 0; i < queue.size(); ++i)
                for (const Door &d : links) {
                    const int next = d.a == queue[i] ? d.b : d.b == queue[i] ? d.a : -1;

                    if (next >= 0 && distance[next] < 0) {
                        distance[next] = distance[queue[i]] + 1;
                        queue.push_back(next);
                    }
                }

            return distance;
        }
    };

    void placeBranchRooms(Plan &plan, LayoutRandom &random, std::size_t firstDoor, float minZ);
    void stockBranches(const Plan &plan, LayoutRandom &random);
    void shapeChamber(Sector &room, int variant, LayoutRandom &random);
}
