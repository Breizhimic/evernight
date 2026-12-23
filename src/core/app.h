#pragma once

#include "core/audio.h"
#include "core/cinema.h"
#include "core/dialogue.h"
#include "core/lore.h"
#include "core/game_menu.h"
#include "core/hud.h"
#include "core/vitals.h"
#include "core/inventory.h"
#include "core/inventory_screen.h"
#include "core/quest_screens.h"
#include "core/quests.h"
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
#include "world/road_graph.h"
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
    std::string routeTo;      // --route <lieu | x,z> : itinéraire tracé dès le départ (essais, captures)
    std::string travelTo;     // --travel <lieu> : voyage vers ce lieu à 1 s (essais, captures)
    std::string scene;        // --scene <id> : cinématique de scenes.ini jouée au départ (essais, captures)
    bool train = false;       // --train : exercice de combat dès le départ, ses leçons se ferment seules (essais, captures)
    float mapDarkness = -1.0f;   // --map-darkness : ambiance de la carte (0..1) ; < 0 = [map] darkness
    std::string menuPage;     // --menu : menu ouvert au départ sur cette page (captures)
    bool openInventory = false;   // --inventory : inventaire ouvert au départ (captures)
    float vitals[3] = {-1.0f, -1.0f, -1.0f};   // --vitals v,m,e : valeurs de départ (captures)
    bool swimPose = false;    // --swim-pose : animations de nage même sur la terre (essai)
    bool startInBoat = false; // --boat : départ assis dans la barque la plus proche
    bool startOnHorse = false; // --horse : départ sur le cheval le plus proche
    std::vector<float> interactAt;   // --interact-at : appuis sur Interagir à ces instants (s), essais
    std::vector<float> attackAt;     // --attack-at : appuis sur Attaquer à ces instants (s), essais
    std::vector<float> chargeAt;     // --charge-at : Attaquer tenu 1 s à ces instants (s), essais
    std::vector<float> dodgeAt;      // --dodge-at : esquives à ces instants (s), essais
    std::vector<float> ringAt;       // --ring-at : cloche à main sonnée à ces instants (s), essais
    std::vector<float> blockAt;      // --block-at : bouclier levé 1 s à ces instants (s), essais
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
    float hour = -1.0f;            // --hour <h> : heure de départ (essais, captures) ; < 0 : celle de la partie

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
    void populateWorld();   // barques, bêtes, ennemis, coffres, habitants, marchands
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
    // Heure du jour (0 à 24, [dusk] day_minutes réelles par jour) : le
    // crépuscule vient vers midi. duskAmount : 0 la nuit, 1 en pleine lueur.
    float hour_ = 9.0f;
    float duskAmount() const;
    // Aube ([dawn]) : 0 tant que la Première Cloche n'a pas sonné, puis monte
    // à 1 en `rise` s. dayAmount : 0 la nuit, 1 en plein jour.
    float dawn_ = 0.0f;
    float dayAmount() const;
    void ringFirstBell();   // dernier chapitre (ring) : la Voix tombée, la cloche sonne sur place
    // Cloches (materials.ini [bells]) : au début du crépuscule, chaque chapelle
    // sonne, et la grande cloche si l'histoire l'a réparée ; les morts de leurs
    // environs se couchent jusqu'au jour suivant (minuit). On entend la plus
    // proche : tollsLeft_ coups, à tollAt_.
    void ringBells();
    int layDead(float x, float z, float range);   // squelettes dont le camp est à portée ; renvoie ceux qui tombent
    bool underBell(float x, float z) const;        // à portée d'une cloche qui sonne au crépuscule
    int tollsLeft_ = 0;
    float tollTimer_ = 0.0f, tollHearing_ = 1.0f;
    Vector2 tollAt_{0.0f, 0.0f};
    // Lune, brouillard et ombres de l'instant : la nuit ([light]) glisse vers
    // la lueur du crépuscule ([dusk]) ; nuages et brume de la météo.
    render::LightStyle skyLight() const;
    void drawHud() const;
    void drawOverview() const;   // carte d'ensemble (touche M)
    // Arbres : balancement au vent, pas de fondu des brins (ils restent
    // entiers au loin).
    void drawTrees(const Camera3D& camera, bool reflection);
    void drawTreeFill(const Camera3D& camera, float part, bool reflection);   // part : voir shaders/tree_fill.fs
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
    render::AsciiPass treeText_;    // feuillages, de même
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
    Vector2 mapCenter_{};
    float mapMpp_ = 12.0f;
    void updateMapInput();
    void openBigMap();
    void drawMaps();
    // Itinéraire : celui de la quête suivie (routeQuest_), ou celui choisi d'un
    // clic droit sur la grande carte, qui passe avant ; par les routes, tracé sur
    // la carte et la mini-carte, raccourci à mesure qu'on avance, effacé à
    // l'arrivée. Voyage (Entrée sur une ville découverte de la grande carte) :
    // d'où l'on est à la pierre centrale de cette ville.
    world::RoadGraph roadGraph_;
    std::vector<Vector2> route_;    // points restants (x, z), du plus proche à l'arrivée
    bool routeOn_ = false, routeQuest_ = false;
    Vector2 routeGoal_{};
    float routeRetry_ = 0.0f;       // s avant de recalculer un itinéraire quitté
    int hoveredPlace_ = -1;         // lieu sous le curseur de la grande carte
    float travelFade_ = 0.0f;       // fondu au noir après un voyage (1 = noir)
    // RoadGraph::find, mais par les routes et leurs ponts si une rivière coupe la ligne droite.
    std::vector<world::RoadGraph::Point> findPath(world::RoadGraph::Point a, world::RoadGraph::Point b, bool* onRoads) const;
    void setRoute(Vector2 goal, bool announce = true);
    void updateRoute(float dt);
    float routeLeft() const;        // m jusqu'à l'arrivée, par le tracé
    // Guide vers la quête suivie (touche G). Le vent : une rafale souffle
    // droit vers l'arrivée du tracé (à travers champs, pas le long de la
    // route), couche l'herbe et emporte des traits d'air dans ce sens.
    struct Streak {
        Vector2 from, dir;    // d'où il part, vers l'arrivée (unitaire)
        float left;           // m de `from` à l'arrivée : il s'y arrête
        float along;          // m parcourus depuis `from` (la tête du trait)
        float side, height;   // m : écart à cette droite, hauteur au-dessus du sol
        float speed, phase;
        float age;            // s
        bool gold;            // une étincelle dorée en tête
    };
    std::vector<Streak> streaks_;
    float gustTime_ = 1e9f;   // s depuis le départ de la rafale
    float gust_ = 0.0f;       // sa force (0 à 1)
    void callWind();
    void updateWind(float dt);
    void drawWind() const;
    // Peut-on voyager d'ici ? Sinon, why dit pourquoi.
    bool canTravel(std::string& why) const;
    void travelTo(const world::Place& place);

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
    float farmTimer_ = 5.0f;         // s avant qu'une vache ou un mouton proche appelle
    float combatMusic_ = 0.0f;       // s de musique de combat qu'il reste (après le danger)
    void updateSound(float dt);
    void enemySounds(float dt);
    void playStep(float volume);
    // Son de pas selon le sol en (x, z) pour des pieds à la hauteur y :
    // règle aussi le volume et la hauteur (sable : plus sourd et plus grave).
    Sfx stepSound(float x, float z, float y, float& volume, float& pitch) const;
    float titleTime_ = 0.0f;         // s passées sur l'écran titre (la caméra glisse)
    Vector2 appliedWindowSize_{};   // dernière taille de fenêtre demandée par les réglages
    bool appliedVsync_ = true;      // de même (--no-vsync ne change pas le réglage)
    void applySettings();

    // Barques : posées sur les rives, menées par le joueur assis dedans.
    world::BoatFleet boats_;
    render::BoatRenderer boatRenderer_;
    int boardedBoat_ = -1;       // barque où l'on est assis (-1 : à pied)
    float lastStroke_ = 0.0f;    // pour les remous des pales au début de chaque coup
    void updateBoating(const world::MoveIntent& intent, float dt);
    void toggleBoat();

    // Chevaux : troupeaux sauvages ; celui qu'on monte, le sien (appelé avec H).
    world::HorseHerds herds_;
    render::AnimalModel horseModel_;   // un modèle pour tous : la robe est donnée au dessin ([coat.horse.*])
    // Autres bêtes paisibles : même vie en troupeau, un modèle par sorte.
    struct Wildlife {
        world::HorseHerds herds;
        render::AnimalModel model;
    };
    std::vector<std::unique_ptr<Wildlife>> wildlife_;   // dans l'ordre de materials_.animals
    void placeWildlife();
    // Bête affichée : sa sorte (-1 : cheval ; sinon, numéro dans wildlife_) et son numéro dans ses troupeaux.
    struct ShownAnimal {
        int kind = -1, index = 0;
    };
    std::vector<std::unique_ptr<render::AsciiPass>> animalPasses_;   // un par bête visible
    std::vector<ShownAnimal> animalsShown_;   // bêtes rendues cette image, dans l'ordre des passes
    world::Horse& animalAt(ShownAnimal a) { return (a.kind < 0 ? herds_ : wildlife_[static_cast<size_t>(a.kind)]->herds).horses()[static_cast<size_t>(a.index)]; }
    const render::Coat* coatOf(ShownAnimal a);
    float lengthOf(ShownAnimal a);   // m : longueur du corps, selon sa sorte et sa robe (petits)
    int riddenHorse_ = -1, myHorse_ = -1;
    int tamingHorse_ = -1;           // cheval qu'on apprivoise (en martelant Interagir)
    float tameProgress_ = 0.0f;      // 0..1
    void interact();   // Interagir : barque, cheval

    // Ennemis : squelettes en camps ; un modèle par sorte (posé avant chaque
    // dessin), une passe ASCII par squelette visible.
    world::EnemyCamps enemies_;
    std::array<render::CharacterModel, world::kHumanoidKinds> enemyModels_;   // squelettes, fidèle de l'Oracle
    std::array<render::AnimalModel, world::kEnemyKinds - world::kHumanoidKinds> beastModels_;   // loup, araignée, sanglier, ours, panthère
    std::vector<std::unique_ptr<render::AsciiPass>> enemyPasses_;
    std::vector<int> enemiesShown_;
    std::vector<world::EnemyStrike> strikes_;   // coups portés au joueur à cette image

    // Ce qu'on ramasse : butin des ennemis, herbe de rive au bord de l'eau.
    world::Pickups pickups_;
    render::PickupRenderer pickupRenderer_;
    int pickupHere_ = -1;            // ce qu'Interagir ramasserait (-1 : rien)
    void dropItem(const core::ItemStack& stack);   // jeté depuis l'inventaire
    void dropLoot(world::Enemy& e);
    // Tirage d'une table de butin : or entre min et max, chaque objet selon sa chance.
    static void rollLoot(const ItemCatalog::LootTable& table, std::uint32_t seed, int& gold, std::vector<std::pair<std::string, int>>& items);
    void placeChests();   // coffres des camps de squelettes (même tirage à chaque chargement)
    void pickUp(int index);
    void poseEnemy(const world::Enemy& e);
    void drawEnemyBars();

    // Marchands des villes : les modèles des habitants, mains vides, une passe
    // ASCII par marchand visible ; écran de commerce.
    world::Merchants merchants_;
    std::vector<std::unique_ptr<render::AsciiPass>> merchantPasses_;
    std::vector<int> merchantsShown_;
    TradeScreen tradeScreen_;
    int merchantHere_ = -1;          // marchand à qui Interagir parlerait (-1 : aucun)
    int trading_ = -1;               // marchand de l'écran de commerce ouvert
    void placeMerchants();           // un par ville, stock tiré (même tirage à chaque chargement)

    // Habitants des lieux : un modèle par apparence (render::FolkLook ; le
    // chevalier armé est le garde), posé avant chaque dessin, une passe ASCII
    // pour chacun des plus proches.
    world::Villagers villagers_;
    std::array<render::CharacterModel, 6> villagerModels_;
    std::vector<std::unique_ptr<render::AsciiPass>> villagerPasses_;
    std::vector<int> villagersShown_;
    std::vector<float> villagerStrides_;   // foulée à l'image d'avant (leurs pas)
    std::vector<world::Threat> threats_;
    std::vector<world::GuardStrike> guardStrikes_;
    // Passes ASCII (une image cachée de la taille de l'écran par personnage dessiné).
    void loadPasses(std::vector<std::unique_ptr<render::AsciiPass>>& passes, int count);
    // Parler (E) : la phrase de l'habitant, dans une bulle au-dessus de sa tête.
    Dialogue dialogue_;
    // Lore en jeu (lore.ini) : codex, livres, rumeurs, inscriptions.
    Lore lore_;
    const Lore::Book* reading_ = nullptr;   // livre ouvert dans la boîte de dialogue
    int readingPage_ = 0;
    int inscriptionHere_ = -1;              // pierre gravée à portée : 0 tombe, 1 monument, -1 aucune
    std::uint32_t inscriptionSeed_ = 0;     // sa graine (épitaphe, signes)
    void learn(int entry);                  // entrée du codex apprise (avis si nouvelle)
    void openBook(const Lore::Book& book, int page);
    void readInscription();
    std::vector<int> talks_;         // par habitant : phrases déjà dites
    int villagerHere_ = -1;          // habitant à qui Interagir parlerait (-1 : aucun)
    int speaker_ = -1;               // habitant qui parle
    std::string speech_;
    float speechTime_ = 0.0f;        // s de bulle qu'il reste
    void talkTo(int villager);
    std::string rumor(const world::Villager& v, int count) const;
    void openTrade(int merchant);

    // Quêtes (core/quests) : Interagir près d'un marchand de métier ou d'un
    // garde ouvre une boîte de dialogue (Commerce ou Parler, Travail,
    // Remettre la lettre) ; offre, rappel, récompense ; journal (touche J) ;
    // objectifs marqués sur les cartes.
    QuestBook quests_;
    DialogBox dialog_;
    JournalScreen journal_;
    enum class Answer { Trade, Talk, Work, Deliver, Accept, Story, Page, Ferry, Sail, Forge, ForgePick, ForgeDo, Learn, Train, Bye };
    std::vector<Answer> answers_;     // action de chaque réponse de la boîte ouverte
    float dialogAge_ = 0.0f;          // s depuis qu'elle est ouverte (--train : elle se ferme seule)
    std::vector<int> sailTo_;         // passeur : quai (marchand) de chaque réponse Sail
    std::vector<int> forgeable_;      // forgeron : objet de chaque réponse ForgePick
    int forging_ = -1;                // objet dont il a dit le prix (ForgeDo)
    std::vector<int> toForge() const;   // ce que le joueur porte ou a dans son sac et qui peut être renforcé
    // Coups appris auprès des gardes, dans l'ordre, après assez de quêtes
    // finies : une entrée du codex chacun (que la sauvegarde garde déjà).
    struct Move {
        const char* id;
        const char* name;
        int quests;
    };
    static constexpr const char* kCharged = "coup_charge";
    static constexpr const char* kRiposteId = "riposte";
    static constexpr Move kMoves[] = {{kCharged, "le coup chargé", 3}, {kRiposteId, "la riposte", 6}};
    bool knows(const char* move) const;
    const Move* nextMove() const;   // nullptr : il les connaît tous
    void learnMove();
    // Exercice de combat : proposé avec le premier chapitre, puis chez tout
    // garde. Un squelette se relève à côté du joueur ; une leçon (boîte de
    // dialogue) par étape, puis ce qu'il faut réussir. Il frappe pour de bon,
    // mais ne tue pas. L'heure attend. Exercice fini : une entrée du codex.
    enum Drill { kRiseDrill = -1, kStrikeDrill, kBlockDrill, kDodgeDrill, kHealDrill, kFinishDrill, kDrillsDone };
    static constexpr int kDrillTimes[] = {3, 2, 1, 1, 1000};   // réussites demandées (la dernière : l'achever)
    static constexpr const char* kTrained = "entrainement";
    int trainee_ = -1;             // son numéro d'ennemi (-1 : pas d'exercice)
    int drill_ = kRiseDrill;
    int drillCount_ = 0;           // réussites de cette étape
    float drillPause_ = 0.0f;      // s depuis que l'étape est réussie
    std::pair<int, int> trainer_{-1, -1};   // marchand, habitant qui fait la leçon
    void startTraining();
    void updateTraining(float dt);
    void drillLesson();            // la leçon de l'étape en cours
    void drilled(Drill d) { drillCount_ += trainee_ >= 0 && drill_ == d ? 1 : 0; }
    void dismissSummoned();        // fin de l'exercice, d'une épreuve : ceux qui se sont relevés disparaissent
    void forgeTalk();
    void forgePrice(int item);
    void forge(int item);
    int talkMerchant_ = -1, talkVillager_ = -1;   // à qui l'on parle
    Quest offered_;                   // travail proposé (Accepter)
    QuestWorld questWorld() const;
    QuestGiver giverOf(int merchant, int villager) const;
    void openTalk(int merchant, int villager);
    void say(const std::string& text, std::vector<std::pair<std::string, Answer>> answers);   // boîte au nom de celui à qui l'on parle
    void answer(int choice);
    void work();
    void storyTalk();                 // chapitre de l'histoire : offre, rappel ou fin
    // Passeur : les quais les plus proches sur une autre terre, avec leur
    // prix ; sail : y aller (or payé, cheval compris).
    void ferryTalk();
    void sail(int merchant);
    void storyNextAfter(const std::string& text);   // paroles de fin ; « Suite » si le chapitre suivant est chez lui
    void reward(int quest);           // or et objet promis, quête terminée
    void questKill(int enemy);        // cet ennemi vient de mourir
    void announceReady(const std::vector<int>& filled);   // avis « Objectif rempli »
    int chiefOf(int camp) const;      // chef d'un camp (prime) : le premier de ses ennemis
    void markChief(const Quest& q, bool on);
    static std::uint32_t questChestId(const Quest& q);
    void placeQuestChest(const Quest& q, Vector2 near);   // coffre de l'objet à rapporter, près de ce point
    // Objet à rapporter : son coffre est posé, ou l'épreuve de l'éclat (Trial)
    // attend le joueur. Rien n'en est sauvegardé : au chargement elle reprend du
    // début, sauf si l'éclat est déjà dans un sac au sol, ou sur le joueur.
    void beginFetch(Quest& q);
    void endFetch(const Quest& q);          // abandonnée : coffre, porteur, sac, assaillants
    Vector2 trialAt_{};                     // le lieu de l'épreuve
    float trialTime_ = 0.0f;                // s depuis son début (siège : depuis que plus personne n'est debout)
    float trialRing_ = 0.0f;                // s avant que l'éclat caché sonne de nouveau
    Quest* trialQuest();                    // l'épreuve du chapitre en cours (nullptr : aucune, ou éclat déjà pris)
    void updateTrial(float dt);
    void startTrial(Quest& q);              // l'avis, et l'éclat qui sonne
    void ringShard(float x, float z);
    bool sealed(const world::Pickup& p);    // coffre d'une épreuve pas encore surmontée
    void summonAround(world::EnemyKind kind, int count, Vector2 at, float radius);
    void takeQuestItem(const Quest& q);   // quête sans suite : la lettre ou l'objet trouvé est rendu
    void abandonQuest(int index);
    // Cinématiques (assets/data/scenes.ini) : demandées par un chapitre
    // de l'histoire (story.ini scene_start, scene_done), jouées dès que la
    // boîte de dialogue se ferme. Le jeu est en pause, le monde vit autour
    // de la caméra ; Échap passe la scène.
    Cinema cinema_;
    std::string sceneQueued_;
    Vector2 sceneFrom_{};             // point visé au début du plan (x, z)
    float sceneZoom_ = 19.0f;         // recul de la caméra avant la scène
    void startScene(const std::string& id);
    void updateScene(float dt);
    void endScene();
    void returnToTitle();   // après la cinématique de l'aube
    void openJournal();
    std::vector<Vector2> questMarks() const;   // objectifs (x, z) pour les cartes
    // Quête suivie : celle choisie dans le journal, sinon l'histoire, sinon la
    // première. -1 : aucune, ou le prochain donneur de l'histoire.
    int followed() const;
    void followQuest(int index);   // ligne du journal
    struct Goal {
        std::string objective;     // « Parler au prêtre de Bolceston. » (vide : rien à faire)
        std::string where;         // pas de lieu (récolte) : où en trouver
        Vector2 at{};
        bool marked = false;       // a un lieu : `at`
        int ferry = -1, quay = -1; // outre-mer : le passeur à voir d'abord, et le quai où aller
    };
    Goal goal_;                    // de la quête suivie, remis à jour à chaque image (updateRoute)
    Goal currentGoal() const;
    std::string goalWhere() const;               // « À 3,5 km de route, au nord », passeur compris
    std::string whereFrom(Vector2 goal) const;   // « À 1,5 km au nord-est »
    bool toSee(std::uint32_t seed) const;        // une quête demande de voir ce marchand, ou ce garde
    void drawQuestMarks() const;                 // losange au-dessus de leur tête

    // Inventaire : objets (assets/data/items.ini), sac et équipement, écran
    // (touche I) ; le chevalier y est dessiné en symboles (passe à part).
    ItemCatalog items_;
    Inventory inventory_;
    InventoryScreen inventoryScreen_;
    render::AsciiPass inventoryPass_;
    void openInventory();

    // Interface de jeu : vie, mana, endurance, raccourcis, lieu, météo.
    Vitals vitals_;
    void applyGains();               // maxima d'après les chapitres finis (QuestBook::gains)
    float bellMana() const;          // cloche à main : mana d'un coup, portée (m)
    float bellRange() const;
    Hud hud_;
    int currentPlace_ = -1;          // lieu où l'on est (nom affiché à l'entrée)
    void updateVitals(const world::MoveIntent& intent, float dt);

    // Combat : coup du joueur (touche Attaquer), zone touchée quand il porte.
    struct MeleeReach {
        float x = 0.0f, z = 0.0f, facing = 0.0f;
        float radius = 1.9f;        // m depuis le joueur
        float halfAngle = 1.0f;     // rad de part et d'autre du regard
        int damage = 2;
        bool armed = false;         // une arme en main, sinon le poing
        // Une cible (cercle au sol) est-elle dans l'arc ?
        bool touches(float px, float pz, float bodyRadius) const;
    };
    void startAttack();
    bool onFoot() const;     // à pied, au sol, pas en pleine esquive
    bool canFight() const;   // ... ni essoufflé
    // Ennemi debout le plus proche, à moins de `range` m (nullptr : aucun) ;
    // striking : d'abord celui qui va frapper le premier.
    const world::Enemy* nearestEnemy(float range, bool striking = false) const;
    // Esquive (touche Esquiver) : élan dans la direction de marche (en arrière
    // sans direction), sans être touché pendant l'essentiel du geste.
    void startDodge(const world::MoveIntent& intent);
    // Bouclier levé (touche Parer tenue) : les coups de face coûtent de
    // l'endurance au lieu de la vie ; levé juste à temps, il sonne l'ennemi.
    bool guarding_ = false;
    bool parryReady_ = false;      // levé après un temps de repos : la parade peut sonner
    float guardTime_ = 10.0f;      // s depuis que le bouclier est levé (ou baissé)
    float riposteTime_ = 0.0f;     // s qu'il reste pour riposter
    void updateGuard(world::MoveIntent& intent, bool allowed, float dt);
    bool blockStrike(const world::EnemyStrike& strike);   // vrai : arrêté
    // Cloche à main (touche Sonner) : pour de la mana, elle recouche les morts
    // les plus faibles autour de soi et sonne les autres. Son onde part de
    // bellAt_ à bellTime_ = 0 ; bellHeard_ : les morts qui l'entendront
    // (numéro, s après le départ).
    float bellTime_ = 1e9f;
    Vector2 bellAt_{0.0f, 0.0f};
    std::vector<std::pair<int, float>> bellHeard_;
    void ringHandBell();
    void updateHandBell(float dt);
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
    float lastCry_ = -100.0f;        // instant du dernier cri de douleur
    int blows_ = 0;                  // coups portés (un sur trois : un souffle d'effort)
    void updatePoison(float dt);
    void killPlayer();
    void respawnPlayer();
    bool inDanger() const;           // combat en cours ou vie basse : pas de sauvegarde automatique
    // Un ennemi (undead : un mort) poursuit, frappe ou est sonné à moins de `within` m (musique de combat).
    bool enemyFighting(float within = 30.0f, bool undead = false) const;
    void useQuickSlots();
    void updatePlace();
    std::string interactHint() const;
    // Premières touches d'une partie neuve, montrées une par une à la place de
    // l'indication ; chacune disparaît dès qu'on s'en est servi (pas sauvegardé).
    enum Lesson : unsigned {
        kWalk = 1, kTalk = 2, kJournal = 4, kMap = 8, kRun = 16, kGuide = 32, kDodge = 64, kBlock = 128, kBell = 256, kCharge = 512, kRiposte = 1024,
        kAttack = 2048, kHeal = 4096, kBreath = 8192, kAllLessons = 16383,
        kFightLessons = kDodge | kBlock | kAttack | kHeal | kBreath   // celles de l'exercice de combat
    };
    unsigned lessons_ = 0;   // celles qui restent
    std::string lessonHint() const;
    std::string combatHint() const;   // celles du combat, pendant un combat (ou l'étape de l'exercice)
    std::string keysOf(Action a) const;   // « O / Clic gauche »
    int healingSlot() const;   // premier raccourci (0 à 3) dont l'objet soigne ; -1 : aucun
    void drawGameHud();
    void loadEquipmentModels(const std::string& folder);   // pièces d'armure, armes (items.ini)
    void applyEquipment();   // pièces du chevalier et objets en main selon ce qui est porté
    void drawInventoryCharacter();
    void updateRiding(const world::MoveIntent& intent, float dt);
    Vector3 footing(float x, float z) const;   // debout là : sur le sol, ou sur le tablier d'un pont
    Vector3 horseFeet(const world::Horse& h) const;
    void drawAnimal(ShownAnimal a, Vector3 feet, Vector3 view, float clipBelow);   // sa pose et sa robe
    // Robe de cette bête ([coat.<animal>.*]) ; biome < 0 : tous les pays.
    const render::Coat* coatOf(const char* animal, std::uint32_t seed, int biome) const;
    void advanceGaits(float dt);   // foulées des bêtes et des gens affichés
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
    int lastSave_ = -1;            // emplacement écrit ou chargé en dernier dans cette partie : on y revient en mourant (-1 : aucun)

    // Traînée : positions récentes du joueur, de la plus récente (0) à la
    // plus ancienne ; un chemin le long duquel l'herbe reste écartée un
    // moment puis se redresse.
    struct TrailPoint {
        float x = 0.0f, z = 0.0f;
        float time = -1000.0f;   // instant de passage (s) ; très ancien = inactif
        float strength = 0.0f;   // force au moment du passage
        float radius = 0.5f;     // m
    };
    std::array<TrailPoint, render::GlyphRenderer::kMaxPushers - 1> trail_{};
    void updateGrassPushers();

    // Anneaux dans l'eau autour du joueur.
    int ringHead_ = 0;
    float ringTimer_ = 0.0f;
    float strokeSide_ = 1.0f;   // nage : côté du prochain remous (bras gauche / droit)
    bool wasInWater_ = false;
    void updateWaterRings(float dt);
    void addWaterRing(float x, float z, float birth, float strength);
    void updateWake(float x, float z, float speed);   // sillage : chemin (water_.wake)
};

}  // namespace core
