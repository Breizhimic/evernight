#pragma once

#include "render/materials.h"
#include "world/props.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace render {

// Carte de lumière : les lumières fixes du monde (fenêtres, lanternes),
// autant qu'on veut, peintes vues de dessus dans une texture qui couvre un
// carré autour de la caméra. Chaque lumière y est un disque additif (même
// atténuation que les lumières des shaders) ; les shaders lisent la texture
// au point éclairé (shaders/lighting.glsl, mapLights). Refaite à chaque
// image (vacillement des lanternes) : quelques centaines de disques.
// Les valeurs sont divisées par 4 (marge : plusieurs lumières qui se
// recouvrent dépassent 1).
class LightMap {
public:
    static constexpr int kResolution = 512;
    static constexpr int kTextureUnit = 15;   // unité réservée (les autres shaders utilisent 0 à 4)

    bool load(const std::string& fragmentPath);
    void unload();

    // Peint les lumières dans le carré de côté `size` m centré en `center`
    // (x, z), puis lie la texture à l'unité kTextureUnit.
    void render(const std::vector<world::LightPoint>& lights, Vector2 center, float size, const FireStyle& fire,
                float time);
    Vector4 rect() const { return rect_; }   // x0, z0, côté x, côté z (0 : rien)

private:
    RenderTexture2D target_{};
    Shader shader_{};
    Vector4 rect_{};
};

}  // namespace render
