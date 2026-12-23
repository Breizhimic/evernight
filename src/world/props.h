#pragma once

#include "world/island.h"
#include "world/noise.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace world {

// Espèce d'arbre : ce qui compte pour le placement (sa forme est dessinée par
// le rendu, render::TreeStyle, même numéro).
struct TreeSpecies {
    float heightMin = 4.0f, heightMax = 8.0f;   // m
    float crown = 0.22f;                         // rayon du feuillage / hauteur
    float trunk = 1.0f;                          // facteur du rayon du tronc
};

// Réglages de génération des objets : rochers, colonnes (ruine), arbres.
struct PropSettings {
    unsigned int seed = 7;
    float rockDensity = 17.0f;     // rochers pour 1000 m² d'île
    float rockSizeMin = 0.4f;      // rayon (m)
    float rockSizeMax = 2.0f;
    int columns = 8;               // colonnes disposées en cercle (ruine)
    float columnHeightMin = 1.6f;  // m
    float columnHeightMax = 3.6f;
    float columnRadius = 0.32f;    // m
    float ringRadius = 3.2f;       // rayon du cercle de colonnes (m)
    float brokenChance = 0.4f;     // probabilité qu'une colonne soit cassée
    float modelRockDensity = 4.0f; // rochers modélisés (assets/models/rocks/*.glb) pour 1000 m²
    float modelScaleMin = 0.7f;
    float modelScaleMax = 1.5f;
    // Emprise au sol de chaque modèle à l'échelle 1 (m). Remplie par le jeu
    // après chargement des .glb : le monde ne lit pas les fichiers 3D.
    std::vector<float> modelFootprints;

    // Arbres (conifères). Densités pour 1000 m² : dans les forêts, et hors
    // forêt (arbres isolés). forestCover : part de l'île couverte de forêt ;
    // forestScale : fréquence des massifs (1/m, plus petit = plus grands).
    float treeDensity = 90.0f;
    float loneTreeDensity = 3.0f;
    float forestCover = 0.31f;
    float forestScale = 0.02f;
    // Espèces (au moins une ; la première sert hors biomes).
    std::vector<TreeSpecies> species{TreeSpecies{}};
    // Rochers en forêt : facteur de leur densité au cœur des massifs.
    float forestRocks = 0.25f;

    // Lampadaires le long des chemins (m entre deux) : près des lieux, sur
    // les grandes routes, sur les chemins des régions éclairées (bruit de
    // ~700 m : certaines régions en ont beaucoup, d'autres aucun). 0 = aucun.
    float lampTown = 14.0f, lampRoad = 32.0f, lampTrail = 26.0f;
    float lampRegions = 0.45f;   // part des régions dont les chemins sont éclairés

    // Souches et troncs couchés, pour 1000 m² : en forêt et hors forêt.
    float woodDensity = 12.0f;
    float loneWoodDensity = 1.0f;

    // Bâtiments de métier par ville (assets/data/towns.ini) : hameau,
    // bourg, grande ville, fort. Les auberges d'Azgaar d'une ville comptent
    // parmi ses auberges. Habitants qui flânent (de folkMin à folkMax) et
    // gardes ; une capitale a au moins 2 gardes.
    struct TownBuildings {
        int inns = 0, forges = 0, chapels = 0, stables = 0, stalls = 0;
        int folkMin = 0, folkMax = 0, guards = 0;
    };
    TownBuildings townBuildings[4] = {{0, 0, 1, 0, 0, 3, 5, 0}, {1, 1, 1, 1, 3, 6, 10, 0}, {2, 2, 1, 1, 6, 12, 16, 2}, {0, 1, 0, 1, 0, 0, 0, 4}};
};

enum class PropKind : std::uint8_t { Rock, Column, Model, Tree, Stump, Log, Building, Lamp, Wall, Grave };

// Lumière fixe du monde (fenêtre éclairée, lanterne) : rendue par la carte
// de lumière (render/light_map), autant qu'on veut.
struct LightPoint {
    enum class Kind : std::uint8_t { Window, Lantern };
    Kind kind = Kind::Window;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float radius = 4.0f;       // m
    float intensity = 1.0f;
    float phase = 0.0f;        // vacillement (lanternes)
    float flicker = 0.5f;      // force du vacillement (torches, braseros : plus)
    float glow = 1.0f;         // taille du halo autour de la flamme (0 = aucun)
};

// Lampadaires (Prop::species) : lanterne pendue à une potence en bois,
// lanterne sur un pilier de pierre, double lanterne sur un poteau de fer
// forgé, torchère, brasero sur trépied.
enum class LampStyle : std::uint8_t { Gallows, Pillar, Double, Torch, Brazier };

