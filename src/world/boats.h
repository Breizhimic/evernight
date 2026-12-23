#pragma once

#include "world/places.h"
#include "world/player.h"

#include <cstdint>
#include <vector>

namespace world {

class Island;

// Réglages des barques ([boats] de materials.ini).
struct BoatSettings {
    float shoreSpacing = 150.0f;   // m de rive en moyenne entre deux barques
    float portFactor = 4.0f;       // plus nombreuses près d'un port (x)
    float portRadius = 180.0f;     // m autour d'un port
    float minSpacing = 25.0f;      // m au moins entre deux barques
    float speed = 3.0f;            // m/s en ramant
    float fastSpeed = 4.2f;        // m/s avec la touche de course
    float turnRate = 1.1f;         // rad/s
    float ferryBase = 10.0f;       // or : traversée chez un passeur, plus...
    float ferryPerKm = 3.0f;       // ... tant par km à vol d'oiseau
};

// Barque : sur l'eau, à la position (x, z), cap `heading` (0 = vers +z,
// comme le joueur). Elle avance dans le sens de son cap (vitesse signée :
// négative en reculant).
struct Boat {
    float x = 0.0f, z = 0.0f, heading = 0.0f;
    float speed = 0.0f;         // m/s le long du cap
    float turning = 0.0f;       // rad/s
    float strokePhase = 0.0f;   // coups de rame (cumulé, 1 = un coup)
    float effort = 0.0f;        // 0..1 : on rame plus ou moins fort
    std::uint32_t seed = 0;     // variations (couleur, balancement)

    static constexpr float kLength = 3.6f;   // m
    static constexpr float kWidth = 1.3f;    // m
};

// Les barques de la carte : posées au hasard le long des rives (mer et
// lacs, pas les rivières), parallèles à la rive, plus nombreuses près des
// ports ; elles restent là où on les laisse.
class BoatFleet {
public:
    void place(const Island& island, const std::vector<Place>& places, const BoatSettings& settings);

    std::vector<Boat>& boats() { return boats_; }
    const std::vector<Boat>& boats() const { return boats_; }

    // Barque la plus proche à moins de maxDistance (m) du bord, ou -1.
    int nearest(float x, float z, float maxDistance) const;

    // Barque menée : l'intention (direction voulue à l'écran, course) fait
    // tourner la barque vers cette direction et ramer ; elle garde son élan,
    // bute sur la terre (proue et poupe restent dans l'eau).
    void steer(int index, const MoveIntent& intent, float dt, const Island& island);
    // Barques laissées : l'élan retombe.
    void drift(float dt, int skip, const Island& island);

    // Où poser le pied en descendant : point le plus proche sur la terre ou
    // dans l'eau où l'on a pied, à moins de 4 m du bord. false : rien (on
    // tombe à l'eau à côté de la barque, dans x, z).
    bool landingSpot(const Boat& boat, const Island& island, float wadeDistance, float& x, float& z) const;


private:
    bool afloat(const Island& island, float x, float z, float heading) const;

    std::vector<Boat> boats_;
    BoatSettings settings_;
};

}  // namespace world
