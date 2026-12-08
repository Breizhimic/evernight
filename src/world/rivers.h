#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace world {

// Réglages des rivières (section [rivers] de materials.ini). Azgaar donne
// une largeur à la source et à l'embouchure en unités de dessin : la largeur
// en mètres vaut min + scale x largeur Azgaar (au plus widthMax).
struct RiverSettings {
    bool enabled = true;
    float sourceMin = 1.5f, sourceScale = 25.0f;   // m, m par unité
    float mouthMin = 2.5f, mouthScale = 42.0f;
    float widthMax = 16.0f;    // m (au plus 2 x wade_distance : on traverse à gué)
    float meander = 12.0f;     // m : écart latéral des méandres
    float bank = 6.0f;         // m : berge, où le sol descend jusqu'à l'eau
    float drop = 0.3f;         // m : eau sous le sol de la vallée (petite berge)
    float flow = 0.7f;         // m/s : courant (vagues qui descendent la rivière)
};

// Rivière la plus « présente » en un point (celle dont on est le plus à
// l'intérieur, par rapport à sa largeur).
struct RiverHit {
    float signedDistance = -1e9f;   // m : > 0 dans l'eau (demi-largeur - distance à l'axe)
    float distance = 1e9f;          // m à l'axe
    float halfWidth = 0.0f;         // m
    float level = 0.0f;             // m : niveau de l'eau
};

// Rivières de la carte (rivers.bin, écrit par tools/azgaar_import.py).
// Azgaar relie les centres de ses cellules (~200 m) : le tracé est lissé
// (Catmull-Rom, un point tous les 6 m) et déplacé de côté par un bruit
// (méandres, nuls aux extrémités : confluents et embouchures restent en
// place). La largeur va de la source à l'embouchure. Niveau de l'eau : la
// hauteur du terrain le long du tracé, sans jamais remonter (minimum depuis
// la source), un peu en dessous ; le relief est creusé jusqu'à lui (Island).
// Les segments sont rangés dans une grille de cases de 32 m.
class RiverNetwork {
public:
    // height : hauteur du terrain sans les rivières ; inWater : vrai dans la
    // mer ou un lac (une rivière qui sort d'un lac garde sa largeur ; née
    // sur la terre, elle part d'un filet d'eau).
    bool load(const std::string& file, const RiverSettings& settings, std::uint32_t seed,
              const std::function<float(float, float)>& height, const std::function<bool(float, float)>& inWater);
    bool empty() const { return segments_.empty(); }
    int count() const { return static_cast<int>(rivers_.size()); }

    // Rivière dont le point est le plus à l'intérieur, en cherchant jusqu'à
    // `reach` m au-delà de la berge. false : aucune.
    bool query(float x, float z, float reach, RiverHit& hit) const;
    float bank() const { return settings_.bank; }
    float flowSpeed() const { return settings_.flow; }

    // Tracés (rendu de l'eau) : points, demi-largeur et niveau, de la
    // source à l'embouchure.
    struct Polyline {
        std::vector<float> x, z, halfWidth, level;
        bool spring = false;   // née sur la terre (pas d'un lac)
    };
    const std::vector<Polyline>& rivers() const { return rivers_; }

private:
    struct Segment {
        float ax, az, bx, bz;
        float halfA, halfB, levelA, levelB;
    };
    RiverSettings settings_;
    std::vector<Polyline> rivers_;
    std::vector<Segment> segments_;
    float maxReach_ = 0.0f;
    static constexpr float kCell = 32.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int columns_ = 0, rows_ = 0;
    std::vector<std::uint32_t> cellStart_, cellItems_;
};

}  // namespace world