// Bâtiments : chaumière (un niveau, faîte est-ouest), maison de ville à
// pignon sur rue (deux niveaux, faîte nord-sud, étage en encorbellement),
// longère (deux niveaux, faîte est-ouest), tour ronde à toit conique.
enum class BuildingType : std::uint8_t { Cottage, Townhouse, Longhouse, Tower };

// Objet solide posé sur l'île. Le monde ne garde que ce qui sert au jeu
// (emprise au sol, hauteur) ; la forme détaillée est générée par le rendu à
// partir de `seed`.
struct Prop {
    PropKind kind = PropKind::Rock;
    float x = 0.0f, z = 0.0f;      // centre au sol (m)
    float y = 0.0f;                // hauteur du terrain sous l'objet (m)
    float radius = 1.0f;           // rayon de l'emprise (m) ; arbre : rayon du feuillage
    float height = 1.0f;           // m
    float yaw = 0.0f;              // rad ; (Wall) direction vers l'extérieur de la ville
    bool broken = false;           // colonne, stèle cassée ; (Wall) mur écroulé, crête irrégulière
    std::uint32_t seed = 0;        // hasard propre à l'objet (forme)
    bool brazier = false;          // (Column) socle du brasier au centre de la ruine
    int model = -1;                // (Model) numéro du modèle .glb ; (Wall) numéro du tronçon dans l'enceinte
    float scale = 1.0f;            // (Model) échelle
    float trunk = 0.0f;            // (Tree) rayon du tronc ; (Log) rayon du tronc couché (m)
    std::uint8_t species = 0;      // (Tree) numéro de l'espèce ; (Wall) teinte de la pierre (0-3)
    // (Building) maison alignée sur les axes : demi-largeur (est-ouest),
    // demi-profondeur (nord-sud) ; height = hauteur des murs ; roof = hauteur
    // du toit à deux pans (faîte est-ouest) ; radius = demi-diagonale.
    // (Wall) tronçon d'enceinte : demi-longueur, demi-épaisseur ; height =
    // hauteur du chemin de ronde ; radius = emprise ronde (collisions).
    float halfX = 0.0f, halfZ = 0.0f, roof = 0.0f;
    // (Building) sorte : chaumière, maison à pignon sur rue, longère,
    // tour ; porte sur la façade sud (sinon au nord, cachée en vue 2D).
    BuildingType building = BuildingType::Cottage;
    bool doorSouth = true;
    Trade trade = Trade::None;     // (Building) bâtiment de métier, étal
    bool battlements = false;      // (Building, tour) tour d'enceinte : pierre de la muraille (species), toit de tuiles
    bool bell = false;             // (Building, tour) clocher : baie ouverte au sommet, la cloche se voit
    bool plain = false;            // (Wall) mur de clôture bas : chaperon de pierre, sans créneaux ni chemin de ronde
    bool palisade = false;         // (Wall) palissade de pieux de bois taillés en pointe (species : teinte du bois)
    // (Grave) tombe : stèle au nord (radius : emprise, height : hauteur,
    // halfX : demi-largeur, species : forme 0 arrondie, 1 croix, 2 en ogive,
    // 3 obélisque, broken : cassée), tertre ou dalle au sud sur halfZ m.
    // halfZ = 0 : monument, sur un socle à deux marches, gravé d'une
    // inscription que personne ne sait lire.
};

// Rayon utilisé pour les collisions : un rocher est plus étroit au ras du sol
// que son emprise (forme bosselée), une colonne non, un arbre = son tronc,
// une souche = son emprise. Un tronc couché s'enjambe : 0 = pas d'obstacle.
inline float collisionRadius(const Prop& p) {
    switch (p.kind) {
        case PropKind::Tree: return p.trunk;
        case PropKind::Log: return 0.0f;
        case PropKind::Stump: return p.radius;
        case PropKind::Column: return p.radius;
        case PropKind::Building: return 0.0f;   // rectangle : voir insideBuilding
        case PropKind::Lamp: return p.radius;
        case PropKind::Wall: return p.radius;   // tronçons courts : des cercles qui se chevauchent
        case PropKind::Grave: return p.radius;  // la stèle ; on marche sur la tombe
        default: return p.radius * 0.85f;
    }
}

// Bâtiment : le point (x, z) est-il dans son emprise élargie de `margin` ?
inline bool insideBuilding(const Prop& p, float x, float z, float margin) {
    return std::fabs(x - p.x) < p.halfX + margin && std::fabs(z - p.z) < p.halfZ + margin;
}

