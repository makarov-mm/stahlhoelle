#include "levels/Objectives.h"
#ifdef _WIN32
#include "platform/windows/RattlePlanner.h"
#endif
#include "levels/generation/CampaignPlan.h"
#include "game/Items.h"

#include <climits>
#include <format>
#include <optional>
#include <set>

namespace campaign {
    namespace {
        struct Cell {
            int col, row;
            auto operator<=>(const Cell &) const = default;
        };

        constexpr std::array offsets{
            Cell {
                .col = 1, 
                .row = 0
            }, Cell {
                .col = -1, 
                .row = 0
            }, Cell {
                .col = 0, 
                .row = 1
            }, Cell {
                .col = 0,
                .row = -1
            }
        };

        Cell operator+(const Cell& a, const Cell& b) {
            return {
                .col = a.col + b.col, 
                .row = a.row + b.row
            };
        }

        struct Grid {
            float x, z, width, depth;
            int rows, direction;

            RoomRect rect(const Cell& c) const {
                const float a = x + direction * c.col * width;

                // Both plots compute their shared edge from the same column index.
                const float b = currentLayout >= LayoutVersion::VariableHalls 
                    ? x + direction * (c.col + 1) * width
                    : a + direction * width;

                return {
                    .x0 = std::min(a, b), 
                    .x1 = std::max(a, b), 
                    .z0 = z + c.row * depth, 
                    .z1 = z + (c.row + 1) * depth
                };
            }
        };

        // A run of whole plots is rectangular in world space even when the grid grows west.
        struct PlotRun {
            Cell first, step;
            int length;

            Cell at(const int i) const {
                return first + Cell {
                    .col = step.col * i, 
                    .row = step.row * i
                };
            }

            RoomRect bounds(const Grid &grid) const {
                const RoomRect a = grid.rect(first), b = grid.rect(at(length - 1));

                return {
                    .x0 = std::min(a.x0, b.x0), 
                    .x1 = std::max(a.x1, b.x1), 
                    .z0 = std::min(a.z0, b.z0), 
                    .z1 = std::max(a.z1, b.z1)
                };
            }
        };

        struct HallPattern {
            Cell step, wingOffset;
            int mainLength, wingLength;
        };

        // The offset may extend past either end. Two staggered runs, for example,
        // form a zigzag. Both axes and both sides of the main section are eligible.
        std::vector<HallPattern> patternsFor(int size) {
            std::vector<HallPattern> patterns;

            for (Cell step : {Cell{1, 0}, Cell{0, 1}}) {
                if (size <= 3)
                    patterns.push_back({
                        .step = step, 
                        .wingOffset = {
                            .col = (size - 1) * step.col, 
                            .row = (size - 1) * step.row
                        },
                        .mainLength = size - 1,
                        .wingLength = 1
                    });

                if (size == 2)
                    continue;

                for (int a = (size + 1) / 2; a <= std::min(3, size - 1); ++a) {
                    const int b = size - a;

                    for (int offset = 1 - b; offset < a; ++offset)
                        for (int hand : {-1, 1})
                            patterns.push_back({
                                .step = step,
                                .wingOffset = {
                                    .col = step.col * offset + step.row * hand,
                                    .row = step.row * offset + step.col * hand
                                }, 
                                .mainLength = a, 
                                .wingLength = b
                            });
                }
            }
            return patterns;
        }

        std::vector<int> drawHallSizes(LayoutRandom &random) {
            const int count = 1 + random.draw(5);
            int extra = 10; // Keep ordinary rooms and the overall floor compact.
            std::vector<int> sizes;

            for (int i = 0; i < count; ++i) {
                const int largest = std::min(5, 1 + extra - (count - i - 1));
                const int size = 2 + random.draw(largest - 1);
                sizes.push_back(size);
                extra -= size - 1;
            }

            std::ranges::sort(sizes, std::greater{});
            return sizes;
        }

        using HallFootprint = std::array<PlotRun, 2>;

