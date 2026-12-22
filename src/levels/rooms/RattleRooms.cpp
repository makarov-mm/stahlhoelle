#include "levels/rooms/RattleRooms.h"
#include "game/Items.h"
#include "levels/Objectives.h"
#include "levels/Population.h"
#include "levels/generation/CampaignPlan.h"
#include "levels/rooms/RoomArchitecture.h"
#include "platform/RattleLink.h"
#include "world/DetailFrame.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>

namespace rattle {
    namespace {
        // The files in rattle/stahl/src repeat these numbers.
        static_assert(Wall == 0 && Iron == 1 && Gunmetal == 2 && Walkway == 3 && Copper == 4 && Stripe == 5 &&
                      Water == 6 && Ivory == 7 && Jade == 8 && Amber == 9 && Red == 10 && Violet == 11 && Mark == 12 &&
                      Tile == 13 && Black == 14 && Glass == 17 && Silver == 18 && Pearl == 19 && Slate == 20 &&
                      Olive == 21 && Crimson == 22 && Panel == 24 && BasinTile == 25 && Coolant == 26 &&
                      Planet == 28 && Dawn == 29 && Starfield == 30 && Arc == 32 && Soot == 34 && Planks == 35 &&
                      Timber == 36 && Rust == 37 && Plaster == 39 && Ember == 41 && Sandstone == 42 && Marble == 43 &&
                      Mossy == 44 && Gold == 45 && Lava == 46 && Snow == 47 && Ice == 48 && Basalt == 49 &&
                      Finish::Count == 53);
        static_assert(int(Chamber::Workshop) == 0 && int(Chamber::Vault) == 4 && int(Chamber::Tanks) == 5 &&
                      int(Chamber::Stacks) == 6 && int(Chamber::Ferry) == 10);
        static_assert(int(Prop::Kind::Fuel) == 0 && int(Prop::Kind::Drum) == 1 && int(Prop::Kind::Crate) == 2);
        static_assert(Scene::kMaxPods == 64);
        enum class Part : unsigned {
            Group,
            Still,
            Box,
            Solid,
            Block,
            Tube,
            Quad,
            Triangle,
            Ring,
            Light,
            HangingLamp,
            Plaque,
            Wall,
            Pool,
            Hearth,
            Prop,
            Statue,
            Ladder,
            Lift,
            Blower,
            Desk,
            Rotor,
            Pod,
            Rift,
            Entrance
        };

        // Plays a room's parts on a builder.
        class Player {
            Builder &b_;
            std::span<const unsigned> words_;

            unsigned word() {
                if (words_.empty())
                    throw std::runtime_error("Truncated room from the Rattle worker");
                const unsigned value = words_.front();
                words_ = words_.subspan(1);
                return value;
            }
            unsigned below(unsigned limit) {
                const unsigned value = word();
                if (value >= limit)
                    throw std::runtime_error("Number out of range in a room from the Rattle worker");
                return value;
            }
            bool flag() { return below(2) != 0; }
            float real() { return std::bit_cast<float>(word()); }
            Vec3 vector() {
                const float x = real(), y = real(), z = real();
                return {x, y, z};
            }
            Finish finish() { return static_cast<Finish>(below(Finish::Count)); }
            int sides() {
                const unsigned value = word();
                if (value < 3 || value > 256)
                    throw std::runtime_error("Unsupported outline from the Rattle worker");
                return static_cast<int>(value);
            }
            Frame frame() {
                const Vec3 origin = vector(), normal = vector();
                return facing(origin, normal);
            }

            void part() {
                const auto kind = static_cast<Part>(word());
                switch (kind) {
                case Part::Group:
                    b_.group(b_.room, Motion::Fixed, -1, 0, vector());
                    return;
                case Part::Still:
                    b_.group(b_.room);
                    return;
                case Part::Box:
                    return box(false);
                case Part::Wall:
                    b_.scene.walls.push_back(b_.scene.collision.size());
                    [[fallthrough]];
                case Part::Solid:
                    return box(true);
                case Part::Block: {
                    const Vec3 a = vector(), b = vector();
                    b_.block(a, b);
                    return;
                }
                case Part::Tube: {
                    const Finish f = finish();
                    const Vec3 a = vector(), b = vector();
                    const float radius = real();
                    b_.tube(f, a, b, radius, sides());
                    return;
                }
                case Part::Quad: {
                    const Finish f = finish();
                    const Vec3 a = vector(), b = vector(), c = vector(), d = vector();
                    b_.quad(f, a, b, c, d);
                    return;
                }
                case Part::Triangle: {
                    const Finish f = finish();
                    const Vec3 a = vector(), b = vector(), c = vector();
                    b_.triangle(f, a, b, c);
                    return;
                }
                case Part::Ring: {
                    const Finish f = finish();
                    const DetailFrame detail{b_, frame()};
                    const Vec3 centre = vector();
                    const float radius = real(), width = real();
                    detail.ring(f, centre, radius, width, sides());
                    return;
                }
                case Part::Light: {
                    const Vec3 at = vector(), colour = vector();
                    const float radius = real();
                    b_.light(at, colour, radius, flag());
                    return;
                }
                case Part::HangingLamp: {
                    const Finish f = finish();
                    const Vec3 at = vector();
                    const float roof = real();
                    const bool alongX = flag();
                    hangingLamp(b_, at, roof, alongX, f, vector());
                    return;
                }
                case Part::Plaque:
                    return plate();
                default:
                    return setPiece(kind);
                }
            }

