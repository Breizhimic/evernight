#pragma once

#include "render/glyph_batch.h"
#include "render/glyph_renderer.h"
#include "render/lighting.h"
#include "render/materials.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace render {

class GlyphAtlas;

// Effets d'ambiance : flammes et braises des feux, pluie, halos lumineux.
// Les particules sont des glyphes animés par shaders/particles.vs.
class Atmosphere {
public:
    Atmosphere() = default;
    Atmosphere(const Atmosphere&) = delete;
    Atmosphere& operator=(const Atmosphere&) = delete;
    ~Atmosphere();

    bool load(const std::string& particleVs, const std::string& glyphFs);
    // (Re)crée les particules d'après les réglages (après chargement ou F5).
    void build(const FireStyle& fire, const RainStyle& rain, const GlyphAtlas& atlas);
    void unload();

    const Shader& particleShader() const { return particles_.shader(); }
    void setSoftEdges(bool soft) { particles_.softEdges = soft; }
    // Relief : éclaboussures posées sur le sol en hauteur.
    void setHeightMap(unsigned int texture, Vector4 rect) {
        particles_.heightMap = texture;
        particles_.heightRect = rect;
    }

    // À appeler entre BeginMode3D() et EndMode3D() avec la même caméra.
    void drawFires(const Camera3D& camera, const std::vector<LightSource>& sources, const GlyphAtlas& atlas,
                   float time) const;
    // État de la pluie pour une image (météo) : chute et dérive cumulées
    // (m), part des gouttes affichées, taille, inclinaison due au vent.
    struct RainFrame {
        float travel = 0.0f;
        Vector2 drift{};
        float density = 1.0f;
        float sizeScale = 1.0f;
        Vector2 slant{};
        float stretch = 1.0f;       // gouttes étirées (vue 2D : traits)
        bool nearFade = true;       // gouttes rétrécies près de la caméra (rendu 3D)
        // Zone du sol à couvrir (x, z, largeur, profondeur en m) ; vide = le
        // volume [rain] area autour du point visé.
        Rectangle cover{};
    };
    void drawRain(const Camera3D& camera, Vector3 focus, const GlyphAtlas& atlas, float time, const RainFrame& rain) const;
    // Halos : fusion additive, sans écrire la profondeur (à dessiner en dernier).
    void drawHalos(const Camera3D& camera, const FrameLighting& frame) const;
    // Halos des lanternes du monde (fenêtres : non) dans le rectangle rect
    // (x0, z0, côtés : celui de la carte de lumière).
    void drawLampGlows(const Camera3D& camera, const std::vector<world::LightPoint>& lights, Vector4 rect, float time) const;

private:
    void setCamera(const Camera3D& camera, int mode) const;

    GlyphRenderer particles_;
    GlyphBatch flames_;
    GlyphBatch rain_;
    GlyphBatch splashes_;   // éclaboussures au sol
    Texture2D halo_{};
    FireStyle fire_{};
    RainStyle rainStyle_{};
    int locMode_ = -1, locCamRight_ = -1, locCamForward_ = -1, locAreaMin_ = -1, locAreaSize_ = -1;
    int locRainWind_ = -1, locRainTravel_ = -1, locRainDrift_ = -1, locRainDensity_ = -1, locRainSize_ = -1;
    int locEmitter_ = -1, locEmitterScale_ = -1, locEmitterIntensity_ = -1;
    int locRainStretch_ = -1, locRainNearFade_ = -1;
};

}  // namespace render
