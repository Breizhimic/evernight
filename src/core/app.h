#pragma once

#include "core/audio.h"
#include "core/dialogue.h"
#include "core/game_menu.h"
#include "core/hud.h"
#include "core/vitals.h"
#include "core/inventory.h"
#include "core/inventory_screen.h"
#include "core/save_game.h"
#include "core/settings.h"
#include "core/trade_screen.h"
#include "render/ascii_pass.h"
#include "render/animal_model.h"
#include "render/atmosphere.h"
#include "render/boat_renderer.h"
#include "render/camera_rig.h"
#include "render/character_model.h"
#include "render/glyph_atlas.h"
#include "render/glyph_batch.h"
#include "render/glyph_renderer.h"
#include "render/ground_chunks.h"
#include "render/light_map.h"
#include "render/lighting.h"
#include "render/materials.h"
#include "render/pickup_renderer.h"
#include "render/prop_mesh.h"
#include "render/shadow_map.h"
#include "render/stone_renderer.h"
#include "render/terrain_map.h"
#include "render/view2d.h"
#include "render/water_surface.h"
#include "render/world_map.h"
#include "world/boats.h"
#include "world/enemies.h"
#include "world/exploration.h"
#include "world/horses.h"
#include "world/island.h"
#include "world/merchants.h"
#include "world/pickups.h"
#include "world/villagers.h"
#include "world/places.h"
#include "world/player.h"
#include "world/prop_grid.h"
#include "world/props.h"
#include "world/weather.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace core {

// Réglages de lancement, remplis depuis la ligne de commande.
struct AppConfig {
    int width = 1280;
    int height = 720;
    std::string title = "Evernight";
    bool vsync = true;
    bool antialias = true;    // MSAA 4x + bords de glyphes adoucis (F3 bascule)

    // Rayon de l'île (m) ; 0 = celui de materials.ini ([world] island_radius).
    // Île de test au lieu de la carte : --test-island (ou --radius).
    float islandRadius = 0.0f;
    bool testIsland = false;
    bool overview = false;    // --overview : carte d'ensemble affichée (captures)

    // Distance caméra-cible au départ (m) ; 0 = valeur par défaut.
    float cameraDistance = 0.0f;
    // Point visé au départ (x, z en m) ; sinon la côte sud.
    bool hasCameraTarget = false;
    float cameraTargetX = 0.0f;
    float cameraTargetZ = 0.0f;
    // Ancien rendu 3D (--3d, pour comparer) au lieu de la vue 2D, et son
    // angle de vue (°) ; 0 = celui de la caméra (téléobjectif, 18°).
    bool view3d = false;
    float fov = 0.0f;
    // Point de départ du joueur (x, z en m, --spawn) ; sinon près de la côte sud.
    bool hasSpawn = false;
    float spawnX = 0.0f;
    float spawnZ = 0.0f;
    std::string gotoPlace;    // --goto : départ dans ce lieu de la carte (places.json)
    bool revealAll = false;   // --reveal-all : toute la carte explorée (essais, captures)
    float mapZoom = 0.0f;     // --map-zoom : grande carte ouverte à ce zoom (m par pixel) ; 0 = toute la carte
    float mapDarkness = -1.0f;   // --map-darkness : ambiance de la carte (0..1) ; < 0 = [map] darkness
    std::string menuPage;     // --menu : menu ouvert au départ sur cette page (captures)
    bool openInventory = false;   // --inventory : inventaire ouvert au départ (captures)
    float vitals[3] = {-1.0f, -1.0f, -1.0f};   // --vitals v,m,e : valeurs de départ (captures)
    bool swimPose = false;    // --swim-pose : animations de nage même sur la terre (essai)
    bool startInBoat = false; // --boat : départ assis dans la barque la plus proche
    bool startOnHorse = false; // --horse : départ sur le cheval le plus proche
    std::vector<float> interactAt;   // --interact-at : appuis sur Interagir à ces instants (s), essais
    std::vector<float> attackAt;     // --attack-at : appuis sur Attaquer à ces instants (s), essais
    bool newGame = false;     // --new-game : nouvelle partie (sans reprendre la dernière sauvegarde)
    bool showTitle = false;   // --title : écran titre même en capture
    bool sound = false;       // --sound : le son joue aussi en capture
    int loadSlot = -1;        // --load n : reprend cette partie (même en capture)
    int saveSlot = -1;        // --save n : capture : écrit cette partie à la fin (essais)

