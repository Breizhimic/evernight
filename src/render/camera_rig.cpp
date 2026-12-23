#include "render/camera_rig.h"

#include <algorithm>
#include <cmath>

namespace render {

namespace {
constexpr float kMinDistance = 3.0f;
constexpr float kMaxDistance = 80.0f;   // plus loin, le sol des bords de l'écran n'est plus chargé (GroundChunks, 110 m)
}  // namespace

void CameraRig::update(float dt, float wheel, Vector2 move) {
    // Chaque cran de molette rapproche ou éloigne de 15 %.
    if (wheel != 0.0f) {
        distance_ = std::clamp(distance_ * std::pow(0.85f, wheel), kMinDistance, kMaxDistance);
    }
    if (follow) return;

    // Mode libre. Vitesse proportionnelle à la distance : même vitesse
    // apparente à l'écran.
    const float speed = distance_ * 0.8f;
    target_.x += move.x * speed * dt;
    target_.z += move.y * speed * dt;
}

void CameraRig::followTarget(Vector3 position, Vector3 velocity, float dt) {
    // Lissage exponentiel : à chaque image, la cible parcourt la fraction
    // 1 - exp(-k dt) du chemin restant. Le mouvement est le même quel que
    // soit le nombre d'images par seconde.
    const Vector3 desired{position.x + velocity.x * lookAhead, position.y, position.z + velocity.z * lookAhead};
    const float k = 1.0f - std::exp(-followRate * dt);
    target_.x += (desired.x - target_.x) * k;
    target_.y += (desired.y - target_.y) * k;
    target_.z += (desired.z - target_.z) * k;
}

void CameraRig::setDistance(float distance) {
    distance_ = std::clamp(distance, kMinDistance, kMaxDistance);
}

Vector3 CameraRig::referenceEye() const {
    const float pitch = pitchDegrees * DEG2RAD;
    return Vector3{target_.x, target_.y + distance_ * std::sin(pitch), target_.z + distance_ * std::cos(pitch)};
}

float CameraRig::viewHeight() const {
    return 2.0f * distance_ * std::tan(0.5f * kReferenceFov * DEG2RAD);
}

Camera3D CameraRig::camera() const {
    // La caméra se place en arrière (+Z) et au-dessus de la cible. distance_
    // est la distance avec l'angle de référence ; avec un angle plus serré,
    // la caméra recule d'autant pour garder le même cadrage à la cible.
    const float pitch = pitchDegrees * DEG2RAD;
    const float framing = std::tan(0.5f * kReferenceFov * DEG2RAD) / std::tan(0.5f * fovDegrees * DEG2RAD);
    const float distance = distance_ * framing;
    Camera3D cam{};
    cam.target = target_;
    cam.position = Vector3{target_.x,
                           target_.y + distance * std::sin(pitch),
                           target_.z + distance * std::cos(pitch)};
    cam.up = Vector3{0.0f, 1.0f, 0.0f};
    cam.fovy = fovDegrees;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

}  // namespace render
