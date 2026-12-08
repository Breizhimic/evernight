#include "render/ground_builder.h"

#include "render/glyph_atlas.h"
#include "world/noise.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace render {

namespace {

// Taille du carré > pas de la grille : l'encre d'un symbole comme ' ou . ne
// remplit qu'une partie de sa case. Les carrés se chevauchent, mais leurs
// pixels vides sont abandonnés (discard), donc sans effet visible.

unsigned char mixChannel(unsigned char a, unsigned char b, float t) {
    return static_cast<unsigned char>(std::lround(a + (b - a) * t));
}

// Hasard n° k propre à une case (plusieurs tirages indépendants par case).
float caseRandom(std::uint32_t caseHash, std::uint32_t k) {
    return world::unitFloat(world::hash32(caseHash + k * 0x9e3779b9U));
}

// Numéros de case atlas des symboles d'une recette (symboles absents ignorés).
std::vector<int> atlasIndices(const std::string& symbols, const GlyphAtlas& atlas) {
    int count = 0;
    int* codepoints = LoadCodepoints(symbols.c_str(), &count);
    std::vector<int> indices;
    for (int i = 0; i < count; ++i) {
        const int index = atlas.indexOf(codepoints[i]);
        if (index >= 0) indices.push_back(index);
        else TraceLog(LOG_WARNING, "GROUND: U+%04X not in atlas", codepoints[i]);
    }
    UnloadCodepoints(codepoints);
    return indices;
}

// Couleur, souplesse et symbole d'un glyphe à partir de son ton (0..1).
void paint(GlyphInstance& g, const GroundRecipe& recipe, const std::vector<int>& glyphs, float tone, float jitter) {
    g.r = mixChannel(recipe.dark.r, recipe.light.r, tone);
    g.g = mixChannel(recipe.dark.g, recipe.light.g, tone);
    g.b = mixChannel(recipe.dark.b, recipe.light.b, tone);
    // L'alpha (inutile : glyphes opaques) transporte la souplesse.
    g.a = static_cast<unsigned char>(std::lround(std::clamp(recipe.flex, 0.0f, 1.0f) * 255.0f));
    // Rampe de tons : le ton choisit aussi le symbole (zone claire = symbole
    // plus encré). Le hasard mélange les symboles voisins, comme un tramage.
    const float rampPos = std::clamp(tone + (jitter - 0.5f) * 0.35f, 0.0f, 0.999f);
    g.glyph = static_cast<float>(glyphs[static_cast<size_t>(rampPos * static_cast<float>(glyphs.size()))]);
}

void setRotation(GlyphInstance& g, const Quaternion& q) {
    g.qx = q.x;
    g.qy = q.y;
    g.qz = q.z;
    g.qw = q.w;
}

void setColor(GlyphInstance& g, Color dark, Color light, float tone, float flex) {
    g.r = mixChannel(dark.r, light.r, tone);
    g.g = mixChannel(dark.g, light.g, tone);
    g.b = mixChannel(dark.b, light.b, tone);
    g.a = static_cast<unsigned char>(std::lround(std::clamp(flex, 0.0f, 1.0f) * 255.0f));
}

// Couleur multipliée par une teinte de biome (1 1 1 = inchangée).
unsigned char tinted(unsigned char c, float t) {
    return static_cast<unsigned char>(std::min(255.0f, static_cast<float>(c) * t));
}
void tint(GlyphInstance& g, Vector3 t) {
    g.r = tinted(g.r, t.x);
    g.g = tinted(g.g, t.y);
    g.b = tinted(g.b, t.z);
}
void tint(Color& c, Vector3 t) {
    c.r = tinted(c.r, t.x);
    c.g = tinted(c.g, t.y);
    c.b = tinted(c.b, t.z);
}
bool isPlain(Vector3 t) {
    return t.x == 1.0f && t.y == 1.0f && t.z == 1.0f;
}

// Cône (8 côtés) dans la géométrie d'ombre : la forme qui projette l'ombre
// d'un arbre (shaders/shadow2d).
void addCone(PropGeometry& geo, Vector3 base, float radius, float top) {
    constexpr int kSides = 8;
    const Vector3 apex{base.x, top, base.z};
    for (int i = 0; i < kSides; ++i) {
        const float a0 = 2.0f * PI * static_cast<float>(i) / kSides;
        const float a1 = 2.0f * PI * static_cast<float>(i + 1) / kSides;
        const Vector3 p0{base.x + std::cos(a0) * radius, base.y, base.z + std::sin(a0) * radius};
        const Vector3 p1{base.x + std::cos(a1) * radius, base.y, base.z + std::sin(a1) * radius};
        for (const Vector3& v : {p0, p1, apex}) {
            geo.positions.push_back(v);
            geo.normals.push_back(Vector3{0.0f, 1.0f, 0.0f});
            geo.colors.push_back(WHITE);
        }
        geo.surfaces.push_back(Surface::Stone);
    }
}

// Conifère en glyphes. Un tronc court, puis des étages de branches : chaque
// étage est une « jupe » plus large en bas qu'en haut, et les étages
// rétrécissent jusqu'à la pointe. Les glyphes sont posés sur deux anneaux
// par hauteur (bord du feuillage et intérieur), debout face à la caméra.
// Ton : plus clair en haut et du côté de la lune. Souplesse : nulle au
// tronc, forte à la pointe (le shader fait plier les aiguilles et balancer
// tout l'arbre).
void buildConeTree(const world::Prop& p, const TreeStyle& st, Color light, const std::vector<int>& needles,
                   const std::vector<int>& trunkGlyphs, Vector3 moonDir, int lod, std::vector<GlyphInstance>& out,
                   PropGeometry& shadow) {
    if (needles.empty()) return;
    const float lodScale = lod == 0 ? 1.0f : (lod == 1 ? 1.6f : 2.5f);
    std::uint32_t state = p.seed;
    auto rnd = [&state]() {
        state = world::hash32(state + 0x9e3779b9U);
        return world::unitFloat(state);
    };
    const float height = p.height;
    const float radius = p.radius;
    const float canopyStart = st.crownStart * height;
    const Vector2 moon = Vector2Normalize(Vector2{moonDir.x, moonDir.z});
    const Vector3 up{0.0f, 1.0f, 0.0f};

    // Tronc : quelques traits empilés, un peu au sud du centre (devant les
    // aiguilles du bas, comme vu de trois quarts). Tronc épais : glyphes
    // plafonnés, en plusieurs colonnes.
    if (!trunkGlyphs.empty()) {
        constexpr float kMaxTrunkGlyph = 0.75f;
        const float size = std::clamp(p.trunk * 2.4f, 0.2f, kMaxTrunkGlyph);
        const int columns = p.trunk * 2.4f > kMaxTrunkGlyph ? 2 : 1;
        for (float y = 0.0f; y < canopyStart + 0.3f; y += size * 0.6f) for (int c = 0; c < columns; ++c) {
            GlyphInstance g;
            g.x = p.x + (columns > 1 ? (c == 0 ? -0.45f : 0.45f) * p.trunk : 0.0f);
            g.z = p.z + p.trunk * 0.5f;
            g.y = y + size * 0.45f;
            g.size = size;
            setRotation(g, QuaternionFromAxisAngle(up, (rnd() - 0.5f) * 0.3f));
            const float shade = 0.7f + 0.3f * rnd();
            g.r = static_cast<unsigned char>(st.trunk.r * shade);
            g.g = static_cast<unsigned char>(st.trunk.g * shade);
            g.b = static_cast<unsigned char>(st.trunk.b * shade);
            g.a = 0;
            g.glyph = static_cast<float>(trunkGlyphs[static_cast<size_t>(rnd() * trunkGlyphs.size()) % trunkGlyphs.size()]);
            out.push_back(g);
        }
    }

    // Étages de branches : chaque hauteur est un disque rempli de glyphes
    // (vu de trois quarts, le dessus des étages se voit : le feuillage doit
    // être plein, pas seulement son bord). Les glyphes du bord, côté lune et
    // en haut, sont clairs et encrés ; ceux de l'intérieur, sombres et légers.
    constexpr float kTierLength = 0.9f;   // m : hauteur d'un étage
    const float step = st.tierSpacing * lodScale;
    const float spacing = st.spacing * lodScale;
    for (float y = canopyStart; y < height - 0.15f; y += step) {
        const float t = (y - canopyStart) / (height - canopyStart);   // 0 en bas, 1 à la pointe
        const float u = std::fmod(y - canopyStart, kTierLength) / kTierLength;   // position dans l'étage
        const float r = radius * std::pow(1.0f - t, 0.9f) * (1.0f - 0.35f * u) + 0.05f;
        const int count = std::max(3, static_cast<int>(std::lround(PI * r * r / (spacing * spacing))));
        for (int k = 0; k < count; ++k) {
            const float a = rnd() * 2.0f * PI;
            const float edge = std::sqrt(rnd());   // 0 au centre, 1 au bord (répartition uniforme)
            const float d = r * edge;
            GlyphInstance g;
            g.x = p.x + std::cos(a) * d;
            g.z = p.z + std::sin(a) * d;
            // Les bouts de branches retombent un peu.
            g.y = y + (rnd() - 0.5f) * 0.1f - 0.15f * d / std::max(radius, 0.1f);
            g.size = st.glyphSize * lodScale * (0.85f + 0.3f * rnd());
            setRotation(g, QuaternionFromAxisAngle(up, (rnd() - 0.5f) * 0.6f));
            const float facing = 0.5f + 0.5f * (std::cos(a) * moon.x + std::sin(a) * moon.y);
            const float tone = std::clamp(0.08f + 0.35f * t + 0.25f * edge + 0.3f * facing * edge +
                                              (rnd() - 0.5f) * 0.2f - 0.1f * u,
                                          0.0f, 1.0f);
            setColor(g, st.dark, light, tone, 0.25f + 0.7f * t);
            // Symbole selon le ton (rampe du plus léger au plus encré).
            const float rampPos = std::clamp(tone + (rnd() - 0.5f) * 0.3f, 0.0f, 0.999f);
            g.glyph = static_cast<float>(needles[static_cast<size_t>(rampPos * static_cast<float>(needles.size()))]);
            out.push_back(g);
        }
    }
    // Pointe.
    GlyphInstance tip;
    tip.x = p.x;
    tip.z = p.z;
    tip.y = height - 0.05f;
    tip.size = st.glyphSize * 1.2f * lodScale;
    setRotation(tip, QuaternionIdentity());
    setColor(tip, st.dark, light, 0.85f, 1.0f);
    tip.glyph = static_cast<float>(needles[needles.size() / 2]);
    out.push_back(tip);

    addCone(shadow, Vector3{p.x, p.y + canopyStart * 0.6f, p.z}, radius * 0.95f, p.y + height);
}

// Silhouette pleine d'un arbre pour la vue 2D : le cône du feuillage et le
// tronc, « aplatis » dans le plan vertical qui passe par le tronc. Chaque
// sommet glisse vers ce plan en montant d'autant (screen up = k y - z
// inchangé) : à l'écran, même forme que le cône ; en profondeur, celle du
// tronc. Dessinée opaque sous les glyphes, elle bouche les trous entre les
// aiguilles et cache ce qui passe derrière l'arbre (comme un sprite).
void addTreeFill(PropGeometry& geo, const world::Prop& p, const TreeStyle& st, float k) {
    constexpr int kSides = 12;
    const float canopyStart = st.crownStart * p.height;
    const float base = p.y + canopyStart * 0.8f;
    const float top = p.y + p.height * 0.97f;
    const float r = p.radius * 0.8f;
    auto flatten = [&](Vector3 v) { return Vector3{v.x, v.y + (p.z - v.z) / k, p.z}; };
    auto shade = [&](float y, float f) {
        const float t = std::clamp((y - base) / std::max(top - base, 0.1f), 0.0f, 1.0f);
        const float m = (0.4f + 0.5f * t) * f;
        return Color{static_cast<unsigned char>(st.dark.r * m), static_cast<unsigned char>(st.dark.g * m),
                     static_cast<unsigned char>(st.dark.b * m), 255};
    };
    auto tri = [&](Vector3 a, Vector3 b, Vector3 c, float f) {
        for (const Vector3& v : {a, b, c}) {
            geo.positions.push_back(flatten(v));
            geo.normals.push_back(Vector3{0.0f, 0.0f, 1.0f});
            geo.colors.push_back(shade(v.y, f));
        }
        geo.surfaces.push_back(Surface::Stone);
    };
    const Vector3 apex{p.x, top, p.z}, center{p.x, base, p.z};
    for (int i = 0; i < kSides; ++i) {
        const float a0 = 2.0f * PI * static_cast<float>(i) / kSides;
        const float a1 = 2.0f * PI * static_cast<float>(i + 1) / kSides;
        const Vector3 b0{p.x + std::cos(a0) * r, base, p.z + std::sin(a0) * r};
        const Vector3 b1{p.x + std::cos(a1) * r, base, p.z + std::sin(a1) * r};
        tri(b0, b1, apex, 1.0f);
        tri(center, b1, b0, 0.9f);
    }
    // Tronc.
    const float w = std::max(p.trunk, 0.08f);
    const Vector3 t0{p.x - w, p.y, p.z}, t1{p.x + w, p.y, p.z}, t2{p.x - w, base, p.z}, t3{p.x + w, base, p.z};
    tri(t0, t1, t2, 0.7f);
    tri(t1, t3, t2, 0.7f);
}

// --- Autres formes d'arbres (feuillus, palmiers, arbres morts) -------------

// Symboles et réglages communs aux arbres.
struct TreeKit {
    const std::vector<int>& leaves;   // feuillage (rampe de tons)
    const std::vector<int>& trunks;   // tronc
    const std::vector<int>& lines;    // traits | / - \ (branches, palmes)
    Vector3 moon;                     // vers la lune (normalisé)
    float k;                          // vue 2D : hauteur -> écran
};

// Volume de révolution autour de l'axe vertical (cx, cz) : anneaux (hauteur,
// rayon) du bas vers le haut, fermé en bas et en haut.
//  - Shadow : forme pour les ombres portées (blanche) ;
//  - Solid : silhouette pleine en volume (vue 2D), couleur `color` plus
//    sombre en bas : chaque point garde sa profondeur, les glyphes posés
//    sur la surface passent devant, même au sommet.
enum class LatheMode { Shadow, Solid };
void addLathe(PropGeometry& geo, float cx, float cz, const std::vector<Vector2>& rings, LatheMode mode, Color color) {
    if (rings.size() < 2) return;
    constexpr int kSides = 16;
    const float y0 = rings.front().x, y1 = rings.back().x;
    const bool solid = mode == LatheMode::Solid;
    auto put = [&](Vector3 v) {
        const float t = std::clamp((v.y - y0) / std::max(y1 - y0, 0.1f), 0.0f, 1.0f);
        const float m = 0.45f + 0.45f * t;
        geo.positions.push_back(v);
        geo.normals.push_back(solid ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{0.0f, 1.0f, 0.0f});
        geo.colors.push_back(solid ? Color{static_cast<unsigned char>(color.r * m), static_cast<unsigned char>(color.g * m),
                                           static_cast<unsigned char>(color.b * m), 255}
                                   : WHITE);
    };
    auto ring = [&](size_t i, int s) {
        const float a = 2.0f * PI * static_cast<float>(s % kSides) / kSides;
        return Vector3{cx + std::cos(a) * rings[i].y, rings[i].x, cz + std::sin(a) * rings[i].y};
    };
    for (size_t i = 0; i + 1 < rings.size(); ++i) {
        for (int s = 0; s < kSides; ++s) {
            put(ring(i, s)); put(ring(i + 1, s)); put(ring(i, s + 1));
            put(ring(i, s + 1)); put(ring(i + 1, s)); put(ring(i + 1, s + 1));
            geo.surfaces.push_back(Surface::Stone);
            geo.surfaces.push_back(Surface::Stone);
        }
    }
    for (int end = 0; end < 2; ++end) {   // fonds
        const size_t i = end == 0 ? 0 : rings.size() - 1;
        if (rings[i].y <= 0.01f) continue;
        for (int s = 0; s < kSides; ++s) {
            put(Vector3{cx, rings[i].x, cz}); put(ring(i, s)); put(ring(i, s + 1));
            geo.surfaces.push_back(Surface::Stone);
        }
    }
}

// Âme du tronc (silhouette de la vue 2D) : un trait vertical étroit (2w),
// presque noir, qui bouche seulement les trous entre les glyphes du tronc.
void addTrunkFill(PropGeometry& geo, Vector3 a, Vector3 b, float w, Color color) {
    const Vector3 c[4] = {{a.x - w, a.y, a.z}, {a.x + w, a.y, a.z}, {b.x - w, b.y, b.z}, {b.x + w, b.y, b.z}};
    const Color shade{static_cast<unsigned char>(color.r * 0.15f), static_cast<unsigned char>(color.g * 0.15f),
                      static_cast<unsigned char>(color.b * 0.15f), 255};
    for (const Vector3& v : {c[0], c[1], c[2], c[1], c[3], c[2]}) {
        geo.positions.push_back(v);
        geo.normals.push_back(Vector3{0.0f, 0.0f, 1.0f});
        geo.colors.push_back(shade);
    }
    geo.surfaces.push_back(Surface::Stone);
    geo.surfaces.push_back(Surface::Stone);
}

// Pose les glyphes d'un arbre (hauteurs relatives au pied, comme les
// conifères : l'appelant ajoute la hauteur du terrain).
class TreePainter {
public:
    TreePainter(const world::Prop& p, const TreeStyle& st, Color light, const TreeKit& kit, int lod,
                std::vector<GlyphInstance>& out)
        : lodScale(lod == 0 ? 1.0f : (lod == 1 ? 1.6f : 2.5f)), st_(st), light_(light), kit_(kit), out_(out),
          state_(p.seed ^ 0x5bd1e995U) {}