    // Pilote automatique : le personnage suit un trajet scripté (tests).
    bool autopilot = false;
    bool autopilotWater = false;   // trajet « eau » (--autopilot-water)
    bool asyncChunks = false;      // test : en capture, zones générées sans attendre
    std::string weather;           // temps forcé (--weather), vide = cycle aléatoire
    float weatherSpeed = 1.0f;     // accélère le cycle météo (--weather-speed, aperçu)

    // Mode capture : si non vide, le jeu rend `screenshotSeconds` secondes
    // (temps simulé), enregistre l'image dans ce fichier puis quitte.
    std::string screenshotPath;
    float screenshotSeconds = 3.0f;

    // Enregistrement : si non vide, une image tous les 1/15 s est écrite dans
    // ce dossier (frame_000.png...) pendant `screenshotSeconds`, puis le jeu
    // quitte. Sert à fabriquer des animations de vérification.
    std::string recordDir;
};

enum class ParseResult { Run, ExitOk, ExitError };

// Lit argc/argv. `--help` donne ExitOk, un argument invalide ExitError.
ParseResult parseArgs(int argc, char** argv, AppConfig& config);

// Boucle principale : fenêtre, mise à jour, dessin.
class App {
public:
    explicit App(AppConfig config);

    // Ouvre la fenêtre, tourne jusqu'à la fermeture, renvoie le code de sortie.
    int run();

private:
    bool loadScene();     // atlas, shaders, sol, eau, personnage
    void rebuildWorld();  // (re)lit materials.ini : sol, rochers, colonnes, mousse
    void unloadScene();   // avant CloseWindow() : le contexte OpenGL doit exister
    void update(float dt);
    void draw();
    void draw2D(int width, int height);   // vue 2D (défaut)
    void draw3D(int width, int height);   // ancien rendu 3D (--3d)
    // Lumières, ombres, météo -> uniformes des shaders. propBlobs : taches
    // d'ombre sous les rochers et colonnes (rendu 3D ; la vue 2D a des
    // ombres portées en forme d'objet).
    void prepareLighting(Vector3 eye, bool propBlobs);
    int shadowLightAt(Vector3 point) const;   // lumière qui éclaire le plus ce point (-1 = aucune)
    render::Atmosphere::RainFrame rainFrame() const;
    Color backgroundColor() const;
    void drawHud() const;
    void drawOverview() const;   // carte d'ensemble (touche M)
    // Arbres : balancement au vent, pas de fondu des brins (ils restent
    // entiers au loin).
    void drawTrees(const Camera3D& camera, bool reflection);
    // Voir à travers les arbres : joueur à l'écran (coordonnées normalisées,
    // matrices en cours) et rayon, pour shaders/see_through.glsl.
    Vector4 seeThrough() const;
    Camera3D detailCamera() const;   // caméra « angle de référence » : zones, détails, brouillard

    AppConfig config_;
    std::string gpuName_;
    float time_ = 0.0f;          // temps écoulé dans le jeu, en secondes
    float frameMs_ = 0.0f;       // durée d'image lissée (ms)
    bool showAtlas_ = false;
    bool captureMode_ = false;   // capture/enregistrement : on attend les zones de sol

    render::GlyphAtlas atlas_;
    render::GlyphRenderer glyphRenderer_;
    Shader treeFillShader_{};        // silhouettes des arbres (shaders/tree_fill.*)
    render::LightMap lightMap_;      // fenêtres et lanternes (carte de lumière)
    render::GroundChunks chunks_;   // sol, pierre et mousse par zones, à la demande
    render::StoneRenderer stone_;
    render::MaterialLibrary materials_;
    std::shared_ptr<const world::PropGrid> grid_;   // rochers et colonnes, rangés par cases
    std::vector<render::PropModel> propModels_;   // .glb de assets/models/rocks

