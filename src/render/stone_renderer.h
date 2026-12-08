#pragma once

#include "render/materials.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace render {

class GlyphAtlas;

// Dessine le maillage des rochers et colonnes avec la matière « pierre »
// (shaders/stone.*) : symboles ASCII projetés sur les faces, selon l'éclairage.
class StoneRenderer {
public:
    StoneRenderer() = default;
    StoneRenderer(const StoneRenderer&) = delete;
    StoneRenderer& operator=(const StoneRenderer&) = delete;
    ~StoneRenderer();

    bool load(const std::string& vertexPath, const std::string& fragmentPath);
    void unload();

    void setStyle(const StoneStyle& style, const GlyphAtlas& atlas);

    // Dessine le maillage de pierre d'une zone. À appeler entre BeginMode3D()
    // et EndMode3D(). Lumières et brouillard : uniformes d'éclairage
    // (LightingUniforms), envoyés avant.
    void draw(const Mesh& mesh, const GlyphAtlas& atlas) const;
    const Shader& shader() const { return shader_; }
    const StoneStyle& style() const { return style_; }

    // Mode « texte » : au lieu des symboles, écrit couleur + ton dans une
    // image cachée (convertie ensuite en lignes de texte, voir AsciiPass).
    bool textMode = false;
    // Falaises : pente à partir de laquelle le terrain est de la pierre.
    float cliffSlope = 1.2f;

private:
    Shader shader_{};
    mutable Material material_{};   // shader + atlas (texture changée au dessin)
    StoneStyle style_{};
    std::vector<float> ramp_;
    int locAtlasColumns_ = -1, locAtlasSize_ = -1, locSdfPerTexel_ = -1, locCellInAtlas_ = -1;
    int locCellSize_ = -1, locRamp_ = -1, locRampCount_ = -1, locExposure_ = -1;
    int locDark_ = -1, locLight_ = -1, locBackground_ = -1, locTextMode_ = -1, locCliffNormalY_ = -1;
};

}  // namespace render