            // Parts of which the scene keeps a record: they move, make sounds, have a text or can be used.
            void setPiece(Part kind) {
                Scene &scene = b_.scene;
                switch (kind) {
                case Part::Pool: {
                    const Vec3 centre = vector();
                    const float halfX = real();
                    scene.pools.push_back({b_.room, centre, halfX, real()});
                    return;
                }
                case Part::Hearth:
                    scene.hearths.push_back({b_.room, vector()});
                    return;
                case Part::Prop: {
                    const auto type = static_cast<Prop::Kind>(below(3));
                    const Vec3 base = vector();
                    const float half = real();
                    scene.props.push_back({type, base, half, real()});
                    return;
                }
                case Part::Statue: {
                    const char *model = flag() ? "inferno_skull" : "temple_guardian";
                    const DetailFrame stand{b_, frame()};
                    stand.animate([](float, Vec3, float) { return Placement{}; }, {});
                    stand.model(model);
                    stand.still();
                    return;
                }
                case Part::Ladder:
                    return ladder(b_, vector());
                case Part::Lift: {
                    const Vec3 base = vector();
                    return freightLift(b_, base, real());
                }
                case Part::Blower: {
                    const Vec3 hub = vector();
                    return blower(b_, hub, real());
                }
                case Part::Desk: {
                    const Finish display = finish();
                    return desk(b_, frame(), display);
                }
                case Part::Rotor: {
                    const bool stone = flag();
                    return buildSpikeRotor(b_, vector(), stone);
                }
                case Part::Pod: {
                    const char series = flag() ? 'T' : 'X';
                    const DetailFrame stand{b_, frame()};
                    const bool mature = flag();
                    const auto code = std::format("{}-{:02}", series, scene.pods.size() + 1);
                    return buildIncubatorPod(stand, mature, code, real(), true);
                }
                case Part::Rift:
                    return riftGate(b_, vector() + Vec3{0, gpu::kPortalY - floorY, 0});
                case Part::Entrance: {
                    const Finish ground = finish(), wall = finish(), beam = finish();
                    return entranceShell(b_, b_.room, ground, false, {wall, wall, beam});
                }
                default:
                    throw std::runtime_error("Unknown part from the Rattle worker");
                }
            }

            void box(bool solid) {
                const Finish f = finish();
                const Vec3 centre = vector(), size = vector();
                b_.box(f, centre, size, solid);
            }

            void plate() {
                const Sector &s = sectors[b_.room];
                const unsigned text = word();
                const Frame face = frame();
                const float y = real(), pixel = real();
                if (text == 0)
                    plaque(b_, s.name, face, 0, y, pixel);
                else
                    plaque(b_, std::format("FLOOR {}", s.storey + static_cast<int>(text) - 1), face, 0, y, pixel);
            }

        public:
            Player(Builder &b, std::span<const unsigned> words) : b_(b), words_(words) {}
            void play() {
                while (!words_.empty())
                    part();
            }
        };

        // Sines may differ in the last bit between the two libraries, so visible geometry gets some slack.
        bool near(const Vec3 &a, const Vec3 &b, float slack = 1e-3f) {
            return std::abs(a.x - b.x) <= slack && std::abs(a.y - b.y) <= slack && std::abs(a.z - b.z) <= slack;
        }
        bool near(const Placement &a, const Placement &b) {
            return near(a.origin, b.origin) && near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z);
        }

