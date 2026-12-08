#include "core/input.h"

#include <raylib.h>

#include <cmath>

namespace core {

world::MoveIntent readMoveIntent(const Controls& controls) {
    world::MoveIntent intent;
    if (controls.down(Action::Forward)) intent.z -= 1.0f;
    if (controls.down(Action::Back)) intent.z += 1.0f;
    if (controls.down(Action::Left)) intent.x -= 1.0f;
    if (controls.down(Action::Right)) intent.x += 1.0f;
    intent.run = controls.down(Action::Run);
    intent.jump = controls.pressed(Action::Jump);
    return intent;
}

namespace {
// Vrai si l'un des instants `times` tombe dans l'image (time - dt, time].
template <size_t N>
bool crossed(const float (&times)[N], float time, float dt) {
    for (const float t : times) {
        if (t > time - dt && t <= time) return true;
    }
    return false;
}
}  // namespace

world::MoveIntent autopilotIntent(float time, float dt) {
    world::MoveIntent intent;
    const float cycle = 12.0f;
    const float t = std::fmod(time, cycle);
    // Sauts : un en marchant, un en courant.
    static const float kJumps[] = {3.0f, 8.4f};
    intent.jump = crossed(kJumps, t, dt);
    if (t < 1.0f) return intent;                       // repos
    if (t < 7.0f) {                                    // marche en arc de cercle
        const float a = (t - 1.0f) * 0.6f;
        intent.x = std::cos(a);
        intent.z = -std::sin(a);
        return intent;
    }
    if (t < 10.0f) {                                   // course en ligne droite
        intent.x = -0.7f;
        intent.z = 0.7f;
        intent.run = true;
        return intent;
    }
    return intent;                                     // arrêt
}

world::MoveIntent autopilotWaterIntent(float time, float dt) {
    world::MoveIntent intent;
    // Sauts : dans l'eau en longeant la côte, puis sur place.
    static const float kJumps[] = {7.0f, 9.0f, 12.0f, 15.0f};
    intent.jump = crossed(kJumps, time, dt);
    if (time < 0.5f) return intent;                    // repos
    if (time < 6.0f) {                                 // vers la mer (sud = +z), en courant
        intent.z = 1.0f;
        intent.run = true;
        return intent;
    }
    if (time < 10.0f) {                                // longe la côte vers l'est, en poussant vers la mer
        intent.x = 1.0f;
        intent.z = 0.35f;
        return intent;
    }
    if (time < 14.0f) {                                // puis vers l'ouest
        intent.x = -1.0f;
        intent.z = 0.35f;
        return intent;
    }
    return intent;                                     // arrêt dans l'eau
}

}  // namespace core
