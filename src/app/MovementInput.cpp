#include "app/MovementInput.h"
#include "app/PhotoMode.h"

void MovementInput::fly(PhotoMode &photo, const Scene &scene, const Station &station, float aspect, float dt) const {
    constexpr float slowSpeed = 2.f, fastSpeed = 6.8f;
    const CameraView basis = photo.view(aspect);
    Vec3 wish =
        normalize(basis.forward) * walker.advance + normalize(basis.right) * walker.strafe + Vec3{0.f, vertical, 0.f};
    if (length(wish) > 1.f)
        wish = normalize(wish);
    if (length(wish) > 1e-4f) {
        const float flySpeed = walker.walk ? slowSpeed : fastSpeed;
        photo.move(scene, station, wish * (flySpeed * dt));
    }
}