        bool sameMeshes(const Scene &a, const Scene &b) {
            if (a.instances.size() != b.instances.size())
                return false;
            for (std::size_t i = 0; i < a.instances.size(); ++i) {
                const Instance &p = a.instances[i], &q = b.instances[i];
                const Mesh &m = *a.meshes[p.mesh], &n = *b.meshes[q.mesh];
                if (p.material != q.material || p.albedo != q.albedo || p.motion != q.motion ||
                    p.firstRoom != q.firstRoom || p.lastRoom != q.lastRoom || p.motionIndex != q.motionIndex ||
                    !near(p.pivot, q.pivot) || m.indices != n.indices || m.vertices.size() != n.vertices.size())
                    return false;
                for (std::size_t j = 0; j < m.vertices.size(); ++j)
                    if (!near(m.vertices[j].position, n.vertices[j].position) ||
                        !near(m.vertices[j].normal, n.vertices[j].normal, 1e-2f))
                        return false;
            }
            return true;
        }

        bool sameModels(const Scene &a, const Scene &b) {
            using Mount = Scene::SceneryMount;
            constexpr float moment = 1.7f;
            return std::ranges::equal(a.sceneryMounts, b.sceneryMounts,
                                      [](const Mount &p, const Mount &q) {
                                          return p.model == q.model && near(p.offset, q.offset) &&
                                                 p.albedo == q.albedo && p.motion == q.motion &&
                                                 p.firstRoom == q.firstRoom && p.lastRoom == q.lastRoom &&
                                                 p.motionIndex == q.motionIndex && near(p.frame, q.frame);
                                      }) &&
                   std::ranges::equal(a.decorations, b.decorations, [](const Decoration &p, const Decoration &q) {
                       return near(p.frame, q.frame) && p.phase == q.phase && p.podMask == q.podMask &&
                              near(p.pose(moment, {}), q.pose(moment, {}));
                   });
        }

        // Compares two lists by some fields of their entries, to the last bit.
        template <class T, class... Fields>
        bool agree(const std::vector<T> &a, const std::vector<T> &b, Fields T::*...fields) {
            return std::ranges::equal(a, b, [&](const T &p, const T &q) { return ((p.*fields == q.*fields) && ...); });
        }

        bool sameObstacles(const Scene &a, const Scene &b) {
            return agree(a.collision, b.collision, &Box::lo, &Box::hi) && a.walls == b.walls &&
                   a.metalDecks == b.metalDecks;
        }

        bool sameEquipment(const Scene &a, const Scene &b) {
            using Lift = Scene::Lift;
            using Machine = Scene::Machine;
            using Pod = Scene::Pod;
            return agree(a.pools, b.pools, &PoolSurface::room, &PoolSurface::center, &PoolSurface::w, &PoolSurface::d) &&
                   agree(a.props, b.props, &Prop::kind, &Prop::base, &Prop::half, &Prop::height) &&
                   agree(a.lifts, b.lifts, &Lift::collider, &Lift::base, &Lift::slide, &Lift::startX) &&
                   agree(a.machines, b.machines, &Machine::kind, &Machine::room, &Machine::hub, &Machine::phase) &&
                   agree(a.pods, b.pods, &Pod::room, &Pod::centre, &Pod::forward, &Pod::landing, &Pod::mature) &&
                   agree(a.hearths, b.hearths, &Scene::Hearth::room, &Scene::Hearth::origin) &&
                   agree(a.emitters, b.emitters, &SceneEmitter::loop, &SceneEmitter::position,
                         &SceneEmitter::halfDistance, &SceneEmitter::podId) &&
                   a.ladders == b.ladders && a.terminals == b.terminals && a.texels == b.texels;
        }

        bool sameLamps(const Scene &a, const Scene &b) {
            const auto equal = [](const gpu::vec4 &p, const gpu::vec4 &q) {
                return p.x == q.x && p.y == q.y && p.z == q.z && p.w == q.w;
            };
            return std::ranges::equal(a.lamps, b.lamps, [&](const gpu::Lamp &p, const gpu::Lamp &q) {
                return equal(p.position, q.position) && equal(p.energy, q.energy);
            });
        }

        void compare(int room, const Scene &planned, const Scene &native) {
            const char *what = !sameObstacles(planned, native)   ? "obstacles"
                               : !sameEquipment(planned, native) ? "equipment"
                               : !sameLamps(planned, native)     ? "lamps"
                               : !sameModels(planned, native)    ? "models"
                               : !sameMeshes(planned, native)    ? "geometry"
                                                                 : nullptr;
            if (what)
                throw std::logic_error(
                    std::format("Seed {}: {} of room {} differ between Rattle and C++", campaignSeed, what, room));
            roomAgreed();
        }