    // Ambiance (étape 7).
    render::Atmosphere atmosphere_;
    std::vector<render::LightSource> lights_;          // feux fixes
    std::array<render::LightingUniforms, 6> lightingUniforms_{};   // sol, pierre, eau, perso, particules, silhouettes d'arbres
    render::FrameLighting frame_;
    bool rainOn_ = true;
    bool lanternOn_ = true;    // lanterne portée : îlot de lumière chaude autour du joueur

    // Météo : cycle aléatoire ; chute et dérive de la pluie cumulées.
    world::Weather weather_;
    float rainTravel_ = 0.0f;
    Vector2 rainDrift_{};
    Vector2 rainSlant_{};
    Vector2 fogDrift_{};   // dérive cumulée des nappes de brouillard (m)
    float spawnX_ = 0.0f, spawnZ_ = 0.0f;
    render::WaterSurface water_;
    render::CameraRig cameraRig_;
    render::CharacterModel hero_;
    render::AsciiPass ascii_;
    render::AsciiPass stoneText_;   // pierre en lignes de texte (vue 2D)
    render::View2D view2d_;          // projection « carte » de la vue 2D
    render::ShadowMap2D shadows_;    // ombres portées de la vue 2D
    render::TerrainMap terrainMap_;  // hauteurs du relief, pour les shaders

    std::optional<world::Island> island_;   // créée par rebuildWorld (carte, ou île de test)
    std::vector<world::Place> places_;      // lieux de la carte (places.json)
    Texture2D overviewTexture_{};           // aperçu de la carte (preview_overview.png)
    bool showOverview_ = false;             // grande carte ouverte (touche M)
    // Carte du jeu : zones explorées (sauvegardées), mini-carte, grande carte
    // (centre, zoom, glisser à la souris).
    world::Exploration exploration_;
    render::WorldMap worldMap_;
    bool showMinimap_ = true;
    Vector2 mapCenter_{};
    float mapMpp_ = 12.0f;
    std::string explorationPath_;   // ancien fichier d'exploration (lu si aucune partie n'est reprise)
    void updateMapInput();
    void openBigMap();
    void drawMaps();

    // Menu (Échap) et réglages du joueur (saves/settings.ini ; ni lus ni
    // écrits en capture).
    Settings settings_;
    GameMenu menu_;
    bool settingsFile_ = false;     // réglages lus depuis / écrits dans le fichier
    bool msaaActive_ = false;       // fenêtre ouverte avec le MSAA
    bool quitRequested_ = false;
    // Écran titre : ouvert au lancement ; la partie commence (sauvegarde
    // automatique permise) quand on y choisit Continuer, Nouvelle partie ou
    // une partie à charger.
    bool gameStarted_ = true;

    // Son : ambiances (nuit, vent, eau, pluie) selon le lieu et le temps,
    // pas selon le sol.
    Audio audio_;
    float stepDistance_ = 0.0f;      // m parcourus depuis le dernier pas
    float lastStepX_ = 0.0f, lastStepZ_ = 0.0f;
    bool wasAirborne_ = false;
    // Ennemis proches : état et foulée à l'image d'avant (un son à chaque
    // changement : poursuite, coup, coup reçu, bond, fuite, mort).
    std::vector<world::Enemy::Mode> enemyModes_;
    std::vector<float> enemyStrides_;
    float howlTimer_ = 20.0f;        // s avant qu'une meute proche hurle
    float combatMusic_ = 0.0f;       // s de musique de combat qu'il reste (après le danger)
    void updateSound(float dt);
    void enemySounds(float dt);
    void playStep(float volume);
    // Son de pas selon le sol en (x, z) pour des pieds à la hauteur y :
    // règle aussi le volume et la hauteur (sable : plus sourd et plus grave).
    Sfx stepSound(float x, float z, float y, float& volume, float& pitch) const;
    float titleTime_ = 0.0f;         // s passées sur l'écran titre (la caméra glisse)
    Vector2 appliedWindowSize_{};   // dernière taille de fenêtre demandée par les réglages
    void applySettings();

    // Barques : posées sur les rives, menées par le joueur assis dedans.
    world::BoatFleet boats_;
    render::BoatRenderer boatRenderer_;
    int boardedBoat_ = -1;       // barque où l'on est assis (-1 : à pied)
    float wakeTimer_ = 0.0f;
    float lastStroke_ = 0.0f;    // pour les remous des pales au début de chaque coup
    void updateBoating(const world::MoveIntent& intent, float dt);
    void toggleBoat();