        std::vector<HallFootprint> packHalls(std::set<Cell> &free, const std::vector<int> &sizes, LayoutRandom &random) {
            std::vector<std::vector<HallFootprint>> candidates;

            for (const int size : sizes) {
                std::vector<HallPattern> patterns = patternsFor(size);
                std::vector anchors(free.begin(), free.end());
                random.shuffle(patterns);
                random.shuffle(anchors);
                std::vector<HallFootprint> &choices = candidates.emplace_back();

                for (const HallPattern &p : patterns)
                    for (Cell start : anchors) {
                        HallFootprint parts{
                            PlotRun {
                                .first = start, 
                                .step = p.step, 
                                .length = p.mainLength
                            },
                            PlotRun {
                                .first = start + p.wingOffset, 
                                .step = p.step, 
                                .length = p.wingLength
                            }
                        };

                        const auto fits = [&](const PlotRun &run) {
                            for (int i = 0; i < run.length; ++i)
                                if (!free.contains(run.at(i)))
                                    return false;
                            return true;
                        };

                        if (std::ranges::all_of(parts, fits))
                            choices.push_back(parts);
                    }
            }

            std::vector<HallFootprint> chosen;

            const auto placeNext = [&](this auto &&self) -> bool {
                if (chosen.size() == candidates.size())
                    return true;

                for (const std::array<PlotRun, 2> &parts : candidates[chosen.size()]) {
                    bool available = true;

                    for (const auto &run : parts)
                        for (int i = 0; i < run.length; ++i)
                            available &= free.contains(run.at(i));

                    if (!available)
                        continue;

                    for (const auto &run : parts)
                        for (int i = 0; i < run.length; ++i)
                            free.erase(run.at(i));

                    chosen.push_back(parts);

                    if (self())
                        return true;

                    chosen.pop_back();

                    for (const auto &run : parts)
                        for (int i = 0; i < run.length; ++i)
                            free.insert(run.at(i));
                }

                return false;
            };

            if (!placeNext())
                throw std::logic_error("Cannot fit the selected halls on the floor");

            return chosen;
        }

        bool overlaps(const RoomRect& a, const Sector &s) {
            return std::min(a.x1, s.x1) - std::max(a.x0, s.x0) > .01f && std::min(a.z1, s.z1) - std::max(a.z0, s.z0) > .01f;
        }

        // Find a door-sized stretch of shared exterior wall, including the returns of L-shaped halls.
        std::optional<Door> sharedDoor(const int a, const int b) {
            const Sector &sa = sectors[a], &sb = sectors[b];
            float doorBase = sa.base;
            if (currentLayout >= LayoutVersion::Storeys) {
                if (!sa.stairwell && !sb.stairwell) {
                    if (sa.storey != sb.storey)
                        return std::nullopt;
                    doorBase = sa.base;
                } else if (sa.stairwell && !sb.stairwell) {
                    if (sb.storey != sa.storey && sb.storey != sa.storey + 1)
                        return std::nullopt;
                    doorBase = sb.base;
                } else if (!sa.stairwell && sb.stairwell) {
                    if (sa.storey != sb.storey && sa.storey != sb.storey + 1)
                        return std::nullopt;
                    doorBase = sa.base;
                } else {
                    return std::nullopt;
                }
            }

            std::optional<Door> door;
            float longest = 2 * (doorHalfWidth + .8f) - .01f;

            sa.perimeter([&](bool axis, float plane, float lo, float hi, float normal) {
                sb.perimeter([&](const bool otherAxis, const float otherPlane, const float from, const float to, const float otherNormal) {
                    if (axis != otherAxis || normal == otherNormal || std::abs(plane - otherPlane) > .01f)
                        return;

                    const float length = std::min(hi, to) - std::max(lo, from);

                    if (length <= longest)
                        return;

                    longest = length;
                    const float mid = std::max(lo, from) + length * .5f;

                    door = Door {
                        .a = a, 
                        .b = b, 
                        .x = axis ? mid : plane, 
                        .z = axis ? plane : mid, 
                        .alongX = axis,
                        .base = doorBase
                    };
                });
            });

            return door;
        }

