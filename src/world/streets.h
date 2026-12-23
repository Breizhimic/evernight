#pragma once

#include "world/roads.h"

#include <vector>

namespace world {

class Island;
struct PlaceArea;

// Plan des villes (section [towns] de materials.ini) : taille selon la
// population, rues.
struct TownSettings {
    // Population (places.json) : hameau en dessous de la première,
    // grande ville à partir de la seconde, bourg entre les deux. Les
    // capitales sont des grandes villes.
    float populationTown = 11500.0f, populationCity = 15000.0f;
    // Rayon d'une ville : au plus cette part de la distance à la ville la
    // plus proche (deux villes ne se chevauchent pas).
    float spacing = 0.45f;
    int mainStreets[3] = {2, 3, 4};    // rues principales au moins (hameau, bourg, grande ville)
    float laneEvery = 24.0f;           // m entre deux ruelles le long d'une rue
    float laneMin = 14.0f, laneMax = 30.0f;   // m : longueur des ruelles
    bool pavedCapitals = true;         // rues pavées dans les capitales
    bool walls = true;                 // enceinte des villes fortifiées (places.json walls)
    bool piers = true;                 // quai des ports (places.json port)
    float roadTravelers = 1.0f;        // voyageurs par km de route et de chemin (Villagers::place)
    float roadPedlars = 0.2f;          // part de ces voyageurs qui sont colporteurs (App::placeMerchants)
};

// Rues d'une ville : rues principales (les routes d'Azgaar qui arrivent au
// centre, plus des rues tirées vers les côtés sans route), et ruelles
// tortueuses branchées dessus. Les rues partent du centre de la place et
// s'arrêtent avant l'eau et le bord de la clairière. tier : 0 hameau,
// 1 bourg, 2 grande ville.
std::vector<RoadNetwork::Route> planStreets(const Island& island, const RoadNetwork* roads, const PlaceArea& town,
                                            int tier, const TownSettings& settings, const RoadSettings& widths);

}  // namespace world
