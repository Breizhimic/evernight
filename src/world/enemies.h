#pragma once

#include "world/places.h"

#include <cstdint>
#include <string>
#include <vector>

namespace world {

class Island;
class PropGrid;

// Réglages des ennemis ([enemies] de materials.ini).
struct EnemySettings {
    bool enabled = true;
    float campsPerKm2 = 1.5f;      // groupes par km² (hors lieux, terre ferme)
    int groupMin = 1, groupMax = 3;
    float placeDistance = 350.0f;  // m : jamais plus près d'un lieu (ville, fort...)
    float sightDistance = 14.0f;   // m : voit le joueur et le poursuit
    float leashDistance = 40.0f;   // m : au-delà de son camp, il y retourne
    float walkSpeed = 1.2f;        // m/s
    float runSpeed = 3.4f;         // m/s (le joueur court à 5)
    float respawnTime = 240.0f;    // s : un mort revient à son camp (joueur loin)
    float selfLight = 0.0f;        // lumière propre des ennemis (lisibles la nuit) : 0 = aucune
    // Squelettes, pour ne pas les confondre avec les vivants : lumière propre,
    // dos voûté (degrés), pas saccadés (poses par cycle de marche, 0 = fluide),
    // couleur des yeux qui brillent (0..255, noir = éteints).
    float undeadLight = 0.0f;
    float undeadEyes[3] = {0.0f, 0.0f, 0.0f};
    float undeadHunch = 0.0f;
    int undeadSteps = 0;
    // Fidèles de l'Oracle (docs/lore.md) : un camp de cultSize à côté de
    // chacun de ces lieux (noms d'Azgaar).
    std::vector<std::string> cultPlaces;
    int cultSize = 4;
    float roadPatrols = 0.2f;   // patrouilles de fidèles par km de route et de chemin...
    float duskPatrols = 0.2f;   // ... plus celles-ci, seulement au crépuscule
    int patrolSize = 3;
    int attackers = 2;   // combien se battent à la fois ; les autres tournent autour du joueur
    float beastsPerKm2 = 1.5f;   // sangliers, ours et panthères : tirages par km² (hors de leurs pays : personne)
    float cultLight = 0.0f;   // leur lumière propre (lisibles la nuit)
    float cultTint[3] = {120.0f, 80.0f, 130.0f};   // teinte de leurs habits (0..255, blanc : celle du modèle)
};

// Sortes d'ennemis : squelettes (KayKit Skeletons), fidèles de l'Oracle
// (KayKit Adventurers), puis bêtes (Quaternius ; les trois dernières en sont
// tirées par tools/beasts.py).
enum class EnemyKind { Minion, Warrior, Rogue, Cultist, Wolf, Spider, Boar, Bear, Panther, Count };
constexpr int kEnemyKinds = static_cast<int>(EnemyKind::Count);
constexpr int kSkeletonKinds = 3;   // les premières sortes : des squelettes (des morts : les cloches les couchent)
constexpr int kHumanoidKinds = 4;   // squelettes et fidèles : modèle humanoïde ; ensuite, les bêtes
inline bool isUndead(EnemyKind kind) { return static_cast<int>(kind) < kSkeletonKinds; }
inline bool isBeast(EnemyKind kind) { return static_cast<int>(kind) >= kHumanoidKinds; }
// Sortes de camps (EnemyCamp::group) : leurs noms dans quests.ini, story.ini
// et npcs.ini. Une patrouille (de fidèles) n'est ni une quête ni une rumeur.
enum CampGroup { kSkeletonCamp, kWolfCamp, kSpiderCamp, kCultCamp, kPatrolCamp, kBoarCamp, kBearCamp, kPantherCamp, kCampGroups };
constexpr const char* kCampNames[kCampGroups] = {"skeleton", "wolf", "spider", "cult", "patrol", "boar", "bear", "panther"};
struct EnemyKindInfo {
    const char* name;
    const char* key;   // sa table de butin (items.ini, [loot]) et ses robes (materials.ini, [coat.<key>.*])
    int health;
    int damage;
    float reach;       // m : distance d'attaque (du centre au joueur)
    float speed;       // facteur de vitesse (course : runSpeed x speed)
    float radius;      // m : emprise au sol
    float attackTime;  // s : durée du geste d'un coup, sans l'élan retenu (il porte à mi-geste)
    float windup;      // s : du début de l'élan au moment où le coup porte (le temps de réagir)
    float height;      // m : haut du corps (barre de vie)
    float sight;       // facteur de la distance de vue (sight_distance x sight)
    bool venom;        // morsure venimeuse (araignée)
};

// Ennemi : position, cap (0 = vers +z), vitesse le long du cap.
// Flee : loup qui s'enfuit (blessé, meute décimée), ou porteur d'un éclat ; Leap : araignée ou
// panthère qui bondit ; Charge : sanglier qui gratte le sol, puis fonce ;
// Evade : vagabond qui saute en arrière ; Cast : chef qui prépare son coup à
// lui ; Rise : mort relevé là où il était tombé.
struct Enemy {
    enum class Mode { Idle, Wander, Chase, Attack, Hurt, Dead, Return, Flee, Leap, Charge, Evade, Cast, Rise };
    // Coup propre aux chefs de l'histoire (story.ini, move). Knell : une onde
    // part du Sonneur et relève ses morts ; Sermon : des cercles de feu sous
    // les pieds du joueur ; Voice : tour à tour des ondes et des cercles.
    enum class Move { None, Knell, Sermon, Voice };
    EnemyKind kind = EnemyKind::Minion;
    int camp = -1;             // son groupe (meute)
    Mode mode = Mode::Idle;
    float x = 0.0f, z = 0.0f, heading = 0.0f, speed = 0.0f;
    float homeX = 0.0f, homeZ = 0.0f;       // son camp
    float targetX = 0.0f, targetZ = 0.0f;
    float timer = 0.0f;        // s avant de changer d'occupation (repos, errance) ; charge : avant le choc
    float stateTime = 0.0f;    // s dans le mode en cours (attaque, coup reçu, mort)
    float cooldown = 0.0f;     // s avant la prochaine attaque
    float idleTime = 0.0f;     // s dans l'animation de repos
    float stride = 0.0f;       // m parcourus (pas entendus)
    float gait = 0.0f;         // cycles de foulée de l'animation (App::advanceGaits)
    float lastHit = -100.0f;   // instant (s de jeu) du dernier coup reçu (barre de vie)
    float stun = 0.0f;         // s : encore sonné par une parade juste à temps
    float flinchRest = 0.0f;   // s : un coup reçu ne l'interrompt plus avant ce temps
    bool front = false;        // c'est son tour de se battre (EnemySettings::attackers)
    float guard = 0.0f;        // guerrier : bouclier levé (0..1)
    int blocked = 0;           // guerrier : coups arrêtés depuis que sa garde a cédé
    float evadeRest = 0.0f;    // vagabond : s avant de pouvoir esquiver
    Move move = Move::None;
    float castRest = 0.0f;     // s avant son prochain coup de chef
    int casts = 0;
    bool raised = false;       // relevé par le Sonneur : pas de second butin
    int health = 1, healthMax = 1;
    bool chief = false;        // chef de camp mis à prix (quête) : plus de vie, coups plus forts
    bool carrier = false;      // porte l'objet d'une épreuve (App::beginFetch) ; s'il n'est pas chef, il fuit le joueur
    bool struck = false;       // le coup de cette attaque est déjà parti
    bool laid = false;         // couché par une cloche : ne revient plus à son camp
    std::uint32_t seed = 0;
    bool alive() const { return mode != Mode::Dead; }
    // Aux prises avec le joueur.
    bool fighting() const {
        return mode == Mode::Chase || mode == Mode::Attack || mode == Mode::Hurt || mode == Mode::Leap || mode == Mode::Charge ||
               mode == Mode::Evade || mode == Mode::Cast || mode == Mode::Rise;
    }
};

// Coup porté au joueur par un ennemi pendant cette mise à jour.
struct EnemyStrike {
    int enemy = -1;
    int damage = 0;
    float fromX = 0.0f, fromZ = 0.0f;
    bool venom = false;        // empoisonne (araignée)
    bool wide = false;         // onde ou cercle d'un chef : le bouclier n'y fait rien
};

// Onde d'un chef : un anneau qui s'élargit et frappe une fois, au passage.
struct Shock {
    int from = -1;             // son chef
    float x = 0.0f, z = 0.0f, radius = 0.0f;
    bool passed = false;       // elle a atteint le joueur (touché ou non)
};

// Cercle de feu d'un chef : il éclate au bout de `left` s (négatif : s depuis).
struct Omen {
    int from = -1;
    float x = 0.0f, z = 0.0f, left = 0.0f;
};

// Camp : son centre, qui y vit (CampGroup), sa graine (la case de sa grille : la même à chaque
// chargement) et une place libre près du centre (hors des troncs, rochers,
// maisons) pour un coffre. Patrouille : son centre va et vient sur la route
// `route` (RoadNetwork::routes), entre ses points lo et hi ; at : où il en est
// (numéro de point, fractionnaire), dir : son sens (+1, -1).
struct EnemyCamp {
    float x = 0.0f, z = 0.0f;
    int group = kSkeletonCamp;
    std::uint32_t seed = 0;
    float chestX = 0.0f, chestZ = 0.0f;
    int route = -1, lo = 0, hi = 0;
    float at = 0.0f, dir = 1.0f;
    bool dusk = false;         // patrouille du crépuscule : absente le reste du temps
};

class EnemyCamps {
public:
    static constexpr float kHurtTime = 0.45f;        // s : sonné après un coup reçu
    static constexpr float kDeathTime = 1.1f;        // s : chute
    static constexpr float kCorpseTime = 6.0f;       // s : le corps reste, puis disparaît
    static constexpr float kSinkTime = 2.5f;         // s : ... en s'enfonçant dans le sol (fin du temps ci-dessus)
    static constexpr float kFleeTime = 6.0f;         // s : un loup s'enfuit, puis rentre au camp
    static constexpr float kLostDistance = 45.0f;    // m : ... le porteur d'un éclat, une fois le joueur à cette distance
    static constexpr float kWinded = 4.0f;           // s : ce porteur court à toute allure, puis s'essouffle
    static constexpr float kLeapTime = 0.55f;        // s : bond d'une araignée, d'une panthère
    static constexpr float kChargeWarn = 0.75f, kChargeRun = 1.2f;   // s : le sanglier gratte le sol, puis fonce
    static constexpr float kChargeSpeed = 8.0f;      // m/s (le joueur court à 5) : il faut s'écarter
    static constexpr float kChargeMin = 3.5f, kChargeMax = 9.0f;     // m : distance d'où il charge
    static constexpr float kCrashStun = 1.8f;        // s : assommé contre un arbre ou un rocher
    static constexpr float kEvadeTime = 0.35f;       // s : saut en arrière d'un vagabond
    static constexpr float kCastTime = 1.1f;         // s : un chef lève les bras avant son coup
    static constexpr float kShockSpeed = 7.0f, kShockRange = 10.0f;   // m/s, m : son onde
    static constexpr float kOmenTime = 0.9f, kOmenGlow = 0.3f;        // s : cercle de feu avant d'éclater, éclat
    static constexpr float kOmenRadius = 1.6f;       // m
    static constexpr float kLeapMin = 2.4f, kLeapMax = 4.8f;   // m : distance d'où elle bondit

