#pragma once

#include "world/places.h"
#include "world/props.h"

#include <cstdint>
#include <vector>

namespace world {

class Island;
class PropGrid;

// Habitants des lieux : ils flânent autour de la place (d'un point libre à un
// autre, avec des pauses), se tournent vers le joueur quand il est tout
// près ; les gardes font une ronde entre deux points. Posés au chargement
// (même tirage à chaque fois), pas sauvegardés. Seuls ceux proches du
// joueur vivent.
enum class VillagerRole { Townsfolk, Guard, Traveler };

struct Villager {
    VillagerRole role = VillagerRole::Townsfolk;
    int place = -1;                        // lieu (index dans la liste des lieux)
    int look = 0;                          // apparence (modèle)
    float x = 0.0f, z = 0.0f, heading = 0.0f, speed = 0.0f;
    float homeX = 0.0f, homeZ = 0.0f, roam = 10.0f;   // m : il reste dans ce rayon
    float targetX = 0.0f, targetZ = 0.0f;
    float nearest = 1e9f, vain = 0.0f;     // m : au plus près de ce but ; s de marche depuis, sans mieux
    float timer = 0.0f;                    // s de pause qu'il reste (0 : il marche)
    float idleTime = 0.0f;                 // s dans l'animation de repos
    float stride = 0.0f;                   // m parcourus (pas entendus)
    float gait = 0.0f;                     // cycles de foulée de l'animation (App::advanceGaits)
    float walkSpeed = 1.1f;                // m/s
    bool patrolOut = true;                 // garde : vers le 2e point de sa ronde
    bool fleeing = false;                  // un ennemi est près : il court vers le centre du lieu
    int foe = -1;                          // garde : l'ennemi qu'il combat (-1 : aucun)
    float swing = -1.0f;                   // garde : s depuis le début de son coup (< 0 : pas de coup)
    float cooldown = 0.0f;                 // garde : s avant le prochain coup
    std::uint32_t seed = 0;
    // Voyageur des routes : sa route (RoadNetwork::routes, -1 : aucune), le
    // point visé et son sens (+1, -1).
    int route = -1, routeAt = 0, routeDir = 1;
    bool pedlar = false;   // colporteur (App::placeMerchants) : un marchand le suit, mains vides
};

// Ennemi debout près d'un lieu (position, numéro dans la liste des ennemis).
struct Threat {
    float x = 0.0f, z = 0.0f;
    int enemy = -1;
};
// Coup d'un garde qui porte, à appliquer à l'ennemi.
struct GuardStrike {
    int enemy = -1;
    int damage = 0;
    float fromX = 0.0f, fromZ = 0.0f;
};

class Villagers {
public:
    static constexpr float kRadius = 0.35f;   // m : emprise au sol
    static constexpr float kGuardSight = 20.0f;   // m : un garde voit un ennemi et le combat
    static constexpr float kGuardLeash = 35.0f;   // m : ... sans s'éloigner plus de son poste
    static constexpr float kFleeSight = 15.0f;    // m : un habitant voit un ennemi et s'enfuit
    static constexpr float kSwingTime = 0.9f;     // s : coup d'un garde (il porte à mi-geste)
    static constexpr int kGuardDamage = 9;

    // Habitants : selon la taille de la ville (towns.ini : habitants,
    // gardes ; une capitale a au moins 2 gardes), maison de marchands 3,
    // auberge hors des villes 2 ou 3 voyageurs ; sur les routes et chemins,
    // roadTravelers ([towns] road_travelers) voyageurs par km, qui vont d'un bout à l'autre de
    // leur route. `looks` : apparences des habitants et voyageurs (les gardes
    // ont la leur : 0).
    void place(const Island& island, const PropGrid* props, const std::vector<Place>& places, const PropSettings& settings, int looks,
               float roadTravelers);
    // Vie de ceux à moins de `radius` m du joueur. `threats` : ennemis
    // debout ; les gardes les combattent (coups dans `strikes`), les autres
    // s'enfuient vers le centre du lieu.
    void update(float dt, const Island& island, const PropGrid* props, float playerX, float playerZ, float radius,
                const std::vector<Threat>& threats, std::vector<GuardStrike>& strikes);

    std::vector<Villager>& all() { return villagers_; }
    const std::vector<Villager>& all() const { return villagers_; }

private:
    void pickTarget(Villager& v, const Island& island, const PropGrid* props);
    std::vector<Villager> villagers_;
    std::uint32_t random_ = 0x2545F491U;
};

// Place où un personnage peut se tenir : terre ferme, pente douce, ni maison,
// ni tronc, ni rocher à moins de `clear` m.
bool clearSpot(const Island& island, const PropGrid* props, float x, float z, float clear);

}  // namespace world
