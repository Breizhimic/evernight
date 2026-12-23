#pragma once

#include <raylib.h>

#include <string>
#include <vector>

namespace render {

class GlyphAtlas;

// Conversion d'un rendu 3D en art ASCII.
//  1. begin()/end() : on dessine des objets (le personnage) dans une image
//     cachée de la taille de l'écran, avec couleur et profondeur.
//  2. draw() : un rectangle plein écran découpe l'écran en cases. Chaque case
//     lit l'image cachée et choisit un symbole : selon la luminosité (rampe
//     de symboles), ou selon l'orientation d'un contour (| - / \). La
//     profondeur est écrite pour que le décor puisse passer devant.
// La grille est attachée à un point de l'objet (ancre) et non à l'écran :
// quand l'objet se déplace, ses symboles ne glissent pas.
class AsciiPass {
public:
    AsciiPass() = default;
    AsciiPass(const AsciiPass&) = delete;
    AsciiPass& operator=(const AsciiPass&) = delete;
    ~AsciiPass();

    bool load(const std::string& vertexPath, const std::string& fragmentPath, const GlyphAtlas& atlas);
    // Rampe de symboles du moins au plus encré (vide, ou sans appel : celle du
    // personnage).
    void setRamp(const std::string& ramp, const GlyphAtlas& atlas);
    // Feuillages : rampes d'un conifère à gauche, au milieu, à droite (trois
    // mots de même longueur), après celle des feuilles (stone_text.fs).
    void setLeafRamps(const std::string& leaves, const std::string& needles, const GlyphAtlas& atlas);
    void unload();

    // Image cachée : (re)créée si la taille de l'écran a changé.
    void begin(int width, int height);
    void end();

    // À appeler entre BeginMode3D() et EndMode3D() (test de profondeur actif).
    // anchor : point d'ancrage de la grille, en pixels écran (origine en haut à gauche).
    void draw(const GlyphAtlas& atlas, Vector2 anchor) const;
    // Idem avec une taille de case donnée directement en pixels.
    void drawCells(const GlyphAtlas& atlas, Vector2 anchor, Vector2 cellPx) const;

    Vector2 cellPixels{5.0f, 8.0f};   // taille d'une case pour un écran de 720 px de haut
    float exposure = 0.75f;            // luminosité -> position dans la rampe
    float edgeThreshold = 0.9f;        // force de contour à partir de laquelle on trace | - / \ .
    bool softEdges = true;
    // >= 0 : toute la silhouette est écrite à cette profondeur (vue 2D : le
    // personnage est un sprite, à la profondeur de ses pieds). -1 : celle
    // de l'image cachée.
    float forcedDepth = -1.0f;
    // Pierre en blocs de texte (stone_text.fs) : fond entre les lettres
    // (fraction de leur couleur) et épaississement des traits.
    float backgroundScale = 0.14f;
    float bold = 0.0f;
    // Zone utile de l'écran (pixels, origine en haut à gauche) : seule zone
    // effacée, dessinée et convertie (test « scissor » du GPU). Un sprite
    // n'occupe qu'un petit rectangle : sans elle, chaque passe traite tout
    // l'écran. Largeur 0 : tout l'écran. Même zone pour begin() et drawCells().
    Rectangle region{0.0f, 0.0f, 0.0f, 0.0f};
    // Part de la case d'atlas (64 px) lue pour une case de la grille : plus
    // petit = la lettre remplit davantage sa case (texte plus serré).
    Vector2 glyphBox{0.60f, 0.85f};

private:
    void beginRegion(float margin = 0.0f) const;   // test scissor sur la zone utile, agrandie de margin px
    RenderTexture2D target_{};
    Shader shader_{};
    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;
    std::vector<float> ramp_;          // cases d'atlas, du moins au plus encré (-1 = vide)
    int needles_ = 0;                  // symboles par côté d'un conifère, à la fin de ramp_
    float edgeGlyphs_[4] = {-1, -1, -1, -1};   // | - / \ .

    int locAtlas_ = -1, locColor_ = -1, locDepth_ = -1;
    int locScreen_ = -1, locAnchor_ = -1, locCell_ = -1, locCellInAtlas_ = -1;
    int locAtlasColumns_ = -1, locAtlasSize_ = -1, locSdfPerTexel_ = -1, locSoft_ = -1;
    int locRamp_ = -1, locRampCount_ = -1, locNeedles_ = -1, locEdgeGlyphs_ = -1, locEdgeThreshold_ = -1, locExposure_ = -1;
    int locForcedDepth_ = -1, locBackgroundScale_ = -1, locBold_ = -1;
};

}  // namespace render
