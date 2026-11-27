#pragma once
#include "Camera.h"
#include "Scene.h"

struct Movement {
    float strafe{}, advance{};
    bool run{}, jump{};
};
class Player {
  public:
    void ride(Vec3 delta) {
        feet_ = feet_ + delta;
        previousEyeBase_ = previousEyeBase_ + delta;
    }
    void look(float dx, float dy);
    void move(const Scene &, Movement, float dt);
    [[nodiscard]] CameraView view(float aspect, float alpha = 1.f) const;
    [[nodiscard]] bool wading() const;
    [[nodiscard]] Vec3 position() const { return feet_; }

  private:
    Vec3 feet_{-4.90f, 1.20f, 13.18f};
    float yaw_ = .18f, pitch_ = -.038f, vertical_ = 0;
    bool grounded_ = true;
    Vec3 previousEyeBase_ = feet_;
    float stairOffset_{};
};
