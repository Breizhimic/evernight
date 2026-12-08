#pragma once

#include <cstdint>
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
    int routeCount() const { return routes_; }

    // 1 au milieu d'une route, 0 en dehors (bord progressif).
    float at(float x, float z) const;

    // Tracés (lissés, avec méandres) et demi-largeur de chaque route.
    struct Route {
        std::vector<float> x, z;
        float halfWidth = 1.0f;
        int kind = 2;   // 1 grande route, 2 chemin
    };
    const std::vector<Route>& routes() const { return routeLines_; }

private:
    std::vector<Route> routeLines_;
    struct Segment {
        float ax, az, bx, bz;
        float half;   // demi-largeur (m)
    };
    std::vector<Segment> segments_;
    int routes_ = 0;
    static constexpr float kCell = 32.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int columns_ = 0, rows_ = 0;
    std::vector<std::uint32_t> cellStart_;   // segments de la case c : cellItems_[cellStart_[c] .. cellStart_[c + 1])
    std::vector<std::uint32_t> cellItems_;
};

}  // namespace world
