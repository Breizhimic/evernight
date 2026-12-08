#pragma once

#include <raylib.h>

namespace render {

// Vue 2D du jeu, comme un RPG 2D vu de dessus.
//  - Le sol est vu exactement de dessus : la carte s'affiche telle quelle
//    (x vers la droite = est, z vers le bas de l'écran = sud), sans
//    perspective ni inclinaison.
//  - Ce qui a de la hauteur (brins d'herbe, flammes, pluie, pierres) est
//    dessiné vers le haut de l'écran : un point à la hauteur y monte de
//    heightScale * y. C'est la « vue de trois quarts » des jeux 2D.
//  - Ordre de dessin : plus un point est au sud, plus il est devant. Un
//    brin, un rocher ou le personnage plus bas sur l'écran cache ce qui est
//    derrière lui (tri par profondeur fait par le tampon de profondeur).
// Le tout est une seule matrice linéaire (projection parallèle oblique) :
// les shaders existants n'ont rien à changer.
class View2D {
public:
    // center : point de la carte au centre de l'écran (y = hauteur visée).
    // viewHeight : hauteur de carte visible à l'écran (m).
    void set(Vector3 center, float viewHeight, int screenWidth, int screenHeight);

    // Comme BeginMode3D() : matrices + test de profondeur. mirrored : monde
    // retourné sous le plan de l'eau (y -> 2 mirrorLevel - y) : chaque objet est dessiné
    // tête en bas sous sa base, comme son reflet (les faces s'inversent :
    // culling des faces avant).
    // depthBias (m) : tout est un peu repoussé vers le fond (sous-couche du
    // relief : les glyphes posés dessus passent devant).
    void begin(bool mirrored = false, float depthBias = 0.0f) const;
    void end() const;     // comme EndMode3D()

    Vector2 toScreen(Vector3 p) const;   // pixels, origine en haut à gauche
    float depthOf(Vector3 p) const;      // profondeur écrite pour ce point (0..1)
    float pixelsPerMeter() const { return ppm_; }
    float viewHeight() const { return viewHeight_; }
    Vector3 center() const { return center_; }

    // Caméras « classiques » pour le code qui en demande une :
    //  - cull : au-dessus du centre, regard vers le bas (choix des zones
    //    visibles ; distance au sol = lodDistance pour les niveaux de détail) ;
    //  - billboard : au sud, regard vers le nord (flammes, halos, pluie : les
    //    panneaux face à elle sont droits à l'écran).
    Camera3D cullCamera(float lodDistance) const;
    Camera3D billboardCamera() const;

    float heightScale = 0.77f;   // = cos(40°) : même vue que le personnage
    float mirrorLevel = 0.0f;    // vue retournée : plan de l'eau (y -> 2 niveau - y)

private:
    Matrix viewMatrix(bool mirrored, float depthBias) const;
    Matrix projectionMatrix() const;

    Vector3 center_{};
    float viewHeight_ = 8.0f;
    int width_ = 1280, height_ = 720;
    float ppm_ = 90.0f;
};

}  // namespace render