        void connectNodes(Plan &plan, std::span<const int> nodes, LayoutRandom &random) {
            std::vector<Door> candidates;

            for (auto a = nodes.begin(); a != nodes.end(); ++a)
                for (auto b = a + 1; b != nodes.end(); ++b)
                    if (auto door = sharedDoor(*a, *b))
                        candidates.push_back(*door);

            random.shuffle(candidates);

            std::array<int, sector::count> parent{};

            for (const int id : nodes)
                parent[id] = id;

            const auto root = [&](int id) {
                while (id != parent[id])
                    id = parent[id];

                return id;
            };

            std::vector<Door> shortcuts;

            for (const Door &door : candidates) {
                const int a = root(door.a);

                if (const int b = root(door.b); a == b)
                    shortcuts.push_back(door);
                else {
                    parent[a] = b;
                    plan.links.push_back(door);
                }
            }

            const int loops = extraLoopsPerLevel + (plan.stage == levels::Base ? 2 : 1);

            if (plan.links.size() != nodes.size() || std::ssize(shortcuts) < loops)
                throw std::logic_error(std::format("Stage {}: {} connections for {} rooms, {} spare doors",
                                                   plan.stage + 1, plan.links.size(), nodes.size(), shortcuts.size()));
            // Open the longest detour first. Recompute after each door so shortcuts serve different branches.
            for (int n = 0; n < loops; ++n) {
                auto best = std::ranges::max_element(shortcuts, {}, [&](const Door &d) { return plan.distances(d.a)[d.b]; });
                plan.links.push_back(*best);
                shortcuts.erase(best);
            }
        }

        void connectInterior(Plan &plan, LayoutRandom &random) {
            connectNodes(plan, plan.interior, random);
        }

