#pragma once
#include <filesystem>

void check_campaign(const std::filesystem::path &assets, unsigned seed);

void check_deathmatch(const std::filesystem::path &assets, unsigned seed, int level);
