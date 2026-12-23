#pragma once

#include "world/places.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace world {

// Nature du sol en un point. Le monde ne sait rien de l'affichage : c'est le
// rendu qui associe une recette de glyphes à chaque type de sol.
enum class Ground : std::uint8_t { Water, Sand, Grass, Snow };

// Biome de la carte (numéro Azgaar) : ce qui change pour le monde. Le rendu
// a ses propres réglages par biome (teintes, brins : render::BiomeStyle).
struct BiomeSettings {
    Ground ground = Ground::Grass;   // sol hors des plages : herbe, sable (désert), neige (glacier)
    float forest = 0.31f;            // part couverte de forêt (0..1)
    float trees = 1.0f;              // facteur des densités d'arbres (forêt et isolés)
    float lone = 1.0f;               // facteur en plus pour les arbres isolés (hors forêt)
    float rocks = 1.0f;              // facteur de la densité des rochers
    // Espèces d'arbres (numéros dans PropSettings::species) et leurs poids.
    // Vide : la première espèce.
    struct Species {
        int index = 0;
        float weight = 1.0f;
    };
    std::vector<Species> species;
};

// Biomes mélangés en un point (frontière adoucie) : jusqu'à 4 biomes, poids
// de somme 1.
struct BiomeMix {
    int count = 0;
    int id[4] = {};
    float weight[4] = {};
};

// Colline : un plateau au bord irrégulier, bordé d'une falaise, sauf d'un
// côté où une rampe en pente douce permet de monter.
struct HillSettings {
    bool enabled = true;
    float offsetX = -12.0f;      // centre, par rapport au point de départ (m)
    float offsetZ = -14.0f;
    float radius = 7.0f;         // rayon du plateau (m)
    float height = 3.0f;         // m
    float rampDirection = 90.0f; // direction de la rampe (°) : 0 nord, 90 est, 180 sud, 270 ouest
    float rampSpread = 45.0f;    // demi-largeur angulaire de la rampe (°)
    float rampLength = 9.0f;     // m pour descendre du plateau au sol
    float cliffWidth = 0.6f;     // m : la falaise est presque verticale
    float roughness = 0.18f;     // irrégularité du bord (fraction du rayon)
};

// Chemins : réseau de sentiers sinueux tracé par un bruit (là où il passe
// par une valeur donnée : des lignes courbes qui se rejoignent).
struct PathSettings {
    bool enabled = true;
    float scale = 0.025f;        // fréquence (1/m) : plus petit = boucles plus grandes
    float width = 1.4f;          // largeur d'un sentier (m)
};

// Rectangle de la carte (x0, z0) - (x1, z1).
struct Bounds {
    float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;
    bool empty() const { return x1 <= x0 || z1 <= z0; }
    bool overlaps(float ax0, float az0, float ax1, float az1) const {
        return !empty() && ax0 < x1 && ax1 > x0 && az0 < z1 && az1 > z0;
    }
};

// Pente au-delà de laquelle on ne peut plus marcher (dénivelé / distance).
constexpr float kMaxWalkSlope = 1.0f;

// Carte importée (tools/azgaar_import.py) : conversion des hauteurs Azgaar en
// mètres et détail ajouté par le moteur (section [map] de materials.ini).
struct MapSettings {
    float verticalScale = 60.0f;   // m : hauteur Azgaar 100 (le plus haut sommet)
    float heightCurve = 1.5f;      // exposant : > 1 = plaines plus plates, sommets marqués
    float detail = 1.5f;           // m : bosses ajoutées par le moteur (nulles sur la côte)
    float beach = 6.0f;            // m : largeur moyenne des plages
    float lakeShore = 16.0f;       // m : bande où le sol descend doucement vers un lac
    float lakeBeach = 0.35f;       // largeur des plages des lacs (fraction de beach)
    float shoreNoise = 10.0f;      // m : bruit qui rend les côtes sinueuses (0 = côtes d'Azgaar)
};

