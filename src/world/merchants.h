#pragma once

#include "world/places.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace world {

class Island;
class PropGrid;

// Marchand : debout près du centre d'une capitale, d'une ville ou d'une
// maison de marchands, tourné vers le sud (vers la caméra). Il ne bouge pas.
// Son stock (objet, nombre) et son or sont remplis par l'appelant au
// chargement ; la partie garde ceux des marchands avec qui on a commercé.
struct Merchant {
    std::string place;       // nom du lieu
    float x = 0.0f, z = 0.0f, heading = 0.0f;
    int look = 0;            // apparence (modèle), tirée au hasard
    std::uint32_t seed = 0;  // graine (même tirage à chaque chargement)
    int gold = 0;
    std::vector<std::pair<std::string, int>> stock;
    bool traded = false;     // on a commercé avec lui (son stock est sauvegardé)
};

class Merchants {
public:
    static constexpr float kRadius = 0.4f;   // m : emprise au sol (le joueur ne le traverse pas)

    // Un marchand par lieu de ces sortes (capital, city, merchant-houses),
    // sur une place libre (ni maison, ni tronc, ni rocher, ni eau, ni pente
    // raide) au plus près du centre du lieu. `looks` : nombre d'apparences.
    void place(const Island& island, const PropGrid* props, const std::vector<Place>& places, int looks);

    // Le plus proche à moins de `reach` m, ou -1.
    int nearest(float x, float z, float reach) const;
    std::vector<Merchant>& all() { return merchants_; }
    const std::vector<Merchant>& all() const { return merchants_; }

private:
    std::vector<Merchant> merchants_;
};

}  // namespace world
