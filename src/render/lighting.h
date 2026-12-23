#pragma once

#include "render/materials.h"
#include "world/prop_grid.h"

#include <raylib.h>

#include <array>
#include <vector>

namespace render {

// Une lumière ponctuelle de la scène (feu, bougie).
struct LightSource {
    enum class Kind { Brazier, Candle };
    Kind kind = Kind::Candle;
    Vector3 position{};
    float phase = 0.0f;   // décalage du vacillement (chaque feu vacille à sa façon)
};

// Un objet qui projette une fausse ombre au sol (cercle, étiré à l'opposé
// de la lumière la plus proche).
struct ShadowCaster {
    float x = 0.0f, z = 0.0f, radius = 0.5f;
};

// Tout ce que les shaders reçoivent pour une image (voir shaders/lighting.glsl).
struct FrameLighting {
    static constexpr int kMaxLights = 8;     // = taille des tableaux dans lighting.glsl
    static constexpr int kMaxRings = 8;      // = taille des tableaux dans lighting.glsl
    static constexpr int kMaxShadows = 24;   // = taille des tableaux dans glyph.vs
    Vector3 moonDir{0, 1, 0};
    Vector3 moonColor{};
    Vector3 ambient{};
    std::array<Vector4, kMaxLights> lightPos{};     // xyz, rayon
    std::array<Vector4, kMaxLights> lightColor{};   // rgb x intensité
    int lightCount = 0;
    Vector3 fogColor{};
    float fogDensity = 0.0f;
    float fogHeight = 1.0f;
    Vector3 viewPos{};
    Vector2 fogDrift{};                 // m : déplacement cumulé des nappes de brouillard
    std::array<Vector4, kMaxShadows> shadows{};     // x, z, rayon, force
    std::array<Vector4, kMaxShadows> shadowDirs{};  // direction (x, z), étirement, 0
    std::array<Vector4, kMaxRings> rings{};         // ondes et cercles de lumière : x, z, rayon (m), force
    std::array<Vector4, kMaxRings> ringColors{};    // rgb, épaisseur de l'anneau (m ; 0 : cercle plein)
    int ringCount = 0;
    Vector4 lightMapRect{};                         // carte de lumière (render/light_map) ; côté 0 = aucune
};

// Lumières fixes de la scène : brasier(s) de la ruine, petits feux au pied
// des rochers les plus proches du départ.
std::vector<LightSource> placeLights(const world::PropGrid& props, const FireStyle& fire, float spawnX,
                                     float spawnZ);

// Calcule l'éclairage d'une image : vacillement des feux, lanterne portée
// (si `lantern`), ombres des objets les plus proches de `focus`.
FrameLighting buildFrameLighting(const LightStyle& light, const FireStyle& fire,
                                 const std::vector<LightSource>& sources, bool lantern, Vector3 lanternPos,
                                 const std::vector<ShadowCaster>& casters, Vector3 focus, Vector3 viewPos,
                                 float time);

// Emplacements des uniformes d'éclairage d'un shader (-1 si absent).
class LightingUniforms {
public:
    void fetch(const Shader& shader);
    // Envoie les valeurs au shader (elles restent en place jusqu'au prochain envoi).
    void apply(const FrameLighting& frame) const;

private:
    unsigned int shaderId_ = 0;
    int moonDir_ = -1, moonColor_ = -1, ambient_ = -1, lightPos_ = -1, lightColor_ = -1, lightCount_ = -1;
    int fogColor_ = -1, fogDensity_ = -1, fogHeight_ = -1, viewPos_ = -1, shadows_ = -1, shadowDirs_ = -1;
    int fogDrift_ = -1, lightMap_ = -1, lightMapRect_ = -1, rings_ = -1, ringColors_ = -1, ringCount_ = -1;
};

}  // namespace render
