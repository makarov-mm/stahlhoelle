#pragma once
// The moving parts of the base. For now these are the doors, which open for whoever comes near.

#include "Level.h"

#include <array>

struct Scene;

class Station {
  public:
    std::array<float, doors.size()> lift{}; // how far each door has risen
    unsigned visited = 1;                   // one bit per sector

    // One bit per door that is not shut.
    [[nodiscard]] unsigned openDoors() const;
    // Advances the doors by `dt` for somebody standing at `feet`.
    void tick(Scene &scene, Vec3 feet, float dt);

  private:
    friend class Checkpoint;
    std::array<bool, doors.size()> opening_{};
    std::array<float, doors.size()> phase_{}; // 0 shut .. 1 open
};
