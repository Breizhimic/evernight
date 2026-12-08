#include "render/glyph_batch.h"

#include <rlgl.h>

#include <cstddef>

namespace render {

namespace {

// Numéros d'attributs : identiques aux layout(location = N) de glyph.vs.
enum Attribute : unsigned int {
    kCorner = 0,
    kPosSize = 1,
    kRotation = 2,
    kColor = 3,
    kGlyph = 4,
};

// Carré unité centré sur l'origine, dans le plan XY, en 2 triangles.
constexpr float kQuadCorners[] = {
    -0.5f, -0.5f,   0.5f, -0.5f,   0.5f,  0.5f,
    -0.5f, -0.5f,   0.5f,  0.5f,  -0.5f,  0.5f,
};

// Déclare un attribut lu dans le tampon d'instances, avancé d'un cran par
// instance (diviseur 1) au lieu d'un cran par sommet.
void instanceAttribute(unsigned int index, int components, int type, bool normalized, size_t offset) {
    rlSetVertexAttribute(index, components, type, normalized, static_cast<int>(sizeof(GlyphInstance)),
                         static_cast<int>(offset));
    rlSetVertexAttributeDivisor(index, 1);
    rlEnableVertexAttribute(index);
}

}  // namespace

GlyphBatch::~GlyphBatch() { unload(); }

void GlyphBatch::upload(const std::vector<GlyphInstance>& instances) {
    unload();
    if (instances.empty()) return;

    vao_ = rlLoadVertexArray();
    rlEnableVertexArray(vao_);

    // rlLoadVertexBuffer crée le tampon et le laisse actif : les attributs
    // déclarés juste après lisent dans ce tampon.
    quadVbo_ = rlLoadVertexBuffer(kQuadCorners, sizeof(kQuadCorners), false);
    rlSetVertexAttribute(kCorner, 2, RL_FLOAT, false, 0, 0);
    rlEnableVertexAttribute(kCorner);

    instanceVbo_ = rlLoadVertexBuffer(instances.data(),
                                      static_cast<int>(instances.size() * sizeof(GlyphInstance)), false);
    instanceAttribute(kPosSize, 4, RL_FLOAT, false, offsetof(GlyphInstance, x));
    instanceAttribute(kRotation, 4, RL_FLOAT, false, offsetof(GlyphInstance, qx));
    instanceAttribute(kColor, 4, RL_UNSIGNED_BYTE, true, offsetof(GlyphInstance, r));   // 0..255 -> 0..1
    instanceAttribute(kGlyph, 1, RL_FLOAT, false, offsetof(GlyphInstance, glyph));

    rlDisableVertexArray();
    rlDisableVertexBuffer();
    count_ = static_cast<int>(instances.size());
}

void GlyphBatch::unload() {
    if (vao_ != 0) rlUnloadVertexArray(vao_);
    if (quadVbo_ != 0) rlUnloadVertexBuffer(quadVbo_);
    if (instanceVbo_ != 0) rlUnloadVertexBuffer(instanceVbo_);
    vao_ = quadVbo_ = instanceVbo_ = 0;
    count_ = 0;
}

}  // namespace render