    // Chevaux : troupeaux sauvages ; celui qu'on monte, le sien (appelé avec H).
    world::HorseHerds herds_;
    std::array<render::AnimalModel, 2> horseModels_;   // robes : bai, blanc
    std::vector<std::unique_ptr<render::AsciiPass>> horsePasses_;   // un par cheval visible
    std::vector<int> horsesShown_;   // chevaux rendus cette image, dans l'ordre des passes
    int riddenHorse_ = -1, myHorse_ = -1;
    int tamingHorse_ = -1;           // cheval qu'on apprivoise (en martelant Interagir)
    float tameProgress_ = 0.0f;      // 0..1
    void interact();   // Interagir : barque, cheval

    // Ennemis : squelettes en camps ; un modèle par sorte (posé avant chaque
    // dessin), une passe ASCII par squelette visible.
    world::EnemyCamps enemies_;
    std::array<render::CharacterModel, world::kSkeletonKinds> enemyModels_;   // squelettes
    std::array<render::AnimalModel, world::kEnemyKinds - world::kSkeletonKinds> beastModels_;   // loup, araignée
    std::vector<std::unique_ptr<render::AsciiPass>> enemyPasses_;
    std::vector<int> enemiesShown_;
    std::vector<world::EnemyStrike> strikes_;   // coups portés au joueur à cette image

    // Ce qu'on ramasse : butin des ennemis, herbe de rive au bord de l'eau.
    world::Pickups pickups_;
    render::PickupRenderer pickupRenderer_;
    int pickupHere_ = -1;            // ce qu'Interagir ramasserait (-1 : rien)
    void dropLoot(const world::Enemy& e);
    // Tirage d'une table de butin : or entre min et max, chaque objet selon sa chance.
    static void rollLoot(const ItemCatalog::LootTable& table, std::uint32_t seed, int& gold, std::vector<std::pair<std::string, int>>& items);
    void placeChests();   // coffres des camps de squelettes (même tirage à chaque chargement)
    void pickUp(int index);
    void poseEnemy(const world::Enemy& e);
    void drawEnemyBars();

    // Marchands des villes : un modèle par apparence (posé avant chaque
    // dessin), une passe ASCII par marchand visible ; écran de commerce.
    world::Merchants merchants_;
    std::array<render::CharacterModel, 2> merchantModels_;   // voyageur (Ranger), fourreur (Barbarian)
    std::vector<std::unique_ptr<render::AsciiPass>> merchantPasses_;
    std::vector<int> merchantsShown_;
    TradeScreen tradeScreen_;
    int merchantHere_ = -1;          // marchand à qui Interagir parlerait (-1 : aucun)
    int trading_ = -1;               // marchand de l'écran de commerce ouvert
    void placeMerchants();           // un par ville, stock tiré (même tirage à chaque chargement)

    // Habitants des lieux : un modèle par apparence (0 : garde, chevalier
    // armé ; puis barbare, rôdeur, mage, voleur, voleur encapuchonné), une
    // passe ASCII pour chacun des plus proches.
    world::Villagers villagers_;
    std::array<render::CharacterModel, 6> villagerModels_;
    std::vector<std::unique_ptr<render::AsciiPass>> villagerPasses_;
    std::vector<int> villagersShown_;
    int villagersHidden_ = 0;        // habitants visibles sans passe libre (journal, essais)
    std::vector<float> villagerStrides_;   // foulée à l'image d'avant (leurs pas)
    std::vector<world::Threat> threats_;
    std::vector<world::GuardStrike> guardStrikes_;
    void resizeVillagerPasses(int count);   // Paramètres > Graphismes > Habitants affichés
    // Parler (E) : la phrase de l'habitant, dans une bulle au-dessus de sa tête.
    Dialogue dialogue_;
    std::vector<int> talks_;         // par habitant : phrases déjà dites
    int villagerHere_ = -1;          // habitant à qui Interagir parlerait (-1 : aucun)
    int speaker_ = -1;               // habitant qui parle
    std::string speech_;
    float speechTime_ = 0.0f;        // s de bulle qu'il reste
    void talkTo(int villager);
    std::string rumor(const world::Villager& v, int count) const;
    void openTrade(int merchant);

