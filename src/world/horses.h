#pragma once

#include "world/player.h"

#include <cstdint>
#include <vector>

namespace world {

class Island;
class PropGrid;

// Réglages des chevaux ([horses] de materials.ini).
struct HorseSettings {
    float herdsPerKm2 = 5.0f;     // troupeaux par km² de prairie ou de savane
    float clearingHerds = 0.5f;   // ... part de cette densité dans les clairières des forêts tempérées et de la taïga
    int herdMin = 2, herdMax = 5; // chevaux par troupeau
    float walkSpeed = 1.6f;       // m/s
    float trotSpeed = 4.5f;       // m/s, monté sans la touche de course
    float gallopSpeed = 9.5f;     // m/s, monté avec la touche de course
    float fleeDistance = 14.0f;   // m : un cheval sauvage s'enfuit si l'on arrive en courant
    float startleDistance = 1.8f; // m : ... ou si l'on surgit tout près
};

// Cheval : position, cap (0 = vers +z), vitesse ; sauvage (en troupeau) ou
// apprivoisé (il vient quand on l'appelle).
struct Horse {
    enum class Mode { Graze, Rest, Walk, Flee, Come, Ridden };
    float x = 0.0f, z = 0.0f, heading = 0.0f;
    float speed = 0.0f;
    float targetX = 0.0f, targetZ = 0.0f;
    float timer = 0.0f;           // s avant de changer d'occupation
    float restTime = 0.0f;        // s dans l'animation de repos
    float stride = 0.0f;          // m parcourus (cycle de foulée de l'animation)
    int herd = 0;
    int coat = 0;                 // robe : 0 bai, 1 blanc
    bool tamed = false;
    bool beingTamed = false;      // le joueur l'apprivoise : il reste calme, ne fuit pas
    Mode mode = Mode::Graze;
    std::uint32_t seed = 0;
};

class HorseHerds {
public:
    // Troupeaux posés au hasard dans les prairies et les savanes, et dans les
    // clairières (hors forêt, orest) des forêts tempérées et de la taïga ;
    // terre en pente douce, loin de l'eau. Chacun autour d'un centre où il
    // revient brouter. Toute la carte est remplie d'un coup (pas par zones) ;
    // seuls les chevaux proches du joueur vivent et sont dessinés.
    void place(const Island& island, const PropGrid* forest, const HorseSettings& settings);
    void clear() { horses_.clear(); herdCenters_.clear(); }

    std::vector<Horse>& horses() { return horses_; }
    const std::vector<Horse>& horses() const { return horses_; }
    const HorseSettings& settings() const { return settings_; }

    // Vie des chevaux proches du joueur (à moins de `radius` m) : brouter,
    // se reposer, marcher dans le pré, fuir le joueur qui court ou surgit ;
    // un cheval appelé vient vers lui. `ridden` : celui qu'on monte (mené
    // à part). props : rochers, troncs, maisons, qu'ils contournent (nullptr :
    // aucun).
    void update(float dt, const Island& island, const PropGrid* props, float playerX, float playerZ, float playerSpeed,
                int ridden, float radius);
    // Cheval monté : l'intention (direction à l'écran, course) le fait tourner
    // et avancer au pas, au trot ou au galop ; il reste sur la terre (ou dans
    // l'eau où l'on a pied) et bute sur les rochers, troncs et maisons.
    void ride(int index, const MoveIntent& intent, float dt, const Island& island, const PropGrid* props, float wadeDistance);
    // Cheval le plus proche à moins de maxDistance (m), ou -1.
    int nearest(float x, float z, float maxDistance) const;
    // Appel : le cheval apprivoisé `index` vient vers le joueur (de loin, il
    // arrive d'abord hors de vue).
    void call(int index, float playerX, float playerZ, const Island& island);

private:
    bool walkable(const Island& island, float x, float z, float wade) const;
    // Avance selon cap et vitesse ; renvoie vrai s'il a buté sur un objet.
    bool move(Horse& h, float dt, const Island& island, const PropGrid* props, float wade);

    std::vector<Horse> horses_;
    std::vector<float> herdCenters_;   // x, z par troupeau
    HorseSettings settings_;
};

}  // namespace world
