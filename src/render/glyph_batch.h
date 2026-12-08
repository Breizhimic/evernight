#pragma once

#include <vector>

namespace render {

// Données d'un glyphe posé dans la scène, telles qu'envoyées au GPU.
// L'ordre et la taille des champs correspondent aux attributs du shader
// shaders/glyph.vs : ne pas les modifier sans mettre à jour les deux.
struct GlyphInstance {
    float x = 0, y = 0, z = 0;              // centre du glyphe (mètres)
    float size = 1;                         // côté du carré (mètres)
    float qx = 0, qy = 0, qz = 0, qw = 1;   // orientation (quaternion)
    unsigned char r = 255, g = 255, b = 255, a = 255;   // couleur
    float glyph = 0;                        // numéro de case dans l'atlas
};
static_assert(sizeof(GlyphInstance) == 40, "GlyphInstance doit faire 40 octets");

// Un lot de glyphes stockés sur le GPU et dessinés en un seul appel.
// Sommets : un carré de 2 triangles (6 sommets), commun à tous les glyphes.
// Instances : un GlyphInstance par glyphe, lu une fois par copie du carré.
class GlyphBatch {
public:
    GlyphBatch() = default;
    GlyphBatch(const GlyphBatch&) = delete;
    GlyphBatch& operator=(const GlyphBatch&) = delete;
    ~GlyphBatch();

    // Remplace le contenu du lot (données statiques, envoyées une fois).
    void upload(const std::vector<GlyphInstance>& instances);
    void unload();

    unsigned int vao() const { return vao_; }
    int count() const { return count_; }

private:
    unsigned int vao_ = 0;          // VAO : décrit où le GPU lit chaque attribut
    unsigned int quadVbo_ = 0;      // sommets du carré
    unsigned int instanceVbo_ = 0;  // un GlyphInstance par glyphe
    int count_ = 0;
};

}  // namespace render
