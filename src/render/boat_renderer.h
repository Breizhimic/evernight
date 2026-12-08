#pragma once

#include "render/glyph_batch.h"
#include "world/boats.h"

#include <raylib.h>

#include <vector>

namespace world {
class Island;
}

namespace render {

class GlyphAtlas;
class GlyphRenderer;

// Barques en glyphes. La coque est un modèle en glyphes dans le repère de la
// barque (z vers la proue), fait une fois ; à chaque image, les barques
// visibles sont posées sur l'eau (cap, léger balancement) et leurs rames
// suivent les coups de rame. Tout passe dans un lot refait à chaque image
// (quelques centaines de glyphes par barque).
//
// Coque : bordés (trois rangs de planches, plus larges en haut), plat-bord
// clair, fond, deux bancs, étrave ; rames rangées dans la barque, ou sorties
// et animées quand on rame (pale dans l'eau en tirant, levée au retour).
class BoatRenderer {
public:
    void setup(const GlyphAtlas& atlas, Color woodDark, Color woodLight);
    void unload() { batch_.unload(); }

    // Glyphes des barques dans `area` (sol, m). rowed : barque menée (-1 :
    // aucune). k : vue 2D, hauteur -> écran (choix des traits | / - \).
    void build(const std::vector<world::Boat>& boats, const world::Island& island, Rectangle area, float time, int rowed,
               float k);
    void draw(const GlyphRenderer& renderer, const GlyphAtlas& atlas, float time) const;
    bool empty() const { return batch_.count() == 0; }
    int glyphCount() const { return batch_.count(); }

    // Siège du rameur (repère de la barque) : on y pose le personnage.
    static constexpr float kSeatZ = 0.15f;    // m vers la proue
    static constexpr float kFloorY = 0.06f;   // m au-dessus de l'eau

private:
    struct Piece {
        Vector3 p;       // repère de la barque (x vers tribord, y en haut, z vers la proue)
        float size;
        bool lying;      // couché (fond, bancs) ou debout face à la caméra
        Color color;
        int glyph;
        bool paint;      // haut des bordés : prend la peinture de la barque
    };
    std::vector<Piece> hull_;
    int line_[4] = {0, 0, 0, 0};   // | / - \ (rames)
    int blade_ = 0, oarRest_ = 0;
    std::vector<GlyphInstance> instances_;
    GlyphBatch batch_;
};

}  // namespace render
