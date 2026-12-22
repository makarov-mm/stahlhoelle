#pragma once
#include <cstddef>
#include <filesystem>
#include <optional>

namespace campaign {
    struct Plan;
    namespace rattle {
        void enable(const std::filesystem::path &directory, bool check);
        bool checking();
        void report();
        std::optional<int> choose(const Plan &plan, std::size_t firstDoor, int firstStair);
    }
}
