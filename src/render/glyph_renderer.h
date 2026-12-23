#pragma once

#include <raylib.h>

#include <array>
#include <string>

namespace render {

class GlyphAtlas;
class GlyphBatch;

// Alpha-to-coverage : avec le MSAA, chaque pixel a 4 échantillons. L'alpha du
// shader dit combien d'échantillons le glyphe couvre (0.5 -> 2 sur 4). Le bord
// devient progressif sans mélange de couleurs, donc toujours sans tri. Le
// mélange (blend) est coupé et l'alpha écrit forcé à 1.
void beginSoftEdges();
void endSoftEdges();

// Dessine des lots de glyphes avec le shader shaders/glyph.vs + glyph.fs.
class GlyphRenderer {
public:
    GlyphRenderer() = default;
    GlyphRenderer(const GlyphRenderer&) = delete;
    GlyphRenderer& operator=(const GlyphRenderer&) = delete;
    ~GlyphRenderer();

    bool load(const std::string& vertexPath, const std::string& fragmentPath);
    void unload();

    // À appeler entre BeginMode3D() et EndMode3D(). `time` (s) anime le vent.
    void draw(const GlyphBatch& batch, const GlyphAtlas& atlas, float time) const;
    const Shader& shader() const { return shader_; }

    // Seuil du bord dans le SDF : 0.5 = forme exacte, moins = glyphes plus gras.
    float edge = 0.5f;

    // Bords adoucis par alpha-to-coverage. Nécessite une fenêtre MSAA
    // (FLAG_MSAA_4X_HINT) ; sinon les bords restent nets.
    bool softEdges = false;

    // Vent : agit sur les glyphes souples (alpha de la couleur > 0).
    Vector2 windDirection{0.8f, -0.6f};   // (x, z), normalisé au dessin
    float windStrength = 0.22f;           // déplacement du haut d'un brin / sa taille
    Vector2 windOffset{};                 // défilement cumulé des rafales (m)

    // Brins debout : fondu de disparition entre x et y mètres de la caméra
    // (0, 0 = jamais).
    Vector2 bladeFade{28.0f, 42.0f};

    // Ce qui écarte l'herbe : x, z (m), rayon (m), force (0 = inactif). Un
    // chemin : 0 (le joueur), puis 1, 2... (sa traînée, de la plus récente à
    // la plus ancienne) ; l'herbe est écartée le long des segments.
    static constexpr int kMaxPushers = 16;   // = taille du tableau dans glyph.vs
    std::array<Vector4, kMaxPushers> pushers{};

    // Ombres portées de la vue 2D (ShadowMap2D) : texture (0 = aucune),
    // lumière ponctuelle dont l'ombre est dans le canal vert, force (0..1).
    unsigned int shadowMap = 0;
    int shadowLight = -1;
    float shadowStrength = 0.0f;

    // Arbres : balancement de tout l'arbre au vent (0 = autres glyphes).
    float treeSway = 0.0f;

    // Voir à travers (shaders/see_through.glsl) : centre du joueur à l'écran
    // (coordonnées normalisées) et rayon ; w = 0 : rien. Rapport largeur /
    // hauteur de l'image.
    Vector4 seeThrough{};
    float viewAspect = 16.0f / 9.0f;

    // Relief (TerrainMap) : hauteur du sol sous chaque glyphe.
    unsigned int heightMap = 0;
    Vector4 heightRect{};

private:
    Shader shader_{};
    int locMvp_ = -1;
    int locAtlas_ = -1;
    int locAtlasColumns_ = -1;
    int locAtlasSize_ = -1;
    int locEdge_ = -1;
    int locSdfPerTexel_ = -1;
    int locSoftEdges_ = -1;
    int locTime_ = -1;
    int locWindDir_ = -1;
    int locWindStrength_ = -1;
    int locPushers_ = -1, locPushBox_ = -1;
    int locBladeFade_ = -1;
    int locWindOffset_ = -1;
    int locShadowMap_ = -1, locShadowMapOn_ = -1, locShadowLight_ = -1, locShadowStrength_ = -1;
    int locTreeSway_ = -1, locHeightMap_ = -1, locHeightRect_ = -1;
    int locSeeThrough_ = -1, locViewAspect_ = -1;
};

}  // namespace render