    float rnd() {
        state_ = world::hash32(state_ + 0x9e3779b9U);
        return world::unitFloat(state_);
    }

    // Feuille : le ton (0 sombre, 1 clair) choisit la couleur et le symbole.
    void leaf(Vector3 at, float size, float tone, float flex) {
        if (kit_.leaves.empty()) return;
        tone = std::clamp(tone, 0.0f, 1.0f);
        GlyphInstance g = place(at, size, 0.6f);
        setColor(g, st_.dark, light_, tone, flex);
        const float pos = std::clamp(tone + (rnd() - 0.5f) * 0.3f, 0.0f, 0.999f);
        g.glyph = static_cast<float>(kit_.leaves[static_cast<size_t>(pos * static_cast<float>(kit_.leaves.size()))]);
        out_.push_back(g);
    }

    // Trait de a à b (tronc, branche, palme) : un glyphe | / - \ tous les
    // ~0,55 taille, choisi selon la direction vue à l'écran.
    void line(Vector3 a, Vector3 b, float size, Color color, float flexA, float flexB, bool bands = false) {
        const float length = Vector3Distance(a, b);
        const int steps = std::max(1, static_cast<int>(std::ceil(length / (size * 0.55f))));
        const float glyph = lineGlyph(Vector3Subtract(b, a));
        for (int i = 0; i < steps; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(steps);
            GlyphInstance g = place(Vector3Lerp(a, b, t), size, 0.1f);
            const float shade = (bands && (i & 1)) ? 0.7f : 0.85f + 0.15f * rnd();
            g.r = tinted(color.r, shade);
            g.g = tinted(color.g, shade);
            g.b = tinted(color.b, shade);
            g.a = static_cast<unsigned char>(std::lround(std::clamp(flexA + (flexB - flexA) * t, 0.0f, 1.0f) * 255.0f));
            g.glyph = glyph;
            out_.push_back(g);
        }
    }

    // Tronc droit : symboles du tronc empilés (comme les conifères), en
    // colonnes côte à côte si le tronc est plus large qu'un glyphe.
    void trunk(float x, float z, float top, float radius) {
        if (kit_.trunks.empty()) return;
        const float size = std::clamp(radius * 2.4f, 0.2f, 0.45f);
        const int columns = std::clamp(static_cast<int>(std::lround(2.0f * radius / (size * 0.5f))), 1, 4);
        for (float y = 0.0f; y < top; y += size * 0.6f) for (int c = 0; c < columns; ++c) {
            const float offset = columns > 1 ? (static_cast<float>(c) / (columns - 1) - 0.5f) * 1.2f * radius : 0.0f;
            GlyphInstance g = place(Vector3{x + offset, y + size * 0.45f, z}, size, 0.3f);
            const float shade = 0.7f + 0.3f * rnd();
            g.r = tinted(st_.trunk.r, shade);
            g.g = tinted(st_.trunk.g, shade);
            g.b = tinted(st_.trunk.b, shade);
            g.a = 0;
            g.glyph = static_cast<float>(kit_.trunks[static_cast<size_t>(rnd() * kit_.trunks.size()) % kit_.trunks.size()]);
            out_.push_back(g);
        }
    }

    float glyphSize() { return st_.glyphSize * lodScale * (0.85f + 0.3f * rnd()); }

    const float lodScale;

private:
    GlyphInstance place(Vector3 at, float size, float yawJitter) {
        GlyphInstance g;
        g.x = at.x;
        g.y = at.y;
        g.z = at.z;
        g.size = size;
        setRotation(g, QuaternionFromAxisAngle(Vector3{0.0f, 1.0f, 0.0f}, (rnd() - 0.5f) * yawJitter));
        return g;
    }
    // | / - \ selon l'angle du trait à l'écran (vue 2D : haut = k y - z).
    float lineGlyph(Vector3 d) {
        if (kit_.lines.size() < 4) return kit_.trunks.empty() ? 0.0f : static_cast<float>(kit_.trunks[0]);
        float a = std::atan2(kit_.k * d.y - d.z, d.x);
        if (a < 0.0f) a += PI;
        const int sector = a < PI / 8.0f || a >= 7.0f * PI / 8.0f ? 2 : a < 3.0f * PI / 8.0f ? 1 : a < 5.0f * PI / 8.0f ? 0 : 3;
        return static_cast<float>(kit_.lines[static_cast<size_t>(sector)]);
    }

    const TreeStyle& st_;
    Color light_;
    const TreeKit& kit_;
    std::vector<GlyphInstance>& out_;
    std::uint32_t state_;
};

// Feuillu : squelette de branches visible dans une enveloppe (ellipsoïde),
// bouquets de feuilles au bout des branches et des rameaux, ombrés en trois
// tons (ombre, demi-teinte, lumière) au bord découpé ; couronne aérée, on
// voit les branches entre les bouquets. Puis : tronc (fourchu : acacia),
// branches pendantes (saule, lianes), ombre portée et silhouette pleine
// (vue 2D) sous chaque bouquet, éclairée comme les feuilles.
struct Lump {
    Vector3 c;   // centre (hauteur relative au pied)
    float rh, rv;
    float cover = 1.0f;   // part des feuilles posées (le reste est caché dans d'autres masses)
};

// Vrai si `at` est dans une autre masse que j (à `limit` près, 1 = surface).
bool inOtherLump(const std::vector<Lump>& lumps, size_t j, Vector3 at, float limit) {
    for (size_t o = 0; o < lumps.size(); ++o) {
        if (o == j) continue;
        const Lump& m = lumps[o];
        const float dx = (at.x - m.c.x) / m.rh, dy = (at.y - m.c.y) / m.rv, dz = (at.z - m.c.z) / m.rh;
        if (dx * dx + dy * dy + dz * dz < limit) return true;
    }
    return false;
}

// Lumière des feuillages : la lune, relevée vers le haut (le dessus des
// masses reste le plus clair, même lune basse).
Vector3 leafLight(const TreeKit& kit) {
    return Vector3Normalize(Vector3Add(Vector3Scale(kit.moon, 0.7f), Vector3{0.0f, 0.8f, 0.0f}));
}

// Masse de feuillage ombrée en aplats : glyphes sur la face visible de
// l'ellipsoïde j, sauf là où une autre masse la recouvre. Trois tons nets
// selon l'éclairage (bord entre deux tons un peu tremblé), plus clair vers
// le haut de l'arbre. Près du contour, des feuilles dépassent (bord
// découpé, pas un rond parfait).
void paintMass(TreePainter& tp, std::vector<Lump>& lumps, size_t j, const TreeKit& kit, float y0, float H,
               float spacing, float flexBase) {
    const Lump l = lumps[j];
    const Vector3 view = Vector3Normalize(Vector3{0.0f, 1.0f, kit.k});
    const Vector3 light = leafLight(kit);
    const float area = 2.0f * PI * (2.0f * l.rh * l.rh + l.rh * l.rv) / 3.0f;   // moitié de l'ellipsoïde
    const int count = std::max(6, static_cast<int>(area * 0.95f / (spacing * spacing)));
    int painted = 0;
    for (int i = 0; i < count; ++i) {
        Vector3 n{0.0f, 1.0f, 0.0f};
        bool visible = false;
        for (int tries = 0; tries < 6 && !visible; ++tries) {
            const float u = tp.rnd() * 2.0f - 1.0f, th = tp.rnd() * 2.0f * PI, s = std::sqrt(1.0f - u * u);
            n = Vector3{s * std::cos(th), u, s * std::sin(th)};
            visible = Vector3DotProduct(n, view) > -0.05f;
        }
        if (!visible) continue;
        const float facing = Vector3DotProduct(n, view);
        const float bump = facing < 0.35f ? 1.0f + 0.22f * tp.rnd() * tp.rnd() : 1.0f - 0.05f * tp.rnd();
        const Vector3 at{l.c.x + n.x * l.rh * bump, l.c.y + n.y * l.rv * bump, l.c.z + n.z * l.rh * bump};
        if (inOtherLump(lumps, j, at, 0.55f)) continue;   // bien à l'intérieur d'une autre masse : caché
        const float lit = Vector3DotProduct(n, light) + (tp.rnd() - 0.5f) * 0.25f;
        const float band = lit > 0.45f ? 0.95f : (lit > -0.05f ? 0.6f : 0.28f);
        const float up = std::clamp((at.y - y0) / std::max(H - y0, 0.1f), 0.0f, 1.0f);
        tp.leaf(at, tp.glyphSize(), band + 0.08f * up + (tp.rnd() - 0.5f) * 0.08f, flexBase + 0.6f * up);
        ++painted;
    }
    lumps[j].cover = static_cast<float>(painted) / static_cast<float>(count);
}

// Silhouette d'une masse (vue 2D) : l'ellipsoïde un peu rétréci, en volume,
// couleur du feuillage selon l'éclairage de chaque point (sombre dessous et
// à l'opposé de la lune, plus clair dessus) : entre les glyphes, on voit une
// masse verte ombrée, pas une boule noire. Alpha < 255 : le shader des
// silhouettes l'éclaire comme les feuilles (lune, lanternes, brouillard).
void addMassFill(PropGeometry& geo, const Lump& l, float baseY, float shrink, Color dark, Color light, Vector3 sun) {
    constexpr int kSides = 16, kRings = 7;
    const float rh = l.rh * shrink, rv = l.rv * shrink;
    auto vertex = [&](int ring, int side) {
        const float e = -1.0f + 2.0f * static_cast<float>(ring) / static_cast<float>(kRings - 1);   // bas -> haut
        const float r = std::sqrt(std::max(1.0f - e * e, 0.0f));
        const float a = 2.0f * PI * static_cast<float>(side % kSides) / kSides;
        const Vector3 n = Vector3Normalize(Vector3{r * std::cos(a), e, r * std::sin(a)});
        const float lit = Vector3DotProduct(n, sun);
        const float tone = 0.03f + 0.27f * std::clamp((lit + 0.4f) / 1.2f, 0.0f, 1.0f) - 0.03f * std::max(-n.y, 0.0f);
        geo.positions.push_back(Vector3{l.c.x + r * std::cos(a) * rh, baseY + l.c.y + e * rv, l.c.z + r * std::sin(a) * rh});
        geo.normals.push_back(n);
        geo.colors.push_back(Color{mixChannel(dark.r, light.r, tone), mixChannel(dark.g, light.g, tone),
                                   mixChannel(dark.b, light.b, tone), 200});
    };
    for (int i = 0; i + 1 < kRings; ++i) {
        for (int s = 0; s < kSides; ++s) {
            vertex(i, s); vertex(i + 1, s); vertex(i, s + 1);
            vertex(i, s + 1); vertex(i + 1, s); vertex(i + 1, s + 1);
            geo.surfaces.push_back(Surface::Stone);
            geo.surfaces.push_back(Surface::Stone);
        }
    }
}

// Bouquets : branches maîtresses (angle d'or autour du tronc) qui montent
// en s'arquant vers le bord de l'enveloppe, deux rameaux chacune ; un
// bouquet de feuilles au bout de chaque branche et de chaque rameau, un au
// sommet. Entre les bouquets, on voit les branches et ce qui est derrière.
std::vector<Lump> bouquetsCrown(const world::Prop& p, const TreeStyle& st, const TreeKit& kit, TreePainter& tp,
                                const std::vector<Vector3>& crotch, float y0, float a, float cy) {
    const float H = p.height, R = p.radius;
    const float flat = std::clamp(a / std::max(R, 0.1f), 0.45f, 1.0f);
    const float rb = std::clamp(0.3f * R, 0.45f, 1.6f);   // rayon d'un bouquet
    const float size = std::clamp(p.trunk * 2.0f, 0.18f, 0.36f);
    const Color wood = st.trunk;
    std::vector<Lump> lumps;
    auto bouquet = [&](Vector3 at, float scale) {
        const float rh = rb * scale;
        lumps.push_back({at, rh, rh * flat * (0.62f + 0.15f * tp.rnd())});
    };
    auto onEnvelope = [&](float polar, float az, float reach) {
        return Vector3{p.x + std::sin(polar) * std::cos(az) * R * reach, cy + std::cos(polar) * a * reach,
                       p.z + std::sin(polar) * std::sin(az) * R * reach};
    };
    const int branches = st.branches;
    const float turn = tp.rnd() * 2.0f * PI;
    for (int b = 0; b < branches; ++b) {
        const float az = turn + static_cast<float>(b) * 2.39996f + (tp.rnd() - 0.5f) * 0.6f;
        const float polar = 0.35f + 0.95f * tp.rnd();
        const Vector3 start = Vector3Add(crotch[static_cast<size_t>(b) % crotch.size()], Vector3{0.0f, -0.25f * a * tp.rnd(), 0.0f});
        const Vector3 end = onEnvelope(polar, az, 0.8f);
        const Vector3 mid = Vector3Add(Vector3Lerp(start, end, 0.5f), Vector3{0.0f, 0.12f * a, 0.0f});
        tp.line(start, mid, size, wood, 0.05f, 0.2f);
        tp.line(mid, end, size * 0.75f, wood, 0.2f, 0.35f);
        bouquet(end, 0.9f + 0.3f * tp.rnd());
        for (float side : {-1.0f, 1.0f}) {
            if (tp.rnd() > 0.8f) continue;
            const Vector3 tip = onEnvelope(std::clamp(polar + 0.25f * tp.rnd(), 0.2f, 1.6f), az + side * (0.5f + 0.3f * tp.rnd()), 0.9f);
            tp.line(mid, tip, size * 0.55f, wood, 0.25f, 0.4f);
            bouquet(tip, 0.7f + 0.25f * tp.rnd());
        }
    }
    bouquet(Vector3{p.x, cy + 0.72f * a, p.z}, 1.1f);
    const float spacing = st.spacing * tp.lodScale * 0.95f;
    for (size_t j = 0; j < lumps.size(); ++j) paintMass(tp, lumps, j, kit, y0, H, spacing, 0.25f);
    return lumps;
}

void buildRoundTree(const world::Prop& p, const TreeStyle& st, Color light, const TreeKit& kit, int lod,
                    std::vector<GlyphInstance>& out, PropGeometry& shadow, PropGeometry& fill) {
    TreePainter tp(p, st, light, kit, lod, out);
    const float H = p.height, R = p.radius;
    const float y0 = st.crownStart * H;
    const float a = 0.5f * (H - y0), cy = y0 + a;

    // Tronc ; fourchu : deux branches sous la couronne. Les branches de la
    // couronne partent de la fourche (crotch).
    const float trunkTop = st.fork ? 0.6f * y0 : y0 + 0.15f * a;
    tp.trunk(p.x, p.z + p.trunk * 0.5f, trunkTop, p.trunk);
    std::vector<Vector3> crotch;
    if (st.fork) {
        const float phi = tp.rnd() * PI;
        for (float sgn : {-1.0f, 1.0f}) {
            const Vector3 from{p.x, trunkTop, p.z + p.trunk * 0.5f};
            const Vector3 to{p.x + sgn * std::cos(phi) * 0.4f * R, y0 + 0.25f * a, p.z + sgn * std::sin(phi) * 0.4f * R};
            tp.line(from, to, std::clamp(p.trunk * 2.2f, 0.2f, 0.4f), st.trunk, 0.0f, 0.1f);
            crotch.push_back(to);
        }
    } else {
        crotch.push_back(Vector3{p.x, trunkTop, p.z + p.trunk * 0.5f});
    }

    const std::vector<Lump> lumps = bouquetsCrown(p, st, kit, tp, crotch, y0, a, cy);

    // Branches pendantes (saule, lianes) : rideaux de traits sous la couronne.
    if (st.strands > 0.0f) {
        const int count = static_cast<int>(st.strands * 2.0f * PI * R / (0.16f * tp.lodScale));
        for (int i = 0; i < count; ++i) {
            const float phi = tp.rnd() * 2.0f * PI, rr = R * (0.6f + 0.35f * tp.rnd());
            const float ys = cy - a * (0.2f + 0.3f * tp.rnd());
            const float len = ys * (0.45f + 0.4f * tp.rnd());
            const float x = p.x + std::cos(phi) * rr, z = p.z + std::sin(phi) * rr;
            const float size = tp.glyphSize() * 0.85f;
            for (float y = ys; y > ys - len; y -= size * 0.55f) {
                const float tone = 0.15f + 0.4f * (y - (ys - len)) / std::max(len, 0.1f) + tp.rnd() * 0.1f;
                if (tp.rnd() < 0.6f) {
                    tp.line(Vector3{x, y + 0.01f, z}, Vector3{x, y, z}, size,
                            Color{mixChannel(st.dark.r, light.r, tone), mixChannel(st.dark.g, light.g, tone),
                                  mixChannel(st.dark.b, light.b, tone), 255},
                            0.9f, 0.9f);
                } else {
                    tp.leaf(Vector3{x, y, z}, size, tone, 0.9f);
                }
            }
        }
    }

    // Ombre portée : ellipsoïde de la couronne, tronc.
    std::vector<Vector2> rings;
    for (int i = 0; i <= 6; ++i) {
        const float t = static_cast<float>(i) / 6.0f;
        const float yy = cy - a + 2.0f * a * t;
        const float e = (yy - cy) / a;
        rings.push_back(Vector2{p.y + yy, 0.85f * R * std::sqrt(std::max(1.0f - e * e, 0.0f))});
    }
    addLathe(shadow, p.x, p.z, rings, LatheMode::Shadow, WHITE);
    addCone(shadow, Vector3{p.x, p.y, p.z}, p.trunk * 1.2f, p.y + y0 + a * 0.3f);
    // Silhouette : chaque bouquet, un peu rétréci, ombré ; sauf ceux presque
    // entièrement cachés dans d'autres (sinon une boule nue apparaîtrait).
    const Vector3 sun = leafLight(kit);
    for (const Lump& l : lumps) {
        if (l.cover > 0.3f) addMassFill(fill, l, p.y, 0.86f, st.dark, light, sun);
    }
    addTrunkFill(fill, Vector3{p.x, p.y, p.z}, Vector3{p.x, p.y + trunkTop, p.z}, 0.45f * p.trunk, st.trunk);
}

// Palmier : tronc courbe et annelé (deux colonnes de traits, plus épais au
// pied), palmes larges qui montent puis retombent depuis le sommet. Une
// palme : la nervure, et de chaque côté des folioles en arêtes de poisson
// (un trait de la nervure vers le bord, qui retombe et file vers la
// pointe), plus longues au milieu de la palme. Dessous, la palme pleine
// (ruban vert ombré, plié le long de la nervure) bouche les trous entre les
// traits : on voit une feuille, pas un squelette de feuille.
void buildPalmTree(const world::Prop& p, const TreeStyle& st, Color light, const TreeKit& kit, int lod,
                   std::vector<GlyphInstance>& out, PropGeometry& shadow, PropGeometry& fill) {
    TreePainter tp(p, st, light, kit, lod, out);
    const float H = p.height, R = p.radius;
    const float lean = tp.rnd() * 2.0f * PI, bend = H * (0.08f + 0.22f * tp.rnd());
    auto trunkAt = [&](float t) {
        return Vector3{p.x + std::cos(lean) * bend * t * t, H * 0.94f * t, p.z + std::sin(lean) * bend * t * t};
    };
    // Tronc : deux colonnes de traits annelés (bandes claires et sombres).
    const float size = std::clamp(p.trunk * 3.0f, 0.26f, 0.5f) * std::min(tp.lodScale, 1.3f);
    const int segments = std::max(3, static_cast<int>(std::ceil(H * 0.94f / (size * 0.55f))));
    for (int i = 0; i < segments; ++i) {
        const float t0 = static_cast<float>(i) / segments, t1 = static_cast<float>(i + 1) / segments;
        const float half = 0.3f * size * (1.0f - 0.35f * t0);   // plus fin vers la tête
        for (float column : {-1.0f, 1.0f}) {
            const Vector3 off{column * half, 0.0f, 0.0f};
            tp.line(Vector3Add(trunkAt(t0), off), Vector3Add(trunkAt(t1), off), size * (1.0f - 0.25f * t0), st.trunk, 0.05f,
                    0.05f + 0.3f * t0, true);
        }
        // Anneaux : un trait en travers une fois sur deux.
        if ((i & 1) == 0) {
            const Vector3 c = trunkAt(t0);
            const Color ring{static_cast<unsigned char>(st.trunk.r * 0.75f), static_cast<unsigned char>(st.trunk.g * 0.75f),
                             static_cast<unsigned char>(st.trunk.b * 0.75f), 255};
            tp.line(Vector3{c.x - half, c.y, c.z}, Vector3{c.x + half, c.y, c.z}, size * 0.9f, ring, 0.05f, 0.05f + 0.3f * t0);
        }
    }
    const Vector3 top = trunkAt(1.0f);
    const Vector3 sun = leafLight(kit);
    const float glyph = st.glyphSize * tp.lodScale;
    auto colorAt = [&](float tone, unsigned char alpha) {
        tone = std::clamp(tone, 0.0f, 1.0f);
        return Color{mixChannel(st.dark.r, light.r, tone), mixChannel(st.dark.g, light.g, tone), mixChannel(st.dark.b, light.b, tone),
                     alpha};
    };
    for (int f = 0; f < st.fronds; ++f) {
        const float th = 2.0f * PI * static_cast<float>(f) / st.fronds + (tp.rnd() - 0.5f) * 0.5f;
        const float length = R * (0.8f + 0.35f * tp.rnd());
        const float droop = 0.7f + 0.35f * tp.rnd();   // combien la palme retombe
        const Vector3 dir{std::cos(th), 0.0f, std::sin(th)}, perp{-std::sin(th), 0.0f, std::cos(th)};
        auto at = [&](float s) {
            return Vector3{top.x + dir.x * length * s, top.y + length * (0.35f * s - droop * s * s), top.z + dir.z * length * s};
        };
        // Demi-largeur des folioles : nulle au départ, la plus grande au tiers, fine à la pointe.
        auto width = [&](float s) { return 0.2f * length * std::pow(std::sin(PI * std::min(s * 1.25f, 1.0f)), 0.7f) * (1.0f - 0.35f * s); };
        const int steps = std::max(5, static_cast<int>(length / (glyph * 0.5f)));
        for (int i = 1; i <= steps; ++i) {
            const float s0 = static_cast<float>(i - 1) / steps, s1 = static_cast<float>(i) / steps, sm = 0.5f * (s0 + s1);
            const Vector3 a = at(s0), b = at(s1), m = at(sm);
            const Vector3 along = Vector3Normalize(Vector3Subtract(b, a));
            const float flex0 = 0.4f + 0.6f * s0, flex1 = 0.4f + 0.6f * s1;
            tp.line(a, b, glyph, colorAt(0.45f + 0.25f * (1.0f - s1), 255), flex0, flex1);
            // Folioles : de part et d'autre, éclairées selon le côté.
            const float w = width(sm);
            for (float sgn : {-1.0f, 1.0f}) {
                const Vector3 out3 = Vector3Scale(perp, sgn);
                const Vector3 tip = Vector3Add(m, Vector3Add(Vector3Scale(out3, w), Vector3Add(Vector3Scale(along, 0.35f * w), Vector3{0.0f, -0.45f * w, 0.0f})));
                const Vector3 n = Vector3Normalize(Vector3Add(Vector3{0.0f, 1.0f, 0.0f}, Vector3Scale(out3, 0.8f)));
                const float lit = Vector3DotProduct(n, sun);
                const float tone = 0.2f + 0.45f * std::clamp((lit + 0.3f) / 1.3f, 0.0f, 1.0f) + 0.15f * (1.0f - s1) + (tp.rnd() - 0.5f) * 0.12f;
                if (w > glyph * 0.3f) tp.line(m, tip, glyph * 0.85f, colorAt(tone, 255), flex0, flex1 + 0.1f);
            }
        }
        // Palme pleine (vue 2D) : ruban plié le long de la nervure, un peu plus
        // étroit que les folioles ; couleur de l'éclairage de chaque face.
        constexpr int kStrip = 10;
        auto edge = [&](float s, float sgn) {
            const float w = 0.85f * width(s);
            const Vector3 c = at(s);
            return Vector3{c.x + perp.x * w * sgn + dir.x * 0.3f * w, p.y + c.y - 0.4f * w, c.z + perp.z * w * sgn + dir.z * 0.3f * w};
        };
        auto spine = [&](float s) {
            const Vector3 c = at(s);
            return Vector3{c.x, p.y + c.y, c.z};
        };
        for (int i = 0; i < kStrip; ++i) {
            const float s0 = static_cast<float>(i) / kStrip, s1 = static_cast<float>(i + 1) / kStrip;
            for (float sgn : {-1.0f, 1.0f}) {
                const Vector3 q[4] = {spine(s0), edge(s0, sgn), spine(s1), edge(s1, sgn)};
                Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(q[2], q[0]), Vector3Subtract(q[1], q[0])));
                if (n.y < 0.0f) n = Vector3Negate(n);
                const float lit = Vector3DotProduct(n, sun);
                const Color c = colorAt(0.03f + 0.27f * std::clamp((lit + 0.4f) / 1.2f, 0.0f, 1.0f), 200);
                for (const Vector3& v : {q[0], q[1], q[2], q[2], q[1], q[3]}) {
                    fill.positions.push_back(v);
                    fill.normals.push_back(n);
                    fill.colors.push_back(c);
                }
                fill.surfaces.push_back(Surface::Stone);
                fill.surfaces.push_back(Surface::Stone);
            }
        }
    }
    for (int i = 0; i < 4; ++i) {   // cœur et fruits
        tp.leaf(Vector3{top.x + (tp.rnd() - 0.5f) * 0.4f, top.y - 0.15f, top.z + (tp.rnd() - 0.5f) * 0.4f}, tp.glyphSize() * 1.2f,
                0.05f, 0.3f);
    }
    const std::vector<Vector2> crown{{p.y + top.y - 0.9f, R * 0.3f}, {p.y + top.y - 0.35f, R * 0.95f}, {p.y + top.y + 0.2f, R * 0.35f}};
    addLathe(shadow, top.x, top.z, crown, LatheMode::Shadow, WHITE);
    addCone(shadow, Vector3{p.x, p.y, p.z}, p.trunk * 1.4f, p.y + top.y);
    for (int i = 0; i < segments; ++i) {
        Vector3 a = trunkAt(static_cast<float>(i) / segments), b = trunkAt(static_cast<float>(i + 1) / segments);
        a.y += p.y;
        b.y += p.y;
        // Aplati dans le plan du pied (même règle que les autres silhouettes).
        a = Vector3{a.x, a.y + (p.z - a.z) / kit.k, p.z};
        b = Vector3{b.x, b.y + (p.z - b.z) / kit.k, p.z};
        // Âme du tronc : aussi large que les deux colonnes, brun sourd (pas
        // noir : le tronc se lit comme un volume, pas comme un trait).
        const float w = 0.42f * size * (1.0f - 0.3f * static_cast<float>(i) / segments);
        const Vector3 c[4] = {{a.x - w, a.y, a.z}, {a.x + w, a.y, a.z}, {b.x - w, b.y, b.z}, {b.x + w, b.y, b.z}};
        const Color bark{static_cast<unsigned char>(st.trunk.r * 0.45f), static_cast<unsigned char>(st.trunk.g * 0.45f),
                         static_cast<unsigned char>(st.trunk.b * 0.45f), 255};
        for (const Vector3& v : {c[0], c[1], c[2], c[1], c[3], c[2]}) {
            fill.positions.push_back(v);
            fill.normals.push_back(Vector3{0.0f, 0.0f, 1.0f});
            fill.colors.push_back(bark);
        }
        fill.surfaces.push_back(Surface::Stone);
        fill.surfaces.push_back(Surface::Stone);
    }
}