    static const EnemyKindInfo& info(EnemyKind kind);
    // Coup annoncé : s avant qu'il porte (coup, bond ou charge) ; négatif : aucun en vue.
    static float strikeIn(const Enemy& e);
    // Où en est le geste du coup (0..1, 0,5 : il porte) : l'arme se lève vite,
    // reste levée, puis s'abat.
    static float attackProgress(const Enemy& e);

    // Groupes posés au hasard sur la terre ferme, loin des lieux et des
    // routes, selon le pays : meutes de loups (prairies, forêts tempérées,
    // taïga, toundra), araignées (bois denses, marais), squelettes
    // ailleurs ; à part, sangliers (prairies, forêts, marais), ours (forêts
    // froides, toundra) et panthères (savane, jungles). Toute la carte d'un coup ; seuls ceux proches du joueur vivent.
    void place(const Island& island, const PropGrid* props, const std::vector<Place>& places, const EnemySettings& settings);

    // Vie des ennemis à moins de `radius` m du joueur. `targetable` : le
    // joueur peut être poursuivi (à pied ou à cheval ; pas dans l'eau ni en
    // barque). Coups portés au joueur : ajoutés à `strikes`.
    void update(float dt, const Island& island, const PropGrid* props, float playerX, float playerZ, bool targetable,
                float radius, std::vector<EnemyStrike>& strikes);
    // Le joueur roule en (x, z) : les ondes toutes proches lui passent dessus sans
    // le toucher, même s'il roule dans leur sens (elles le rattraperaient après).
    void slip(float x, float z);
    // Le joueur lance un coup, tourné vers `facing` : un vagabond devant lui peut sauter en arrière.
    void swing(float x, float z, float facing);
    // Coup venu de (fromX, fromZ) arrêté par le bouclier d'un guerrier de face ;
    // au troisième, sa garde cède : il reste sonné.
    bool wards(int index, float fromX, float fromZ, bool heavy = false);   // heavy : coup chargé, il passe et ouvre la garde
    // Coup du joueur : l'ennemi sursaute (pas à chaque coup : flinchRest) ; renvoie vrai s'il meurt.
    bool hurt(int index, int damage, float fromX, float fromZ, float time);
    // Coup paré juste à temps : repoussé et sonné `seconds` s, sans dégâts.
    void stagger(int index, float seconds);
    // Cloche (docs/lore.md) : le mort se couche (s'il était debout, il tombe,
    // sans butin) et ne revient plus à son camp tant que `laid` reste vrai.
    // Renvoie vrai s'il était debout.
    bool layDown(int index);
    // Un mort (pas couché par une cloche) se relève à son camp ; renvoie vrai s'il l'a fait.
    bool rise(int index);
    // Un mort se relève là où il est tombé, à mi-vie et sans second butin.
    void raise(int index);
    // Exercice de combat, épreuves : un ennemi sans camp ni butin se relève en
    // (x, z), tourné vers (toX, toZ) ; renvoie son numéro, le dernier. Il ne
    // revient jamais ; dismiss enlève tous ceux qui sont venus ainsi.
    int summon(EnemyKind kind, float x, float z, float toX, float toZ);
    void dismiss();
    // Crépuscule loin des cloches : les squelettes debout voient et poursuivent
    // `factor` fois plus loin (1 : comme d'habitude).
    void setRestless(float factor) { restless_ = factor; }
    // Crépuscule : les patrouilles du crépuscule sortent (et se retirent
    // ensuite, hors de vue).
    void setDusk(bool dusk) { dusk_ = dusk; }

