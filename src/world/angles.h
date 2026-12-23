#pragma once

#include <cmath>

// Angles (rad) et lissages communs au monde.
namespace world {

inline constexpr float kPi = 3.14159265f;

// Écart d'angle ramené dans [-pi, pi] (pour tourner du côté le plus court).
inline float angleDelta(float from, float to) {
    float d = std::fmod(to - from + kPi, 2.0f * kPi);
    if (d < 0.0f) d += 2.0f * kPi;
    return d - kPi;
}

// Fraction du chemin à parcourir pendant dt pour suivre une cible avec un
// lissage exponentiel : même résultat à 60 ou à 240 images par seconde.
inline float smoothFactor(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }

}  // namespace world