        // An empty builder with whatever the building of a room depends on.
        Builder bench(const Builder &b) {
            Builder result;
            result.scene.loadedLevel = b.scene.loadedLevel;
            result.scene.casting.room = b.scene.casting.room;
            result.scene.pump.room = b.scene.pump.room;
            result.scene.pools = b.scene.pools;
            result.scene.pods = b.scene.pods;
            result.scene.props = b.scene.props;
            return result;
        }

        bool entrance(int room) { return room == campaign::starts[sectors[room].level]; }

        // The floor plan and the finishes of the levels.
        void writePlans(Writer &to) {
            const auto rect = [&](const RoomRect &r) {
                for (const float value : {r.x0, r.x1, r.z0, r.z1})
                    to.real(value);
            };
            to.number(sectors.size());
            for (const Sector &s : sectors) {
                to.number(s.level);
                rect({s.x0, s.x1, s.z0, s.z1});
                to.real(s.roof);
                to.real(s.base);
                rect(s.bay);
                rect(s.mainSection);
                to.number(s.stairwell);
                to.number(s.plots);
                for (const RoomRect &plot : s.hallPlots)
                    rect(plot);
            }
            to.number(doors.size());
            for (const Door &door : doors) {
                to.number(door.a);
                to.number(door.b);
                to.real(door.x);
                to.real(door.z);
                to.number(door.alongX);
                to.real(door.base);
            }
            for (int stage = 0; stage < kLevels; ++stage) {
                const Palette &p = levelPalette(stage);
                to.number(p.floor);
                to.number(p.wall);
                to.number(p.trim);
                to.number(p.lamp);
                to.vector(p.light);
            }
        }
    } // namespace

    void RoomPlans::read(std::span<const unsigned char> request, std::span<const int> rooms) {
        const auto reply = exchange(request);
        Reader from(reply);
        if (from.count() != rooms.size())
            throw std::runtime_error("The Rattle worker planned the wrong number of rooms");
        parts_.resize(sectors.size());
        for (const int room : rooms) {
            auto &words = parts_[room];
            words.resize(from.count());
            for (unsigned &word : words)
                word = from.word();
        }
        from.finish();
    }

    RoomPlans RoomPlans::furniture(const Builder &b, std::span<const int> rooms) {
        RoomPlans result;
        // The worker knows the rules of the latest layouts only. Older saves keep the native code.
        if (!enabled() || currentLayout < LayoutVersion::Storeys || rooms.empty())
            return result;
        Writer to(Request::Furnish);
        writePlans(to);
        to.word(campaignSeed);
        to.number(currentLayout);
        to.number(b.scene.pods.size());
        for (const Arrival &arrival : kArrivals)
            to.vector(arrival.feet);

        std::vector<std::vector<const Spawn *>> patrols(sectors.size());
        for (std::size_t i = 0; i < plannedPatrols.size(); ++i)
            patrols[spawnRooms[i]].push_back(&plannedPatrols[i]);
        to.number(rooms.size());
        for (const int room : rooms) {
            to.number(room);
            to.number(campaign::styles[room]);
            to.number(entrance(room));
            to.number(b.scene.includes(room));
            to.number(plannedPickupSites[room].size());
            for (const Vec3 &at : plannedPickupSites[room])
                to.vector(at);
            to.number(patrols[room].size());
            for (const Spawn *patrol : patrols[room]) {
                to.vector(patrol->post);
                to.vector(patrol->beat);
            }
        }
        result.read(to.bytes, rooms);
        return result;
    }

    RoomPlans RoomPlans::reliefs(const Builder &b, std::span<const int> rooms) {
        RoomPlans result;
        if (!enabled() || rooms.empty())
            return result;
        Writer to(Request::Dress);
        writePlans(to);
        to.number(rooms.size());
        for (const int room : rooms) {
            const bool pool = std::ranges::any_of(b.scene.pools, [&](const PoolSurface &p) { return p.room == room; });
            to.number(room);
            to.number(entrance(room));
            to.number(b.scene.includes(room));
            to.number(!pool && room != b.scene.casting.room && room != b.scene.pump.room);
        }
        result.read(to.bytes, rooms);
        return result;
    }

    void RoomPlans::build(Builder &b, int room, void (*native)(Builder &, int)) const {
        if (parts_.empty())
            return native(b, room);
        const auto play = [&](Builder &to) {
            to.group(room);
            Player(to, parts_[room]).play();
        };
        if (!checking())
            return play(b);
        Builder planned = bench(b), expected = bench(b);
        play(planned);
        native(expected, room);
        compare(room, planned.finish(), expected.finish());
        native(b, room);
    }
} // namespace rattle
