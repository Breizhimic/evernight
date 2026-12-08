#pragma once

#include "world/places.h"

#include <cstdint>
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
};

// Sortes d'ennemis : squelettes (KayKit Skeletons), puis bêtes (Quaternius).
enum class EnemyKind { Minion, Warrior, Rogue, Wolf, Spider, Count };
constexpr int kEnemyKinds = static_cast<int>(EnemyKind::Count);
constexpr int kSkeletonKinds = 3;   // les premières sortes : des squelettes (modèle humanoïde)
inline bool isBeast(EnemyKind kind) { return static_cast<int>(kind) >= kSkeletonKinds; }
struct EnemyKindInfo {
    const char* name;
    int health;
    int damage;
    float reach;       // m : distance d'attaque (du centre au joueur)
    float speed;       // facteur de vitesse (course : runSpeed x speed)
    float radius;      // m : emprise au sol
    float attackTime;  // s : durée d'un coup (il porte à mi-geste)
    float height;      // m : haut du corps (barre de vie)
    float sight;       // facteur de la distance de vue (sight_distance x sight)
    bool venom;        // morsure venimeuse (araignée)
};

// Ennemi : position, cap (0 = vers +z), vitesse le long du cap.
// Flee : loup qui s'enfuit (blessé, meute décimée) ; Leap : araignée qui bondit.
struct Enemy {
    enum class Mode { Idle, Wander, Chase, Attack, Hurt, Dead, Return, Flee, Leap };
    EnemyKind kind = EnemyKind::Minion;
    int camp = -1;             // son groupe (meute)
    Mode mode = Mode::Idle;
    float x = 0.0f, z = 0.0f, heading = 0.0f, speed = 0.0f;
    float homeX = 0.0f, homeZ = 0.0f;       // son camp
    float targetX = 0.0f, targetZ = 0.0f;
    float timer = 0.0f;        // s avant de changer d'occupation (repos, errance)
    float stateTime = 0.0f;    // s dans le mode en cours (attaque, coup reçu, mort)
    float cooldown = 0.0f;     // s avant la prochaine attaque
    float idleTime = 0.0f;     // s dans l'animation de repos
    float stride = 0.0f;       // m parcourus (cycle de pas)
    float lastHit = -100.0f;   // instant (s de jeu) du dernier coup reçu (barre de vie)
    int health = 1, healthMax = 1;
    bool struck = false;       // le coup de cette attaque est déjà parti
    std::uint32_t seed = 0;
    bool alive() const { return mode != Mode::Dead; }
};

// Coup porté au joueur par un ennemi pendant cette mise à jour.
struct EnemyStrike {
    int enemy = -1;
    int damage = 0;
    float fromX = 0.0f, fromZ = 0.0f;
    bool venom = false;        // empoisonne (araignée)
};

// Camp : son centre, qui y vit (0 squelettes, 1 loups, 2 araignées), sa
// graine (la case de sa grille : la même à chaque chargement) et une place
// libre près du centre (hors des troncs, rochers, maisons) pour un coffre.
struct EnemyCamp {
    float x = 0.0f, z = 0.0f;
    int group = 0;
    std::uint32_t seed = 0;
    float chestX = 0.0f, chestZ = 0.0f;
};

class EnemyCamps {
public:
    static constexpr float kAttackHitAt = 0.5f;      // part du coup où il porte
    static constexpr float kHurtTime = 0.45f;        // s : sonné après un coup reçu
    static constexpr float kDeathTime = 1.1f;        // s : chute
    static constexpr float kCorpseTime = 6.0f;       // s : le corps reste, puis disparaît
    static constexpr float kSinkTime = 2.5f;         // s : ... en s'enfonçant dans le sol (fin du temps ci-dessus)
    static constexpr float kFleeTime = 6.0f;         // s : un loup s'enfuit, puis rentre au camp
    static constexpr float kLeapTime = 0.55f;        // s : bond d'une araignée
    static constexpr float kLeapMin = 2.4f, kLeapMax = 4.8f;   // m : distance d'où elle bondit

    static const EnemyKindInfo& info(EnemyKind kind);

    // Groupes posés au hasard sur la terre ferme, loin des lieux et des
    // routes, selon le pays : meutes de loups (prairies, forêts tempérées,
    // taïga, toundra), araignées (bois denses, marais), squelettes
    // ailleurs. Toute la carte d'un coup ; seuls ceux proches du joueur vivent.
    void place(const Island& island, const PropGrid* props, const std::vector<Place>& places, const EnemySettings& settings);
    void clear() { enemies_.clear(); }

    // Vie des ennemis à moins de `radius` m du joueur. `targetable` : le
    // joueur peut être poursuivi (à pied ou à cheval ; pas dans l'eau ni en
    // barque). Coups portés au joueur : ajoutés à `strikes`. time : s de jeu.
    void update(float dt, float time, const Island& island, const PropGrid* props, float playerX, float playerZ, bool targetable,
                float radius, std::vector<EnemyStrike>& strikes);
    // Coup du joueur : l'ennemi est sonné et repoussé ; renvoie vrai s'il meurt.
    bool hurt(int index, int damage, float fromX, float fromZ, float time);

    std::vector<Enemy>& enemies() { return enemies_; }
    const std::vector<Enemy>& enemies() const { return enemies_; }
    const EnemySettings& settings() const { return settings_; }
    const std::vector<EnemyCamp>& camps() const { return camps_; }

private:
    bool walkable(const Island& island, float x, float z) const;
    void move(Enemy& e, float dt, const Island& island, const PropGrid* props);

    std::vector<Enemy> enemies_;
    std::vector<int> campSize_;   // membres de chaque groupe au départ
    std::vector<EnemyCamp> camps_;
    EnemySettings settings_;
};

}  // namespace world