// Arbre mort : tronc un peu penché, branches nues qui montent en biais,
// une petite branche sur chacune.
void buildBareTree(const world::Prop& p, const TreeStyle& st, Color light, const TreeKit& kit, int lod,
                   std::vector<GlyphInstance>& out, PropGeometry& shadow, PropGeometry& fill) {
    TreePainter tp(p, st, light, kit, lod, out);
    const float H = p.height;
    const float lean = tp.rnd() * 2.0f * PI, bend = H * 0.06f * tp.rnd();
    const Vector3 base{p.x, 0.0f, p.z + p.trunk * 0.5f};
    const Vector3 top{p.x + std::cos(lean) * bend, H * 0.8f, p.z + p.trunk * 0.5f + std::sin(lean) * bend};
    const float size = std::clamp(p.trunk * 2.4f, 0.2f, 0.4f);
    tp.line(base, top, size, st.trunk, 0.0f, 0.1f);
    tp.line(top, Vector3{top.x, H, top.z}, size * 0.7f, st.trunk, 0.1f, 0.2f);
    const int branches = 3 + static_cast<int>(tp.rnd() * 3.0f);
    for (int i = 0; i < branches; ++i) {
        const float h = 0.35f + 0.45f * tp.rnd();
        const Vector3 from = Vector3Lerp(base, top, h / 0.8f);
        const float th = tp.rnd() * 2.0f * PI, elev = (35.0f + 30.0f * tp.rnd()) * DEG2RAD;
        const float length = H * (0.2f + 0.25f * tp.rnd()) * (1.0f - 0.4f * h);
        const Vector3 dir{std::cos(th) * std::cos(elev), std::sin(elev), std::sin(th) * std::cos(elev)};
        const Vector3 tip = Vector3Add(from, Vector3Scale(dir, length));
        tp.line(from, tip, size * 0.75f, st.trunk, 0.1f, 0.25f);
        const Vector3 mid = Vector3Lerp(from, tip, 0.5f);
        const float th2 = th + (tp.rnd() < 0.5f ? -0.7f : 0.7f), elev2 = elev + 15.0f * DEG2RAD;
        const Vector3 dir2{std::cos(th2) * std::cos(elev2), std::sin(elev2), std::sin(th2) * std::cos(elev2)};
        tp.line(mid, Vector3Add(mid, Vector3Scale(dir2, length * 0.5f)), size * 0.6f, st.trunk, 0.2f, 0.3f);
    }
    addCone(shadow, Vector3{p.x, p.y, p.z}, p.trunk * 1.5f, p.y + H * 0.8f);
    (void)fill;   // traits fins : pas de silhouette (elle se verrait comme une planche)
}

// Un arbre de l'espèce `st` : glyphes (hauteurs relatives au pied), ombre et
// silhouette pleine (vue 2D). Couleur claire : celle de l'espèce ou une de
// ses variantes, tirée par arbre.
void buildTree(const world::Prop& p, const TreeStyle& st, const TreeKit& kit, int lod, std::vector<GlyphInstance>& out,
               PropGeometry& shadow, PropGeometry& fill) {
    Color light = st.light;
    if (!st.variants.empty()) {
        const size_t pick = static_cast<size_t>(world::unitFloat(world::hash32(p.seed + 0x51ed27U)) *
                                                static_cast<float>(st.variants.size() + 1));
        if (pick > 0) light = st.variants[std::min(pick, st.variants.size()) - 1];
    }
    switch (st.shape) {
        case TreeStyle::Shape::Cone:
            buildConeTree(p, st, light, kit.leaves, kit.trunks, kit.moon, lod, out, shadow);
            addTreeFill(fill, p, st, kit.k);
            break;
        case TreeStyle::Shape::Round: buildRoundTree(p, st, light, kit, lod, out, shadow, fill); break;
        case TreeStyle::Shape::Palm: buildPalmTree(p, st, light, kit, lod, out, shadow, fill); break;
        case TreeStyle::Shape::Bare: buildBareTree(p, st, light, kit, lod, out, shadow, fill); break;
    }
}

// Pont en bois : fond du tablier plein (█, sombre), planches en travers (=)
// par-dessus, couchés à la hauteur du tablier ; poteaux (|) et garde-corps
// de chaque côté, debout, dont le symbole suit la direction du pont à
// l'écran (| / - \). k : vue 2D, hauteur -> écran.
void buildBridge(const world::Bridge& b, const std::vector<int>& deck, const std::vector<int>& lines,
                 const WoodStyle& wood, float k, int lod, std::vector<GlyphInstance>& flat,
                 std::vector<GlyphInstance>& upright) {
    if (deck.size() < 2) return;
    const float length = b.length();
    if (length < 0.5f) return;
    const Vector2 along{(b.bx - b.ax) / length, (b.bz - b.az) / length};
    const Vector2 across{-along.y, along.x};
    const Quaternion lieFlat = QuaternionFromAxisAngle(Vector3{1, 0, 0}, -PI / 2.0f);
    // Le symbole couché a son axe x en travers du pont (planches).
    const Quaternion turn = QuaternionFromAxisAngle(Vector3{0, 1, 0}, std::atan2(-across.y, across.x));
    const Quaternion lying = QuaternionMultiply(turn, lieFlat);
    const float scale = lod == 0 ? 1.0f : (lod == 1 ? 2.0f : 4.0f);
    std::uint32_t state = world::hash32(static_cast<std::uint32_t>(std::lround(b.ax * 10.0f)) ^
                                        static_cast<std::uint32_t>(std::lround(b.az * 10.0f)) * 0x9e3779b9U);
    auto rnd = [&state]() {
        state = world::hash32(state + 0x9e3779b9U);
        return world::unitFloat(state);
    };
    auto shade = [](Color c, float m) {
        return Color{static_cast<unsigned char>(std::min(255.0f, c.r * m)), static_cast<unsigned char>(std::min(255.0f, c.g * m)),
                     static_cast<unsigned char>(std::min(255.0f, c.b * m)), 255};
    };
    auto put = [&](std::vector<GlyphInstance>& out, float t, float side, float lift, float size, Quaternion q, Color c,
                   int glyph) {
        GlyphInstance g;
        g.x = b.ax + (b.bx - b.ax) * t + across.x * side;
        g.z = b.az + (b.bz - b.az) * t + across.y * side;
        g.y = b.deckHeight(t) + lift;
        g.size = size;
        setRotation(g, q);
        g.r = c.r;
        g.g = c.g;
        g.b = c.b;
        g.a = 0;
        g.glyph = static_cast<float>(glyph);
        out.push_back(g);
    };
    // Tablier : fond plein, puis rangées de planches. Le █ n'occupe que
    // ~60 % de la largeur de sa case : carrés deux fois plus grands que le
    // pas, pour qu'il ne reste pas de fente.
    const float step = 0.16f * scale;
    const float half = b.halfWidth;
    for (float s = 0.0f; s <= length; s += step) {
        for (float u = -half + 0.5f * step; u <= half - 0.5f * step + 1e-3f; u += step) {
            put(flat, s / length, u, 0.01f, step * 2.0f, lying, shade(wood.dark, 0.8f), deck[0]);
        }
    }
    const float plankStep = 0.25f * scale;
    for (float s = plankStep * 0.5f; s < length; s += plankStep) {
        const Color plank = shade(wood.light, 0.75f + 0.35f * rnd());
        for (float u = -half + 0.1f; u <= half - 0.1f; u += 0.16f * scale) {
            put(flat, s / length, u, 0.02f, 0.2f * scale, lying, plank, deck[1]);
        }
    }
    // Poteaux et garde-corps.
    const Quaternion facing = QuaternionIdentity();
    for (float sideSign : {-1.0f, 1.0f}) {
        const float side = sideSign * (half - 0.1f);
        const int posts = std::max(2, static_cast<int>(std::ceil(length / 1.6f)) + 1);
        for (int i = 0; i < posts; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(posts - 1);
            put(upright, t, side, 0.375f * 0.9f, 0.9f, facing, shade(wood.light, 1.25f), lines.empty() ? deck[0] : lines[0]);
        }
        if (lines.size() >= 4) {
            // Symbole du garde-corps selon sa direction à l'écran (haut = k y - z).
            const float dy = b.deckHeight(1.0f) - b.deckHeight(0.0f);
            float a = std::atan2(k * dy / length - along.y, along.x);
            if (a < 0.0f) a += PI;
            const int sector = a < PI / 8.0f || a >= 7.0f * PI / 8.0f ? 2 : a < 3.0f * PI / 8.0f ? 1 : a < 5.0f * PI / 8.0f ? 0 : 3;
            for (float s = 0.1f; s < length; s += 0.18f * scale) {
                put(upright, s / length, side, 0.8f, 0.34f, facing, shade(wood.light, 1.45f), lines[static_cast<size_t>(sector)]);
            }
        }
    }
}

