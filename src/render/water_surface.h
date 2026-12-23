#pragma once

#include "render/materials.h"

#include <raylib.h>

#include <array>
#include <string>
#include <vector>

namespace world {
class Island;
}

namespace render {

class GlyphAtlas;

// Eau en art ASCII. Un grand plan horizontal pour la mer (y = 0) et un
// rectangle par lac, à son niveau ; le masque dit pour chaque point quelle
// étendue d'eau y est (le plan d'une autre l'abandonne). Chaque plan est
// découpé par le shader en une grille fixe de cases. À chaque image, chaque case calcule le reflet
// (ciel, lune, berge) vu à travers des vagues animées, puis choisit :
//  - son symbole selon la luminosité, dans une rampe " .-=~+*o#%@" ;
//  - sa couleur selon la couleur du reflet.
// Contrairement au sol, rien n'est figé : les symboles changent avec les vagues.
class WaterSurface {
public:
    WaterSurface() = default;
    WaterSurface(const WaterSurface&) = delete;
    WaterSurface& operator=(const WaterSurface&) = delete;
    ~WaterSurface();

    bool load(const std::string& vertexPath, const std::string& fragmentPath, const GlyphAtlas& atlas);
    // Masque terre/eau calculé depuis l'île, et plan qui couvre la mer.
    void build(const world::Island& island);
    void unload();

    // Reflet : entre beginReflection() et endReflection(), dessiner ce qui
    // dépasse de l'eau avec la caméra renvoyée (symétrique sous la surface).
    // L'image est à demi-résolution. level : niveau de l'eau reflétante (m).
    Camera3D beginReflection(const Camera3D& camera, int screenWidth, int screenHeight, float level = 0.0f);
    void endReflection();

    // À appeler entre BeginMode3D() et EndMode3D().
    // Lune, feux, brouillard et position de la caméra : uniformes d'éclairage
    // (voir LightingUniforms), envoyés avant.
    void draw(const GlyphAtlas& atlas, float time) const;
    const Shader& shader() const { return shader_; }

    // Réglages + symboles des crêtes d'anneaux (cherchés dans l'atlas).
    void setStyle(const WaterStyle& style, const GlyphAtlas& atlas);

    bool softEdges = true;
    float rainSplash = 0.0f;              // gouttes de pluie sur l'eau (0 = aucune)
    float waveScale = 1.0f;               // météo : multiplie la hauteur des vagues
    float moonLight = 0.37f;              // clarté de la lune, sans les éclairs : voile la lune et les étoiles reflétées
    float wadeDistance = 0.0f;            // m : bande où l'on marche (fond sableux visible)
    // Vue 2D : reflet déjà à l'endroit sous les objets (pas de retournement)
    // et œil virtuel de trois quarts (xyz, w = 1). Rendu 3D : true et w = 0.
    bool reflectionFlip = true;
    Vector4 eye2d{};

    // Anneaux en cours : x, z, instant de naissance (s), force (0 = inactif).
    static constexpr int kMaxRings = 24;   // = taille du tableau dans water.fs
    std::array<Vector4, kMaxRings> rings{};

    // Sillage : chemin des dernières positions de ce qui fend l'eau (barque,
    // nageur), du point 0 (qui suit) au plus ancien : x, z, instant de
    // passage (s), vitesse (m/s ; 0 = point sans sillage).
    static constexpr int kWakePoints = 16;     // = taille du tableau dans water.fs
    static constexpr float kWakeLife = 4.0f;   // s
    std::array<Vector4, kWakePoints> wake{};
    float wakeWidth = 0.3f;                    // m : demi-largeur au départ (coque, nageur)

private:
    Shader shader_{};
    WaterStyle style_{};
    RenderTexture2D reflection_{};        // image du reflet (caméra miroir)
    Texture2D mask_{};                    // distance lisse à la côte (m, > 0 dans l'eau), flottants
    Texture2D bodyMask_{};                // étendue d'eau la plus proche (0 mer, 1+ lacs)
    int locBodyMask_ = -1;
    unsigned int vao_ = 0;                // plan de la mer (6 sommets), puis un rectangle par lac
    unsigned int vbo_ = 0;
    int bodies_ = 0;                      // étendues d'eau (la mer, puis les lacs)
    // Rivières : rubans (x, y, z, distance à la berge, courant x, z).
    unsigned int riverVao_ = 0, riverVbo_ = 0;
    int riverVertices_ = 0;
    int locRiverMode_ = -1;
    int locBodyId_ = -1;
    float shoreNoise_ = 0.0f;             // bruit des côtes (Island::shoreWiggle), refait par le shader
    int shoreSeed_ = 0;
    int locShoreNoise_ = -1, locShoreSeed_ = -1;
    Vector4 maskRect_{};                  // x, z du coin + largeur, profondeur (m)
    std::vector<float> ramp_;             // cases d'atlas de la rampe (-1 = vide)
    float ringGlyphs_[2] = {-1.0f, -1.0f};   // crête faible, crête forte (-1 = rampe normale)

    int locMvp_ = -1, locAtlas_ = -1, locMask_ = -1;
    int locAtlasColumns_ = -1, locAtlasSize_ = -1, locSdfPerTexel_ = -1;
    int locSoftEdges_ = -1, locMaskRect_ = -1, locRainSplash_ = -1, locMoonLight_ = -1, locTime_ = -1;
    int locCellSize_ = -1, locCellInAtlas_ = -1, locPixelsPerMeter_ = -1, locCellPixels_ = -1;
    int locReflectionFlip_ = -1, locEye2d_ = -1, locMaskMeters_ = -1, locWadeDistance_ = -1;
    float maskMeters_ = 1.0f;             // m pour une unité du masque au-delà de la côte
    int locRamp_ = -1, locRampCount_ = -1, locExposure_ = -1;
    int locWaveStrength_ = -1, locReflectionTex_ = -1, locViewProj_ = -1, locReflectionStrength_ = -1;
    int locRings_ = -1, locRingSpeed_ = -1, locRingLife_ = -1, locRingStrength_ = -1;
    int locRingWavelength_ = -1, locRingWidth_ = -1, locRingBrightness_ = -1, locRingGlyphs_ = -1;
    int locWake_ = -1, locWakeBox_ = -1, locWakeLife_ = -1, locWakeWidth_ = -1;
};

}  // namespace render