        void placeStoreyRooms(Plan &plan, LayoutRandom &random, std::size_t firstDoor, float minZ) {
            const auto &lobby = sectors[plan.foyer];
            const auto &entry = sectors[plan.start];
            const Vec3 centre = lobby.centre();

            constexpr int rows = 6;
            const int direction = plan.links.front().alongX && random.draw(2) ? -1 : 1;
            const float w = 26.f + random.draw(5), h = 22.f + random.draw(2);
            const float gridZ = std::max(minZ, centre.z - rows * h * .5f + (plan.stage == levels::Base ? -h : 0.f));
            const int entryRow = std::clamp(static_cast<int>((centre.z - gridZ) / h), 0, rows - 1);
            const int rowA = entryRow == 0 ? 1 : entryRow == rows - 1 ? rows - 2 : entryRow - 1;
            const int rowB = entryRow == 0 ? 2 : entryRow == rows - 1 ? rows - 3 : entryRow + 1;
            const Cell landing{2, entryRow};
            const Grid grid{(direction > 0 ? lobby.x1 : lobby.x0) - direction * 2 * w, gridZ, w, h, rows, direction};

            // Dedicated vertical stairwell cores on the column-2 spine, keeping columns 3+ completely hole-free.
            const bool flipStairs = random.draw(2) != 0;
            const Cell stairCell0{2, flipStairs ? rowB : rowA}; // connects Floor -1 <-> Floor 0
            const Cell stairCell1{2, flipStairs ? rowA : rowB}; // connects Floor  0 <-> Floor +1
            const Cell stairCell2 = stairCell0;                 // connects Floor +1 <-> Floor +2 (stacked above stair 0)

            const int firstStair = sector::groundCount + plan.stage * sector::stairsPerLevel;
            const std::array<std::pair<Cell, int>, sector::stairsPerLevel> stairDefs{{
                {stairCell0, -1},
                {stairCell1, 0},
                {stairCell2, 1},
            }};
            for (int s = 0; s < sector::stairsPerLevel; ++s) {
                const RoomRect rect = grid.rect(stairDefs[s].first);
                const Vec3 c = rect.centre();
                const int lowStorey = stairDefs[s].second;
                const float roof = floorY + float(lowStorey + 1) * storeyPitch + 7.4f;
                plan.place(firstStair + s, c.x, c.z, rect.x1 - rect.x0, rect.z1 - rect.z0, roof, Chamber::Gallery,
                           lowStorey, true);
                auto &sec = sectors[firstStair + s];
                sec.x0 = rect.x0;
                sec.x1 = rect.x1;
                sec.z0 = rect.z0;
                sec.z1 = rect.z1;
            }

            auto ids = plan.interior;
            std::erase(ids, plan.foyer);
            const auto sizes = drawHallSizes(random);

            // Distribute rooms and merged halls across all four stacked storeys: 0, +1, -1, +2.
            constexpr std::array<int, 4> kStoreys{0, 1, -1, 2};
            std::array<int, 4> roomCounts{};
            for (int i = 0; i < std::ssize(ids); ++i)
                ++roomCounts[i % 4];
            std::array<std::vector<int>, 4> floorHalls;
            for (int i = 0; i < std::ssize(sizes); ++i)
                floorHalls[i % 4].push_back(sizes[i]);

            const auto stairsOnFloor = [&](int storey) {
                std::vector<Cell> reserved;
                if (storey == -1 || storey == 0)
                    reserved.push_back(stairCell0);
                if (storey == 0 || storey == 1)
                    reserved.push_back(stairCell1);
                if (storey == 1 || storey == 2)
                    reserved.push_back(stairCell2);
                return reserved;
            };

            const auto availableOn = [&](Cell c, int storey, const std::vector<Cell> &reserved) {
                if (c.col < 2 || c.row < 0 || c.row >= rows)
                    return false;
                if (std::ranges::find(reserved, c) != reserved.end())
                    return false;
                if (storey == 0 && (overlaps(grid.rect(c), entry) || overlaps(grid.rect(c), lobby)))
                    return false;
                return true;
            };

            const auto placeRoom = [&](int id, RoomRect rect, Chamber type, int storey) {
                const Vec3 c = rect.centre();
                const float base = floorY + float(storey) * storeyPitch;
                // Keep normal single-storey room ceiling heights (6.8 .. 8.8 m above floor).
                plan.place(id, c.x, c.z, rect.x1 - rect.x0, rect.z1 - rect.z0, base + 6.8f + random.draw(3), type,
                           storey, false);
                auto &s = sectors[id];
                s.x0 = rect.x0;
                s.x1 = rect.x1;
                s.z0 = rect.z0;
                s.z1 = rect.z1;
            };

            // Choose which storey hosts the locked guard hall and exit portal (Foundry keeps Floor 0 for molten pour).
            const int exitStorey = plan.stage == levels::Foundry ? 0 : (plan.stage % 2 == 0 ? 2 : -1);
            std::set<Cell> exitStoreyCells;
            bool placedPool = false, placedFerry = false, placedLoft = false;

            for (int fIdx = 0; fIdx < 4; ++fIdx) {
                const int storey = kStoreys[fIdx];
                const auto reserved = stairsOnFloor(storey);
                int plots = roomCounts[fIdx];
                for (int sz : floorHalls[fIdx])
                    plots += sz - 1;

                std::set<Cell> cells, frontier;
                const auto seedCell = [&](Cell c) {
                    if (availableOn(c, storey, reserved) && !cells.contains(c) && std::ssize(cells) < plots) {
                        cells.insert(c);
                        frontier.erase(c);
                        for (auto off : offsets) {
                            Cell n = c + off;
                            if (availableOn(n, storey, reserved) && !cells.contains(n))
                                frontier.insert(n);
                        }
                    }
                };

                // Seed the hole-free column-3 spine so the lobby and stairwell doors on this storey always connect.
                if (storey == 0) {
                    seedCell(landing);
                    seedCell({3, entryRow});
                    seedCell({3, rowA});
                    seedCell({3, rowB});
                } else if (storey == 1) {
                    seedCell({3, entryRow});
                    seedCell({3, rowA});
                    seedCell({3, rowB});
                } else {
                    const Cell anchor = storey == -1 ? stairCell0 : stairCell2;
                    seedCell({3, anchor.row});
                    seedCell({3, entryRow});
                }

                constexpr int centreCol = 4;
                while (std::ssize(cells) < plots) {
                    Cell best{};
                    int lowest = INT_MAX;
                    for (Cell c : frontier) {
                        const int dx = c.col - centreCol, dz = 2 * c.row - (rows - 1);
                        const int score = 4 * dx * dx + dz * dz + random.draw(12);
                        if (score < lowest) {
                            best = c;
                            lowest = score;
                        }
                    }
                    seedCell(best);
                }

                if (storey == exitStorey)
                    exitStoreyCells = cells;

                auto freeCells = cells;
                for (const auto &parts : packHalls(freeCells, floorHalls[fIdx], random)) {
                    const auto main = parts[0].bounds(grid), wing = parts[1].bounds(grid);
                    const int id = ids.back();
                    ids.pop_back();
                    placeRoom(id,
                              {std::min(main.x0, wing.x0), std::max(main.x1, wing.x1), std::min(main.z0, wing.z0),
                               std::max(main.z1, wing.z1)},
                              random.draw(2) ? Chamber::Gallery : Chamber::Machinery, storey);
                    auto &room = sectors[id];
                    room.mainSection = main;
                    room.bay = wing;
                    room.plots = parts[0].length + parts[1].length;
                    int plot = 0;
                    for (const auto &run : parts)
                        for (int i = 0; i < run.length; ++i)
                            room.hallPlots[plot++] = grid.rect(run.at(i));
                }

                std::vector<Cell> singles(freeCells.begin(), freeCells.end());
                random.shuffle(singles);
                const auto touchesStair = [&](Cell c) {
                    return std::ranges::any_of(reserved, [&](Cell sc) {
                        return std::abs(c.col - sc.col) + std::abs(c.row - sc.row) == 1;
                    });
                };
                for (int i = 0; i < std::ssize(singles); ++i) {
                    const int id = ids.back();
                    ids.pop_back();
                    Chamber type = static_cast<Chamber>(random.draw(8));
                    if (!placedPool) {
                        type = Chamber::Pool;
                        plan.pool = id;
                        placedPool = true;
                    } else if (!placedFerry) {
                        type = Chamber::Ferry;
                        plan.ferry = id;
                        placedFerry = true;
                    } else if (!placedLoft) {
                        type = Chamber::Loft;
                        plan.loft = id;
                        placedLoft = true;
                    }
                    placeRoom(id, grid.rect(singles[i]), type, storey);
                    if ((storey != 0 || singles[i] != landing) && !touchesStair(singles[i]) && i % 2 == 0)
                        shapeChamber(sectors[id], (i + fIdx) % 4, random);
                }
            }

            // Place the locked guard hall and portal exit on `exitStorey` adjacent to a regular room on that floor.
            const auto exitReserved = stairsOnFloor(exitStorey);
            std::set<Cell> exitFrontier;
            for (Cell c : exitStoreyCells)
                for (auto off : offsets) {
                    Cell n = c + off;
                    if (availableOn(n, exitStorey, exitReserved) && !exitStoreyCells.contains(n))
                        exitFrontier.insert(n);
                }
            Cell guardCell{}, exitCell{};
            int bestScore = INT_MAX;
            for (Cell guard : exitFrontier)
                for (auto off : offsets) {
                    Cell exit = guard + off;
                    if (!availableOn(exit, exitStorey, exitReserved) || exitStoreyCells.contains(exit))
                        continue;
                    const int dxG = guard.col - 3, dxE = exit.col - 3;
                    const int score = 6 * (dxG * dxG + dxE * dxE) + random.draw(12);
                    if (score < bestScore) {
                        bestScore = score;
                        guardCell = guard;
                        exitCell = exit;
                    }
                }
            if (bestScore == INT_MAX)
                throw std::logic_error("Missing adjacent guard and exit plots on exit storey");

            placeRoom(plan.guard, grid.rect(guardCell), Chamber::Arena, exitStorey);
            placeRoom(plan.exit, grid.rect(exitCell), Chamber::Portal, exitStorey);

            std::vector<int> allNodes = plan.interior;
            for (int s = 0; s < sector::stairsPerLevel; ++s)
                allNodes.push_back(firstStair + s);
            connectNodes(plan, allNodes, random);

            const auto distance = plan.distances(plan.start);
            std::optional<Door> gate;
            for (int id : plan.interior)
                if (!gate || distance[id] > distance[gate->a])
                    if (auto d = sharedDoor(id, plan.guard))
                        gate = d;
            if (!gate)
                throw std::logic_error("Guard chamber has no approach on exit storey");

            auto &lock = kLocks[plan.stage];
            lock.doors.reset();
            lock.doors.set(firstDoor + plan.links.size());
            lock.found = "KEY ACCEPTED - GUARD HALL UNLOCKED";
            plan.links.push_back(*gate);
            plan.links.push_back(sharedDoor(plan.guard, plan.exit).value());
            kGoals[plan.stage] = sectors[plan.exit].centre() + Vec3{0, sectors[plan.exit].base, 0};
#ifdef _WIN32
            const auto chosen = rattle::choose(plan, firstDoor, firstStair);
            if (chosen && !rattle::checking()) {
                plan.key = *chosen;
                return;
            }
#endif
            const auto fromGate = plan.distances(plan.guard);
            plan.key = *std::ranges::max_element(
                plan.interior, {}, [&](int id) { return std::min(distance[id], fromGate[id]) * 100 + distance[id]; });
#ifdef _WIN32
            if (chosen && *chosen != plan.key)
                throw std::logic_error(std::format("Level {}: Rattle chose key room {}, expected {}",
                                                   plan.stage + 1, *chosen, plan.key));
#endif
        }
    }