// Étendue d'eau : la mer (n° 0, niveau 0) ou un lac (n° 1, 2...), avec son
// niveau (m) et le rectangle qui la contient (rives comprises).
struct WaterBody {
    float level = 0.0f;
    Bounds bounds;
};

// Lieu posé sur le terrain (ville, fort, lieu remarquable) : sol aplani,
// clairière sans arbres ni rochers, place en terre battue, pierre levée.
struct PlaceArea {
    float x = 0.0f, z = 0.0f;
    float radius = 10.0f;    // m : clairière et sol aplani
    float plaza = 0.0f;      // m : rayon de la place en terre battue (0 = aucune)
    float marker = 0.0f;     // m : hauteur de la pierre levée au centre (0 = aucune)
    int houses = 0;          // maisons autour de la place
    std::uint8_t kind = 0;   // 0 lieu remarquable, 1 capitale, 2 ville, 3 fort, 4 nécropole (enclos, clocher), 5 ruines bâties (ruines, donjon)
    std::uint8_t tier = 0;   // ville : 0 hameau, 1 bourg, 2 grande ville
    bool paved = false;      // rues pavées (capitales)
    bool walls = false;      // ville fortifiée : enceinte (PropPlacement)
    bool port = false;       // port : un quai (Island::buildBridges)
    // Lieux d'Azgaar dans la ville (auberge, guilde...) : leur numéro dans
    // la liste des lieux et leur bâtiment, construit à leur nom.
    std::vector<std::pair<int, Trade>> halls;
    Site site = Site::Town;  // lieu remarquable : son décor (PropPlacement::placeSite)
    float height = 0.0f;     // m : hauteur du sol aplani (calculée par setPlaces)
};

// Pont : tablier droit de a à b (extrémités sur la terre ferme), en arc
// au-dessus de l'eau.
struct Bridge {
    float ax = 0.0f, az = 0.0f, bx = 0.0f, bz = 0.0f;
    float halfWidth = 1.5f;      // m
    float ya = 0.0f, yb = 0.0f;  // m : hauteur du tablier aux extrémités (le sol)
    float arch = 0.0f;           // m : bosse au milieu (passage au-dessus de l'eau)
    bool pier = false;           // quai d'un port : de la rive (a) au large (b), sur pilotis, sans garde-corps
    float length() const;
    float deckHeight(float t) const;   // t : 0 en a, 1 en b
};

class RoadNetwork;
class RiverNetwork;
struct RiverSettings;

// Le monde : île de test (disque dont la côte est déformée par du bruit,
// colline de test) ou carte importée (loadMap). Axes : X vers l'est, Z vers
// le sud (vers la caméra), Y vers le haut ; mètres.
class Island {
public:
    Island(float radius, std::uint32_t seed);

    // Carte importée (terrain.bin) : remplace le disque. false si illisible.
    bool loadMap(const std::string& terrainFile, const MapSettings& settings);
    bool hasMap() const { return map_ != nullptr; }

    Ground groundAt(float x, float z) const;
    // Idem, le biome du point étant déjà connu (biomeAt) ; ragged : plage
    // plus ou moins large (part de sa largeur, pour un bord en dégradé).
    Ground groundAt(float x, float z, int biome, float ragged = 0.0f) const;

    // Biomes (carte importée). La grille d'Azgaar est lue en un point décalé
    // par un bruit (frontières sinueuses, pas de lignes droites), puis
    // interpolée entre les 4 cases voisines (frontières adoucies).
    // biomes[N] = réglages du biome N ; fallback pour les autres numéros.
    void setBiomes(std::vector<BiomeSettings> biomes, const BiomeSettings& fallback);
    bool hasBiomes() const { return map_ != nullptr; }
    BiomeMix biomeMix(float x, float z) const;              // count = 0 sans carte
    int biomeAt(float x, float z) const;                     // biome dominant ; -1 sans carte
    const BiomeSettings& biome(int id) const;                // réglages d'un biome (défaut si inconnu)
    const std::vector<BiomeSettings>& biomes() const { return biomes_; }
    BiomeSettings biomeSettingsAt(float x, float z) const;   // forêt, arbres, rochers mélangés
    BiomeSettings blend(const BiomeMix& mix) const;          // idem, mélange déjà calculé (sans espèces)

