#pragma once
#include <filesystem>

struct Scene;
struct AssetCache;
void addWallPanels(Scene &scene, const std::filesystem::path &assets, AssetCache &cache);