    void placeBranchRooms(Plan &plan, LayoutRandom &random, std::size_t firstDoor, float minZ) {
        if (currentLayout >= LayoutVersion::Storeys) {
            placeStoreyRooms(plan, random, firstDoor, minZ);
            return;
        }
        const auto &lobby = sectors[plan.foyer];
        const auto &entry = sectors[plan.start];
        const Vec3 centre = lobby.centre();

        // The first and last levels can grow outwards into unused world space.
        const int rows = plan.stage == levels::Base || plan.stage == levels::Citadel ? 7 : 6;
        const int direction = plan.links.front().alongX && random.draw(2) ? -1 : 1;
        const float w = 26.f + random.draw(5), h = 22.f + random.draw(2);
        const float gridZ = std::max(minZ, centre.z - rows * h * .5f + (plan.stage == levels::Base ? -h : 0.f));
        const int entryRow = static_cast<int>((centre.z - gridZ) / h);
        const Cell landing{2, entryRow};
        const Grid grid{(direction > 0 ? lobby.x1 : lobby.x0) - direction * 2 * w, gridZ, w, h, rows, direction};
        const auto available = [&](Cell c) {
            return c.col >= 0 && c.row >= 0 && c.row < rows && !overlaps(grid.rect(c), entry) &&
                   !overlaps(grid.rect(c), lobby);
        };
        std::set<Cell> cells, frontier;
        const int roomCount = static_cast<int>(plan.interior.size()) - 1;
        const bool variable = currentLayout >= LayoutVersion::VariableHalls;
        const auto sizes = variable ? drawHallSizes(random) : std::vector<int>{4, 3, 2};
        int plots = roomCount;
        for (int size : sizes)
            plots += size - 1;
        const int centreCol = 1 + (plots / rows) / 2;
        frontier.insert(landing);
        while (std::ssize(cells) < plots) {
            Cell best{};
            int lowest = INT_MAX;
            for (Cell c : frontier) {
                const int dx = c.col - centreCol, dz = 2 * c.row - (rows - 1);
                const int score = 5 * dx * dx + dz * dz + random.draw(15);
                if (score < lowest) {
                    best = c;
                    lowest = score;
                }
            }
            frontier.erase(best);
            cells.insert(best);
            for (auto offset : offsets) {
                Cell c = best + offset;
                if (available(c) && !cells.contains(c))
                    frontier.insert(c);
            }
        }
        // Tuck the guard and exit into a free pair along the perimeter of the cluster.
        Cell guardCell{}, exitCell{};
        int bestScore = INT_MAX;
        for (Cell guard : frontier)
            for (auto offset : offsets) {
                Cell exit = guard + offset;
                if (!available(exit) || cells.contains(exit))
                    continue;
                const auto cost = [&](Cell c) {
                    const int dx = c.col - centreCol;
                    return 8 * dx * dx + (2 * c.row - rows + 1) * (2 * c.row - rows + 1);
                };
                const int score = cost(guard) + cost(exit) + random.draw(12);
                if (score < bestScore) {
                    bestScore = score;
                    guardCell = guard;
                    exitCell = exit;
                }
            }
        if (bestScore == INT_MAX)
            throw std::logic_error("Missing adjacent guard and exit plots");
        auto ids = plan.interior;
        std::erase(ids, plan.foyer);
        const auto place = [&](int id, RoomRect rect, Chamber type) {
            const Vec3 c = rect.centre();
            plan.place(id, c.x, c.z, rect.x1 - rect.x0, rect.z1 - rect.z0, 8.f + random.draw(3), type);
            auto &s = sectors[id];
            s.x0 = rect.x0;
            s.x1 = rect.x1;
            s.z0 = rect.z0;
            s.z1 = rect.z1;
        };
        if (variable) {
            for (const auto &parts : packHalls(cells, sizes, random)) {
                const auto main = parts[0].bounds(grid), wing = parts[1].bounds(grid);
                const int id = ids.back();
                ids.pop_back();
                place(id,
                      {std::min(main.x0, wing.x0), std::max(main.x1, wing.x1), std::min(main.z0, wing.z0),
                       std::max(main.z1, wing.z1)},
                      random.draw(2) ? Chamber::Gallery : Chamber::Machinery);
                auto &room = sectors[id];
                room.mainSection = main;
                room.bay = wing;
                room.plots = parts[0].length + parts[1].length;
                int plot = 0;
                for (const auto &run : parts)
                    for (int i = 0; i < run.length; ++i)
                        room.hallPlots[plot++] = grid.rect(run.at(i));
            }
        } else
            for (int bar : {3, 2, 1}) { // v15 checkpoints replay these exact draws.
                struct Outline {
                    Cell first, wing;
                };
                std::vector<Outline> options;
                for (Cell first : cells) {
                    bool complete = true;
                    for (int r = 1; r < bar; ++r)
                        complete &= cells.contains(first + Cell{0, r});
                    if (!complete)
                        continue;
                    for (int hand : {-1, 1})
                        for (int r = (bar == 3 ? 1 : 0); r < (bar == 3 ? 2 : bar); ++r) {
                            const Cell wing = first + Cell{hand, r};
                            if (cells.contains(wing))
                                options.push_back({first, wing});
                        }
                }
                if (options.empty())
                    throw std::logic_error("No adjacent plots for a merged room");
                const auto [first, wing] = options[random.draw(static_cast<int>(options.size()))];
                const auto base = grid.rect(first), bay = grid.rect(wing);
                const int id = ids.back();
                ids.pop_back();
                place(
                    id,
                    {std::min(base.x0, bay.x0), std::max(base.x1, bay.x1), base.z0, grid.rect(first + Cell{0, bar - 1}).z1},
                    bar == 1 ? Chamber::Gallery : Chamber::Machinery);
                sectors[id].bay = bay;
                sectors[id].plots = bar + 1;
                cells.erase(wing);
                for (int r = 0; r < bar; ++r)
                    cells.erase(first + Cell{0, r});
            }
        std::vector<Cell> singles(cells.begin(), cells.end());
        random.shuffle(singles);
        for (int i = 0; i < std::ssize(singles); ++i) {
            const int id = ids[i];
            Chamber type = static_cast<Chamber>(random.draw(8));
            if (i == 0) {
                type = Chamber::Pool;
                plan.pool = id;
            }
            if (i == 1) {
                type = Chamber::Ferry;
                plan.ferry = id;
            }
            if (i == 2) {
                type = Chamber::Loft;
                plan.loft = id;
            }
            place(id, grid.rect(singles[i]), type);
            if (singles[i] != landing && i >= 3 && i < 3 + (std::ssize(singles) - 3) * 2 / 3)
                shapeChamber(sectors[id], i % 4, random);
        }
        place(plan.guard, grid.rect(guardCell), Chamber::Arena);
        place(plan.exit, grid.rect(exitCell), Chamber::Portal);
        connectInterior(plan, random);
        const auto distance = plan.distances(plan.start);
        std::optional<Door> gate;
        for (int id : plan.interior)
            if (!gate || distance[id] > distance[gate->a])
                if (auto d = sharedDoor(id, plan.guard))
                    gate = d;
        if (!gate)
            throw std::logic_error("Guard chamber has no approach");
        auto &lock = kLocks[plan.stage];
        lock.doors.reset();
        lock.doors.set(firstDoor + plan.links.size());
        lock.found = "KEY ACCEPTED - GUARD HALL UNLOCKED";
        plan.links.push_back(*gate);
        plan.links.push_back(sharedDoor(plan.guard, plan.exit).value());
        kGoals[plan.stage] = sectors[plan.exit].centre() + Vec3{0, floorY, 0};
        const auto fromGate = plan.distances(plan.guard);
        plan.key = *std::ranges::max_element(
            plan.interior, {}, [&](int id) { return std::min(distance[id], fromGate[id]) * 100 + distance[id]; });
    }

