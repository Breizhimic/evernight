#pragma once

#include "world/enemies.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace core {

// Paroles des habitants (assets/data/npcs.ini) : phrases par rôle
// (habitant, garde, voyageur) et modèles de rumeurs, dont les mots entre
// accolades sont remplacés au moment où l'on parle.
struct Dialogue {
    std::array<std::vector<std::string>, 3> lines;   // dans l'ordre de world::VillagerRole
    float rumorChance = 0.4f;
    float rumorRange = 4000.0f;   // m
    std::array<std::string, world::kCampGroups> camps;   // par sorte de camp (vide : on n'en parle pas)
    std::string chest, town;
    // Exercice de combat : l'offre, une leçon par étape (App::Drill), la fin, le cadeau.
    std::string drillOffer, drillEnd, drillGift;
    std::array<std::string, 5> drills;

    bool load(const std::string& path);

    // « au nord », « au nord-est », « à l'est »... : direction de (dx, dz)
    // (x vers l'est, z vers le sud).
    static std::string direction(float dx, float dz);
    // « à 50 m », « à 650 m », « à 2,5 km », « à 12 km ».
    static std::string distance(float meters);
    // Remplace chaque {mot} par sa valeur.
    static std::string fill(std::string text, const std::vector<std::pair<std::string, std::string>>& words);
};

}  // namespace core
