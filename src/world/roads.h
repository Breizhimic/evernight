#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace world {

// Largeurs et tracé des routes de la carte (section [roads] de materials.ini).
struct RoadSettings {
    float roadWidth = 3.2f;     // m : grandes routes
    float trailWidth = 2.2f;    // m : chemins
    float wiggle = 4.0f;        // m : écart latéral au tracé d'Azgaar (méandres)
};

// Réseau de routes de la carte (routes.bin, écrit par tools/azgaar_import.py).
// Azgaar relie les centres de ses cellules (~155 m entre deux points) : le
// tracé est lissé (courbe de Catmull-Rom, un point tous les ~6 m) puis
// déplacé de côté par un bruit (méandres). Les segments sont rangés dans une
// grille de cases de 32 m : une lecture ne regarde que la case du point.
class RoadNetwork {
public:
    bool load(const std::string& file, const RoadSettings& settings, std::uint32_t seed);
    bool empty() const { return segments_.empty(); }
    int routeCount() const { return static_cast<int>(routeLines_.size()); }

    // Sort les routes de la mer et des lacs (Azgaar relie ses cellules tout
    // droit) : une anse est contournée par la rive ; un chemin qui traverse un
    // lac s'arrête au bord et reprend en face. coast : m jusqu'à la rive, > 0
    // dans l'eau.
    void keepDry(const std::function<float(float, float)>& coast);

    // 1 au milieu d'une route, 0 en dehors (bord progressif).
    float at(float x, float z) const;

    // Place libre pour une rivière : m jusqu'au bord de la route la plus
    // proche (< 0 dessus), au plus reach (6 m ou plus) ; moins là où une
    // deuxième route est tout près (deux ponts s'y toucheraient).
    float gap(float x, float z, float reach) const;

    // Tracés (lissés, avec méandres) et demi-largeur de chaque route.
    struct Route {
        std::vector<float> x, z;
        float halfWidth = 1.0f;
        int kind = 2;   // 1 grande route, 2 chemin, 3 rue principale d'une ville, 4 ruelle
    };
    const std::vector<Route>& routes() const { return routeLines_; }

    // Ajoute des tracés tels quels (rues des villes : world/streets.h).
    void addRoutes(std::vector<Route> routes);
    // Un chemin de a à b, avec les mêmes méandres que les autres (pas encore ajouté).
    Route trail(float ax, float az, float bx, float bz) const;

private:
    void index();   // segments des tracés, rangés dans la grille
    RoadSettings settings_;
    std::uint32_t seed_ = 0;
    std::vector<Route> routeLines_;
    struct Segment {
        float ax, az, bx, bz;
        float half;   // demi-largeur (m)
        int route;    // numéro de la route
    };
    std::vector<Segment> segments_;
    static constexpr float kCell = 32.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int columns_ = 0, rows_ = 0;
    std::vector<std::uint32_t> cellStart_;   // segments de la case c : cellItems_[cellStart_[c] .. cellStart_[c + 1])
    std::vector<std::uint32_t> cellItems_;
};

}  // namespace world
