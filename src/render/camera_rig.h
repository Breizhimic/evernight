#pragma once

#include <raylib.h>

namespace render {

// Caméra en perspective, inclinée vers le sol, qui regarde un point cible.
// Deux modes :
//  - suivi : la cible rejoint en douceur le personnage (avec un peu d'avance
//    dans le sens de la marche) ;
//  - libre : les touches de déplacement déplacent la cible.
// La molette règle la distance dans les deux modes.
class CameraRig {
public:
    // wheel : crans de molette ; move : direction voulue en mode libre
    // (x vers l'est, y vers le sud, -1..1), touches lues par l'appelant.
    void update(float dt, float wheel, Vector2 move);
    void followTarget(Vector3 position, Vector3 velocity, float dt);
    Camera3D camera() const;
    // Position qu'aurait la caméra avec l'angle de référence (40°) : sert au
    // brouillard, aux niveaux de détail et au fondu des brins, pour qu'ils ne
    // changent pas quand on resserre l'angle de vue.
    Vector3 referenceEye() const;
    // Hauteur de monde vue à l'écran au niveau de la cible (m) : sert de
    // zoom à la vue 2D (la molette agit dessus via la distance).
    float viewHeight() const;
    Vector3 target() const { return target_; }
    float distance() const { return distance_; }

    void setTarget(Vector3 target) { target_ = target; }
    void setDistance(float distance);

    bool follow = true;
    float pitchDegrees = 52.0f;     // inclinaison : 90 = vue de dessus
    // Angle de vue vertical. Petit = téléobjectif : la caméra recule pour
    // garder le même cadrage, la perspective s'aplatit (les objets gardent
    // presque la même taille de près comme de loin, les colonnes restent
    // droites) : l'image se lit comme une illustration plutôt qu'en 3D.
    float fovDegrees = 18.0f;
    static constexpr float kReferenceFov = 40.0f;
    float followRate = 6.0f;        // rapidité du suivi (1/s)
    float lookAhead = 0.25f;         // avance de la cible : vitesse x lookAhead (s)

private:
    Vector3 target_{0.0f, 0.0f, 0.0f};
    float distance_ = 6.0f;         // de la caméra à la cible (m)
};

}  // namespace render
