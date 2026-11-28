#pragma once
#include "ContactBody.h"

#include <array>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace Promzona {
    // Port of CityContactWorld's circle/OBB narrow phase and contact impulses.
    // Stable entity IDs replace managed object/list indices in the warm-start cache.
    class ContactWorld {
      public:
        // Statistics of the last step.
        std::size_t candidate_pairs{}, contact_count{};

        // Advances every body by `dt` seconds; throws std::invalid_argument unless dt is in (0, 0.05].
        void step(std::span<Body *const> bodies, double dt, Vec2 gravity = {});

        // Normal impulse that the last step applied between two bodies; zero if they did not touch.
        [[nodiscard]] double normalImpulse(const Body &a, const Body &b) const {
            const auto it = warm_.find(pair_key(a, b));
            return it == warm_.end() ? 0.0 : it->second.impulses[0].x + it->second.impulses[1].x;
        }

        void clear() {
            warm_.clear();
            grid_.clear();
            contacts_.clear();
        }

      private:
        struct Point {
            Vec2 p;
            double penetration{}, vn0{}, normal{}, tangent{}, mass_n{}, mass_t{}, bias{};
        };

        struct Contact {
            Body *a{}, *b{};
            Vec2 n;
            std::array<Point, 2> p{};
            int count{};
        };

        // Accumulated (normal, tangent) impulses of a pair, carried into the next step.
        struct Warm {
            std::array<Vec2, 2> impulses{};
            Vec2 normal{};
        };

        struct Candidate {
            std::uint64_t key{};
            Body *a{}, *b{};
        };

        [[nodiscard]] static std::uint64_t pair_key(const Body &a, const Body &b);
        void find_candidates(std::span<Body *const> bodies, double dt, Vec2 gravity);
        void collide(Body &a, Body &b);
        void prepare_contacts(double dt);
        void solve_contacts();
        void store_impulses();
        static void integrate(std::span<Body *const> bodies, double dt);

        std::vector<Contact> contacts_;
        std::unordered_map<std::uint64_t, Warm> warm_;
        // The cells and the candidate list keep their memory from one step to the next.
        std::unordered_map<std::uint64_t, std::vector<Body *>> grid_;
        std::vector<Candidate> candidates_;
    };
}