    // Distance (m) à la côte : > 0 dans l'eau, < 0 sur la terre.
    float coastDistance(float x, float z) const;
    // Sans le bruit qui rend la côte sinueuse (champ lisse, pour une texture),
    // et ce bruit seul (m). Le bruit n'est ajouté qu'à moins de
    // 4 shoreNoise() + 2 m de la côte lisse.
    float smoothCoastDistance(float x, float z) const;
    float shoreWiggle(float x, float z) const;
    float shoreNoise() const { return map_ ? mapSettings_.shoreNoise : 0.0f; }
    // Carte : taille des cases de ses grilles (m) ; 0 sans carte. Une
    // texture alignée sur ces cases reproduit exactement les lectures du
    // moteur (interpolation bilinéaire entre centres de cases).
    float mapCellSize() const { return map_ ? map_->cell : 0.0f; }

    // Grilles brutes de la carte, en lecture seule (carte du jeu). Vide
    // (w = 0) sans carte. Lignes du nord au sud.
    struct MapView {
        int w = 0, h = 0;
        float cell = 0.0f, x0 = 0.0f, z0 = 0.0f;
        const float* height = nullptr;          // m (lacs : leur niveau)
        const float* distance = nullptr;        // m à la côte (> 0 dans l'eau)
        const std::uint8_t* water = nullptr;    // 0 terre, 1 mer, 2+ lac
        const std::uint8_t* biome = nullptr;    // numéro Azgaar
    };
    MapView mapView() const;
    float beachWidth() const;            // m : largeur moyenne des plages
    Bounds bounds() const;               // rectangle utile (terre et un peu de mer)
    // Carte : comme coastDistance, mais sans les rivières (mer et lacs seulement).
    float seaCoastDistance(float x, float z) const;

    // Eau : mer et lacs, chacun à son niveau. waterBodyAt : étendue d'eau la
    // plus proche (celle où l'on est, dans l'eau) ; waterLevelAt : son niveau.
    const std::vector<WaterBody>& waterBodies() const { return bodies_; }
    int waterBodyAt(float x, float z) const;
    float waterLevelAt(float x, float z) const;

    // Île de test : distance au centre en rayons, déformée par le bruit de
    // la côte : < 0.86 herbe, < 1 sable, >= 1 eau.
    float coastMetric(float x, float z) const;

    // Relief : colline placée par rapport à un point (le départ du joueur).
    void setHill(const HillSettings& hill, float originX, float originZ);
    float heightAt(float x, float z) const;              // m (0 = plaine)
    float slopeAt(float x, float z) const;               // dénivelé par mètre (0 = plat)
    void normalAt(float x, float z, float& nx, float& ny, float& nz) const;
    Bounds terrainBounds() const;                        // où le relief n'est pas nul

    // Sentiers : 1 au milieu d'un sentier, 0 en dehors (bord progressif).
    // Île de test : réseau tracé par un bruit ; carte : routes d'Azgaar
    // (setRoads) et places des lieux.
    void setPaths(const PathSettings& paths) { paths_ = paths; }
    float pathAt(float x, float z) const;
    void setRoads(std::shared_ptr<const RoadNetwork> roads) { roads_ = std::move(roads); }
    const RoadNetwork* roads() const { return roads_.get(); }

