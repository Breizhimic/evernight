#pragma once

#include "render/glyph_batch.h"
#include "render/materials.h"
#include "render/prop_mesh.h"
#include "world/island.h"
#include "world/prop_grid.h"

#include <memory>
#include <string>
#include <vector>

namespace render {

class GlyphAtlas;

// Contenu d'une zone : glyphes du sol en deux lots, couchés (sable, tapis
// d'herbe) et brins debout (seuls ceux-ci se reflètent dans l'eau) ; pierre
// et mousse des objets dont le centre est dans la zone.
struct GroundGlyphs {
    std::vector<GlyphInstance> flat;
    std::vector<GlyphInstance> upright;
    PropGeometry stone;
    std::vector<GlyphInstance> moss;
    std::vector<GlyphInstance> trees;   // arbres dont le pied est dans la zone
    PropGeometry treeShadow;            // cônes qui projettent leur ombre (rien d'autre)
    PropGeometry underlay;              // relief opaque (couleur du fond) : cache ce qui est derrière
    PropGeometry cliff;                 // falaises : pierre (sans ombre portée propre)
    PropGeometry treeFill;              // silhouettes pleines des arbres (vue 2D)
};

// Tout ce qu'il faut pour générer le sol, sans rien de graphique : peut être
// lu par plusieurs fils en même temps (rien n'y est modifié après création).
struct GroundContext {
    world::Island island;
    MaterialLibrary materials;
    std::shared_ptr<const world::PropGrid> props;   // objets (pas d'herbe sous la pierre)
    std::vector<int> sandGlyphs, grassGlyphs, bladeGlyphs, mossGlyphs;   // cases d'atlas des recettes
    std::shared_ptr<const std::vector<PropModel>> models;   // rochers modélisés (.glb)
    // Arbres : feuillage et tronc par espèce (même ordre que materials.trees),
    // traits | / - \ (branches, palmes).
    std::vector<std::vector<int>> leafGlyphs, trunkGlyphs;
    std::vector<int> lineGlyphs;
    std::vector<int> pathGlyphs;                             // terre battue des sentiers
    std::vector<int> pavingGlyphs;                           // pavés (rues des capitales)
    std::vector<int> snowGlyphs;                             // neige (glaciers)
    std::vector<int> bridgeGlyphs;                           // ponts : fond du tablier, planches
    std::vector<int> houseGlyphs;                            // maisons (houseSymbols(), dans l'ordre)
    std::vector<int> barkGlyphs, ringGlyphs, logGlyphs;      // bois mort
    // Décor : cases d'atlas des symboles et des sommets, une liste par recette
    // (même ordre que materials.decor).
    std::vector<std::vector<int>> decorGlyphs, decorAccents;
    float viewHeightScale = 0.766f;   // vue 2D : hauteur -> écran (View2D::heightScale)
    bool textLeaves = true;           // vue 2D : feuillages convertis en texte (tree_fill.fs) ; 3D : tout en glyphes
};

// Numéros de case d'atlas des symboles (symboles absents ignorés).
std::vector<int> glyphIndices(const std::string& symbols, const GlyphAtlas& atlas);
// Symboles des maisons en glyphes (GroundContext::houseGlyphs).
const char* houseSymbols();

// Sol (sable, herbe) du carré [x0, x0+size) x [z0, z0+size), au niveau de
// détail `lod` (0 = complet, 1 = 4 fois moins de glyphes et pas de brins, 2 =
// 16 fois moins). La grille est alignée sur le monde : deux zones voisines
// se raccordent sans couture.
GroundGlyphs buildGroundChunk(const GroundContext& ctx, float x0, float z0, float size, int lod);

// Mousse : touffes posées sur les faces de pierre tournées vers le ciel
// (recette materials.moss), en plaques irrégulières. Souples au vent.
// densityScale < 1 : moins de touffes, plus grosses (zones lointaines).
std::vector<GlyphInstance> buildMoss(const PropGeometry& geometry, const std::vector<int>& glyphs,
                                     const GroundRecipe& recipe, unsigned int seed, float densityScale);

}  // namespace render
