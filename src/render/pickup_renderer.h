#pragma once

#include "render/glyph_batch.h"
#include "world/pickups.h"

#include <raylib.h>

#include <vector>

namespace world {
class Island;
}

namespace render {

class GlyphAtlas;
class GlyphRenderer;

// Ce qu'on ramasse, en glyphes, refait à chaque image (comme les barques) :
//  - touffe d'herbe de rive : quelques brins ψ ♣ vert pâle, debout, qui
//    plient au vent (plus claire que l'herbe autour : on la repère) ;
//  - sac de butin : petit sac de toile en █, noué (^), et un éclat d'or ;
//  - coffre : caisse de planches █ cerclée de fer (|), serrure (o), fermée
//    ou ouverte (couvercle levé derrière).
// Hauteurs absolues (posées sur le relief ici, pas par le shader). Chaque
// glyphe est avancé vers la caméra le long du rayon de vue : même place à
// l'écran, mais devant les brins d'herbe haute qui le cacheraient.
class PickupRenderer {
public:
    void setup(const GlyphAtlas& atlas);
    void unload() { batch_.unload(); }
    // `highlight` : celui qu'Interagir ramasserait (-1 : aucun), un peu plus clair.
    // `k` : View2D::heightScale (haut de l'écran = k y - z).
    void build(const std::vector<world::Pickup>& pickups, const world::Island& island, Rectangle area, float time, int highlight, float k);
    void draw(const GlyphRenderer& renderer, const GlyphAtlas& atlas, float time) const;

private:
    void add(float x, float y, float z, float size, Color c, int glyph, unsigned char flex);
    void buildChest(const world::Pickup& p, float ground, float time, float lift);

    int herbGlyphs_[3] = {0, 0, 0};
    int block_ = 0, tie_ = 0, glint_ = 0, band_ = 0, lock_ = 0;
    float k_ = 0.77f;   // View2D::heightScale de la construction en cours
    std::vector<GlyphInstance> instances_;
    GlyphBatch batch_;
};

}  // namespace render