    // Inventaire : objets (assets/data/items.ini), sac et équipement, écran
    // (touche I) ; le chevalier y est dessiné en symboles (passe à part).
    ItemCatalog items_;
    Inventory inventory_;
    InventoryScreen inventoryScreen_;
    render::AsciiPass inventoryPass_;
    void openInventory();

    // Interface de jeu : vie, mana, endurance, raccourcis, lieu, météo.
    Vitals vitals_;
    Hud hud_;
    int currentPlace_ = -1;          // lieu où l'on est (nom affiché à l'entrée)
    void updateVitals(const world::MoveIntent& intent, float dt);

    // Combat : coup du joueur (touche Attaquer), zone touchée quand il porte.
    struct MeleeReach {
        float x = 0.0f, z = 0.0f, facing = 0.0f;
        float radius = 1.9f;        // m depuis le joueur
        float halfAngle = 1.0f;     // rad de part et d'autre du regard
        int damage = 2;
        // Une cible (cercle au sol) est-elle dans l'arc ?
        bool touches(float px, float pz, float bodyRadius) const;
    };
    void startAttack();
    MeleeReach meleeReach() const;
    void meleeHit();
    // Coups reçus, mort et retour (dernière partie sauvegardée, sinon point
    // de départ).
    bool playerDead_ = false;
    float deathTime_ = 0.0f;         // s depuis la mort
    std::string deathNote_;          // « Retour à la dernière sauvegarde (Partie 2) »
    void takeHit(const world::EnemyStrike& strike);
    float poison_ = 0.0f;            // s de venin restant (morsure d'araignée)
    float lastFlinch_ = -100.0f;     // instant du dernier sursaut (coup reçu)
    void updatePoison(float dt);
    void killPlayer();
    void respawnPlayer();
    bool inDanger() const;           // combat en cours ou vie basse : pas de sauvegarde automatique
    bool enemyFighting() const;    // un ennemi poursuit, frappe ou est sonné à moins de 30 m (musique de combat)
    void useQuickSlots();
    void updatePlace();
    std::string interactHint() const;
    void drawGameHud();
    void loadEquipmentModels(const std::string& folder);   // pièces d'armure, armes (items.ini)
    void applyEquipment();   // pièces du chevalier et objets en main selon ce qui est porté
    void drawInventoryCharacter();
    void updateRiding(const world::MoveIntent& intent, float dt);
    Vector3 horseFeet(const world::Horse& h) const;
    void poseHorse(const world::Horse& h);
    void saveSettings();
    void setSoftEdges(bool soft);
    world::Player player_;

    // Parties sauvegardées (core/save_game) : emplacements 1 à 3 et
    // sauvegarde automatique (0, toutes les 5 min et en quittant). Ni lues
    // ni écrites en capture.
    bool savesEnabled_ = false;
    std::string mapName_;          // carte en cours (« tivia »)
    float playTime_ = 0.0f;        // s de jeu de la partie
    float lastAutosave_ = 0.0f;    // time_ de la dernière sauvegarde automatique
    bool saveGame(int slot);
    bool loadGame(int slot);       // remet barques et chevaux à leur tirage, puis la partie
    int latestSave() const;        // emplacement de la partie la plus récente de cette carte (-1 : aucune)

    // Traînée : positions récentes du joueur. L'herbe y reste écartée un
    // moment puis se redresse.
    struct TrailPoint {
        float x = 0.0f, z = 0.0f;
        float time = -1000.0f;   // instant de passage (s) ; très ancien = inactif
        float strength = 0.0f;   // force au moment du passage
        float radius = 0.5f;     // m
    };
    std::array<TrailPoint, render::GlyphRenderer::kMaxPushers - 1> trail_{};
    int trailHead_ = 0;
    float trailTimer_ = 0.0f;
    void updateGrassPushers(float dt);

    // Anneaux dans l'eau autour du joueur.
    int ringHead_ = 0;
    float ringTimer_ = 0.0f;
    float strokeSide_ = 1.0f;   // nage : côté du prochain remous (bras gauche / droit)
    bool wasInWater_ = false;
    void updateWaterRings(float dt);
    void addWaterRing(float x, float z, float birth, float strength);
};

}  // namespace core
