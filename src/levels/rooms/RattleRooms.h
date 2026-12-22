#pragma once
#include <span>
#include <vector>

class Builder;

// The Rattle worker plans the parts of rooms from the campaign's tables alone. Builder makes the meshes and
// obstacles here. Without a worker, the native code builds everything.
namespace rattle {
    class RoomPlans {
        std::vector<std::vector<unsigned>> parts_; // by room; empty if there is no plan

        RoomPlans() = default;
        void read(std::span<const unsigned char> request, std::span<const int> rooms);

    public:
        // The shells and the furniture of rooms, in the order in which they will be built.
        static RoomPlans furniture(const Builder &b, std::span<const int> rooms);
        // Reliefs, ceiling beams and floor insets. They keep clear of the pools and channels in the scene.
        static RoomPlans reliefs(const Builder &b, std::span<const int> rooms);

        // Builds a room by its plan, or with `native` if it has none. In a check, both versions of the room are
        // compared first, each on a bench of its own, and `native` builds the real one.
        void build(Builder &b, int room, void (*native)(Builder &, int)) const;
    };
}