// Façade sud d'un bâtiment : du coin ouest au milieu de la porte (m), tiré
// de sa graine ; la chapelle et le mausolée l'ont au milieu. Partagé par le rendu
// (buildGlyphHouse) et les marchands (devant la porte).
inline float doorOffset(const Prop& p) {
    if (p.trade == Trade::Chapel || p.trade == Trade::Tomb) return p.halfX;
    return p.halfX + (unitFloat(hash32(p.seed + 5U)) - 0.5f) * (p.halfX - 0.9f);
}
// Forge : du coin ouest au milieu de la grande baie (l'enclume est devant).
inline float forgeBayOffset(const Prop& p) {
    const float w = 2.0f * p.halfX;
    return 0.3f * w + 0.5f * std::min(2.2f, 0.55f * w);
}

// Placement des objets, case par case, sans liste globale.
//
// Chaque sorte d'objet a sa grille de « places » (4 m pour les rochers, 2 m
// pour les arbres). Une place reçoit au plus un objet, tiré au hasard à
// partir de ses coordonnées et de la graine : le résultat ne dépend que de
// la place, pas de l'ordre de calcul. Un objet est gardé s'il tient sur la
// terre ferme, loin du départ, et si aucun objet voisin plus « prioritaire »
// (hasard) ne le chevauche. On peut ainsi calculer n'importe quelle case de
// la carte, à la demande, en ne regardant que ses voisines : le coût ne
// dépend pas de la taille de la carte.
//
// Seuls les repères (cercle de colonnes de la ruine et son brasier) sont
// placés une fois pour toutes.
class PropPlacement {
public:
    PropPlacement(const Island& island, const PropSettings& settings, float spawnX, float spawnZ);

    static constexpr float kCellSize = 8.0f;   // m : case de la grille spatiale

    // Objets dont le centre tombe dans la case (cx, cz) de côté kCellSize.
    void cellProps(int cx, int cz, std::vector<Prop>& out) const;

    const std::vector<Prop>& landmarks() const { return landmarks_; }
    // Lumières fixes : fenêtres des maisons, lanternes des portes et des
    // chemins (calculées une fois, à la construction).
    const std::vector<LightPoint>& lights() const { return lights_; }
    // Bâtiments des lieux d'Azgaar d'une ville : numéro du lieu, devant la
    // porte.
    struct NamedBuilding {
        int place = -1;
        float x = 0.0f, z = 0.0f;
    };
    const std::vector<NamedBuilding>& named() const { return named_; }
    // Bâtiments de métier des villes (forges, auberges, chapelles, écuries,
    // étals, halles ; pas les clochers) : leurs marchands s'y tiennent.
    const std::vector<Prop>& workshops() const { return workshops_; }
    // Maisons, tours et murailles de toute la carte (grande carte) : sans
    // calculer les cases, qui coûtent cher sur de grandes surfaces.
    std::vector<Prop> structures() const;
    float maxRadius() const { return maxRadius_; }   // plus grande emprise possible (m)
    // Forêt en (x, z) : 0 = clairière, 1 = cœur d'un massif.
    float forestAt(float x, float z) const;

private:
    struct Candidate;
    bool rockCandidate(int sx, int sz, Candidate& out) const;
    bool rockAlive(int sx, int sz, Prop* prop) const;
    bool treeCandidate(int sx, int sz, Candidate& out) const;
    bool treeAlive(int sx, int sz, Prop* prop) const;
    bool woodCandidate(int sx, int sz, Candidate& out) const;
    bool woodAlive(int sx, int sz, Prop* prop) const;
    bool blockedByRockOrTree(float x, float z, float radius) const;
    bool nearLandmark(float x, float z, float radius) const;
    float forestFrom(float x, float z, float cover) const;   // forêt pour une couverture donnée
    int pickSpecies(const BiomeMix& mix, std::uint32_t h) const;

    Island island_;
    PropSettings settings_;
    float spawnX_, spawnZ_;
    std::vector<Prop> landmarks_;
    std::unordered_map<std::uint64_t, std::vector<Prop>> markers_;   // pierres levées, maisons, lampadaires, par case
    std::vector<LightPoint> lights_;
    std::vector<NamedBuilding> named_;
    std::vector<Prop> workshops_;
    void addMarker(const Prop& p);
    const std::vector<Prop>& markersIn(int cx, int cz) const;   // d'une case (vide : aucune)
    void placeRoadLamps();
    void placeSite(const PlaceArea& place);   // décor d'un lieu remarquable
    float ruinX_ = 0.0f, ruinZ_ = 0.0f, ruinRadius_ = 0.0f;
    float maxRockRadius_ = 0.0f;
    float maxRadius_ = 0.0f;
    float maxTrees_ = 1.0f, maxRocks_ = 1.0f, maxLone_ = 1.0f;   // plus grands facteurs des biomes
};

}  // namespace world