// Bâtiments en glyphes. En vue 2D, on voit la façade sud et le toit ; les
// pignons est et ouest sont vus par la tranche, le mur nord est caché. Les
// sortes (world::BuildingType) :
//  - chaumière : soubassement de pierre, murs à colombages, toit raide
//    (faîte est-ouest), cheminée ;
//  - maison de ville : rez-de-chaussée en pierre, étage à colombages en
//    encorbellement (35 cm en avant), pignon sur rue (faîte nord-sud) ;
//  - longère : comme la maison de ville, faîte est-ouest, cheminée ;
//  - tour : ronde, en pierre, meurtrières, toit conique et girouette.
// Matières en glyphes : pierre (blocs ▓ de tons variés, joints ░), enduit (░)
// entre poteaux et poutres (| =) avec croix de Saint-André (/ \), porte en
// planches (|) sous un arc de pierre, fenêtres à petits carreaux (#) avec
// volets (▌ ▐) et appui (_), toit en bardeaux, ardoise, chaume ou tuiles,
// faîte affaissé, bord d'égout irrégulier, mousse. Derrière, une silhouette
// pleine (plus sombre) bouche les trous ; une forme pleine projette l'ombre.
// Symboles : kHouseSymbols, dans l'ordre de HouseGlyph.
const char* const kHouseSymbols = "|=[]▓#▒░^-_/\\Ov▌▐*~>,'()X█o";
enum HouseGlyph {
    kPipe, kBeam, kOpen, kClose, kDark, kLattice, kStone, kPlaster, kTile, kRidge, kSill, kSlash, kBackslash,
    kBarrel, kShingle, kShutterL, kShutterR, kStar, kTilde, kFlag, kComma, kQuote, kParenL, kParenR, kCross,
    kBlock, kRing, kHouseGlyphCount
};

struct HouseCell {
    int glyph = -1;   // -1 : rien
    Color color{0, 0, 0, 255};
};

Color tinted(Color c, float m) {
    return Color{static_cast<unsigned char>(std::clamp(c.r * m, 0.0f, 255.0f)),
                 static_cast<unsigned char>(std::clamp(c.g * m, 0.0f, 255.0f)),
                 static_cast<unsigned char>(std::clamp(c.b * m, 0.0f, 255.0f)), 255};
}

void buildGlyphHouse(const world::Prop& p, const std::vector<int>& sym, float k, int lod, std::vector<GlyphInstance>& out,
                     PropGeometry& fill, PropGeometry& shadow) {
    if (sym.size() < static_cast<size_t>(kHouseGlyphCount)) return;
    using world::BuildingType;
    static const Color kPlasters[] = {{204, 188, 150, 255}, {186, 172, 142, 255}, {214, 204, 180, 255}, {178, 158, 122, 255}};
    static const Color kStones[] = {{122, 118, 110, 255}, {134, 132, 128, 255}, {120, 116, 102, 255}, {110, 112, 118, 255}};
    static const Color kShutters[] = {{56, 86, 62, 255}, {114, 50, 40, 255}, {58, 68, 98, 255}, {92, 72, 42, 255}};
    // Couvertures : ardoise, bardeaux, chaume, tuiles.
    static const Color kRoofs[] = {{92, 98, 112, 255}, {118, 84, 54, 255}, {150, 126, 72, 255}, {150, 74, 54, 255}};
    const float s = lod == 0 ? 1.0f : (lod == 1 ? 1.6f : 2.5f);
    const std::uint32_t seed = p.seed;
    auto pickColor = [&](const Color* table, std::uint32_t salt) { return table[world::hash32(seed + salt) % 4U]; };
    const Color plaster = pickColor(kPlasters, 11U), stone = pickColor(kStones, 13U), shutter = pickColor(kShutters, 17U);
    const int roofKind = static_cast<int>(world::hash32(seed + 23U) % 4U);
    const Color roof = kRoofs[roofKind];
    const Color timber = tinted(Color{88, 62, 40, 255}, 0.85f + 0.3f * world::unitFloat(world::hash32(seed + 29U)));
    const Color doorWood{84, 58, 36, 255}, iron{64, 64, 70, 255}, glass{255, 206, 124, 255};
    auto cellRandom = [&](int a, int b, std::uint32_t salt) { return world::unitFloat(world::hash2(a, b, seed + salt)); };

    // Pose d'un glyphe debout, face à la caméra.
    auto put = [&](Vector3 at, float size, Color c, int glyph) {
        if (glyph < 0) return;
        GlyphInstance g;
        g.x = at.x;
        g.y = at.y;
        g.z = at.z;
        g.size = size;
        setRotation(g, QuaternionIdentity());
        g.r = c.r;
        g.g = c.g;
        g.b = c.b;
        g.a = 0;
        g.glyph = static_cast<float>(sym[static_cast<size_t>(glyph)]);
        out.push_back(g);
    };
    // Décalage vers la caméra le long du regard (0, 1, k) : même place à
    // l'écran, devant la silhouette pleine.
    auto towardCamera = [&](Vector3 v, float d) { return Vector3{v.x, v.y + d, v.z + d * k}; };

    const float cw = 0.15f * s, ch = 0.22f * s, cell = ch * 1.15f;

    // --- Matières des murs (u, v : m depuis le coin bas gauche du pan) ---
    auto stoneAt = [&](float u, float v) {
        constexpr float kCourse = 0.3f;
        const int row = static_cast<int>(std::floor(v / kCourse));
        const float offset = cellRandom(row, 0, 41U) * 0.6f;
        const float bw = 0.42f + 0.35f * cellRandom(row, 1, 43U);
        const float uu = u + offset;
        const int col = static_cast<int>(std::floor(uu / bw));
        const float fu = uu - static_cast<float>(col) * bw, fv = v - static_cast<float>(row) * kCourse;
        if (fu < 0.06f || fv < 0.05f) return HouseCell{kPlaster, tinted(stone, 0.42f)};
        const float tone = 0.7f + 0.5f * cellRandom(col, row, 47U);
        return HouseCell{cellRandom(col, row, 53U) < 0.2f ? kStone : kDark, tinted(stone, tone)};
    };
    auto plasterAt = [&](float u, float v) {
        const int i = static_cast<int>(u / cw), j = static_cast<int>(v / ch);
        return HouseCell{kPlaster, tinted(plaster, 0.8f + 0.2f * cellRandom(i, j, 59U))};
    };
    // Colombages : poteaux, sablières, croix de Saint-André (une travée sur
    // deux), enduit entre.
    auto timberAt = [&](float u, float v, float width, float height) {
        const int bays = std::max(1, static_cast<int>(std::lround(width / 1.3f)));
        const float bay = width / static_cast<float>(bays);
        const int index = std::min(static_cast<int>(u / bay), bays - 1);
        const float fu = u - static_cast<float>(index) * bay;
        if (fu < cw * 0.9f || u > width - cw * 0.9f) return HouseCell{kPipe, timber};
        if (v < ch * 0.9f || v > height - ch * 0.9f) return HouseCell{kBeam, timber};
        const float rise = fu * height / bay;
        const bool cross = ((index + static_cast<int>(seed)) & 1) == 0;
        if (std::fabs(v - rise) < 0.13f * s) return HouseCell{kSlash, timber};
        if (cross && std::fabs(v - (height - rise)) < 0.13f * s) return HouseCell{kBackslash, timber};
        return plasterAt(u, v);
    };

    // --- Ouvertures ---
    // Fenêtre : carreaux (#) éclairés, cadre, appui, volets.
    struct Window {
        float u, v, w, h;   // centre, largeur, hauteur
    };
    auto windowCell = [&](float u, float v, const Window& wnd, HouseCell& c) {
        const float du = std::fabs(u - wnd.u), dv = v - wnd.v;
        if (du < 0.5f * wnd.w && std::fabs(dv) < 0.5f * wnd.h) {
            c = HouseCell{kLattice, tinted(glass, 0.85f + 0.2f * cellRandom(static_cast<int>(u * 20.0f), static_cast<int>(v * 20.0f), 61U))};
            return true;
        }
        if (du < 0.5f * wnd.w + 0.09f && std::fabs(dv) < 0.5f * wnd.h + 0.09f) {
            c = HouseCell{dv < -0.5f * wnd.h ? kSill : (std::fabs(dv) > 0.5f * wnd.h ? kBeam : kPipe), timber};
            return true;
        }
        if (du < 0.5f * wnd.w + 0.4f && std::fabs(dv) < 0.5f * wnd.h + 0.05f) {
            c = HouseCell{u < wnd.u ? kShutterL : kShutterR, tinted(shutter, 0.85f + 0.2f * cellRandom(static_cast<int>(v * 10.0f), 0, 67U))};
            return true;
        }
        return false;
    };
    // Porte en planches sous un arc de pierre ; ferrures.
    auto doorCell = [&](float u, float v, float doorU, HouseCell& c) {
        constexpr float kHalf = 0.5f, kSpring = 1.55f;
        const float du = std::fabs(u - doorU);
        const float arch = v > kSpring ? std::sqrt(du * du + (v - kSpring) * (v - kSpring)) : du;
        if (arch < kHalf) {
            if ((v > 0.45f && v < 0.57f) || (v > 1.25f && v < 1.37f)) c = HouseCell{kBeam, iron};
            else c = HouseCell{kPipe, tinted(doorWood, 0.75f + 0.3f * cellRandom(static_cast<int>(u / cw), 0, 71U))};
            return true;
        }
        if (arch < kHalf + 0.2f && v < kSpring + kHalf + 0.2f) {
            c = HouseCell{kDark, tinted(stone, 1.15f + 0.15f * cellRandom(static_cast<int>(u / cw), static_cast<int>(v / ch), 73U))};
            return true;
        }
        return false;
    };

    // Pan de mur vertical (face sud) : grille de cases, matière par case.
    auto wall = [&](float xa, float width, float ya, float height, float z, auto&& material) {
        const int columns = std::max(1, static_cast<int>(std::lround(width / cw)));
        const int rows = std::max(1, static_cast<int>(std::lround(height / ch)));
        for (int j = 0; j < rows; ++j) {
            const float v = (static_cast<float>(j) + 0.5f) * height / static_cast<float>(rows);
            for (int i = 0; i < columns; ++i) {
                const float u = (static_cast<float>(i) + 0.5f) * width / static_cast<float>(columns);
                const HouseCell c = material(u, v);
                put(Vector3{xa + u, ya + v, z}, cell, c.color, c.glyph);
            }
        }
    };

    // Silhouette pleine et ombre.
    auto tri = [](PropGeometry& g, Vector3 a, Vector3 b, Vector3 c, Color color) {
        for (const Vector3& v : {a, b, c}) {
            g.positions.push_back(v);
            g.normals.push_back(Vector3{0.0f, 0.0f, 1.0f});
            g.colors.push_back(color);
        }
        g.surfaces.push_back(Surface::Stone);
    };
    auto quad = [&](PropGeometry& g, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color) {
        tri(g, a, b, c, color);
        tri(g, a, c, d, color);
    };

    // Toit en bardeaux : glyphe et couleur d'une case du toit (rangée r,
    // colonne i), avec mousse par taches.
    auto shingle = [&](float x, float z, int r, int i, float light) {
        HouseCell c;
        switch (roofKind) {
            case 0: c.glyph = (r & 1) ? kTile : kShingle; break;                     // ardoise
            case 1: c.glyph = kShingle; break;                                         // bardeaux
            case 2: c.glyph = ((i + r) & 1) ? kComma : kQuote; break;                 // chaume
            default: c.glyph = kTile; break;                                           // tuiles
        }
        const float tone = light * (0.8f + 0.35f * cellRandom(i, r, 79U));
        c.color = tinted(roof, tone);
        const float moss = world::fbm(x * 0.9f, z * 0.9f, seed + 83U, 2);
        if (moss > 0.62f && roofKind != 2) c.color = tinted(Color{70, 104, 58, 255}, tone * 0.9f);
        return c;
    };

    const float x0 = p.x - p.halfX, x1 = p.x + p.halfX, z0 = p.z - p.halfZ, z1 = p.z + p.halfZ;
    const float W = 2.0f * p.halfX, y0 = p.y;
    const float doorU = p.halfX + (world::unitFloat(world::hash32(seed + 5U)) - 0.5f) * (p.halfX - 0.9f);

    if (p.building == BuildingType::Tower) {
        // --- Tour ronde ---
        const float r = p.halfX, H = p.height;
        const int arcCells = std::max(6, static_cast<int>(PI * r / cw));
        const int rows = std::max(2, static_cast<int>(H / ch));
        for (int j = 0; j < rows; ++j) {
            const float v = (static_cast<float>(j) + 0.5f) * H / static_cast<float>(rows);
            for (int i = 0; i < arcCells; ++i) {
                const float a = PI * (static_cast<float>(i) + 0.5f) / static_cast<float>(arcCells);   // 0 est, pi ouest
                const float u = a * r;
                HouseCell c = stoneAt(u, v);
                const float front = std::fabs(a - 0.5f * PI) * r;   // m depuis l'axe de la façade
                // Meurtrières, porte.
                for (float sh : {3.0f, 5.6f}) {
                    if (sh < H - 1.0f && std::fabs(front - 0.9f) < 0.14f && std::fabs(v - sh) < 0.45f) c = HouseCell{kLattice, glass};
                }
                HouseCell d;
                if (p.doorSouth && doorCell(r * 0.5f * PI + (a - 0.5f * PI) * r, v, r * 0.5f * PI, d)) c = d;
                if (v > H - 0.35f) c = HouseCell{kBeam, tinted(stone, 0.8f)};   // corniche
                const Vector3 at{p.x + std::cos(a) * (r + 0.03f), y0 + v, p.z + std::sin(a) * (r + 0.03f)};
                put(at, cell, c.color, c.glyph);
            }
        }
        // Toit conique : rangées de la base débordante à la pointe.
        const float o = 0.45f, cone = p.roof, base = y0 + H - 0.1f;
        const int coneRows = std::max(3, static_cast<int>(std::hypot(r + o, cone) / (0.2f * s)));
        for (int j = 0; j < coneRows; ++j) {
            const float t = (static_cast<float>(j) + 0.5f) / static_cast<float>(coneRows);
            const float radius = (r + o) * (1.0f - t);
            // Tout le tour (la profondeur cache l'arrière) : pas de trou vers la pointe.
            const int around = std::max(3, static_cast<int>(2.0f * PI * radius / cw));
            for (int i = 0; i < around; ++i) {
                const float a = 2.0f * PI * (static_cast<float>(i) + 0.5f) / static_cast<float>(around);
                const float x = p.x + std::cos(a) * radius, z = p.z + std::sin(a) * radius;
                const HouseCell c = shingle(x, z, j, i, 1.5f + 0.5f * std::cos(a));
                put(towardCamera(Vector3{x, base + cone * t, z}, 0.3f), 0.2f * s * 1.6f, c.color, c.glyph);
            }
        }
        // Girouette : mât et fanion.
        put(Vector3{p.x, base + cone + 0.35f, p.z + 0.2f}, 0.7f, iron, kPipe);
        put(Vector3{p.x + 0.22f, base + cone + 0.55f, p.z + 0.2f}, 0.35f, Color{170, 40, 36, 255}, kFlag);
        // Silhouette et ombre : cylindre et cône.
        const std::vector<Vector2> body{{y0, r}, {y0 + H, r}, {base, r + o}, {base + cone, 0.05f}};
        addLathe(fill, p.x, p.z, body, LatheMode::Solid, tinted(stone, 0.3f));
        addLathe(shadow, p.x, p.z, body, LatheMode::Shadow, WHITE);
        return;
    }

    // --- Maisons ---
    const bool twoFloors = p.building != BuildingType::Cottage;
    const float groundH = twoFloors ? 2.4f : p.height, upperH = p.height - groundH;
    const float jetty = twoFloors ? 0.35f : 0.0f;
    const float plinth = 0.9f;   // chaumière : soubassement de pierre
    // Fenêtres : une tous les ~1,8 m, pas devant la porte.
    std::vector<Window> windows;
    for (float wu = 1.0f; wu < W - 0.7f; wu += 1.7f + 0.3f * cellRandom(static_cast<int>(wu * 10.0f), 1, 89U)) {
        if (p.doorSouth && std::fabs(wu - doorU) < 1.25f) continue;
        windows.push_back(Window{wu, twoFloors ? 1.35f : 1.4f, 0.55f, 0.7f});
        if (twoFloors) windows.push_back(Window{wu, groundH + 0.5f * upperH + 0.05f, 0.65f, 0.85f});
    }
    // Façade sud : rez-de-chaussée, puis étage en encorbellement.
    auto facade = [&](float u, float v, bool upper) {
        HouseCell c;
        const float vv = upper ? v + groundH : v;
        if (!upper && p.doorSouth && doorCell(u, v, doorU, c)) return c;
        for (const Window& wnd : windows) {
            if (windowCell(u, vv, wnd, c)) return c;
        }
        if (upper) return timberAt(u, v, W, upperH);
        if (twoFloors) return stoneAt(u, v);
        return v < plinth ? stoneAt(u, v) : timberAt(u, v - plinth, W, groundH - plinth);
    };
    wall(x0, W, y0, groundH, z1 + 0.03f, [&](float u, float v) { return facade(u, v, false); });
    if (twoFloors) {
        wall(x0, W, y0 + groundH, upperH, z1 + jetty + 0.03f, [&](float u, float v) { return facade(u, v, true); });
        // Poutre de l'encorbellement (bouts des solives).
        for (float u = 0.1f; u < W; u += 0.3f) put(Vector3{x0 + u, y0 + groundH + 0.05f, z1 + jetty + 0.05f}, cell, timber, kBeam);
    }
    const float frontZ = z1 + jetty;   // façade de l'étage (ou du rez-de-chaussée)
    const float wallTop = y0 + p.height;
    const Color wallFill = tinted(plaster, 0.28f), roofFill = tinted(roof, 0.22f);
    quad(fill, {x0, y0, z1}, {x1, y0, z1}, {x1, y0 + groundH, z1}, {x0, y0 + groundH, z1}, wallFill);
    if (twoFloors) quad(fill, {x0, y0 + groundH, frontZ}, {x1, y0 + groundH, frontZ}, {x1, wallTop, frontZ}, {x0, wallTop, frontZ}, wallFill);
    // Ombre : la boîte (toit compris plus bas).
    quad(shadow, {x0, y0, z1}, {x1, y0, z1}, {x1, wallTop, z1}, {x0, wallTop, z1}, WHITE);
    quad(shadow, {x0, y0, z0}, {x1, y0, z0}, {x1, wallTop, z0}, {x0, wallTop, z0}, WHITE);
    quad(shadow, {x0, y0, z0}, {x0, y0, z1}, {x0, wallTop, z1}, {x0, wallTop, z0}, WHITE);
    quad(shadow, {x1, y0, z0}, {x1, y0, z1}, {x1, wallTop, z1}, {x1, wallTop, z0}, WHITE);

    const float o = 0.55f;                                   // débord du toit
    const float sag = 0.1f + 0.04f * W;                      // affaissement du faîte au milieu
    if (p.building == BuildingType::Townhouse) {
        // Pignon sur rue : triangle au-dessus de l'étage, colombages.
        const float rise = p.roof, gz = frontZ + 0.03f;
        const int rows = std::max(2, static_cast<int>(rise / ch));
        for (int j = 0; j < rows; ++j) {
            const float v = (static_cast<float>(j) + 0.5f) * rise / static_cast<float>(rows);
            const float half = p.halfX * (1.0f - v / rise);
            for (float u = -half + 0.5f * cw; u < half; u += cw) {
                HouseCell c;
                const float au = std::fabs(u), av = v;
                if (au < 0.3f && av > 0.22f * rise && av < 0.22f * rise + 0.6f) c = HouseCell{kLattice, glass};   // lucarne
                else if (au < 0.4f && av > 0.22f * rise - 0.1f && av < 0.22f * rise + 0.7f) c = HouseCell{kPipe, timber};
                else if (au < cw * 0.6f && av > 0.22f * rise + 0.7f) c = HouseCell{kPipe, timber};                   // poinçon
                else if (std::fabs(av - 0.12f * rise) < ch * 0.5f) c = HouseCell{kBeam, timber};                    // entrait
                else if (half - au < cw * 1.1f) c = HouseCell{u < 0.0f ? kSlash : kBackslash, timber};
                else c = plasterAt(u + p.halfX, v);
                put(Vector3{p.x + u, wallTop + v, gz}, cell, c.color, c.glyph);
            }
        }
        tri(fill, {x0, wallTop, frontZ}, {x1, wallTop, frontZ}, {p.x, wallTop + rise, frontZ}, wallFill);
        // Deux pans (est, ouest) de l'égout au faîte nord-sud, du devant
        // (débord sur la rue) à l'arrière.
        const float zFront = frontZ + o, zBack = z0 - o;
        const float depth = zFront - zBack;
        const int along = std::max(2, static_cast<int>(depth / (0.2f * s)));
        const float drop = o * rise / std::max(p.halfX, 0.1f);
        for (int side = 0; side < 2; ++side) {
            const float sgn = side == 0 ? -1.0f : 1.0f;   // ouest, est
            const float light = side == 0 ? 1.45f : 1.85f;
            const float eaveX = p.x + sgn * (p.halfX + o);
            const int across = std::max(2, static_cast<int>((p.halfX + o) / cw));
            for (int r = 0; r < along; ++r) {
                const float z = zFront - (static_cast<float>(r) + 0.5f) * depth / static_cast<float>(along);
                const float sagHere = sag * std::sin(PI * (zFront - z) / depth);
                const float jag = 0.25f * (cellRandom(r, side, 97U) - 0.5f);   // bord d'égout irrégulier
                for (int i = 0; i < across; ++i) {
                    const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(across);   // 0 égout, 1 faîte
                    if (t < 0.06f + jag * 0.2f) continue;
                    const float x = eaveX + (p.x - eaveX) * t;
                    const float y = (wallTop - drop) + (rise + drop - sagHere) * t;
                    HouseCell c = shingle(x, z, i, r, light);
                    if (i == across - 1) c = HouseCell{kRidge, tinted(roof, light * 1.1f)};
                    put(towardCamera(Vector3{x, y, z}, 0.25f), 0.2f * s * 1.6f, c.color, c.glyph);
                }
            }
            // Rive (planche de bord) le long du pignon.
            for (int i = 0; i < across; ++i) {
                const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(across);
                const Vector3 at{eaveX + (p.x - eaveX) * t, (wallTop - drop) + (rise + drop) * t, zFront + 0.02f};
                put(towardCamera(at, 0.3f), 0.2f * s * 1.6f, timber, side == 0 ? kSlash : kBackslash);
            }
            quad(fill, {eaveX, wallTop - drop, zFront}, {eaveX, wallTop - drop, zBack}, {p.x, wallTop + rise, zBack},
                 {p.x, wallTop + rise, zFront}, tinted(roofFill, side == 0 ? 1.0f : 1.2f));
        }
        quad(shadow, {x0, wallTop, zFront}, {x1, wallTop, zFront}, {p.x, wallTop + rise, zFront}, {p.x, wallTop + rise, zFront}, WHITE);
        quad(shadow, {x0, wallTop, zFront}, {x0, wallTop, zBack}, {p.x, wallTop + rise, zBack}, {p.x, wallTop + rise, zFront}, WHITE);
        quad(shadow, {x1, wallTop, zFront}, {x1, wallTop, zBack}, {p.x, wallTop + rise, zBack}, {p.x, wallTop + rise, zFront}, WHITE);
    } else {
        // Toit à deux pans, faîte est-ouest affaissé au milieu.
        const float rise = p.roof;
        const float drop = o * rise / std::max(p.halfZ, 0.1f);
        const float span = W + 2.0f * o;
        const int columns = std::max(2, static_cast<int>(span / cw));
        for (int side = 0; side < 2; ++side) {
            const float eaveZ = side == 0 ? frontZ + o : z0 - o;
            const float light = side == 0 ? 1.5f : 2.0f;   // pan nord : vers la lune
            const float slope = std::hypot(eaveZ - p.z, rise + drop);
            const int rows = std::max(2, static_cast<int>(slope / (0.2f * s)));
            for (int i = 0; i < columns; ++i) {
                const float u = (static_cast<float>(i) + 0.5f) * span / static_cast<float>(columns);
                const float sagHere = sag * std::sin(PI * u / span);
                const float jag = 0.3f * (cellRandom(i, side, 101U) - 0.5f);
                for (int r = 0; r < rows; ++r) {
                    const float t = (static_cast<float>(r) + 0.5f) / static_cast<float>(rows);
                    if (t < 0.05f + jag * 0.25f) continue;
                    const float y = (wallTop - drop) + (rise + drop - sagHere) * t;
                    const float z = eaveZ + (p.z - eaveZ) * t;
                    HouseCell c = shingle(x0 - o + u, z, r, i, light);
                    if (r == rows - 1) c = HouseCell{kRidge, tinted(roof, light * 1.1f)};
                    put(towardCamera(Vector3{x0 - o + u, y, z}, 0.25f), 0.2f * s * 1.6f, c.color, c.glyph);
                }
            }
            quad(fill, {x0 - o, wallTop - drop, eaveZ}, {x1 + o, wallTop - drop, eaveZ}, {x1 + o, wallTop + rise, p.z},
                 {x0 - o, wallTop + rise, p.z}, tinted(roofFill, side == 0 ? 1.0f : 1.25f));
            quad(shadow, {x0, wallTop, eaveZ}, {x1, wallTop, eaveZ}, {x1, wallTop + rise, p.z}, {x0, wallTop + rise, p.z}, WHITE);
        }
        // Cheminée en pierre, près d'un pignon, sortant du faîte.
        if (cellRandom(0, 0, 103U) < 0.75f) {
            const float cx = cellRandom(1, 0, 107U) < 0.5f ? x0 + 0.9f : x1 - 0.9f;
            const float top = wallTop + rise + 0.9f;
            for (float y = wallTop + rise - 0.7f; y < top; y += ch) {
                for (float dx = -0.22f; dx <= 0.23f; dx += cw) {
                    const HouseCell c = y > top - ch ? HouseCell{kBeam, tinted(stone, 0.6f)} : stoneAt(dx + 0.3f, y - wallTop);
                    put(towardCamera(Vector3{cx + dx, y, p.z + 0.35f}, 0.35f), cell, c.color, c.glyph);
                }
            }
        }
    }

    // Abords : tonneaux, caisse, lanterne sur un poteau (près de la porte).
    if (p.doorSouth) {
        const float zf = z1 + 0.55f;
        if (cellRandom(2, 0, 109U) < 0.6f) {
            const float bx = x0 + doorU + (cellRandom(3, 0, 113U) < 0.5f ? -1.1f : 1.1f);
            put(Vector3{bx, y0 + 0.32f, zf}, 0.6f, tinted(doorWood, 1.3f), kBarrel);
            put(Vector3{bx + 0.45f, y0 + 0.28f, zf + 0.15f}, 0.52f, tinted(doorWood, 1.1f), kBarrel);
        }
        if (cellRandom(4, 0, 127U) < 0.4f) {
            put(Vector3{x0 + 0.5f, y0 + 0.28f, zf}, 0.5f, tinted(doorWood, 1.4f), kCross);
        }
        if (cellRandom(5, 0, 131U) < 0.5f) {
            // Lanterne de porte sur un poteau (sa lumière : LightPoint, même place).
            const float lx = x1 + 0.35f;
            const Color post{150, 110, 72, 255}, ironC{112, 114, 124, 255}, flameC{255, 222, 150, 255};
            for (float y = 0.12f; y < 1.25f; y += 0.22f) {
                put(Vector3{lx, y0 + y, zf}, 0.2f, tinted(post, 0.85f), kBlock);
                put(Vector3{lx + 0.03f, y0 + y, zf + 0.02f}, 0.19f, tinted(post, 1.3f), kPipe);
            }
            put(Vector3{lx, y0 + 1.78f, zf}, 0.3f, ironC, kTile);
            put(Vector3{lx - 0.14f, y0 + 1.5f, zf}, 0.36f, ironC, kOpen);
            put(Vector3{lx + 0.14f, y0 + 1.5f, zf}, 0.36f, ironC, kClose);
            put(Vector3{lx, y0 + 1.48f, zf + 0.03f}, 0.32f, flameC, kStar);
            put(Vector3{lx, y0 + 1.28f, zf}, 0.3f, ironC, kRidge);
        }
    }
}

