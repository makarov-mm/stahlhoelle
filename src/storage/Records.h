#pragma once
#include "game/Challenge.h"
#include <filesystem>

struct Records {
    std::array<unsigned, kModes.size()> best{};
    unsigned kills{}, waves{}, floors{}, victories{}, day{}, dailyBest{};
    bool dirty{};
    void load(const std::filesystem::path &directory);
    bool save(const std::filesystem::path &directory);
    void record(const Challenge &, unsigned score, bool won);
    [[nodiscard]] std::vector<std::string> lines() const;
    [[nodiscard]] bool unlocked(Modifier mod) const;
    [[nodiscard]] Modifier cycle(Modifier mod, int step) const;
};
