#pragma once
#include <filesystem>

struct Scene;
struct AssetCache;
void addSceneryModels(Scene &scene, const std::filesystem::path &assets, AssetCache &cache);
