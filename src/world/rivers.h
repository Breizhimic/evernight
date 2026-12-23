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
    float widthMax = 14.0f;    // m (au plus 2 x (wade_distance - 0,6) : on traverse à gué)
    float meander = 12.0f;     // m : écart latéral des méandres
    float bank = 6.0f;         // m : berge, où le sol descend jusqu'à l'eau
    float drop = 0.3f;         // m : eau sous le sol de la vallée (petite berge)
    float flow = 0.7f;         // m/s : courant (vagues qui descendent la rivière)
};

// Rivière la plus « présente » en un point (celle dont on est le plus à
// l'intérieur, par rapport à sa largeur).
struct RiverHit {
    float signedDistance = -1e9f;   // m : > 0 dans l'eau (demi-largeur - distance à l'axe)
    float halfWidth = 0.0f;         // m
    float level = 0.0f;             // m : niveau de l'eau
};

// Rivières de la carte (rivers.bin, écrit par tools/azgaar_import.py).
// Azgaar relie les centres de ses cellules (~200 m) : le tracé est lissé
// (Catmull-Rom), déplacé de côté par un bruit (méandres) et contourne les
// routes et les places, qui passent par les mêmes centres. Un affluent finit
// sur l'axe et au niveau de la rivière qu'il rejoint. La largeur va de la
// source (petit bassin, puis filet d'eau) à l'embouchure. Niveau de l'eau :
// la hauteur du terrain le long du tracé, sans jamais remonter (minimum depuis
// la source), un peu en dessous ; le relief est creusé jusqu'à lui (Island).
// Les segments sont rangés dans une grille de cases de 32 m.
class RiverNetwork {
public:
    // Place libre en un point : m jusqu'au bord de la route ou de la place la
    // plus proche (< 0 dessus), au plus `reach` (3e argument).
    using Room = std::function<float(float, float, float)>;

    // height : hauteur du terrain sans les rivières ; inWater : vrai dans la
    // mer ou un lac (une rivière qui sort d'un lac garde sa largeur ; née
    // sur la terre, elle part d'une source).
    bool load(const std::string& file, const RiverSettings& settings, std::uint32_t seed,
              const std::function<float(float, float)>& height, const std::function<bool(float, float)>& inWater,
              const Room& room);
    bool empty() const { return segments_.empty(); }
    int count() const { return static_cast<int>(rivers_.size()); }

    // Rivière dont le point est le plus à l'intérieur, en cherchant jusqu'à
    // `reach` m au-delà de la berge. false : aucune.
    bool query(float x, float z, float reach, RiverHit& hit) const;
    // Relief `height` creusé : dans l'eau, le niveau ; sur la berge
    // (RiverSettings::bank m), raccord en douceur jusqu'au terrain, seulement
    // vers le bas. Le plus bas de tous les tronçons proches l'emporte :
    // continu aux confluents, où deux rivières n'ont pas le même niveau.
    float carve(float x, float z, float height) const;
    float flowSpeed() const { return settings_.flow; }
    // Berges irrégulières : la berge avance ou recule d'au plus cela (m),
    // selon la demi-largeur et un bruit (-1 à 1, refait par shaders/water.fs).
    static float roughness(float halfWidth);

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
    float bankNoise(float x, float z) const;

    RiverSettings settings_;
    std::uint32_t seed_ = 0;
    std::vector<Polyline> rivers_;
    std::vector<Segment> segments_;
    float maxReach_ = 0.0f;
    static constexpr float kCell = 32.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int columns_ = 0, rows_ = 0;
    std::vector<std::uint32_t> cellStart_, cellItems_;
};

}  // namespace world
