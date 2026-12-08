#pragma once

#include <vector>

namespace world {

class Island;
class PropGrid;

// Direction voulue par le joueur (ou le pilote automatique), dans le plan du
// sol : x vers la droite, z vers la caméra. Longueur 0 à 1.
struct MoveIntent {
    float x = 0.0f;
    float z = 0.0f;
    bool run = false;
    bool jump = false;   // appui sur saut pendant cette image
};

// Ce qui s'est passé pendant la dernière mise à jour (pour les effets).
struct PlayerEvents {
    bool jumped = false;
    bool landed = false;
    float landingSpeed = 0.0f;   // m/s vers le bas au moment de l'atterrissage
};

// Personnage joueur : position, vitesse, orientation. Ne sait rien du rendu
// ni du clavier : il reçoit une intention et avance.
class Player {
public:
    static constexpr float kWalkSpeed = 2.2f;   // m/s
    static constexpr float kRunSpeed = 5.0f;    // m/s
    static constexpr float kRadius = 0.3f;      // m, pour rester hors de l'eau
    static constexpr float kJumpSpeed = 4.0f;   // m/s au décollage (~0,8 m de haut)
    static constexpr float kGravity = 10.0f;    // m/s²
    static constexpr float kSwimSpeed = 1.4f;       // m/s, brasse tranquille
    static constexpr float kSwimFastSpeed = 2.3f;   // m/s, crawl (touche de course)

    void spawn(float x, float z);
    // Porté par autre chose (assis dans une barque) : position, hauteur des
    // pieds, orientation et vitesse imposées ; ni saut ni nage.
    void carry(float x, float y, float z, float facing, float vx, float vz);
    // Poussé de côté (contre un ennemi) : seulement la position au sol.
    void nudge(float dx, float dz) {
        x_ += dx;
        z_ += dz;
    }
    // Tourné vers un ennemi en frappant (rad, 0 = vers +Z).
    void face(float angle) { facing_ = angle; }
    void update(const MoveIntent& intent, float dt, const Island& island, const PropGrid& props);

    float x() const { return x_; }
    float z() const { return z_; }
    float velocityX() const { return vx_; }
    float velocityZ() const { return vz_; }
    float speed() const;
    float facing() const { return facing_; }   // angle (rad) autour de la verticale ; 0 = vers +Z
    float y() const { return y_; }             // hauteur des pieds (m) ; négative dans l'eau
    float velocityY() const { return vy_; }
    bool airborne() const { return airborne_; }
    float airTime() const { return airTime_; }          // s depuis le décollage
    float timeSinceLanding() const { return landTime_; }   // s depuis le dernier atterrissage
    const PlayerEvents& events() const { return events_; }

    // Eau peu profonde : distance au-delà de la côte (m) où l'on peut encore
    // marcher, et enfoncement maximal (m) au bout de cette bande.
    float wadeDistance = 1.5f;
    float sinkMax = 0.35f;
    // Au-delà de la bande où l'on a pied : on nage, les pieds swimDepth (m)
    // sous la surface (épaules à fleur d'eau).
    float swimDepth = 0.62f;
    bool swimming() const { return swimming_; }
    // Distance (m) entre le joueur et la côte, côté mer (0 sur la terre ferme).
    float distanceIntoWater(const Island& island) const;
    // Enfoncement actuel (m) : 0 sur terre, sinkMax au bout de la bande praticable.
    float sink(const Island& island) const;

private:
    bool walkable(float x, float z, const Island& island) const;

    float groundHeight(float x, float z, const Island& island) const;

    float x_ = 0.0f, z_ = 0.0f;
    float vx_ = 0.0f, vz_ = 0.0f;
    float facing_ = 0.0f;
    float y_ = 0.0f, vy_ = 0.0f;
    bool airborne_ = false;
    bool swimming_ = false;
    float airTime_ = 0.0f;
    float landTime_ = 10.0f;
    PlayerEvents events_;
};

}  // namespace world
