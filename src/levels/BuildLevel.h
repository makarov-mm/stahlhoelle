#pragma once
#include "world/Scene.h"

#include <filesystem>
#include <functional>

// Builds the level; the models of its garrison are read from `assets`.
// `progress`, if given, is called now and then with the share of the work that is done, 0 .. 1.
// `smoothCharacters` is the high model detail: it subdivides and de-quantizes the animated models, about twice the
// triangles of the whole scene, and gives weapons and pickups a second subdivision pass.
[[nodiscard]] Scene buildBase(const std::filesystem::path &assets, const std::function<void(float)> &progress = {},
                              int arenaLevel = -1, bool smoothCharacters = true);
