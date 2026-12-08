#pragma once

#include <raylib.h>

#include <string>
#include <unordered_map>
#include <vector>

namespace render {

// Une police et les symboles (texte UTF-8) à lui emprunter.
struct GlyphSource {
    std::string fontPath;
    std::string symbols;
};

// Atlas de glyphes : une texture découpée en cases carrées de même taille,
// une case par symbole. Chaque case contient un champ de distance signé (SDF) :
// la valeur d'un pixel dit à quelle distance il est du bord du glyphe
// (0.5 = sur le bord, plus = dedans, moins = dehors).
//
// Plusieurs polices peuvent remplir le même atlas ; si un symbole existe dans
// plusieurs polices, la première de la liste l'emporte.
class GlyphAtlas {
public:
    static constexpr int kCellSize = 64;                      // pixels par case
    static constexpr int kColumns = 16;                       // cases par ligne
    static constexpr int kTextureSize = kCellSize * kColumns; // 1024 x 1024
    static constexpr int kMaxGlyphs = kColumns * kColumns;    // 256

    // Pente du SDF : la valeur (0..255) change de kSdfScale par pixel de
    // distance au bord. Doit rester égal à FONT_SDF_PIXEL_DIST_SCALE
    // (CMakeLists.txt), utilisé par raylib pour générer le SDF.
    static constexpr float kSdfScale = 16.0f;

    GlyphAtlas() = default;
    GlyphAtlas(const GlyphAtlas&) = delete;
    GlyphAtlas& operator=(const GlyphAtlas&) = delete;
    ~GlyphAtlas();

    // Génère l'atlas et l'envoie au GPU. Renvoie false si aucune police n'a pu
    // être lue. Les symboles absents d'une police sont signalés dans le journal.
    bool build(const std::vector<GlyphSource>& sources);
    void unload();

    // Numéro de case d'un symbole, ou -1 s'il n'est pas dans l'atlas.
    int indexOf(int codepoint) const;

    const Texture2D& texture() const { return texture_; }
    int glyphCount() const { return static_cast<int>(indices_.size()); }

private:
    Texture2D texture_{};
    std::unordered_map<int, int> indices_;   // codepoint -> case
};

}  // namespace render
