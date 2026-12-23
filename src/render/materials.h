#pragma once

#include "render/coat.h"
#include "world/boats.h"
#include "world/enemies.h"
#include "world/horses.h"
#include "world/props.h"
#include "world/rivers.h"
#include "world/roads.h"
#include "world/streets.h"
#include "world/weather.h"

#include <raylib.h>

#include <map>
#include <string>
#include <vector>

namespace render {

// Autre bête paisible que les chevaux ([animal.<nom>]) : même vie en
// troupeau ; ses robes sont dans [coat.<nom>.*].
struct AnimalStyle {
    std::string name;
    std::string model;             // assets/models/<model>
    world::HorseSettings herds;
};

// Recette de placement d'une matière faite de glyphes posés (sable, herbe,
// mousse) : quels symboles, où, comment. Chaque matière a sa propre grille.
struct GroundRecipe {
    // Symboles rangés du moins encré au plus encré (rampe de tons, comme en
    // art ASCII) : une zone claire reçoit les derniers, une zone sombre les
    // premiers.
    std::string symbols;
    Color dark{0, 0, 0, 255};      // couleur des zones sombres
    Color light{255, 255, 255, 255};  // couleur des zones claires
    float spacing = 0.1f;          // pas de la grille (m)
    float density = 1.0f;          // probabilité de poser un glyphe par case (0..1)
    float sizeMin = 0.1f;          // côté du glyphe (m)
    float sizeMax = 0.1f;
    float jitter = 0.8f;           // décalage aléatoire, en fraction du pas
    float yawRange = 180.0f;       // rotation aléatoire autour du flux (°)
    float colorScale = 0.2f;       // fréquence des taches claires/sombres (1/m)
    float layer = 0.0f;            // hauteur de base (m), évite le z-fighting entre matières
    float flowScale = 0.0f;        // fréquence du champ de directions (1/m)
    float flowStrength = 0.0f;     // 0 = pas de flux, 1 = tourbillons marqués
    bool upright = false;          // false = couché, true = debout (brin)
    float flex = 0.0f;             // souplesse au vent : 0 = rigide, 1 = brin libre
    float minNormalY = 0.0f;       // (mousse) pente maximale : 1 = seulement le plat
    float patchThreshold = 0.0f;   // (mousse) 0 = partout, plus = plaques plus rares
};

// Matière « pierre » : shader ASCII appliqué directement sur un maillage.
struct StoneStyle {
    std::string ramp;              // rampe de symboles (espace = case vide)
    Color dark{30, 34, 44, 255};   // symboles des zones sombres
    Color light{170, 178, 196, 255};  // symboles des zones éclairées
    Color background{8, 10, 16, 255};  // fond de la pierre, entre les symboles
    Vector2 cellSize{0.07f, 0.11f};    // case de la grille (m)
    float exposure = 1.0f;         // éclairage -> position dans la rampe
    float textExposure = 1.0f;     // idem pour la pierre en blocs de texte (vue 2D)
    // Pierre en blocs de texte (vue 2D) : l'objet est fait de lettres, pas
    // habillé de lettres. Rampe sans case vide, cases serrées, traits épais,
    // lettres sombres encore visibles, fond entre les lettres de la couleur
    // de la pierre (fraction de la couleur des lettres).
    std::string textRamp = "ivxczunoaewqpdbkhmQ%$&8#@";
    Vector2 textCell{0.09f, 0.14f};
    float textBold = 0.08f;        // épaississement des traits (seuil SDF)
    Color textDark{70, 76, 94, 255};
    float textBackground = 0.14f;
    Vector2 textGlyphBox{0.50f, 0.64f};   // part de la case d'atlas lue : lettres qui remplissent leur case
    Color rockTint{255, 255, 255, 255};
    Color columnTint{255, 255, 255, 255};
    Color mossTint{150, 205, 140, 255};   // faces « moss » des modèles Blender
};


// Eau : grille ASCII, reflets, anneaux, eau où l'on peut marcher.
struct WaterStyle {
    Vector2 cellSize{0.11f, 0.17f};   // case de niveau 0 (m) : proportions et ancrage de la grille
    float cellPixels = 6.5f;          // taille d'une case à l'écran (px, pour 720 lignes)
    float exposure = 5.0f;            // luminosité -> position dans la rampe
    float waveStrength = 1.0f;        // pente des vagues (1 = réglage d'origine)
    float reflection = 2.0f;          // intensité du reflet de la scène
    float wadeDistance = 8.0f;        // m d'eau praticable depuis la côte
    float sinkMax = 0.75f;            // m : enfoncement à la limite (à la taille)
    float ringSpeed = 0.9f;           // m/s : vitesse d'élargissement d'un anneau
    float ringLife = 3.2f;            // s : durée de vie d'un anneau
    float ringIntervalMoving = 0.2f;  // s entre deux anneaux en marchant (sillage)
    float ringIntervalIdle = 1.0f;    // s entre deux anneaux à l'arrêt
    float ringStrength = 0.35f;       // pente des ondes (ondulation du reflet)
    float ringWavelength = 0.42f;     // m entre deux crêtes
    float ringWidth = 0.9f;           // m : largeur du paquet de crêtes
    std::string ringSymbols = "◦○";   // symboles des crêtes : faible, forte
    float ringBrightness = 1.0f;      // contraste crêtes claires / creux sombres
    float splashStrength = 2.5f;      // force de l'éclaboussure à l'entrée dans l'eau
};

// Ambiance de nuit : lune, lumière ambiante, brouillard, fausses ombres.
struct LightStyle {
    Vector3 moonDirection{0.25f, 0.85f, -0.45f};   // vers la lune
    Color moonColor{150, 170, 230, 255};
    float moonIntensity = 0.55f;
    Color ambient{16, 20, 36, 255};             // lumière ambiante (sombre)
    Color fogColor{6, 8, 16, 255};
    float fogDensity = 0.035f;                  // par mètre
    float fogHeight = 2.0f;                     // m au-dessus de la mer : plus haut, il s'éclaircit
    float shadowStrength = 0.7f;                // fausses ombres (0 = aucune)
    float shadowLength = 1.8f;                  // vue 2D : allonge l'ombre portée de la lune
};

// Crépuscule (docs/lore.md) : chaque jour vers midi, le soleil s'approche
// de l'horizon sans le franchir ; une lueur rouge et rasante vient du sud.
// Pendant le crépuscule, la lumière de la lune glisse vers celle-ci.
struct DuskStyle {
    float dayMinutes = 24.0f;            // minutes réelles par jour de jeu
    float startHour = 9.0f;              // heure d'une nouvelle partie
    float from = 11.5f, to = 12.5f;      // heures de pleine lueur
    float fade = 0.5f;                   // h de fondu avant et après
    Vector3 direction{0.0f, 0.3f, 1.0f};   // vers la lueur : au sud, basse
    Color color{230, 70, 45, 255};
    float intensity = 0.5f;
    Color ambient{30, 16, 26, 255};
    Color fogColor{18, 8, 12, 255};
    float shadowLength = 4.0f;           // ombres longues (lueur rasante)
    // Bande rouge en bas de l'écran (le sud, vue de dessus) : opacité au
    // plus fort, part de la hauteur de l'écran.
    float band = 0.25f;
    float bandHeight = 0.45f;
};

// Aube (docs/lore.md) : une fois la Première Cloche sonnée (story.ini
// [story] dawn), le soleil repart, pendant la cinématique de l'aube (qui
// finit le jeu). L'aube monte en `rise` s ; soleil levé de `from` à `to` h
// (fondu de `fade` h), de l'est à l'ouest, rasant et chaud à l'horizon.
struct DawnStyle {
    float rise = 26.0f;                  // s : de la nuit au jour
    float from = 6.0f, to = 19.0f;       // heures de soleil levé
    float fade = 1.5f;                   // h de fondu avant et après
    Color color{255, 228, 190, 255};     // soleil haut
    Color colorLow{255, 160, 105, 255};  // soleil bas
    float intensity = 0.65f;
    Color ambient{74, 64, 54, 255};
    Color fogColor{125, 110, 95, 255};
    float fogDensity = 0.018f;
    float shadowLength = 1.2f;
};

// Endurance ([stamina]) : ce qu'en coûte une seconde de course à pied ou de
// galop (sur 100). Nager vite et ramer fort gardent leur coût (App::updateVitals).
struct StaminaStyle {
    float run = 5.0f;      // 20 s de course, partie pleine
    float gallop = 3.5f;   // ~29 s de galop
};

// Combat ([combat]) : ce que coûtent l'esquive, un coup arrêté au bouclier et la cloche à main.
struct CombatStyle {
    float dodge = 20.0f;   // endurance d'une esquive
    float block = 1.5f;    // endurance par point de dégâts arrêté
    float bellMana = 50.0f, bellRange = 8.0f;   // cloche à main : mana d'un coup, portée (m)
};

// Cloches (docs/lore.md) : au crépuscule, chaque chapelle sonne ; les morts
// (squelettes) à portée se couchent et ne se relèvent plus. La grande cloche
// (lieu `great`) porte bien plus loin ; elle reste muette tant que
// l'histoire ne l'a pas réparée (story.ini [story] great_bell).
struct BellStyle {
    float chapelRange = 250.0f, chapelHearing = 500.0f;   // m : morts couchés, son entendu
    std::string great = "Tutford Necropolis";
    float greatRange = 3000.0f, greatHearing = 6000.0f;
    int tolls = 3;                // coups
    float tollInterval = 3.0f;    // s entre deux coups
    // Loin des cloches, le crépuscule relève les morts tombés ; ceux qui sont
    // debout voient et poursuivent `restless` fois plus loin. Près d'une cloche
    // (sa portée), le joueur est à l'abri : aucun ennemi ne le poursuit.
    float restless = 2.0f;
};

// Feux : brasier de la ruine, petits feux au pied des rochers, lanterne.
struct FireStyle {
    Color brazierColor{255, 120, 45, 255};
    float brazierIntensity = 3.0f;
    float brazierRadius = 10.0f;               // m
    int candles = 3;                           // petits feux près du départ
    Color candleColor{255, 160, 70, 255};
    float candleIntensity = 1.6f;
    float candleRadius = 5.0f;
    float flicker = 0.25f;                     // vacillement (0 = fixe)
    Color lanternColor{255, 195, 130, 255};    // lanterne portée (touche L)
    float lanternIntensity = 1.3f;
    float lanternRadius = 6.0f;
    float haloSize = 1.0f;                     // taille des halos (multiplicateur)
    float haloStrength = 0.5f;                 // intensité des halos
    std::string flameSymbols = "^*'\")";       // symboles des flammes
    std::string emberSymbols = "·.";           // symboles des braises
    // Lumières fixes du monde (carte de lumière) : fenêtres éclairées,
    // lanternes des portes et lampadaires des chemins.
    Color windowColor{255, 186, 110, 255};
    float windowIntensity = 2.2f;
    Color lampColor{255, 172, 92, 255};
    float lampIntensity = 2.5f;
};

// Pluie : gouttes de glyphes animées par la carte graphique.
struct RainStyle {
    bool enabled = true;
    int drops = 20000;
    float speed = 9.0f;                        // m/s
    float sizeMin = 0.1f, sizeMax = 0.2f;      // m
    float areaWidth = 26.0f, areaHeight = 10.0f;   // volume autour du joueur (m)
    Color color{120, 130, 150, 255};
    float wind = 0.25f;                        // inclinaison dans le sens du vent
    float splash = 0.6f;                       // éclaboussures sur l'eau (0 = aucune)
    std::string symbols = "|'/";
    // Éclaboussures au sol : symboles qui apparaissent un instant là où une
    // goutte touche (nombre d'éclaboussures simultanées possibles).
    std::string splashSymbols = "·∘◦o";
    int splashes = 3000;
    float stretch2d = 2.5f;                    // vue 2D : gouttes étirées en traits
};

// Espèce d'arbre faite de glyphes (section [tree.<nom>]). Le placement
// (densités, forêts, hauteur, largeur du feuillage) est dans
// world::PropSettings (world::TreeSpecies, même numéro).
//  - cone : conifère, tronc court puis étages d'aiguilles en cône ;
//  - round : feuillu, couronne faite de plusieurs boules (« lumps ») dont on
//    ne pose que la surface tournée vers la caméra ; aplatie et haute sur le
//    tronc = parasol (acacia) ; « strands » = branches ou lianes qui pendent
//    (saule) ; « fork » = tronc fourchu ;
//  - palm : tronc courbe, palmes qui retombent depuis le sommet ;
//  - bare : arbre mort, branches nues.
struct TreeStyle {
    enum class Shape { Cone, Round, Palm, Bare };
    std::string name = "pine";
    Shape shape = Shape::Cone;
    std::string needleSymbols = "'\"^v*/\\AMW#";   // feuillage, du plus léger au plus encré
    std::string trunkSymbols = "|!I";
    Color dark{12, 34, 30, 255};      // feuillage à l'ombre (intérieur, bas)
    Color light{96, 160, 110, 255};   // feuillage éclairé (bord, haut, côté lune)
    std::vector<Color> variants;      // autres couleurs claires possibles (une tirée par arbre)
    Color trunk{58, 42, 30, 255};
    float glyphSize = 0.3f;           // m
    float spacing = 0.15f;            // m entre deux glyphes du feuillage
    float crownStart = 0.16f;         // début du feuillage (fraction de la hauteur)
    int branches = 6;                 // (round) branches maîtresses (un bouquet au bout, deux rameaux)
    float strands = 0.0f;             // (round) branches pendantes : 0 = aucune, 1 = rideau (saule)
    bool fork = false;                // (round) tronc fourchu sous la couronne
    int fronds = 8;                   // (palm) nombre de palmes
};

// Décor en masse (buissons, fleurs, roseaux, fougères, galets...) : une
// recette générique par sorte, lue dans materials.ini. Chaque recette pose
// des grappes de glyphes là où son milieu (habitat) le permet, en plaques
// (bruit), zone par zone : on peut en mettre des milliers sur la carte.
struct DecorRecipe {
    enum class Shape { Dome, Tuft, Fan, Flat };
    std::string name;
    Shape shape = Shape::Tuft;
    // Milieux (combinables) : herbe, sable, rivage, forêt, prairie (herbe hors
    // forêt), sentier.
    bool onGrass = false, onSand = false, onShore = false, inForest = false, inMeadow = false, onPath = false;
    // Numéros de biome dans « habitat » : aussi partout sur l'herbe de ces
    // biomes. Clé « biomes » : seulement dans ces biomes (vide = tous ; -1,
    // écrit « test », = l'île de test).
    std::vector<int> habitatBiomes, onlyBiomes;
    float density = 5.0f;            // grappes pour 100 m² là où le milieu convient
    float patches = 0.08f;           // fréquence des plaques (1/m)
    float patchThreshold = 0.0f;     // 0 = partout, plus = plaques plus rares
    float radiusMin = 0.2f, radiusMax = 0.4f;   // rayon d'une grappe (m)
    int countMin = 4, countMax = 8;  // glyphes par grappe
    float sizeMin = 0.12f, sizeMax = 0.2f;      // côté d'un glyphe (m)
    float height = 0.3f;             // hauteur de la grappe (m)
    std::string symbols;             // du plus léger au plus encré (le ton choisit)
    Color dark{20, 40, 20, 255};
    Color light{90, 150, 80, 255};
    float flex = 0.5f;               // souplesse au vent
    // Sommet de la grappe (fleurs) : symboles et couleurs à part (une couleur
    // tirée par grappe). Vide = comme le reste.
    std::string accentSymbols;
    std::vector<Color> accentColors;
    int maxLod = 0;                  // 0 = seulement de près, 1 = aussi à mi-distance
};

// Sentiers : terre battue (glyphes couchés) là où passe un sentier.
struct PathStyle {
    world::PathSettings paths;
    GroundRecipe ground;
    GroundRecipe paving;   // pavés des rues des capitales ([paving])
};

// Bois mort (souches, troncs couchés) en glyphes.
struct WoodStyle {
    std::string barkSymbols = "|!(/)\\";   // côtés
    std::string ringSymbols = "o@0O";      // dessus d'une souche, bouts d'un tronc
    std::string logSymbols = "=-#~";       // dessus d'un tronc couché
    Color dark{34, 24, 16, 255};
    Color light{120, 92, 62, 255};
    float glyphSize = 0.16f;
};

// Carte importée d'Azgaar (section [map]) : dossier des fichiers produits par
// tools/azgaar_import.py, lieu de départ, conversion des hauteurs.
struct MapStyle {
    bool enabled = true;
    std::string folder = "assets/maps/tivia";
    std::string spawn = "Bolceston";
    world::MapSettings settings;
    world::RoadSettings roads;   // section [roads]
    world::RiverSettings rivers; // section [rivers]
    // Lieux (section [places]) selon leur sorte : rayon de la clairière,
    // rayon de la place en terre battue, hauteur de la pierre levée (m).
    struct PlaceKind {
        float radius = 8.0f, plaza = 0.0f, marker = 2.2f;
        int houses = 0;
    };
    // Villes selon leur taille (hameau, bourg, grande ville ; [towns] pour
    // les seuils de population et les rues).
    PlaceKind tiers[3] = {{32.0f, 7.0f, 3.0f, 8}, {55.0f, 10.0f, 3.5f, 22}, {85.0f, 13.0f, 4.5f, 45}};
    world::TownSettings towns;   // section [towns]
    PlaceKind fort{24.0f, 7.0f, 4.0f, 3};
    PlaceKind other{8.0f, 0.0f, 2.2f, 0};   // lieux remarquables (sans décor propre)
    // Lieux remarquables, selon leur décor (world::Site).
    PlaceKind hall{18.0f, 5.0f, 1.8f, 2};       // auberge, maison de marchands, guilde, douane, bibliothèque
    PlaceKind lighthouse{20.0f, 0.0f, 0.0f, 0}; // phare : une tour (PropPlacement::placeSite)
    PlaceKind ruin{14.0f, 0.0f, 0.0f, 0};       // ruines, donjon : murs écroulés ; bois sacré : cercle de colonnes
    PlaceKind graves{20.0f, 0.0f, 0.0f, 0};     // champ de bataille : stèles
    PlaceKind necropolis{40.0f, 0.0f, 0.0f, 0}; // nécropole : enclos, clocher, mausolées, tombes
    PlaceKind camp{16.0f, 0.0f, 0.0f, 0};       // repaire de brigands : palissade, tentes, feu
    PlaceKind mine{16.0f, 0.0f, 0.0f, 1};       // mine : éboulis, cabane
    PlaceKind cave{14.0f, 0.0f, 0.0f, 0};       // grotte : cercle de rochers
    PlaceKind statue{8.0f, 0.0f, 0.0f, 0};      // statue : monument gravé (placeSite)
    const PlaceKind& remarkable(world::Site site) const {
        switch (site) {
            case world::Site::Hall: return hall;
            case world::Site::Lighthouse: return lighthouse;
            case world::Site::Ruin: return ruin;
            case world::Site::Graves: return graves;
            case world::Site::Camp: return camp;
            case world::Site::Mine: return mine;
            case world::Site::Cave: return cave;
            case world::Site::Statue: return statue;
            default: return other;
        }
    }
    // Rendu des maisons : blocs de texte (comme la pierre) ou glyphes posés
    // (murs, colombages, fenêtres, porte, tuiles).
    enum class HouseStyle { Text, Glyphs };
    HouseStyle houseStyle = HouseStyle::Glyphs;
    float revealRadius = 110.0f;   // m découverts autour du joueur sur la carte du jeu
    // Ambiance de la carte du jeu ([map] darkness) : 0 = claire, 1 = nuit.
    float mapDarkness = 1.0f;
};

// Biome de la carte (section [biome.N], N = numéro Azgaar) : réglages du
// monde (sol, forêt, arbres, rochers) et du rendu. Les teintes multiplient
// les couleurs des recettes (1 1 1 = inchangé) ; elles sont mélangées d'un
// biome à l'autre près des frontières.
struct BiomeStyle {
    world::BiomeSettings world;
    float blades = 1.0f;                 // part des brins debout gardés (0..1)
    Vector3 grassTint{1.0f, 1.0f, 1.0f}; // herbe, brins, décor (sauf fleurs)
    Vector3 sandTint{1.0f, 1.0f, 1.0f};  // sable (plages, déserts)
    Vector3 treeTint{1.0f, 1.0f, 1.0f};  // arbres
};

// Relief : colline (monde) et rendu des pentes.
struct TerrainStyle {
    world::HillSettings hill;
    float cliffSlope = 1.2f;             // pente à partir de laquelle on dessine une falaise (bloc de texte)
    Color cliffTint{205, 196, 180, 255}; // teinte de la pierre des falaises
};

struct MaterialLibrary {
    GroundRecipe sand;
    GroundRecipe grass;            // tapis couché
    GroundRecipe blades;           // brins debout
    GroundRecipe snow;             // neige (glaciers)
    GroundRecipe moss;             // sur la pierre, tournée vers le ciel
    std::vector<BiomeStyle> biomes;   // index = numéro Azgaar (vide = tous par défaut)
    StoneStyle stone;
    std::vector<TreeStyle> trees{TreeStyle{}};   // espèces (index = world::Prop::species)
    float treeSway = 0.014f;                     // balancement de tout l'arbre au vent
    std::string treeTextRamp = ".,:;~+co*%&8@#"; // feuillage en texte : symboles, du plus léger au plus encré
    std::string treeNeedleRamps = ".:;/// .:^^AA .:;\\\\\\";   // conifères : de même, côtés gauche, milieu, droit
    float treeTextBackground = 0.3f;             // fond entre les lettres (fraction de leur couleur)
    TerrainStyle terrain;
    MapStyle map;
    PathStyle path;
    WoodStyle wood;
    std::vector<DecorRecipe> decor;
    WaterStyle water;
    LightStyle light;
    DuskStyle dusk;
    DawnStyle dawn;
    StaminaStyle stamina;
    CombatStyle combat;
    BellStyle bells;
    FireStyle fire;
    RainStyle rain;
    world::PropSettings props;     // génération des rochers et colonnes
    world::BoatSettings boats;     // barques sur les rives ([boats])
    world::HorseSettings horses;   // chevaux sauvages ([horses])
    std::vector<AnimalStyle> animals;   // autres bêtes paisibles ([animal.<nom>])
    world::EnemySettings enemies;  // squelettes ([enemies])
    std::map<std::string, std::vector<Coat>> coats;   // robes des bêtes ([coat.<bête>.<nom>])
    FolkStyle folk;                // couleurs des gens ([folk])
    world::WeatherSettings weather;   // cycle météo
    float islandRadius = 40.0f;    // m
};

// Valeurs par défaut (utilisées pour toute clé absente du fichier).
MaterialLibrary defaultMaterials();

// Lit le fichier ; renvoie false s'il est introuvable (out = valeurs par défaut).
bool loadMaterials(const std::string& path, MaterialLibrary& out);

}  // namespace render
