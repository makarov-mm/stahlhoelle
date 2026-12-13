#pragma once
#include "core/Camera.h"
#include "levels/Level.h"
#include <optional>

class Sound;
class Station;
struct Scene;
struct FrameState;
enum class Cue;

class GameFeedback {
  public:
    void update(Sound &, Station &, const Scene &, const CameraView &, float dt, bool fired, bool playing,
                float beforePump, const std::array<float, doorCapacity> &beforeLifts);
    void damageIndicator(FrameState &, const CameraView &, bool photoMode) const;
    [[nodiscard]] bool takingDamage() const { return hurt > 0; }
    static Cue stepCue(StepSurface);

  private:
    std::array<int, doorCapacity> doorDirection{};
    bool wasDead{}, wasComplete{};
    float sinceArc = 10, sincePain = 10;
    float hurt{}, intensity{};
    std::optional<Vec3> hurtSource;
};