    void stockBranches(const Plan &plan, LayoutRandom &random) {
        std::vector<int> rooms = plan.interior;
        std::erase(rooms, plan.pool);
        random.shuffle(rooms);
        const auto distance = plan.distances(plan.start);
        std::ranges::stable_sort(rooms, [&](const int a, const int b) { return distance[a] < distance[b]; });
        const int count = static_cast<int>(rooms.size());
        std::array<int, sector::count> stock{};
        std::array<std::bitset<static_cast<std::size_t>(Item::Count)>, sector::count> contents{};
        const auto add = [&](Item item, int id, Vec3 at) {
            pickups.push_back({item, at});
            ++stock[id];
            contents[id].set(static_cast<std::size_t>(item));
        };
        const auto floor = [](int id) { return sectors[id].centre() + Vec3{0, sectors[id].base, 0}; };

        const auto put = [&](const Item& item, const int room) {
            const Sector &s = sectors[room];

            const Vec3 at = stock[room] && s.compound() 
                ? s.bay.centre() + Vec3 {
                    .x = 0,
                    .y = s.base,
                    .z = 0
                }
                : floor(room) + (stock[room] 
                ? Vec3 {
                    .x = -4,
                    .y = 0,
                    .z = -3
                }
                : Vec3 {
                    .x = 3,
                    .y = 0,
                    .z = 4
                });

            add(item, room, at);
        };

        // Prefer a free room at the desired distance; a second item is allowed after all rooms have a use.
        const auto placeNear = [&](Item item, int rank) {
            int room = -1;
            std::pair best{INT_MAX, INT_MAX};

            for (int i = 0; i < count; ++i) {
                const int id = rooms[i];

                if (stock[id] >= 2 || contents[id].test(static_cast<std::size_t>(item)))
                    continue;

                const std::pair score{stock[id], std::abs(i - rank)};
                if (score < best) {
                    room = id;
                    best = score;
                }
            }

            if (room < 0)
                throw std::logic_error("No free supply position for this item");

            put(item, room);
        };

        put(Item::Keycard, plan.key);
        add(Item::Ward, plan.ferry, floor(plan.ferry) + Vec3{7, 3.15f, -6});
        add(Item::Armour, plan.loft, floor(plan.loft) + Vec3{-5.5f, 3.15f, -6});

        if (plan.stage == levels::Base) {
            const auto first = std::ranges::find_if(
                authoredPickups, [&](const Pickup &p) {
                    return p.item == Item::Shotgun && sectors[plan.start].contains(p.at.x, p.at.z);
                });

            if (first == authoredPickups.end())
                throw std::logic_error("The first level has no shotgun at its entrance");

            add(Item::Shotgun, plan.start, first->at);
        }

        for (int i = 0; i < std::ssize(weaponItems); ++i) {
            constexpr std::array debut{0, 0, 1, 2, 3, 5, 6};

            if (plan.stage < debut[i])
                continue;

            const int rank = i == 0 ? 0 : plan.stage == debut[i] ? count / 2 : i * count / 12;
            placeNear(weaponItems[i], rank);

            if (plan.stage == debut[i] && i != 0)
                placeNear(weaponItems[i], 3 * count / 4);
        }

        put(Item::Shells, plan.guard);
        put(Item::Health, plan.guard);

        const auto spread = [&](const Item& item, const int boxes) {
            for (int i = 0; i < boxes; ++i) {
                placeNear(item, (i * count + random.draw(count)) / boxes);
            }
        };

        spread(Item::Shells, (count + 1) / 2);
        spread(Item::Health, std::max(3, count / 5));
        spread(Item::Armour, 2);

        if (plan.stage >= levels::Foundry)
            spread(Item::Nails, std::max(3, count / 6));

        if (plan.stage >= levels::Glacier)
            spread(Item::Rockets, 3);

        if (plan.stage >= levels::Reservoir)
            spread(Item::Cells, 3);
    }
}