// Lampadaire : poteau (|), potence (-), lanterne (# éclairé sous un
// chapeau ^). Sa lumière vient de la carte de lumière (LightPoint).
void buildLampPost(const world::Prop& p, const std::vector<int>& sym, std::vector<GlyphInstance>& out, PropGeometry& shadow) {
    if (sym.size() < static_cast<size_t>(kHouseGlyphCount)) return;
    using world::LampStyle;
    // Glyphe debout en (x, y, z) relatifs au pied ; flex > 0 : plie au vent
    // (flammes).
    auto put = [&](float x, float y, float z, float size, Color c, int glyph, float flex = 0.0f) {
        GlyphInstance g;
        g.x = p.x + x;
        g.y = p.y + y;
        g.z = p.z + z;
        g.size = size;
        setRotation(g, QuaternionIdentity());
        g.r = c.r;
        g.g = c.g;
        g.b = c.b;
        g.a = static_cast<unsigned char>(std::lround(std::clamp(flex, 0.0f, 1.0f) * 255.0f));
        g.glyph = static_cast<float>(sym[static_cast<size_t>(glyph)]);
        out.push_back(g);
    };
    std::uint32_t state = p.seed ^ 0x6a09e667U;
    auto rnd = [&state]() {
        state = world::hash32(state + 0x9e3779b9U);
        return world::unitFloat(state);
    };
    // Matières sombres : la lanterne les éclaire fort (silhouette sur le halo).
    const Color wood{30, 21, 14, 255}, darkWood{24, 17, 12, 255}, iron{28, 29, 34, 255};
    const Color flame{255, 222, 150, 255}, fire{255, 150, 60, 255}, ember{255, 96, 40, 255}, glass{255, 236, 190, 255};
    // Poteau vertical : bloc plein (█) et liseré clair (|) côté lune.
    auto post = [&](float x, float z, float y0, float y1, float width, Color c) {
        const float size = width * 1.7f, step = size * 0.7f;
        for (float y = y0 + 0.5f * size; y < y1; y += step) {
            put(x, y, z, size, tinted(c, 0.85f + 0.25f * rnd()), kBlock);
            put(x + 0.25f * width, y, z + 0.02f, size * 0.95f, tinted(c, 1.6f), kPipe);
        }
    };
    // Lanterne : chapeau (^), anneau, cage de fer ([ ]) autour d'une flamme
    // vive (* et '), fond (-). Centre en (x, y, z).
    auto lantern = [&](float x, float y, float z, float scale) {
        const float s = scale;
        put(x, y + 0.3f * s, z, 0.3f * s, iron, kTile);
        put(x, y + 0.42f * s, z, 0.16f * s, iron, kRing);
        put(x - 0.13f * s, y, z, 0.34f * s, iron, kOpen);
        put(x + 0.13f * s, y, z, 0.34f * s, iron, kClose);
        put(x, y - 0.02f * s, z + 0.03f, 0.3f * s, flame, kStar);
        put(x, y + 0.1f * s, z + 0.04f, 0.2f * s, glass, kQuote);
        put(x, y - 0.19f * s, z, 0.3f * s, iron, kRidge);
    };
    // Flammes nues (torche, brasero) : plusieurs langues qui plient au vent.
    auto flames = [&](float x, float y, float z, float width, int count) {
        for (int i = 0; i < count; ++i) {
            const float u = (rnd() - 0.5f) * width, h = rnd();
            const Color c = h < 0.3f ? ember : (h < 0.7f ? fire : flame);
            put(x + u, y + 0.08f + 0.3f * h, z + 0.03f, 0.22f + 0.14f * (1.0f - h), c, h < 0.5f ? kTile : kQuote, 0.6f + 0.4f * h);
        }
        put(x, y + 0.1f, z + 0.04f, 0.3f, flame, kStar, 0.5f);
    };
    const float ux = std::cos(p.yaw), uz = std::sin(p.yaw);   // vers la route
    switch (static_cast<LampStyle>(p.species)) {
        case LampStyle::Gallows: {
            // Potence : poteau de bois, bras vers la route avec une jambe de
            // force, lanterne pendue à une chaîne.
            post(0.0f, 0.0f, 0.0f, 2.55f, 0.14f, wood);
            put(0.0f, 2.62f, 0.0f, 0.24f, darkWood, kTile);
            for (float t = 0.1f; t <= 0.7f; t += 0.12f) put(ux * t, 2.45f, uz * t, 0.26f, darkWood, kBeam);
            for (float t = 0.08f; t <= 0.32f; t += 0.11f) put(ux * t, 2.18f + t, uz * t, 0.22f, darkWood, ux >= 0.0f ? kSlash : kBackslash);
            put(ux * 0.6f, 2.32f, uz * 0.6f, 0.16f, iron, kPipe);
            lantern(ux * 0.6f, 2.05f, uz * 0.6f, 1.4f);
            break;
        }
        case LampStyle::Pillar: {
            // Pilier de pierre (blocs de tons variés), chapiteau, lanterne.
            for (float y = 0.12f; y < 1.5f; y += 0.2f) {
                for (float x : {-0.13f, 0.0f, 0.13f}) {
                    put(x, y, 0.0f, 0.3f, tinted(Color{46, 45, 43, 255}, 0.75f + 0.45f * rnd()), rnd() < 0.2f ? kStone : kDark);
                }
            }
            for (float x : {-0.2f, 0.0f, 0.2f}) put(x, 1.55f, 0.02f, 0.26f, Color{56, 54, 50, 255}, kBeam);
            lantern(0.0f, 1.85f, 0.0f, 1.45f);
            break;
        }
        case LampStyle::Double: {
            // Fer forgé : poteau, traverse le long de la route, volutes, deux
            // lanternes pendues, fleuron.
            const float ax = -uz, az = ux;   // le long de la route
            post(0.0f, 0.0f, 0.0f, 2.85f, 0.1f, iron);
            put(0.0f, 2.95f, 0.0f, 0.24f, iron, kTile);
            for (float t = -0.65f; t <= 0.66f; t += 0.13f) put(ax * t, 2.72f, az * t, 0.24f, iron, kBeam);
            for (float sgn : {-1.0f, 1.0f}) {
                put(ax * 0.72f * sgn, 2.78f, az * 0.72f * sgn, 0.2f, iron, kRing);
                put(ax * 0.65f * sgn, 2.6f, az * 0.65f * sgn, 0.16f, iron, kPipe);
                lantern(ax * 0.65f * sgn, 2.35f, az * 0.65f * sgn, 1.25f);
            }
            break;
        }
        case LampStyle::Torch: {
            // Torchère : perche de bois, tête enveloppée, flamme nue.
            post(0.0f, 0.0f, 0.0f, 1.85f, 0.1f, darkWood);
            put(0.0f, 1.9f, 0.02f, 0.26f, Color{46, 30, 18, 255}, kLattice);
            flames(0.0f, 1.95f, 0.0f, 0.2f, 6);
            break;
        }
        case LampStyle::Brazier: {
            // Brasero : trépied de fer, panier, braises et flammes.
            for (float t = 0.15f; t < 1.0f; t += 0.2f) {
                put(-0.28f * (1.0f - t), t, 0.0f, 0.24f, iron, kBackslash);
                put(0.28f * (1.0f - t), t, 0.0f, 0.24f, iron, kSlash);
                put(0.0f, t, -0.05f, 0.2f, tinted(iron, 0.8f), kPipe);
            }
            put(-0.26f, 1.08f, 0.0f, 0.28f, iron, kBackslash);
            put(0.26f, 1.08f, 0.0f, 0.28f, iron, kSlash);
            for (float x = -0.15f; x <= 0.16f; x += 0.15f) put(x, 0.98f, 0.0f, 0.26f, iron, kSill);
            for (float x = -0.16f; x <= 0.17f; x += 0.08f) put(x, 1.1f, 0.03f, 0.18f, rnd() < 0.5f ? ember : fire, kStar);
            flames(0.0f, 1.15f, 0.0f, 0.34f, 9);
            break;
        }
    }
    addCone(shadow, Vector3{p.x, p.y, p.z}, 0.14f, p.y + p.height);
}

