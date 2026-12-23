#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace world {

class RoadNetwork;
struct PlaceArea;

// Graphe des routes, pour les itinéraires de la carte : un nœud par point
// des tracés (un tous les ~6 m), relié à ses voisins le long de sa route et,
// aux croisements, au point le plus proche de chaque autre route passant à
// moins de kJoin m (les routes d'Azgaar se rejoignent aux centres de ses
// cellules, à quelques mètres près après les méandres).
class RoadGraph {
public:
    struct Point {
        float x = 0.0f, z = 0.0f;
    };
    static constexpr float kJoin = 10.0f;   // m

    void build(const RoadNetwork& roads);
    int nodeCount() const { return static_cast<int>(nodes_.size()); }

    // Itinéraire de a à b : en ligne droite jusqu'au point de route le plus
    // proche, le long des routes (A*), puis en ligne droite jusqu'à b. Points
    // du départ (a) à l'arrivée (b). Tout droit si c'est plus court que
    // d'aller chercher la route, ou si aucune route ne relie les deux bouts
    // (onRoads : faux dans ce cas). shortcut = false : par les routes même si
    // tout droit est plus court (une rivière entre les deux).
    // Routes de plus de `most` m : comme si rien ne reliait les deux bouts.
    std::vector<Point> find(Point a, Point b, bool* onRoads = nullptr, bool shortcut = true, float most = 1e9f) const;

private:
    friend int connectRoads(RoadNetwork&, const std::vector<PlaceArea>&, const std::function<bool(float, float)>&);
    int nearest(float x, float z, float maxDistance) const;   // -1 : aucun
    int cellOf(float x, float z) const;

    std::vector<Point> nodes_;
    std::vector<std::uint32_t> edgeStart_;   // voisins du nœud n : edges_[edgeStart_[n] .. edgeStart_[n + 1])
    std::vector<std::uint32_t> edges_;
    // Grille des nœuds (cases de kCell m), pour trouver le plus proche.
    static constexpr float kCell = 32.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int columns_ = 0, rows_ = 0;
    std::vector<std::uint32_t> cellStart_, cellItems_;
};

// Les routes d'Azgaar oublient des villages, laissent des trous et des détours
// de 10 km entre villes voisines. Ajoute des chemins, là où l'on peut passer
// (open) : de chaque ville sans route, puis de chaque bout de réseau à part, à
// la route la plus proche (à moins de 320 m) ; enfin entre deux villes à moins
// de 1 km, si la route est plus de trois fois plus longue (à 200 m près).
// Renvoie leur nombre.
int connectRoads(RoadNetwork& roads, const std::vector<PlaceArea>& places, const std::function<bool(float, float)>& open);

}  // namespace world
