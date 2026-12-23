#pragma once
#include <span>
#include <vector>

class Builder;

// The Rattle worker plans the parts of rooms from the campaign's tables alone. Builder turns them into meshes
// and obstacles here.
namespace rattle {
    class RoomPlans {
        std::vector<std::vector<unsigned>> parts_; // by room

        RoomPlans() = default;
        void read(std::span<const unsigned char> request, std::span<const int> rooms);

    public:
        // The shells and the furniture of rooms, in the order in which they will be built.
        static RoomPlans furniture(const Builder &b, std::span<const int> rooms);
        // Reliefs, ceiling beams and floor insets. They keep clear of the pools and channels in the scene.
        static RoomPlans reliefs(const Builder &b, std::span<const int> rooms);

        void build(Builder &b, int room) const;
    };
}