// Bois mort : souche (anneau d'écorce et dessus en cernes) ou tronc couché
// (traits le long de l'axe, bouts en cernes). Glyphes debout, rigides.
void buildWood(const world::Prop& p, const WoodStyle& st, const std::vector<int>& bark, const std::vector<int>& rings,
               const std::vector<int>& logs, Vector3 moonDir, std::vector<GlyphInstance>& out, PropGeometry& shadow) {
    if (bark.empty() || rings.empty() || logs.empty()) return;
    std::uint32_t state = p.seed;
    auto rnd = [&state]() {
        state = world::hash32(state + 0x9e3779b9U);
        return world::unitFloat(state);
    };
    const Vector2 moon = Vector2Normalize(Vector2{moonDir.x, moonDir.z});
    const Vector3 up{0.0f, 1.0f, 0.0f};
    auto pick = [&](const std::vector<int>& set, float tone) {
        const float pos = std::clamp(tone + (rnd() - 0.5f) * 0.4f, 0.0f, 0.999f);
        return static_cast<float>(set[static_cast<size_t>(pos * static_cast<float>(set.size()))]);
    };
    auto glyph = [&](float x, float y, float z, float size, float tone, float glyphIndex) {
        GlyphInstance g;
        g.x = x;
        g.y = p.y + y;
        g.z = z;
        g.size = size;
        setRotation(g, QuaternionFromAxisAngle(up, (rnd() - 0.5f) * 0.3f));
        setColor(g, st.dark, st.light, std::clamp(tone, 0.0f, 1.0f), 0.0f);
        g.glyph = glyphIndex;
        out.push_back(g);
    };
    const float s = st.glyphSize;
    if (p.kind == world::PropKind::Stump) {
        // Écorce : anneau de traits, du sol au dessus.
        const int around = std::max(6, static_cast<int>(2.0f * PI * p.radius / (s * 0.7f)));
        for (float y = s * 0.45f; y < p.height; y += s * 0.7f) {
            for (int k = 0; k < around; ++k) {
                const float a = 2.0f * PI * (static_cast<float>(k) + rnd() * 0.5f) / static_cast<float>(around);
                const float facing = 0.5f + 0.5f * (std::cos(a) * moon.x + std::sin(a) * moon.y);
                const float tone = 0.15f + 0.35f * y / p.height + 0.3f * facing;
                glyph(p.x + std::cos(a) * p.radius, y, p.z + std::sin(a) * p.radius, s, tone, pick(bark, tone));
            }
        }
        // Dessus : cernes (plus clairs, bois nu).
        const int top = std::max(3, static_cast<int>(PI * p.radius * p.radius / (s * s * 0.5f)));
        for (int k = 0; k < top; ++k) {
            const float a = rnd() * 2.0f * PI, d = std::sqrt(rnd()) * p.radius * 0.85f;
            glyph(p.x + std::cos(a) * d, p.height + s * 0.2f, p.z + std::sin(a) * d, s * 0.9f, 0.75f + 0.2f * rnd(),
                  pick(rings, 0.5f));
        }
        addCone(shadow, Vector3{p.x, p.y, p.z}, p.radius, p.y + p.height);
        return;
    }
    // Tronc couché : deux rangées de traits le long de l'axe (dessus clair,
    // flanc sombre), cernes aux deux bouts.
    const Vector2 axis{std::cos(p.yaw), std::sin(p.yaw)};
    const int steps = std::max(3, static_cast<int>(2.0f * p.radius / (s * 0.6f)));
    for (int k = 0; k <= steps; ++k) {
        const float t = -1.0f + 2.0f * static_cast<float>(k) / static_cast<float>(steps);
        const float x = p.x + axis.x * p.radius * t, z = p.z + axis.y * p.radius * t;
        glyph(x, p.trunk * 0.7f, z, s, 0.25f + 0.15f * rnd(), pick(logs, 0.3f));
        glyph(x, p.trunk * 1.5f, z, s, 0.6f + 0.25f * rnd(), pick(logs, 0.7f));
        if (k % 3 == 0) addCone(shadow, Vector3{x, p.y, z}, p.trunk, p.y + 2.0f * p.trunk);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        glyph(p.x + axis.x * p.radius * sgn, p.trunk, p.z + axis.y * p.radius * sgn, s * 1.3f, 0.7f, pick(rings, 0.6f));
    }
}

// Décor : une grappe de glyphes selon la forme de sa recette, centrée en
// (cx, cz) au sol groundY. `shade` = lumière du relief (1 = plat) ; `biomeTint`
// = teinte du biome (pas sur les sommets : les fleurs gardent leur couleur).
void buildDecorCluster(const DecorRecipe& r, const std::vector<int>& glyphs, const std::vector<int>& accents,
                       std::uint32_t seed, float cx, float cz, float groundY, float shade, Vector3 biomeTint, int lod,
                       Vector3 moonDir, std::vector<GlyphInstance>& upright, std::vector<GlyphInstance>& flat) {
    if (glyphs.empty()) return;
    std::uint32_t state = seed;
    auto rnd = [&state]() {
        state = world::hash32(state + 0x9e3779b9U);
        return world::unitFloat(state);
    };
    const Vector2 moon = Vector2Normalize(Vector2{moonDir.x, moonDir.z});
    const Vector3 up{0.0f, 1.0f, 0.0f};
    const Quaternion lieFlat = QuaternionFromAxisAngle(Vector3{1, 0, 0}, -PI / 2.0f);
    const float lodSize = lod == 0 ? 1.0f : 1.5f;
    const float radius = r.radiusMin + (r.radiusMax - r.radiusMin) * rnd();
    int count = r.countMin + static_cast<int>(rnd() * static_cast<float>(r.countMax - r.countMin + 1));
    if (lod > 0) count = std::max(1, count / 2);
    const Color accent = r.accentColors.empty()
                             ? r.light
                             : r.accentColors[static_cast<size_t>(rnd() * r.accentColors.size()) % r.accentColors.size()];

    auto emit = [&](float x, float y, float z, float size, float tone, float flex, bool lying, bool isAccent) {
        GlyphInstance g;
        g.x = x;
        g.z = z;
        g.size = size * lodSize;
        g.y = groundY + (lying ? 0.006f : std::max(y, 0.375f * g.size));
        const Quaternion turn = QuaternionFromAxisAngle(up, (rnd() * 2.0f - 1.0f) * (lying ? PI : 0.35f));
        setRotation(g, lying ? QuaternionMultiply(turn, lieFlat) : turn);
        tone = std::clamp(tone, 0.0f, 1.0f);
        const std::vector<int>& set = isAccent && !accents.empty() ? accents : glyphs;
        if (isAccent && !accents.empty()) {
            const float k = 0.6f + 0.4f * tone;
            g.r = static_cast<unsigned char>(std::min(255.0f, accent.r * k * shade));
            g.g = static_cast<unsigned char>(std::min(255.0f, accent.g * k * shade));
            g.b = static_cast<unsigned char>(std::min(255.0f, accent.b * k * shade));
            g.a = static_cast<unsigned char>(std::lround(std::clamp(flex, 0.0f, 1.0f) * 255.0f));
        } else {
            setColor(g, r.dark, r.light, tone, flex);
            tint(g, Vector3Scale(biomeTint, shade));
        }
        const float pos = std::clamp(tone + (rnd() - 0.5f) * 0.3f, 0.0f, 0.999f);
        g.glyph = static_cast<float>(set[static_cast<size_t>(pos * static_cast<float>(set.size()))]);
        (lying ? flat : upright).push_back(g);
    };
    auto size = [&]() { return r.sizeMin + (r.sizeMax - r.sizeMin) * rnd(); };

    switch (r.shape) {
        case DecorRecipe::Shape::Dome:
            // Buisson : glyphes dans une demi-sphère ; haut et côté lune clairs.
            for (int k = 0; k < count; ++k) {
                const float a = rnd() * 2.0f * PI, e = std::sqrt(rnd()), d = e * radius;
                const float y = r.height * std::sqrt(std::max(1.0f - e * e, 0.0f)) * (0.35f + 0.65f * rnd());
                const float facing = 0.5f + 0.5f * (std::cos(a) * moon.x + std::sin(a) * moon.y);
                const float h = r.height > 0.0f ? y / r.height : 0.0f;
                const float tone = 0.1f + 0.45f * h + 0.3f * facing * e + (rnd() - 0.5f) * 0.2f;
                emit(cx + std::cos(a) * d, y, cz + std::sin(a) * d, size(), tone, r.flex * (0.3f + 0.7f * h), false, false);
            }
            break;
        case DecorRecipe::Shape::Tuft:
            // Touffe : tiges serrées de hauteurs variées ; sommets à part (fleurs).
            for (int k = 0; k < count; ++k) {
                const float a = rnd() * 2.0f * PI, d = std::sqrt(rnd()) * radius;
                const float h = 0.3f + 0.7f * rnd();
                const bool isAccent = !accents.empty() && rnd() < 0.45f;
                const float y = r.height * (isAccent ? 0.85f + 0.15f * rnd() : h);
                emit(cx + std::cos(a) * d, y, cz + std::sin(a) * d, size() * (isAccent ? 1.3f : 1.0f),
                     isAccent ? 0.75f + 0.25f * rnd() : 0.2f + 0.6f * h + (rnd() - 0.5f) * 0.2f, r.flex * (0.4f + 0.6f * h),
                     false, isAccent);
            }
            break;
        case DecorRecipe::Shape::Fan: {
            // Fougère : frondes qui partent du centre, montent puis retombent.
            const int fronds = std::max(3, count / 4);
            const int perFrond = std::max(2, count / fronds);
            const float start = rnd() * 2.0f * PI;
            for (int f = 0; f < fronds; ++f) {
                const float a = start + 2.0f * PI * static_cast<float>(f) / static_cast<float>(fronds) + (rnd() - 0.5f) * 0.5f;
                const float facing = 0.5f + 0.5f * (std::cos(a) * moon.x + std::sin(a) * moon.y);
                for (int k = 1; k <= perFrond; ++k) {
                    const float t = static_cast<float>(k) / static_cast<float>(perFrond);
                    const float y = r.height * std::sin(PI * (0.15f + 0.7f * t));
                    emit(cx + std::cos(a) * radius * t, y, cz + std::sin(a) * radius * t, size() * (1.1f - 0.4f * t),
                         0.2f + 0.35f * t + 0.3f * facing + (rnd() - 0.5f) * 0.15f, r.flex * t, false, false);
                }
            }
            break;
        }
        case DecorRecipe::Shape::Flat:
            // Galets, feuilles mortes : glyphes couchés au sol.
            for (int k = 0; k < count; ++k) {
                const float a = rnd() * 2.0f * PI, d = std::sqrt(rnd()) * radius;
                emit(cx + std::cos(a) * d, 0.0f, cz + std::sin(a) * d, size(), 0.25f + 0.6f * rnd(), 0.0f, true, false);
            }
            break;
    }
}

}  // namespace

std::vector<int> glyphIndices(const std::string& symbols, const GlyphAtlas& atlas) {
    return atlasIndices(symbols, atlas);
}

const char* houseSymbols() {
    return kHouseSymbols;
}