    // Rivières (carte, rivers.bin) : de l'eau comme la mer pour tout ce qui
    // lit coastDistance (sol, joueur, objets), lit creusé dans le relief,
    // niveau propre (waterLevelAt). À charger après loadMap et setRoads :
    // elles contournent les routes et ces lieux.
    bool loadRivers(const std::string& file, const RiverSettings& settings, const std::vector<PlaceArea>& places);
    const RiverNetwork* rivers() const { return rivers_.get(); }

    // Ponts : là où une route traverse une rivière (après setRoads,
    // loadRivers et setPlaces). bridgeAt : sur le tablier d'un pont ? et sa
    // hauteur (m).
    void buildBridges();
    const std::vector<Bridge>& bridges() const;
    bool bridgeAt(float x, float z, float* deckY) const;

    // Lieux (carte) : hauteur du sol aplani calculée ici ; ensuite le relief
    // en tient compte. placeClearing : 1 dans la clairière d'un lieu.
    void setPlaces(std::vector<PlaceArea> places);
    const std::vector<PlaceArea>& places() const;
    float placeClearing(float x, float z) const;
    // Sol pavé (rues et place d'une capitale) : dans la ville, là où
    // passe une rue (pathAt).
    bool pavedAt(float x, float z) const;
    float maxHeight() const;

    float radius() const { return radius_; }   // île de test
    std::uint32_t seed() const { return seed_; }

private:
    // Grilles de la carte importée (cases de `cell` m, centre de la case
    // (i, j) en x0 + (i + 0,5) cell, z0 + (j + 0,5) cell). Partagées entre
    // les copies de l'île (fils de génération) : jamais modifiées.
    struct MapGrid {
        int w = 0, h = 0;
        float cell = 8.0f, x0 = 0.0f, z0 = 0.0f;
        std::vector<float> height;      // m
        std::vector<float> distance;    // m à la côte (> 0 dans l'eau)
        std::vector<std::uint8_t> water;   // 0 terre, 1 océan, 2 + k lac
        std::vector<std::uint8_t> biome;   // numéro Azgaar (eau : biome de la terre la plus proche)
        std::vector<std::uint8_t> body;    // étendue d'eau (0 mer, 1+ lac) ; terre : la plus proche
        float sample(const std::vector<float>& grid, float x, float z, float outside) const;
        size_t cellAt(float x, float z) const;   // case qui contient le point (bornée)
    };
    float mapHeight(float x, float z) const;
    static bool onDeck(const std::vector<Bridge>& bridges, float x, float z, float* deckY);
    Ground mapGround(float x, float z, float coast, int biome, float ragged = 0.0f) const;
    int mapBody(float x, float z) const;

    std::shared_ptr<const MapGrid> map_;
    std::vector<BiomeSettings> biomes_;
    BiomeSettings biomeFallback_{};
    std::vector<WaterBody> bodies_;   // [0] = mer
    std::shared_ptr<const RoadNetwork> roads_;
    std::shared_ptr<const RiverNetwork> rivers_;
    std::shared_ptr<const std::vector<Bridge>> bridges_;
    float carveRivers(float x, float z, float height) const;
    // Lieux rangés dans une grille de cases de 128 m (chaque lieu dans les
    // cases que touche son disque), partagée entre les copies de l'île.
    struct PlaceIndex {
        std::vector<PlaceArea> areas;
        float x0 = 0.0f, z0 = 0.0f;
        int columns = 0, rows = 0;
        std::vector<std::vector<std::uint16_t>> cells;
        const std::vector<std::uint16_t>* at(float x, float z) const;
    };
    std::shared_ptr<const PlaceIndex> places_;
    float flattenPlaces(float x, float z, float height) const;
    MapSettings mapSettings_{};
    float radius_;
    std::uint32_t seed_;
    HillSettings hill_{};
    PathSettings paths_{};
    float hillX_ = 0.0f, hillZ_ = 0.0f;
    float rampAngle_ = 0.0f;     // rad, dans le repère de atan2(dx, -dz)
    float reach_ = 0.0f;         // au-delà de cette distance au centre : 0
};

}  // namespace world