    std::vector<Enemy>& enemies() { return enemies_; }
    const std::vector<Enemy>& enemies() const { return enemies_; }
    const EnemySettings& settings() const { return settings_; }
    const std::vector<Shock>& shocks() const { return shocks_; }
    const std::vector<Omen>& omens() const { return omens_; }
    const std::vector<EnemyCamp>& camps() const { return camps_; }
    int campSize(int camp) const { return camp >= 0 && static_cast<size_t>(camp) < campSize_.size() ? campSize_[static_cast<size_t>(camp)] : 0; }

private:
    bool walkable(const Island& island, float x, float z) const;
    void move(Enemy& e, float dt, const Island& island, const PropGrid* props, float towards);   // towards : cap du déplacement
    void takeTurns(float px, float pz);
    void cast(int index, float dt, float px, float pz);
    void updateShocks(float dt, float px, float pz, bool targetable, std::vector<EnemyStrike>& strikes);

    std::vector<Enemy> enemies_;
    std::vector<int> campSize_;   // membres de chaque groupe au départ
    std::vector<EnemyCamp> camps_;
    std::vector<Shock> shocks_;
    std::vector<Omen> omens_;
    EnemySettings settings_;
    float restless_ = 1.0f;
    bool dusk_ = false;
};

}  // namespace world