GroundGlyphs buildGroundChunk(const GroundContext& ctx, float x0, float z0, float size, int lod) {
    GroundGlyphs result;
    const world::Island& island = ctx.island;

    // Objets proches de la zone, cherchés une seule fois. Carte d'occupation
    // (cases de 25 cm) : pas d'herbe sous la pierre ni dans un tronc.
    std::vector<world::Prop> nearby;
    const float half = size * 0.5f;
    if (ctx.props) {
        ctx.props->forEachNear(x0 + half, z0 + half, half * 1.5f, [&](const world::Prop& p) { nearby.push_back(p); });
    }
    constexpr float kOccupancyCell = 0.25f;
    const int occupancySide = static_cast<int>(std::ceil(size / kOccupancyCell));
    std::vector<std::uint8_t> occupied(static_cast<size_t>(occupancySide) * occupancySide, 0);
    for (const world::Prop& p : nearby) {
        // Tronc couché : les cases proches de son axe.
        if (p.kind == world::PropKind::Log) {
            const Vector2 axis{std::cos(p.yaw), std::sin(p.yaw)};
            const float reach = p.radius + p.trunk;
            const int i0 = std::max(static_cast<int>(std::floor((p.x - reach - x0) / kOccupancyCell)), 0);
            const int i1 = std::min(static_cast<int>(std::floor((p.x + reach - x0) / kOccupancyCell)), occupancySide - 1);
            const int j0 = std::max(static_cast<int>(std::floor((p.z - reach - z0) / kOccupancyCell)), 0);
            const int j1 = std::min(static_cast<int>(std::floor((p.z + reach - z0) / kOccupancyCell)), occupancySide - 1);
            for (int j = j0; j <= j1; ++j) {
                for (int i = i0; i <= i1; ++i) {
                    const float dx = x0 + (static_cast<float>(i) + 0.5f) * kOccupancyCell - p.x;
                    const float dz = z0 + (static_cast<float>(j) + 0.5f) * kOccupancyCell - p.z;
                    const float along = std::clamp(dx * axis.x + dz * axis.y, -p.radius, p.radius);
                    const float ox = dx - axis.x * along, oz = dz - axis.y * along;
                    if (ox * ox + oz * oz < p.trunk * p.trunk) occupied[static_cast<size_t>(j) * occupancySide + i] = 1;
                }
            }
            continue;
        }
        // Maison : tout son rectangle.
        if (p.kind == world::PropKind::Building) {
            for (int j = 0; j < occupancySide; ++j) {
                for (int i = 0; i < occupancySide; ++i) {
                    const float x = x0 + (static_cast<float>(i) + 0.5f) * kOccupancyCell;
                    const float z = z0 + (static_cast<float>(j) + 0.5f) * kOccupancyCell;
                    if (world::insideBuilding(p, x, z, 0.1f)) occupied[static_cast<size_t>(j) * occupancySide + i] = 1;
                }
            }
            continue;
        }
        // Seulement 70 % du rayon des rochers : à leur pied (plus étroits au
        // ras du sol), l'herbe pousse.
        const float r = p.kind == world::PropKind::Tree    ? p.trunk * 1.3f
                        : p.kind == world::PropKind::Stump ? p.radius
                                                           : p.radius * 0.7f;
        const int i0 = std::max(static_cast<int>(std::floor((p.x - r - x0) / kOccupancyCell)), 0);
        const int i1 = std::min(static_cast<int>(std::floor((p.x + r - x0) / kOccupancyCell)), occupancySide - 1);
        const int j0 = std::max(static_cast<int>(std::floor((p.z - r - z0) / kOccupancyCell)), 0);
        const int j1 = std::min(static_cast<int>(std::floor((p.z + r - z0) / kOccupancyCell)), occupancySide - 1);
        for (int j = j0; j <= j1; ++j) {
            for (int i = i0; i <= i1; ++i) {
                const float cx = x0 + (static_cast<float>(i) + 0.5f) * kOccupancyCell - p.x;
                const float cz = z0 + (static_cast<float>(j) + 0.5f) * kOccupancyCell - p.z;
                if (cx * cx + cz * cz < r * r) occupied[static_cast<size_t>(j) * occupancySide + i] = 1;
            }
        }
    }
    // Ponts : rien ne pousse sous le tablier (il le recouvre).
    for (const world::Bridge& b : island.bridges()) {
        const float r = b.halfWidth + 0.2f;
        if (std::max(b.ax, b.bx) + r < x0 || std::min(b.ax, b.bx) - r > x0 + size ||
            std::max(b.az, b.bz) + r < z0 || std::min(b.az, b.bz) - r > z0 + size) {
            continue;
        }
        const float dx = b.bx - b.ax, dz = b.bz - b.az, len2 = std::max(dx * dx + dz * dz, 1e-4f);
        for (int j = 0; j < occupancySide; ++j) {
            for (int i = 0; i < occupancySide; ++i) {
                const float x = x0 + (static_cast<float>(i) + 0.5f) * kOccupancyCell;
                const float z = z0 + (static_cast<float>(j) + 0.5f) * kOccupancyCell;
                const float t = ((x - b.ax) * dx + (z - b.az) * dz) / len2;
                if (t < 0.0f || t > 1.0f) continue;
                if (std::fabs((x - b.ax) * dz - (z - b.az) * dx) / std::sqrt(len2) < r) {
                    occupied[static_cast<size_t>(j) * occupancySide + i] = 1;
                }
            }
        }
    }
    auto blocked = [&](float x, float z) {
        const int i = std::min(static_cast<int>((x - x0) / kOccupancyCell), occupancySide - 1);
        const int j = std::min(static_cast<int>((z - z0) / kOccupancyCell), occupancySide - 1);
        return occupied[static_cast<size_t>(j) * occupancySide + i] != 0;
    };

    // Glyphe couché sur le sol : le carré (plan XY, normale +Z) bascule de
    // -90° autour de X. Sa normale pointe alors vers le haut (+Y) et le haut
    // du symbole vers -Z, donc il se lit à l'endroit depuis la caméra.
    const Quaternion lieFlat = QuaternionFromAxisAngle(Vector3{1, 0, 0}, -PI / 2.0f);

    // Niveau de détail : au loin, le pas de la grille double (4 fois moins
    // de glyphes) et les glyphes doublent de taille : la surface couverte
    // reste la même, pas de changement de teinte d'un niveau à l'autre.
    // Brins debout : seulement au niveau 0 (le shader les efface en fondu
    // entre 28 et 42 m, avant la frontière avec le niveau 1).
    const float spacingScale = lod == 0 ? 1.0f : (lod == 1 ? 2.0f : 4.0f);
    const float flatSizeScale = spacingScale;   // même couverture du sol à chaque niveau
    const float uprightSizeScale = 1.0f;

    // Relief dans la zone ? Sinon (cas le plus courant) : sol plat, aucun
    // calcul de hauteur.
    const bool relief = island.terrainBounds().overlaps(x0, z0, x0 + size, z0 + size);
    const float cliffSlope = ctx.materials.terrain.cliffSlope;
    // Ombre de la lune portée par le relief : direction (au sol) et montée
    // par mètre parcouru vers la lune (mêmes réglages que les ombres des
    // objets : shadow_length allonge l'ombre).
    const Vector3 moon = Vector3Normalize(ctx.materials.light.moonDirection);
    const Vector2 moonFlat = Vector2Normalize(Vector2{moon.x, moon.z});
    const float moonRise = moon.y / std::max(Vector2Length(Vector2{moon.x, moon.z}), 0.05f) /
                           std::max(ctx.materials.light.shadowLength, 0.1f);
    // Lumière reçue par le sol selon sa pente et l'ombre du relief : facteur
    // appliqué à la couleur des glyphes (1 = sol plat éclairé).
    auto terrainShade = [&](float x, float z, float h) {
        float nx, ny, nz;
        island.normalAt(x, z, nx, ny, nz);
        const float flat = moon.y + 0.35f;
        float shade = std::clamp((nx * moon.x + ny * moon.y + nz * moon.z + 0.35f) / flat, 0.45f, 1.35f);
        // Ombre : en marchant vers la lune, le relief passe-t-il au-dessus
        // du rayon ?
        for (int k = 1; k <= 10; ++k) {
            const float t = 0.45f * static_cast<float>(k);
            if (island.heightAt(x + moonFlat.x * t, z + moonFlat.y * t) > h + t * moonRise + 0.05f) {
                shade *= 1.0f - 0.75f * ctx.materials.light.shadowStrength;
                break;
            }
        }
        // Les hauteurs un peu plus claires : le plateau se détache du bas.
        return shade * (1.0f + 0.07f * h);
    };
    // Grille du relief de la zone (cases de 25 cm) : hauteur, pente et
    // lumière calculées une fois par nœud, puis interpolées pour chaque
    // glyphe (bien moins de calculs que glyphe par glyphe).
    constexpr float kReliefCell = 0.25f;
    const int reliefSide = relief ? static_cast<int>(std::ceil(size / kReliefCell)) + 1 : 0;
    std::vector<float> gridHeight, gridSlope, gridShade;
    if (relief) {
        const size_t n = static_cast<size_t>(reliefSide) * reliefSide;
        gridHeight.resize(n);
        gridSlope.resize(n);
        gridShade.resize(n);
        for (int j = 0; j < reliefSide; ++j) {
            for (int i = 0; i < reliefSide; ++i) {
                const float x = x0 + static_cast<float>(i) * kReliefCell;
                const float z = z0 + static_cast<float>(j) * kReliefCell;
                const size_t k = static_cast<size_t>(j) * reliefSide + i;
                gridHeight[k] = island.heightAt(x, z);
                gridSlope[k] = gridHeight[k] > 0.005f ? island.slopeAt(x, z) : 0.0f;
                gridShade[k] = terrainShade(x, z, gridHeight[k]);
            }
        }
    }
    // Valeur interpolée (bilinéaire) d'une grille au point (x, z).
    auto sampleGrid = [&](const std::vector<float>& grid, float x, float z) {
        const float fx = std::clamp((x - x0) / kReliefCell, 0.0f, static_cast<float>(reliefSide - 1) - 0.001f);
        const float fz = std::clamp((z - z0) / kReliefCell, 0.0f, static_cast<float>(reliefSide - 1) - 0.001f);
        const int i = static_cast<int>(fx), j = static_cast<int>(fz);
        const float tx = fx - static_cast<float>(i), tz = fz - static_cast<float>(j);
        const size_t k = static_cast<size_t>(j) * reliefSide + i;
        const float a = grid[k] + (grid[k + 1] - grid[k]) * tx;
        const float b = grid[k + reliefSide] + (grid[k + reliefSide + 1] - grid[k + reliefSide]) * tx;
        return a + (b - a) * tz;
    };

    // Couches de sol. `variant` distingue deux couches d'une même matière
    // (hasards de placement différents).
    struct Layer {
        world::Ground ground;
        const GroundRecipe* recipe;
        const std::vector<int>* glyphs;
        std::uint32_t variant;
        bool path = false;   // terre battue : là où passe un sentier (herbe ou sable)
    };
    const Layer layers[] = {
        {world::Ground::Sand, &ctx.materials.sand, &ctx.sandGlyphs, 0},
        {world::Ground::Snow, &ctx.materials.snow, &ctx.snowGlyphs, 0},
        {world::Ground::Grass, &ctx.materials.grass, &ctx.grassGlyphs, 0},
        {world::Ground::Grass, &ctx.materials.blades, &ctx.bladeGlyphs, 1},
        {world::Ground::Grass, &ctx.materials.path.ground, &ctx.pathGlyphs, 2, true},
    };

    // Sentiers : grille de 50 cm (le tracé est un bruit coûteux), interpolée.
    constexpr float kPathCell = 0.5f;
    const bool paths = ctx.materials.path.paths.enabled && !ctx.pathGlyphs.empty();
    const int pathSide = paths ? static_cast<int>(std::ceil(size / kPathCell)) + 1 : 0;
    std::vector<float> gridPath;
    bool anyPath = false;
    if (paths) {
        gridPath.resize(static_cast<size_t>(pathSide) * pathSide);
        for (int j = 0; j < pathSide; ++j) {
            for (int i = 0; i < pathSide; ++i) {
                const float v = island.pathAt(x0 + static_cast<float>(i) * kPathCell, z0 + static_cast<float>(j) * kPathCell);
                gridPath[static_cast<size_t>(j) * pathSide + i] = v;
                anyPath = anyPath || v > 0.0f;
            }
        }
    }
    auto pathAt = [&](float x, float z) {
        if (!anyPath) return 0.0f;
        const float fx = std::clamp((x - x0) / kPathCell, 0.0f, static_cast<float>(pathSide - 1) - 0.001f);
        const float fz = std::clamp((z - z0) / kPathCell, 0.0f, static_cast<float>(pathSide - 1) - 0.001f);
        const int i = static_cast<int>(fx), j = static_cast<int>(fz);
        const float tx = fx - static_cast<float>(i), tz = fz - static_cast<float>(j);
        const size_t k = static_cast<size_t>(j) * pathSide + i;
        const float a = gridPath[k] + (gridPath[k + 1] - gridPath[k]) * tx;
        const float b = gridPath[k + pathSide] + (gridPath[k + pathSide + 1] - gridPath[k + pathSide]) * tx;
        return a + (b - a) * tz;
    };

    // Biomes (carte) : grille de 50 cm autour de la zone. Chaque nœud garde le
    // biome dominant et les réglages de rendu mélangés (teintes, brins).
    // Chaque glyphe lit le nœud le plus proche d'un point décalé au hasard
    // (jusqu'à 75 cm) : la frontière entre deux sols (herbe, neige, sable du
    // désert) est tramée, comme en art ASCII, et non tranchée net.
    struct BiomeNode {
        int biome = -1;
        Vector3 grassTint{1.0f, 1.0f, 1.0f}, sandTint{1.0f, 1.0f, 1.0f};
        float blades = 1.0f;
    };
    constexpr float kBiomeCell = 0.5f;
    constexpr int kBiomeMargin = 2;        // nœuds en plus autour de la zone (portée du décalage)
    constexpr float kBiomeDither = 0.75f;  // m : décalage maximal
    static const BiomeStyle kPlainBiome;
    const auto biomeStyle = [&](int id) -> const BiomeStyle& {
        const auto& table = ctx.materials.biomes;
        return id >= 0 && static_cast<size_t>(id) < table.size() ? table[static_cast<size_t>(id)] : kPlainBiome;
    };
    const bool biomes = island.hasBiomes();
    const int biomeSide = biomes ? static_cast<int>(std::ceil(size / kBiomeCell)) + 1 + 2 * kBiomeMargin : 0;
    const float biomeX0 = x0 - static_cast<float>(kBiomeMargin) * kBiomeCell;
    const float biomeZ0 = z0 - static_cast<float>(kBiomeMargin) * kBiomeCell;
    std::vector<BiomeNode> biomeNodes(static_cast<size_t>(biomeSide) * biomeSide);
    for (int j = 0; j < biomeSide; ++j) {
        for (int i = 0; i < biomeSide; ++i) {
            const world::BiomeMix mix = island.biomeMix(biomeX0 + static_cast<float>(i) * kBiomeCell,
                                                        biomeZ0 + static_cast<float>(j) * kBiomeCell);
            BiomeNode& node = biomeNodes[static_cast<size_t>(j) * biomeSide + i];
            node.grassTint = node.sandTint = Vector3{0.0f, 0.0f, 0.0f};
            node.blades = 0.0f;
            float best = -1.0f;
            for (int c = 0; c < mix.count; ++c) {
                const BiomeStyle& b = biomeStyle(mix.id[c]);
                const float w = mix.weight[c];
                node.grassTint = Vector3Add(node.grassTint, Vector3Scale(b.grassTint, w));
                node.sandTint = Vector3Add(node.sandTint, Vector3Scale(b.sandTint, w));
                node.blades += w * b.blades;
                if (w > best) {
                    best = w;
                    node.biome = mix.id[c];
                }
            }
        }
    }
    static const BiomeNode kPlainNode;
    auto biomeNode = [&](float x, float z, std::uint32_t h) -> const BiomeNode& {
        if (!biomes) return kPlainNode;
        const float jx = (caseRandom(h, 9) - 0.5f) * 2.0f * kBiomeDither;
        const float jz = (caseRandom(h, 10) - 0.5f) * 2.0f * kBiomeDither;
        const int i = std::clamp(static_cast<int>(std::lround((x + jx - biomeX0) / kBiomeCell)), 0, biomeSide - 1);
        const int j = std::clamp(static_cast<int>(std::lround((z + jz - biomeZ0) / kBiomeCell)), 0, biomeSide - 1);
        return biomeNodes[static_cast<size_t>(j) * biomeSide + i];
    };
    // Teinte des arbres au pied de l'arbre (mélange des biomes voisins).
    auto treeTint = [&](float x, float z) {
        Vector3 t{1.0f, 1.0f, 1.0f};
        if (!biomes) return t;
        const world::BiomeMix mix = island.biomeMix(x, z);
        t = Vector3{0.0f, 0.0f, 0.0f};
        for (int c = 0; c < mix.count; ++c) t = Vector3Add(t, Vector3Scale(biomeStyle(mix.id[c]).treeTint, mix.weight[c]));
        return t;
    };

    // Décor en masse : pour chaque recette, une place par case de sa grille
    // (taille selon la densité) ; la grappe y est posée si le milieu convient
    // et si l'on est dans une de ses plaques (bruit). Choisi avant l'herbe :
    // sous les buissons et les fougères, pas de brins debout (ils les
    // cacheraient).
    struct DecorSpot {
        size_t recipe;
        float x, z, groundY, shade;
        Vector3 tint;
        std::uint32_t seed;
    };
    const auto listed = [](const std::vector<int>& list, int id) {
        return std::find(list.begin(), list.end(), id) != list.end();
    };
    std::vector<DecorSpot> decorSpots;
    std::vector<std::uint8_t> noBlades(static_cast<size_t>(occupancySide) * occupancySide, 0);
    for (size_t index = 0; index < ctx.materials.decor.size() && index < ctx.decorGlyphs.size(); ++index) {
        const DecorRecipe& r = ctx.materials.decor[index];
        if (lod > r.maxLod || r.density <= 0.0f || ctx.decorGlyphs[index].empty()) continue;
        const float slot = std::sqrt(100.0f / r.density);
        std::uint32_t nameSeed = 2166136261U;
        for (char c : r.name) nameSeed = (nameSeed ^ static_cast<unsigned char>(c)) * 16777619U;
        const std::uint32_t seed = world::hash32(nameSeed + island.seed());
        const int col0 = static_cast<int>(std::floor(x0 / slot)), col1 = static_cast<int>(std::floor((x0 + size) / slot));
        const int row0 = static_cast<int>(std::floor(z0 / slot)), row1 = static_cast<int>(std::floor((z0 + size) / slot));
        for (int row = row0; row <= row1; ++row) {
            for (int col = col0; col <= col1; ++col) {
                const std::uint32_t h = world::hash2(col, row, seed);
                const float x = (static_cast<float>(col) + caseRandom(h, 1)) * slot;
                const float z = (static_cast<float>(row) + caseRandom(h, 2)) * slot;
                if (x < x0 || x >= x0 + size || z < z0 || z >= z0 + size) continue;
                // Plaques : le bruit doit dépasser le seuil (bord progressif).
                if (r.patchThreshold > 0.0f) {
                    const float n = world::fbm(x * r.patches, z * r.patches, seed + 7U, 3);
                    const float mask = std::clamp((n - r.patchThreshold) / 0.12f, 0.0f, 1.0f);
                    if (caseRandom(h, 3) >= mask) continue;
                }
                // Milieu (biome du point : sans carte, -1, aucun filtre).
                const BiomeNode& node = biomeNode(x, z, h);
                if (!r.onlyBiomes.empty() && !listed(r.onlyBiomes, node.biome)) continue;
                const world::Ground ground = island.groundAt(x, z, node.biome);
                if (ground == world::Ground::Snow) continue;   // rien ne pousse sur la neige
                const float path = pathAt(x, z);
                bool ok = false;
                if (r.onPath && path > 0.5f) ok = true;
                if (!r.onPath && path > 0.3f) continue;   // le reste laisse les sentiers dégagés
                if (r.onGrass && ground == world::Ground::Grass) ok = true;
                if (r.onSand && ground == world::Ground::Sand) ok = true;
                if (ground == world::Ground::Grass && listed(r.habitatBiomes, node.biome)) ok = true;
                if (r.onShore) {
                    const float coastMeters = island.coastDistance(x, z);
                    if (coastMeters > -2.5f && coastMeters < 1.5f) ok = true;
                }
                if ((r.inForest || r.inMeadow) && ground == world::Ground::Grass && ctx.props) {
                    const float forest = ctx.props->forestAt(x, z);
                    if (r.inForest && forest > 0.5f) ok = true;
                    if (r.inMeadow && forest < 0.15f) ok = true;
                }
                if (!ok) continue;
                if (ground != world::Ground::Water && blocked(x, z)) continue;
                const float groundY = relief ? sampleGrid(gridHeight, x, z) : 0.0f;
                if (relief && groundY > 0.01f && sampleGrid(gridSlope, x, z) > 0.8f) continue;
                const float shade = relief ? sampleGrid(gridShade, x, z) : 1.0f;
                decorSpots.push_back({index, x, z, groundY, shade, node.grassTint, world::hash32(h + 99U)});
                // Buissons, fougères : l'herbe haute s'écarte.
                if (r.shape == DecorRecipe::Shape::Dome || r.shape == DecorRecipe::Shape::Fan) {
                    const float rad = r.radiusMax * 0.85f;
                    const int i0 = std::max(static_cast<int>(std::floor((x - rad - x0) / kOccupancyCell)), 0);
                    const int i1 = std::min(static_cast<int>(std::floor((x + rad - x0) / kOccupancyCell)), occupancySide - 1);
                    const int j0 = std::max(static_cast<int>(std::floor((z - rad - z0) / kOccupancyCell)), 0);
                    const int j1 = std::min(static_cast<int>(std::floor((z + rad - z0) / kOccupancyCell)), occupancySide - 1);
                    for (int j = j0; j <= j1; ++j) {
                        for (int i = i0; i <= i1; ++i) {
                            const float dx = x0 + (static_cast<float>(i) + 0.5f) * kOccupancyCell - x;
                            const float dz = z0 + (static_cast<float>(j) + 0.5f) * kOccupancyCell - z;
                            if (dx * dx + dz * dz < rad * rad) noBlades[static_cast<size_t>(j) * occupancySide + i] = 1;
                        }
                    }
                }
            }
        }
    }
    auto bladeBlocked = [&](float x, float z) {
        const int i = std::min(static_cast<int>((x - x0) / kOccupancyCell), occupancySide - 1);
        const int j = std::min(static_cast<int>((z - z0) / kOccupancyCell), occupancySide - 1);
        return noBlades[static_cast<size_t>(j) * occupancySide + i] != 0;
    };

    for (const Layer& layer : layers) {
        const world::Ground ground = layer.ground;
        const GroundRecipe& recipe = *layer.recipe;
        const std::vector<int>& glyphs = *layer.glyphs;
        if (glyphs.empty()) continue;
        if (recipe.upright && lod >= 1) continue;
        if (layer.path && !anyPath) continue;
        std::vector<GlyphInstance>& out = recipe.upright ? result.upright : result.flat;

        const float spacing = recipe.spacing * spacingScale;
        const float sizeScale = recipe.upright ? uprightSizeScale : flatSizeScale;
        // Graine des taches de ton : la même pour toutes les couches d'une
        // matière, pour que brins et tapis aient les mêmes zones claires.
        const std::uint32_t toneSeed = island.seed() * 7919U + static_cast<std::uint32_t>(ground) * 104729U;
        const std::uint32_t seed = toneSeed + layer.variant * 15485863U + static_cast<std::uint32_t>(lod) * 9973U;

        // Grille alignée sur le monde entier (origine en 0, 0) : les zones
        // voisines se raccordent sans couture. On déborde d'une case autour de
        // la zone, et on ne garde que les glyphes qui tombent dedans.
        const int col0 = static_cast<int>(std::floor(x0 / spacing)) - 1;
        const int col1 = static_cast<int>(std::ceil((x0 + size) / spacing)) + 1;
        const int row0 = static_cast<int>(std::floor(z0 / spacing)) - 1;
        const int row1 = static_cast<int>(std::ceil((z0 + size) / spacing)) + 1;

        for (int row = row0; row <= row1; ++row) {
            for (int col = col0; col <= col1; ++col) {
                const std::uint32_t h = world::hash2(col, row, seed);
                if (caseRandom(h, 0) > recipe.density) continue;

                // Grille en quinconce (une rangée sur deux décalée d'un
                // demi-pas), puis petit décalage aléatoire : on évite l'effet
                // « papier quadrillé ».
                const float stagger = (row & 1) ? 0.5f : 0.0f;
                float x = (static_cast<float>(col) + 0.5f + stagger) * spacing;
                float z = (static_cast<float>(row) + 0.5f) * spacing;
                x += (caseRandom(h, 1) - 0.5f) * recipe.jitter * spacing;
                z += (caseRandom(h, 2) - 0.5f) * recipe.jitter * spacing;
                if (x < x0 || x >= x0 + size || z < z0 || z >= z0 + size) continue;   // zone voisine
                const BiomeNode& node = biomeNode(x, z, h);
                if (layer.path) {
                    // Terre battue : d'autant plus dense qu'on est au milieu du sentier.
                    if (island.coastDistance(x, z) >= 0.0f) continue;
                    if (caseRandom(h, 7) >= pathAt(x, z)) continue;
                } else {
                    if (island.groundAt(x, z, node.biome) != ground) continue;
                    // Sur un sentier, l'herbe s'éclaircit (piétinée).
                    if (ground == world::Ground::Grass && anyPath && caseRandom(h, 7) < pathAt(x, z) * 0.92f) continue;
                }
                if (blocked(x, z)) continue;   // sous la pierre, dans un tronc
                if (recipe.upright && bladeBlocked(x, z)) continue;   // sous un buisson
                // Biome où l'herbe haute est plus rare (toundra).
                if (recipe.upright && node.blades < 1.0f && caseRandom(h, 8) >= node.blades) continue;
                // Relief : hauteur du sol ; rien sur les falaises (bloc de texte).
                const float groundY = relief ? sampleGrid(gridHeight, x, z) : 0.0f;
                if (relief && groundY > 0.01f && sampleGrid(gridSlope, x, z) > cliffSlope) continue;

                GlyphInstance g;
                g.x = x;
                g.z = z;
                g.size = (recipe.sizeMin + (recipe.sizeMax - recipe.sizeMin) * caseRandom(h, 3)) * sizeScale;
                // Petit écart de hauteur (0 à 3,5 mm) : deux glyphes qui se
                // chevauchent ne sont jamais exactement dans le même plan.
                g.y = groundY + recipe.layer + static_cast<float>(h & 7U) * 0.0005f;
                // Brin debout : l'encre est centrée dans sa case et occupe
                // environ les 3/4 de sa hauteur ; on remonte le carré pour que
                // le pied d'un trait comme | touche le sol.
                if (recipe.upright) g.y += 0.375f * g.size;

                // Direction : champ de flux (bruit lisse converti en angle, de
                // -2π à +2π environ) + un peu de hasard autour.
                float yaw = (caseRandom(h, 4) * 2.0f - 1.0f) * recipe.yawRange * DEG2RAD;
                if (recipe.flowStrength > 0.0f) {
                    const float flow = world::fbm(x * recipe.flowScale, z * recipe.flowScale, toneSeed + 3U, 3);
                    yaw += (flow - 0.5f) * 4.0f * PI * recipe.flowStrength;
                }
                // Debout : le carré reste vertical, face à la caméra (+Z),
                // tourné autour de la verticale. Couché : basculé sur le sol.
                const Quaternion turn = QuaternionFromAxisAngle(Vector3{0, 1, 0}, yaw);
                setRotation(g, recipe.upright ? turn : QuaternionMultiply(turn, lieFlat));

                // Ton (0 = sombre, 1 = clair) : grandes taches douces (bruit)
                // + un peu de hasard par glyphe.
                const float patch = world::fbm(x * recipe.colorScale, z * recipe.colorScale, toneSeed + 1U, 3);
                const float tone =
                    std::clamp((patch - 0.5f) * 2.2f + 0.5f + (caseRandom(h, 5) - 0.5f) * 0.3f, 0.0f, 1.0f);
                paint(g, recipe, glyphs, tone, caseRandom(h, 6));
                // Teinte du biome : sable (plages, déserts), herbe et brins.
                if (!layer.path && ground == world::Ground::Sand) tint(g, node.sandTint);
                else if (!layer.path && ground == world::Ground::Grass) tint(g, node.grassTint);
                if (relief) {
                    // Pente tournée vers la lune ou non, ombre du relief.
                    const float shade = sampleGrid(gridShade, x, z);
                    g.r = static_cast<unsigned char>(std::min(255.0f, g.r * shade));
                    g.g = static_cast<unsigned char>(std::min(255.0f, g.g * shade));
                    g.b = static_cast<unsigned char>(std::min(255.0f, g.b * shade));
                }
                out.push_back(g);
            }
        }
    }

    // Décor en masse : grappes choisies plus haut, construites maintenant.
    for (const DecorSpot& spot : decorSpots) {
        buildDecorCluster(ctx.materials.decor[spot.recipe], ctx.decorGlyphs[spot.recipe], ctx.decorAccents[spot.recipe],
                          spot.seed, spot.x, spot.z, spot.groundY, spot.shade, spot.tint, lod, ctx.materials.light.moonDirection,
                          result.upright, result.flat);
    }

    // Ponts dont le milieu est dans la zone (après le sol : au-dessus).
    for (const world::Bridge& b : island.bridges()) {
        const float mx = 0.5f * (b.ax + b.bx), mz = 0.5f * (b.az + b.bz);
        if (mx < x0 || mx >= x0 + size || mz < z0 || mz >= z0 + size) continue;
        buildBridge(b, ctx.bridgeGlyphs, ctx.lineGlyphs, ctx.materials.wood, ctx.viewHeightScale, lod, result.flat,
                    result.upright);
    }

    // Relief : maillages tirés de la grille.
    //  - Falaise : les cases trop raides deviennent de la pierre (rendue en
    //    bloc de texte en vue 2D, en pierre ASCII en 3D, ombres, reflets).
    //  - Sous-couche : tout le relief, opaque, de la couleur du fond. Elle
    //    cache ce qui est derrière une colline (le sol plus bas, des objets),
    //    même entre les glyphes. 3 cm sous le sol : les glyphes passent devant.
    if (relief) {
        // Falaise : alpha 254 = « terrain » pour le shader de pierre, qui ne
        // garde que les pixels assez raides (normale lissée) : le bord de la
        // falaise suit la pente, pas les cases de la grille.
        Color tint = ctx.materials.terrain.cliffTint;
        tint.a = 254;
        auto addQuad = [&](PropGeometry& geo, const Vector3 c[4], Color color, Surface surface, bool smoothNormals) {
            // Deux triangles (p00, p01, p10) et (p10, p01, p11), tournés vers le haut.
            const Vector3 tris[2][3] = {{c[0], c[2], c[1]}, {c[1], c[2], c[3]}};
            for (const auto& t : tris) {
                const Vector3 face = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(t[1], t[0]), Vector3Subtract(t[2], t[0])));
                for (const Vector3& v : t) {
                    Vector3 n = face;
                    Color vc = color;
                    if (smoothNormals) {
                        island.normalAt(v.x, v.z, n.x, n.y, n.z);
                        // Falaise : plus sombre au pied (ombre, humidité), plus
                        // claire vers le bord du haut ; strates horizontales
                        // irrégulières (couches de roche).
                        const float hill = std::max(island.maxHeight() / 1.15f, 0.1f);
                        const float up = std::clamp(v.y / hill, 0.0f, 1.0f);
                        const float strata = std::sin(v.y * 7.0f + 3.0f * world::fbm(v.x * 0.35f, v.z * 0.35f, 811U, 2));
                        const float m = std::clamp(0.5f + 0.7f * up * std::sqrt(up) + 0.2f * strata, 0.3f, 1.3f);
                        vc.r = static_cast<unsigned char>(std::min(255.0f, vc.r * m));
                        vc.g = static_cast<unsigned char>(std::min(255.0f, vc.g * m));
                        vc.b = static_cast<unsigned char>(std::min(255.0f, vc.b * m * 1.05f));
                    }
                    geo.positions.push_back(v);
                    geo.normals.push_back(n);
                    geo.colors.push_back(vc);
                }
                geo.surfaces.push_back(surface);
            }
        };
        for (int j = 0; j + 1 < reliefSide; ++j) {
            for (int i = 0; i + 1 < reliefSide; ++i) {
                const size_t k = static_cast<size_t>(j) * reliefSide + i;
                const float h00 = gridHeight[k], h10 = gridHeight[k + 1];
                const float h01 = gridHeight[k + reliefSide], h11 = gridHeight[k + reliefSide + 1];
                if (std::max({h00, h10, h01, h11}) < 0.01f) continue;
                const float xa = x0 + static_cast<float>(i) * kReliefCell, xb = xa + kReliefCell;
                const float za = z0 + static_cast<float>(j) * kReliefCell, zb = za + kReliefCell;
                const Vector3 under[4] = {{xa, h00 - 0.03f, za}, {xb, h10 - 0.03f, za}, {xa, h01 - 0.03f, zb}, {xb, h11 - 0.03f, zb}};
                addQuad(result.underlay, under, WHITE, Surface::Stone, false);
                // Toutes les cases en pente : le shader garde les pixels raides.
                const float steep = std::max({gridSlope[k], gridSlope[k + 1], gridSlope[k + reliefSide],
                                              gridSlope[k + reliefSide + 1]});
                if (steep > cliffSlope * 0.5f) {
                    const Vector3 face[4] = {{xa, h00, za}, {xb, h10, za}, {xa, h01, zb}, {xb, h11, zb}};
                    addQuad(result.cliff, face, tint, Surface::Stone, true);
                }
            }
        }
    }

    // Objets dont le centre est dans la zone. Arbres : glyphes et cône
    // d'ombre. Rochers et colonnes : forme 3D et mousse (la mousse
    // s'éclaircit au loin, niveau 1, et disparaît au niveau 2).
    {
        std::vector<world::Prop> local;
        for (const world::Prop& p : nearby) {
            if (p.x < x0 || p.x >= x0 + size || p.z < z0 || p.z >= z0 + size) continue;
            if (p.kind == world::PropKind::Tree) {
                const size_t species = std::min<size_t>(p.species, ctx.materials.trees.size() - 1);
                const TreeKit kit{ctx.leafGlyphs[species], ctx.trunkGlyphs[species], ctx.lineGlyphs,
                                  Vector3Normalize(ctx.materials.light.moonDirection), ctx.viewHeightScale};
                const size_t first = result.trees.size();
                const size_t firstFill = result.treeFill.colors.size();
                buildTree(p, ctx.materials.trees[species], kit, lod, result.trees, result.treeShadow, result.treeFill);
                for (size_t i = first; i < result.trees.size(); ++i) result.trees[i].y += p.y;   // sur le relief
                const Vector3 t = treeTint(p.x, p.z);
                if (!isPlain(t)) {
                    for (size_t i = first; i < result.trees.size(); ++i) tint(result.trees[i], t);
                    for (size_t i = firstFill; i < result.treeFill.colors.size(); ++i) tint(result.treeFill.colors[i], t);
                }
            } else if (p.kind == world::PropKind::Lamp) {
                buildLampPost(p, ctx.houseGlyphs, result.trees, result.treeShadow);
            } else if (p.kind == world::PropKind::Building && ctx.materials.map.houseStyle == MapStyle::HouseStyle::Glyphs) {
                buildGlyphHouse(p, ctx.houseGlyphs, ctx.viewHeightScale, lod, result.trees, result.treeFill, result.treeShadow);
            } else if (p.kind == world::PropKind::Stump || p.kind == world::PropKind::Log) {
                buildWood(p, ctx.materials.wood, ctx.barkGlyphs, ctx.ringGlyphs, ctx.logGlyphs,
                          ctx.materials.light.moonDirection, result.trees, result.treeShadow);
            } else {
                local.push_back(p);
            }
        }
        if (!local.empty()) {
            static const std::vector<PropModel> kNoModels;
            const std::vector<PropModel>& models = ctx.models ? *ctx.models : kNoModels;
            const StoneStyle& stone = ctx.materials.stone;
            result.stone = buildPropGeometry(local, models, stone.rockTint, stone.columnTint, stone.mossTint);
            if (lod <= 1) {
                const std::uint32_t mossSeed = world::hash32(ctx.materials.props.seed * 31U +
                                                             world::hash2(static_cast<int>(std::floor(x0 / size)),
                                                                          static_cast<int>(std::floor(z0 / size)), 77U));
                result.moss = buildMoss(result.stone, ctx.mossGlyphs, ctx.materials.moss, mossSeed, lod == 0 ? 1.0f : 0.25f);
            }
        }
    }
    return result;
}
std::vector<GlyphInstance> buildMoss(const PropGeometry& geometry, const std::vector<int>& glyphs,
                                     const GroundRecipe& recipe, unsigned int seed, float densityScale) {
    std::vector<GlyphInstance> out;
    if (glyphs.empty() || recipe.spacing <= 0.0f || densityScale <= 0.0f) return out;

    const float perSquareMeter = recipe.density * densityScale / (recipe.spacing * recipe.spacing);
    const float sizeScale = 1.0f / std::sqrt(std::min(densityScale, 1.0f));   // moins de touffes, plus grosses
    std::uint32_t h = world::hash32(seed * 2246822519U + 3U);
    auto next = [&h]() {
        h = world::hash32(h + 0x9e3779b9U);
        return world::unitFloat(h);
    };

    for (size_t i = 0; i + 2 < geometry.positions.size(); i += 3) {
        const Vector3 n = geometry.normals[i];
        // Nature de la face : « moss » (Blender) = toujours ; pierre générée
        // = selon la pente et les plaques ; pierre nue = jamais.
        const Surface surface = geometry.surfaces[i / 3];
        if (surface == Surface::Stone) continue;
        const bool paintedMoss = surface == Surface::Moss;
        if (!paintedMoss && n.y < recipe.minNormalY) continue;   // trop pentu : pas de mousse
        const Vector3 a = geometry.positions[i], b = geometry.positions[i + 1], c = geometry.positions[i + 2];
        const float area = 0.5f * Vector3Length(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));

        // Nombre de touffes ~ aire x densité (partie fractionnaire tirée au sort).
        const float expected = area * perSquareMeter;
        int count = static_cast<int>(expected);
        if (next() < expected - static_cast<float>(count)) ++count;

        for (int k = 0; k < count; ++k) {
            // Point au hasard dans le triangle (coordonnées barycentriques).
            float u = next(), v = next();
            if (u + v > 1.0f) {
                u = 1.0f - u;
                v = 1.0f - v;
            }
            const Vector3 p = Vector3Add(a, Vector3Add(Vector3Scale(Vector3Subtract(b, a), u),
                                                       Vector3Scale(Vector3Subtract(c, a), v)));
            // Plaques : la mousse ne pousse que là où un bruit dépasse un seuil.
            const float patch = world::fbm(p.x * recipe.colorScale, p.z * recipe.colorScale, seed + 11U, 3);
            if (!paintedMoss && patch < recipe.patchThreshold) continue;

            GlyphInstance g;
            g.size = (recipe.sizeMin + (recipe.sizeMax - recipe.sizeMin) * next()) * sizeScale;
            g.x = p.x;
            g.y = p.y + (recipe.upright ? 0.375f * g.size : 0.003f);
            g.z = p.z;
            const float yaw = (next() * 2.0f - 1.0f) * recipe.yawRange * DEG2RAD;
            setRotation(g, QuaternionFromAxisAngle(Vector3{0, 1, 0}, yaw));
            // Plus la face est à plat et la plaque épaisse, plus la mousse est claire.
            const float tone = paintedMoss
                                   ? std::clamp(patch * std::max(n.y, 0.3f) + (next() - 0.5f) * 0.3f, 0.0f, 1.0f)
                                   : std::clamp((patch - recipe.patchThreshold) * 3.0f * n.y + (next() - 0.5f) * 0.3f, 0.0f, 1.0f);
            paint(g, recipe, glyphs, tone, next());
            out.push_back(g);
        }
    }
    return out;
}

}  // namespace render
