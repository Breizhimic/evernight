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

// Étages de branches d'un conifère : des jupes en étoile qui se recouvrent,
// larges en bas (r0 à la hauteur y0), étroites en haut (r1 à y1), de plus en
// plus petites jusqu'à la pointe. Hauteurs relatives au pied. tips : bout de
// chaque branche (il retombe un peu), une tous les 2 pi / nombre.
struct Tier {
    float y0, y1, r0, r1;
    std::vector<Vector3> tips;
};
std::vector<Tier> coneTiers(const world::Prop& p, const TreeStyle& st) {
    const float start = st.crownStart * p.height, crown = p.height - start;
    const int count = std::clamp(static_cast<int>(std::lround(crown / 1.45f)), 3, 8);
    std::vector<Tier> tiers;
    for (int t = 0; t < count; ++t) {
        const float low = static_cast<float>(t) / static_cast<float>(count), high = std::min(low + 1.7f / static_cast<float>(count), 1.0f);
        const float r = p.radius * std::pow(1.0f - low, 0.85f);
        Tier tier{start + crown * low, start + crown * high, r, t + 2 >= count ? 0.0f : 0.22f * r, {}};   // les deux derniers : en pointe
        const int boughs = std::clamp(static_cast<int>(std::lround(2.0f * PI * r / 0.75f)), 5, 11);
        const std::uint32_t h = world::hash32(p.seed + 977U * static_cast<std::uint32_t>(t));
        for (int i = 0; i < boughs; ++i) {
            const float a = 2.0f * PI * (static_cast<float>(i) + world::unitFloat(h)) / static_cast<float>(boughs);
            const float reach = r * (0.95f + 0.25f * world::unitFloat(world::hash32(h + static_cast<std::uint32_t>(i))));
            tier.tips.push_back({std::cos(a) * reach, tier.y0 - 0.14f * reach, std::sin(a) * reach});
        }
        tiers.push_back(std::move(tier));
    }
    return tiers;
}

// Conifère en glyphes. Un tronc court, puis des étages de branches : chaque
// étage est une « jupe » couverte de glyphes debout face à la caméra. Ton :
// clair au bout des branches et du côté de la lune, sombre sous l'étage du
// dessus. Souplesse : nulle au tronc, forte à la pointe (le shader fait plier
// les aiguilles et balancer tout l'arbre).
void buildConeTree(const world::Prop& p, const TreeStyle& st, Color light, const std::vector<int>& needles,
                   const std::vector<int>& trunkGlyphs, const std::vector<int>& lines, Vector3 moonDir, bool text, int lod,
                   std::vector<GlyphInstance>& out, PropGeometry& shadow) {
    if (needles.empty() || lines.size() < 4) return;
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

    // text : le feuillage est converti en texte (tree_fill.fs) ; il ne reste
    // qu'un trait au bout de chaque branche, qui bouge au vent.
    const float spacing = st.spacing * lodScale;
    for (const Tier& tier : coneTiers(p, st)) {
        if (text) {
            for (const Vector3& tip : tier.tips) {
                GlyphInstance g;
                g.x = p.x + tip.x;
                g.z = p.z + tip.z;
                g.y = tip.y + 0.04f;
                g.size = st.glyphSize * lodScale * (0.8f + 0.3f * rnd());
                setRotation(g, QuaternionFromAxisAngle(up, (rnd() - 0.5f) * 0.4f));
                const float side = tip.x / std::max(std::hypot(tip.x, tip.z), 0.01f);
                setColor(g, st.dark, light, 0.75f + 0.25f * rnd(), 0.25f + 0.7f * tip.y / height);
                g.glyph = static_cast<float>(lines[side < -0.35f ? 1 : side > 0.35f ? 3 : 0]);
                out.push_back(g);
            }
            continue;
        }
        const float slope = std::hypot(tier.r0 - tier.r1, tier.y1 - tier.y0);
        const int count = std::max(8, static_cast<int>(PI * (tier.r0 + tier.r1) * slope * 1.3f / (spacing * spacing)));
        for (int k = 0; k < count; ++k) {
            const float a = rnd() * 2.0f * PI;
            const float u = 1.0f - std::sqrt(rnd());   // 0 au bout des branches, 1 sous l'étage du dessus (surface d'un cône)
            const float jitter = rnd();
            const float d = (tier.r0 + (tier.r1 - tier.r0) * u) * (0.94f + 0.16f * jitter);
            const float y = tier.y0 + (tier.y1 - tier.y0) * u;
            GlyphInstance g;
            g.x = p.x + std::cos(a) * d;
            g.z = p.z + std::sin(a) * d;
            g.y = y;
            g.size = st.glyphSize * lodScale * (0.9f + 0.35f * rnd());
            setRotation(g, QuaternionFromAxisAngle(up, (rnd() - 0.5f) * 0.6f));
            const float t = y / height;
            const float facing = 0.5f + 0.5f * (std::cos(a) * moon.x + std::sin(a) * moon.y);
            const float tone = std::clamp(0.75f - 1.1f * u + 0.3f * (facing - 0.5f) + 0.2f * t + (rnd() - 0.5f) * 0.25f, 0.0f, 1.0f);
            setColor(g, st.dark, light, tone, 0.25f + 0.7f * t);
            // Symbole selon le ton, dans la moitié encrée de la rampe : les
            // plus légers (' ^) ne couvrent presque rien, l'arbre serait creux.
            const float rampPos = std::clamp(0.45f + 0.5f * tone + (rnd() - 0.5f) * 0.3f, 0.0f, 0.999f);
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

// Âme d'un tronc (silhouette de la vue 2D) : un trait vertical étroit (2w),
// presque noir, qui bouche seulement les trous entre les glyphes du tronc.
void addTrunkFill(PropGeometry& geo, Vector3 a, Vector3 b, float w, Color color, float tone = 0.15f) {
    const Vector3 c[4] = {{a.x - w, a.y, a.z}, {a.x + w, a.y, a.z}, {b.x - w, b.y, b.z}, {b.x + w, b.y, b.z}};
    const Color shade{static_cast<unsigned char>(color.r * tone), static_cast<unsigned char>(color.g * tone),
                      static_cast<unsigned char>(color.b * tone), 255};
    for (const Vector3& v : {c[0], c[1], c[2], c[1], c[3], c[2]}) {
        geo.positions.push_back(v);
        geo.normals.push_back(Vector3{0.0f, 0.0f, 1.0f});
        geo.colors.push_back(shade);
    }
    geo.surfaces.push_back(Surface::Stone);
    geo.surfaces.push_back(Surface::Stone);
}

// Alpha des masses de feuillage dans les silhouettes : leur couleur est
// celle de la feuille éclairée, shaders/tree_fill.fs fait les ombres.
constexpr unsigned char kMassAlpha = 150;
constexpr unsigned char kNeedleAlpha = 128;   // conifères : bout des branches ; jusqu'à 28 de moins au creux des étages

// Silhouette d'un conifère (vue 2D), en volume : une jupe par étage, une
// arête par branche, un creux entre deux, et le tronc.
void addTreeFill(PropGeometry& geo, const world::Prop& p, const TreeStyle& st, Color light) {
    const auto put = [&](Vector3 v, Vector3 n, float deep) {
        geo.positions.push_back(v);
        geo.normals.push_back(n);
        geo.colors.push_back(Color{light.r, light.g, light.b, static_cast<unsigned char>(kNeedleAlpha - std::lround(28.0f * deep))});
    };
    for (const Tier& tier : coneTiers(p, st)) {
        const size_t n = tier.tips.size();
        const float r = tier.r0, hollow = 0.6f * r, hollowY = tier.y0 + 0.28f * (tier.y1 - tier.y0);
        for (size_t i = 0; i < n; ++i) {
            const Vector3& tip = tier.tips[i];
            const float a = std::atan2(tip.z, tip.x);
            for (const float side : {-1.0f, 1.0f}) {
                const float b = a + side * PI / static_cast<float>(n);
                const auto at = [&](float angle, float radius, float y) { return Vector3{p.x + std::cos(angle) * radius, p.y + y, p.z + std::sin(angle) * radius}; };
                const Vector3 end{p.x + tip.x, p.y + tip.y, p.z + tip.z}, dip = at(b, hollow, hollowY), in = at(a, tier.r1, tier.y1), in2 = at(b, tier.r1, tier.y1);
                Vector3 normal = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(dip, in), Vector3Subtract(end, in)));
                if (normal.y < 0.0f) normal = Vector3Negate(normal);
                put(in, normal, 1.0f); put(dip, normal, 0.55f); put(end, normal, 0.0f);
                put(in, normal, 1.0f); put(in2, normal, 1.0f); put(dip, normal, 0.55f);
                geo.surfaces.push_back(Surface::Stone);
                geo.surfaces.push_back(Surface::Stone);
            }
        }
    }
    addTrunkFill(geo, Vector3{p.x, p.y, p.z}, Vector3{p.x, p.y + st.crownStart * p.height + 0.2f, p.z}, std::max(p.trunk, 0.08f), st.trunk, 0.3f);
}

// --- Autres formes d'arbres (feuillus, palmiers, arbres morts) -------------

// Symboles et réglages communs aux arbres.
struct TreeKit {
    const std::vector<int>& leaves;   // feuillage (rampe de tons)
    const std::vector<int>& trunks;   // tronc
    const std::vector<int>& lines;    // traits | / - \ (branches, palmes)
    Vector3 moon;                     // vers la lune (normalisé)
    float k;                          // vue 2D : hauteur -> écran
    bool text;                        // feuillage converti en texte : glyphes au bord seulement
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
        // Moitié encrée de la rampe : les plus légers ne couvrent presque rien.
        const float pos = std::clamp(0.35f + 0.6f * tone + (rnd() - 0.5f) * 0.3f, 0.0f, 0.999f);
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
void paintMass(TreePainter& tp, const std::vector<Lump>& lumps, size_t j, const TreeKit& kit, float y0, float H,
               float spacing, float flexBase) {
    const Lump l = lumps[j];
    const Vector3 view = Vector3Normalize(Vector3{0.0f, 1.0f, kit.k});
    const Vector3 light = leafLight(kit);
    const float area = 2.0f * PI * (2.0f * l.rh * l.rh + l.rh * l.rv) / 3.0f;   // moitié de l'ellipsoïde
    const int count = std::max(6, static_cast<int>(area * 0.95f / (spacing * spacing)));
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
        if (kit.text && facing > 0.3f) continue;   // au bord seulement : le reste est du texte
        const float bump = facing < 0.35f ? 1.0f + 0.22f * tp.rnd() * tp.rnd() : 1.0f - 0.05f * tp.rnd();
        const Vector3 at{l.c.x + n.x * l.rh * bump, l.c.y + n.y * l.rv * bump, l.c.z + n.z * l.rh * bump};
        if (inOtherLump(lumps, j, at, 0.55f)) continue;   // bien à l'intérieur d'une autre masse : caché
        const float lit = Vector3DotProduct(n, light) + (tp.rnd() - 0.5f) * 0.25f;
        const float band = lit > 0.55f ? 1.0f : (lit > 0.1f ? 0.55f : 0.18f);
        const float up = std::clamp((at.y - y0) / std::max(H - y0, 0.1f), 0.0f, 1.0f);
        tp.leaf(at, tp.glyphSize(), band + 0.08f * up + (tp.rnd() - 0.5f) * 0.12f, flexBase + 0.6f * up);
    }
}

// Silhouette d'une masse (vue 2D) : l'ellipsoïde, en volume, à la couleur
// de la feuille éclairée ; le shader des silhouettes fait les touffes, les
// ombres et le bord déchiqueté.
void addMassFill(PropGeometry& geo, const Lump& l, float baseY, Color light) {
    constexpr int kSides = 16, kRings = 7;
    const auto seed = static_cast<std::uint32_t>(static_cast<std::int32_t>((l.c.x + 3.0f * l.c.z) * 100.0f));
    auto vertex = [&](int ring, int side) {
        // Bosselé : chaque sommet est un peu tiré ou poussé (pas une boule lisse).
        const float bump = 0.88f + 0.26f * world::unitFloat(world::hash32(seed + static_cast<std::uint32_t>(ring * 64 + side % kSides)));
        const float rh = l.rh * bump, rv = l.rv * bump;
        const float e = -1.0f + 2.0f * static_cast<float>(ring) / static_cast<float>(kRings - 1);   // bas -> haut
        const float r = std::sqrt(std::max(1.0f - e * e, 0.0f));
        const float a = 2.0f * PI * static_cast<float>(side % kSides) / kSides;
        const Vector3 n = Vector3Normalize(Vector3{r * std::cos(a), e, r * std::sin(a)});
        geo.positions.push_back(Vector3{l.c.x + r * std::cos(a) * rh, baseY + l.c.y + e * rv, l.c.z + r * std::sin(a) * rh});
        geo.normals.push_back(n);
        geo.colors.push_back(Color{light.r, light.g, light.b, kMassAlpha});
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
    for (const Lump& l : lumps) addMassFill(fill, l, p.y, light);   // chaque bouquet, en volume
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
        // Âme du tronc : aussi large que les deux colonnes, brun sourd (pas
        // noir : le tronc se lit comme un volume, pas comme un trait).
        const float w = 0.42f * size * (1.0f - 0.3f * static_cast<float>(i) / segments);
        addTrunkFill(fill, a, b, w, st.trunk, 0.45f);
    }
}

// Arbre mort : tronc un peu penché, branches nues qui montent en biais,
// une petite branche sur chacune. Traits fins : pas de silhouette pleine (elle
// se verrait comme une planche).
void buildBareTree(const world::Prop& p, const TreeStyle& st, Color light, const TreeKit& kit, int lod,
                   std::vector<GlyphInstance>& out, PropGeometry& shadow) {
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
    // Chaque arbre a sa clarté : deux voisins de même espèce se distinguent.
    const float clarity = 0.72f + 0.55f * world::unitFloat(world::hash32(p.seed + 0x2c1b3cU));
    light = Color{tinted(light.r, clarity), tinted(light.g, clarity), tinted(light.b, clarity), 255};
    switch (st.shape) {
        case TreeStyle::Shape::Cone:
            buildConeTree(p, st, light, kit.leaves, kit.trunks, kit.lines, kit.moon, kit.text, lod, out, shadow);
            addTreeFill(fill, p, st, light);
            break;
        case TreeStyle::Shape::Round: buildRoundTree(p, st, light, kit, lod, out, shadow, fill); break;
        case TreeStyle::Shape::Palm: buildPalmTree(p, st, light, kit, lod, out, shadow, fill); break;
        case TreeStyle::Shape::Bare: buildBareTree(p, st, light, kit, lod, out, shadow); break;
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
    // Poteaux et garde-corps ; quai : pilotis qui plongent dans l'eau, pas
    // de garde-corps.
    const Quaternion facing = QuaternionIdentity();
    if (b.pier) {
        const int glyph = lines.empty() ? deck[0] : lines[0];
        for (float sideSign : {-1.0f, 1.0f}) {
            const int piles = std::max(2, static_cast<int>(std::ceil(length / 2.4f)) + 1);
            for (int i = 0; i < piles; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(piles - 1);
                for (float lift = -1.3f; lift < 0.35f; lift += 0.32f) {
                    put(upright, t, sideSign * (half + 0.05f), lift, 0.36f, facing, shade(wood.dark, 1.1f - 0.4f * (lift < 0.0f ? -lift : 0.0f)), glyph);
                }
            }
        }
        return;
    }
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
// Symboles : kHouseSymbols, dans l'ordre de HouseGlyph ; à la fin, les
// signes des inscriptions que personne ne sait lire (kRunes...).
const char* const kHouseSymbols = "|=[]▓#▒░^-_/\\Ov▌▐*~>,'()X█o⚒♣✝♞⚜⚖⚓❦●♦" "ϟψλΩ∴╳┼├┤┬┴△▽◊⌒FHKMNRTVY";
constexpr int kRuneCount = 24;
enum HouseGlyph {
    kPipe, kBeam, kOpen, kClose, kDark, kLattice, kStone, kPlaster, kTile, kRidge, kSill, kSlash, kBackslash,
    kBarrel, kShingle, kShutterL, kShutterR, kStar, kTilde, kFlag, kComma, kQuote, kParenL, kParenR, kCross,
    kBlock, kRing, kHammers, kClub, kCrucifix, kKnight, kLily, kScales, kAnchor, kLeaf, kDot, kDiamond, kRunes,
    kHouseGlyphCount = kRunes + kRuneCount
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

// Pierres des maisons et des enceintes (une tour prend celle de sa muraille).
constexpr Color kStones[] = {{122, 118, 110, 255}, {134, 132, 128, 255}, {120, 116, 102, 255}, {110, 112, 118, 255}};

// Pose d'un glyphe debout, face à la caméra ; flex > 0 : plie au vent.
void emitUpright(std::vector<GlyphInstance>& out, Vector3 at, float size, Color c, int glyph, float flex = 0.0f) {
    GlyphInstance g;
    g.x = at.x;
    g.y = at.y;
    g.z = at.z;
    g.size = size;
    setRotation(g, QuaternionIdentity());
    g.r = c.r;
    g.g = c.g;
    g.b = c.b;
    g.a = static_cast<unsigned char>(std::lround(std::clamp(flex, 0.0f, 1.0f) * 255.0f));
    g.glyph = static_cast<float>(glyph);
    out.push_back(g);
}

// Triangle et quadrilatère des silhouettes pleines et des ombres.
void tri(PropGeometry& g, Vector3 a, Vector3 b, Vector3 c, Color color) {
    for (const Vector3& v : {a, b, c}) {
        g.positions.push_back(v);
        g.normals.push_back(Vector3{0.0f, 0.0f, 1.0f});
        g.colors.push_back(color);
    }
    g.surfaces.push_back(Surface::Stone);
}

void quad(PropGeometry& g, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color) {
    tri(g, a, b, c, color);
    tri(g, a, c, d, color);
}

void buildGlyphHouse(const world::Prop& p, const std::vector<int>& sym, float k, int lod, std::vector<GlyphInstance>& out,
                     PropGeometry& fill, PropGeometry& shadow) {
    if (sym.size() < static_cast<size_t>(kHouseGlyphCount)) return;
    using world::BuildingType;
    static const Color kPlasters[] = {{204, 188, 150, 255}, {186, 172, 142, 255}, {214, 204, 180, 255}, {178, 158, 122, 255}};
    static const Color kShutters[] = {{56, 86, 62, 255}, {114, 50, 40, 255}, {58, 68, 98, 255}, {92, 72, 42, 255}};
    // Couvertures : ardoise, bardeaux, chaume, tuiles.
    static const Color kRoofs[] = {{92, 98, 112, 255}, {118, 84, 54, 255}, {150, 126, 72, 255}, {150, 74, 54, 255}};
    const float s = lod == 0 ? 1.0f : (lod == 1 ? 1.6f : 2.5f);
    const std::uint32_t seed = p.seed;
    auto pickColor = [&](const Color* table, std::uint32_t salt) { return table[world::hash32(seed + salt) % 4U]; };
    // Tour d'enceinte : la pierre de sa muraille.
    const Color plaster = pickColor(kPlasters, 11U), stone = p.battlements ? kStones[p.species % 4U] : pickColor(kStones, 13U);
    const Color shutter = pickColor(kShutters, 17U);
    const world::Trade trade = p.trade;
    // Couverture : chapelle et mausolée en ardoise, écurie en chaume, tour d'enceinte en
    // tuiles ; sinon au hasard.
    const int roofKind = trade == world::Trade::Chapel || trade == world::Trade::Tomb ? 0
                         : trade == world::Trade::Stable ? 2
                         : p.battlements                 ? 3
                                                         : static_cast<int>(world::hash32(seed + 23U) % 4U);
    const Color roof = kRoofs[roofKind];
    const Color timber = tinted(Color{88, 62, 40, 255}, 0.85f + 0.3f * world::unitFloat(world::hash32(seed + 29U)));
    const Color doorWood{84, 58, 36, 255}, iron{64, 64, 70, 255}, glass{255, 206, 124, 255};
    auto cellRandom = [&](int a, int b, std::uint32_t salt) { return world::unitFloat(world::hash2(a, b, seed + salt)); };

    auto put = [&](Vector3 at, float size, Color c, int glyph) {
        if (glyph >= 0) emitUpright(out, at, size, c, sym[static_cast<size_t>(glyph)]);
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
    const float doorU = world::doorOffset(p);

    if (trade == world::Trade::Tent) {
        // --- Tente : toile tendue sur un faîte nord-sud (la pointe vers la
        // caméra), pans est et ouest jusqu'au sol, entrée sombre sous un
        // rabat relevé, mât qui dépasse ---
        static const Color kCanvas[] = {{176, 160, 128, 255}, {128, 98, 68, 255}, {150, 84, 62, 255}, {120, 120, 96, 255}};
        const Color canvas = pickColor(kCanvas, 37U);
        const float H = p.height, hx = p.halfX;
        // Pans : du faîte (t = 0) au sol (t = 1), de l'arrière à l'avant ;
        // coutures tous les 0,6 m, pan ouest éclairé par la lune.
        const int along = std::max(2, static_cast<int>((z1 - z0) / (0.2f * s)));
        const int down = std::max(2, static_cast<int>(std::hypot(hx, H) / cw));
        for (int side = -1; side <= 1; side += 2) {
            const float light = side < 0 ? 1.3f : 0.85f;
            for (int j = 0; j < along; ++j) {
                const float z = z0 + (static_cast<float>(j) + 0.5f) * (z1 - z0) / static_cast<float>(along);
                const bool seam = std::fmod(z - z0, 0.6f) < 0.12f;
                for (int i = 0; i < down; ++i) {
                    const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(down);
                    const float tone = light * (seam ? 0.7f : 0.85f + 0.25f * cellRandom(i, j + 40 * side, 151U)) * (1.0f - 0.25f * t);
                    put(towardCamera(Vector3{p.x + side * hx * t, y0 + H * (1.0f - t), z}, 0.2f), cell, tinted(canvas, tone), seam ? kRidge : kBlock);
                }
            }
            quad(fill, {p.x, y0 + H, z0}, {p.x, y0 + H, z1}, {p.x + side * hx, y0, z1}, {p.x + side * hx, y0, z0}, tinted(canvas, 0.3f));
            quad(shadow, {p.x, y0 + H, z0}, {p.x, y0 + H, z1}, {p.x + side * hx, y0, z1}, {p.x + side * hx, y0, z0}, WHITE);
        }
        // Façade triangulaire au sud, entrée sombre, rabat relevé sur le côté.
        const int rows = std::max(2, static_cast<int>(H / ch));
        for (int j = 0; j < rows; ++j) {
            const float v = (static_cast<float>(j) + 0.5f) * H / static_cast<float>(rows);
            const float half = hx * (1.0f - v / H), door = 0.55f * (1.0f - v / (0.8f * H));
            for (float u = -half + 0.5f * cw; u < half; u += cw) {
                const bool open = std::fabs(u) < door;
                const bool flap = !open && u < 0.0f && std::fabs(u + door + 0.12f) < 0.12f;
                const Color c = open ? Color{14, 11, 9, 255} : tinted(canvas, flap ? 1.35f : 1.05f + 0.2f * cellRandom(static_cast<int>(u / cw), j, 157U));
                put(Vector3{p.x + u, y0 + v, z1 + 0.04f}, cell, c, open ? kBlock : (flap ? kBackslash : kBlock));
            }
        }
        tri(fill, {p.x - hx, y0, z1}, {p.x + hx, y0, z1}, {p.x, y0 + H, z1}, tinted(canvas, 0.3f));
        for (float y = H; y < H + 0.4f; y += ch * 0.8f) put(Vector3{p.x, y0 + y, z1 + 0.06f}, cell, tinted(doorWood, 1.3f), kPipe);   // mât
        return;
    }
    if (trade == world::Trade::Stall) {
        // --- Étal : comptoir en planches chargé de marchandises, poteaux,
        // auvent rayé en pente vers l'avant ---
        static const Color kAwnings[] = {{168, 52, 46, 255}, {58, 112, 70, 255}, {54, 80, 140, 255}, {176, 132, 50, 255}};
        const Color stripe = pickColor(kAwnings, 31U), cream{214, 200, 166, 255};
        const float H = p.height, counter = 0.95f;
        wall(x0, W, y0, counter, z1 + 0.03f, [&](float u, float v) {
            return HouseCell{v > counter - ch ? kBeam : kPipe, tinted(doorWood, 0.8f + 0.35f * cellRandom(static_cast<int>(u / cw), 0, 137U))};
        });
        // Marchandises par tas : pommes, choux, pains, étoffes, fromages.
        static const Color kGoods[] = {{196, 58, 44, 255}, {110, 160, 64, 255}, {204, 160, 92, 255}, {90, 110, 180, 255}, {220, 186, 70, 255}};
        static const int kGoodGlyphs[] = {kDot, kClub, kRing, kDiamond, kDot};
        for (float u = 0.2f; u < W - 0.1f; u += 0.28f) {
            const int heap = static_cast<int>(world::hash32(seed + static_cast<std::uint32_t>(u / 0.9f) * 7U) % 5U);
            put(Vector3{x0 + u, y0 + counter + 0.12f + 0.06f * cellRandom(static_cast<int>(u * 10.0f), 2, 139U), z1 - 0.05f}, 0.3f,
                tinted(kGoods[heap], 0.85f + 0.3f * cellRandom(static_cast<int>(u * 10.0f), 3, 141U)), kGoodGlyphs[heap]);
        }
        for (float px : {x0 + 0.08f, x1 - 0.08f}) {
            for (float y = 0.1f; y < H; y += ch) put(Vector3{px, y0 + y, z1 + 0.06f}, cell, timber, kPipe);
        }
        // L'auvent s'arrête au-dessus du comptoir : les marchandises restent visibles d'en haut.
        const float backY = y0 + H + p.roof, frontY = y0 + H - 0.15f, zb = z0 - 0.1f, zf = z1 - 0.1f;
        const float span = W + 0.4f;
        const int columns = std::max(2, static_cast<int>(span / cw));
        const int rows = std::max(2, static_cast<int>(std::hypot(zf - zb, backY - frontY) / (0.2f * s)));
        for (int i = 0; i < columns; ++i) {
            const float u = (static_cast<float>(i) + 0.5f) * span / static_cast<float>(columns);
            const Color c = (static_cast<int>(u / 0.45f) & 1) == 0 ? stripe : cream;
            for (int r = 0; r < rows; ++r) {
                const float t = (static_cast<float>(r) + 0.5f) / static_cast<float>(rows);
                const Vector3 at{x0 - 0.2f + u, backY + (frontY - backY) * t, zb + (zf - zb) * t};
                put(towardCamera(at, 0.25f), 0.2f * s * 1.6f, tinted(c, 1.2f + 0.25f * cellRandom(i, r, 149U)), kBlock);
            }
            put(towardCamera(Vector3{x0 - 0.2f + u, frontY - 0.12f, zf + 0.02f}, 0.3f), 0.2f * s * 1.6f, tinted(c, 1.1f), kShingle);   // feston
        }
        quad(fill, {x0 - 0.2f, frontY, zf}, {x1 + 0.2f, frontY, zf}, {x1 + 0.2f, backY, zb}, {x0 - 0.2f, backY, zb}, tinted(stripe, 0.3f));
        quad(fill, {x0, y0, z1}, {x1, y0, z1}, {x1, y0 + counter, z1}, {x0, y0 + counter, z1}, tinted(doorWood, 0.3f));
        quad(shadow, {x0 - 0.2f, frontY, zf}, {x1 + 0.2f, frontY, zf}, {x1 + 0.2f, backY, zb}, {x0 - 0.2f, backY, zb}, WHITE);
        quad(shadow, {x0, y0, z1}, {x1, y0, z1}, {x1, y0 + counter, z1}, {x0, y0 + counter, z1}, WHITE);
        return;
    }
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
                if (trade == world::Trade::Chapel && !p.bell && front < 0.45f && v > H - 2.1f && v < H - 0.7f) {
                    c = HouseCell{kBeam, tinted(doorWood, 0.6f)};   // abat-son du clocher
                }
                // Beffroi : baie en plein cintre, appui de pierre claire.
                constexpr float kBay = 1.15f;
                const float sill = H - 4.7f, spring = H - 2.7f;   // sous l'avancée du toit
                if (p.bell && front < kBay && v > sill && (v < spring || std::hypot(front, v - spring) < kBay)) {
                    c = HouseCell{kBlock, Color{16, 14, 13, 255}};
                } else if (p.bell && front < kBay + 0.2f && v > sill - ch && v <= sill) {
                    c = HouseCell{kBeam, tinted(stone, 1.3f)};
                }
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
        // Girouette : mât et fanion ; clocher : une croix.
        if (trade == world::Trade::Chapel) {
            put(Vector3{p.x, base + cone + 0.45f, p.z + 0.2f}, 0.9f, Color{196, 170, 110, 255}, kCrucifix);
        } else {
            put(Vector3{p.x, base + cone + 0.35f, p.z + 0.2f}, 0.7f, iron, kPipe);
            put(Vector3{p.x + 0.22f, base + cone + 0.55f, p.z + 0.2f}, 0.35f, Color{170, 40, 36, 255}, kFlag);
        }
        // Beffroi : la cloche de bronze pend dans la baie sous son joug de
        // bois, éclairée à gauche ; lèvre évasée, battant sombre.
        if (p.bell) {
            const Color bronze{226, 168, 72, 255};
            const float zb = p.z + r + 0.08f, top = y0 + H - 2.05f, bh = 1.8f;
            for (float u = -0.95f; u <= 0.95f; u += cw) put(Vector3{p.x + u, top + 0.12f, zb}, cell, tinted(doorWood, 1.1f), kBeam);
            const int bellRows = std::max(3, static_cast<int>(bh / ch));
            for (int j = 0; j < bellRows; ++j) {
                const float t = (static_cast<float>(j) + 0.5f) / static_cast<float>(bellRows);   // 0 couronne, 1 lèvre
                const bool lip = t > 0.88f;
                const float hw = lip ? 0.95f : t < 0.1f ? 0.16f : 0.3f + 0.55f * std::pow(t, 2.2f);   // couronne, flancs qui s'évasent
                for (float u = -hw + 0.5f * cw; u < hw; u += cw) {
                    const float lit = (1.55f - 0.75f * (u + hw) / (2.0f * hw)) * (lip ? 1.15f : 1.0f);
                    put(Vector3{p.x + u, top - t * bh, zb}, cell, tinted(bronze, lit), lip ? kBeam : kBlock);
                }
            }
            put(Vector3{p.x, top - bh - 0.15f, zb}, 0.4f * s, tinted(iron, 0.8f), kDot);
        }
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
    // Chapelle : hautes fenêtres en arc (vitraux) ; forge, écurie : aucune
    // (la forge est ouverte, l'écurie a ses stalles).
    std::vector<Window> windows;
    const bool chapel = trade == world::Trade::Chapel, forge = trade == world::Trade::Forge, stable = trade == world::Trade::Stable;
    const bool tomb = trade == world::Trade::Tomb;   // mausolée : pierre, sans fenêtre, grille de fer
    for (float wu = 1.0f; wu < W - 0.7f && !forge && !stable && !tomb;
         wu += chapel ? 1.4f : 1.7f + 0.3f * cellRandom(static_cast<int>(wu * 10.0f), 1, 89U)) {
        if (p.doorSouth && std::fabs(wu - doorU) < (chapel ? 1.1f : 1.25f)) continue;
        if (chapel) {
            windows.push_back(Window{wu, 2.1f, 0.4f, 1.6f});
            continue;
        }
        windows.push_back(Window{wu, twoFloors ? 1.35f : 1.4f, 0.55f, 0.7f});
        if (twoFloors) windows.push_back(Window{wu, groundH + 0.5f * upperH + 0.05f, 0.65f, 0.85f});
    }
    // Vitrail : fenêtre en arc, verres bleus, rouges et dorés, cadre de pierre.
    auto lancetCell = [&](float u, float v, const Window& wnd, HouseCell& c) {
        const float du = std::fabs(u - wnd.u), dv = v - wnd.v, half = 0.5f * wnd.w;
        const float spring = 0.5f * wnd.h - half;
        const float reach = dv > spring ? std::hypot(du, dv - spring) : du;
        if (dv < -0.5f * wnd.h - 0.1f || reach > half + 0.1f) return false;
        if (reach > half || dv < -0.5f * wnd.h) {
            c = HouseCell{kDark, tinted(stone, 1.25f)};
            return true;
        }
        static const Color kPanes[] = {{110, 140, 230, 255}, {220, 84, 70, 255}, {240, 196, 96, 255}};
        const int pane = static_cast<int>(cellRandom(static_cast<int>(u / cw), static_cast<int>(v / ch), 157U) * 2.99f);
        c = HouseCell{kLattice, kPanes[pane]};
        return true;
    };
    // Forge : grande baie ouverte, foyer rougeoyant au fond.
    const float bayU = 0.3f * W, bayW = std::min(2.2f, 0.55f * W);
    auto forgeCell = [&](float u, float v, HouseCell& c) {
        if (u < bayU || u > bayU + bayW || v > 2.2f) return false;
        if (v > 2.0f) {
            c = HouseCell{kBeam, timber};   // linteau
        } else if (v < 0.8f && std::fabs(u - (bayU + 0.5f * bayW)) < 0.6f) {
            const int i = static_cast<int>(u / cw), j = static_cast<int>(v / ch);
            c = HouseCell{cellRandom(i, j, 163U) < 0.5f ? kStone : kPlaster, tinted(Color{235, 112, 40, 255}, 0.7f + 0.5f * cellRandom(i, j, 167U))};
        } else {
            c = HouseCell{kBlock, Color{26, 20, 16, 255}};
        }
        return true;
    };
    // Écurie : stalles à porte basse ; un cheval passe la tête dans une sur deux.
    auto stableCell = [&](float u, float v, HouseCell& c) {
        if (v > 2.05f) return false;
        for (float bu = 1.2f; bu < W - 0.9f; bu += 2.2f) {
            const float du = std::fabs(u - bu);
            if (du > 0.82f) continue;
            const int bay = static_cast<int>(bu);
            if (du > 0.7f || v > 1.93f) c = HouseCell{du > 0.7f ? kPipe : kBeam, timber};
            else if (v < 1.05f) c = HouseCell{kPipe, tinted(doorWood, 0.8f + 0.3f * cellRandom(static_cast<int>(u / cw), 0, 173U))};
            else if (du < 0.22f && v > 1.3f && v < 1.75f && cellRandom(bay, 0, 179U) < 0.5f) c = HouseCell{kKnight, Color{132, 92, 58, 255}};
            else c = HouseCell{kBlock, Color{22, 18, 14, 255}};
            return true;
        }
        return false;
    };
    auto plankAt = [&](float u, float v) {
        if (v < ch * 0.9f || v > p.height - ch * 0.9f) return HouseCell{kBeam, timber};
        return HouseCell{kPipe, tinted(doorWood, 0.85f + 0.35f * cellRandom(static_cast<int>(u / cw), 0, 151U))};
    };
    // Façade sud : rez-de-chaussée, puis étage en encorbellement.
    auto facade = [&](float u, float v, bool upper) {
        HouseCell c;
        const float vv = upper ? v + groundH : v;
        if (!upper && forge) return forgeCell(u, v, c) ? c : stoneAt(u, v);
        if (!upper && stable) return stableCell(u, v, c) ? c : plankAt(u, v);
        if (!upper && p.doorSouth && doorCell(u, v, doorU, c)) {
            if (tomb && c.glyph != kDark) c = HouseCell{kPipe, (static_cast<int>(u / cw) & 1) ? iron : Color{14, 12, 12, 255}};   // grille
            return c;
        }
        for (const Window& wnd : windows) {
            if (chapel ? lancetCell(u, vv, wnd, c) : windowCell(u, vv, wnd, c)) return c;
        }
        if (chapel || tomb) return stoneAt(u, v);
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
        if (forge || (!chapel && !stable && !tomb && cellRandom(0, 0, 103U) < 0.75f)) {
            const float cx = cellRandom(1, 0, 107U) < 0.5f ? x0 + 0.9f : x1 - 0.9f;
            const float top = wallTop + rise + (forge ? 1.5f : 0.9f);
            for (float y = wallTop + rise - 0.7f; y < top; y += ch) {
                for (float dx = -0.22f; dx <= 0.23f; dx += cw) {
                    HouseCell c = y > top - ch ? HouseCell{kBeam, tinted(stone, 0.6f)} : stoneAt(dx + 0.3f, y - wallTop);
                    if (forge && y > top - ch) c = HouseCell{kStar, Color{255, 150, 60, 255}};   // braises au sommet
                    put(towardCamera(Vector3{cx + dx, y, p.z + 0.35f}, 0.35f), cell, c.color, c.glyph);
                }
            }
        }
        // Chapelle, mausolée : croix au milieu du faîte.
        if (chapel || tomb) put(towardCamera(Vector3{p.x, wallTop + rise + 0.45f, p.z}, 0.35f), 0.8f, Color{196, 170, 110, 255}, kCrucifix);
    }

    // Abords : tonneaux, caisse, lanterne sur un poteau (près de la porte) ;
    // forge : enclume, étincelles, baquet ; écurie : foin, abreuvoir ;
    // enseigne pendue près de la porte (bâtiments de métier, sauf la
    // chapelle).
    if (p.doorSouth && forge) {
        const float ax = x0 + world::forgeBayOffset(p), az = z1 + 1.0f;
        put(Vector3{ax, y0 + 0.16f, az}, 0.34f, tinted(doorWood, 0.9f), kBlock);   // billot
        put(Vector3{ax, y0 + 0.42f, az + 0.02f}, 0.36f, Color{96, 98, 108, 255}, kBlock);
        put(Vector3{ax, y0 + 0.6f, az + 0.04f}, 0.5f, Color{120, 122, 134, 255}, kBeam);   // table de l'enclume
        for (int i = 0; i < 4; ++i) {
            put(Vector3{ax + (cellRandom(i, 7, 181U) - 0.5f) * 0.8f, y0 + 0.8f + 0.5f * cellRandom(i, 8, 191U), az + 0.1f}, 0.18f,
                Color{255, 190, 90, 255}, kStar);
        }
        put(Vector3{ax + 1.0f, y0 + 0.3f, az - 0.2f}, 0.55f, tinted(doorWood, 1.2f), kBarrel);   // baquet
    }
    if (p.doorSouth && stable) {
        const Color hay{204, 172, 84, 255};
        for (int i = 0; i < 14; ++i) {
            const float hx = (i < 7 ? x0 + 0.5f : x1 - 0.5f) + (cellRandom(i, 9, 193U) - 0.5f) * 0.8f;
            put(Vector3{hx, y0 + 0.12f + 0.3f * cellRandom(i, 10, 197U), z1 + 0.5f + 0.4f * cellRandom(i, 11, 199U)}, 0.28f,
                tinted(hay, 0.8f + 0.4f * cellRandom(i, 12, 211U)), (i & 1) ? kComma : kQuote);
        }
        for (float u = 1.6f; u < W - 1.6f; u += 0.3f) put(Vector3{x0 + u, y0 + 0.3f, z1 + 0.6f}, 0.34f, tinted(doorWood, 1.1f), kBeam);   // abreuvoir
    }
    int signGlyph = -1;
    Color signColor{230, 190, 80, 255};
    switch (trade) {
        case world::Trade::Inn: signGlyph = kClub; signColor = Color{110, 180, 90, 255}; break;   // bouchon de taverne
        case world::Trade::Forge: signGlyph = kHammers; signColor = Color{200, 202, 212, 255}; break;
        case world::Trade::Stable: signGlyph = kKnight; signColor = Color{226, 196, 146, 255}; break;
        case world::Trade::Guild: signGlyph = kLily; break;
        case world::Trade::Market: signGlyph = kScales; break;
        case world::Trade::Customs: signGlyph = kAnchor; signColor = Color{190, 200, 222, 255}; break;
        case world::Trade::Library: signGlyph = kLeaf; signColor = Color{206, 156, 96, 255}; break;
        default: break;
    }
    if (p.doorSouth && signGlyph >= 0) {
        // Au bout d'une potence, en avant de l'avant-toit (sinon caché d'en haut).
        const float sx = forge || stable ? x0 + 0.6f : std::min(x0 + doorU + 0.85f, x1 - 0.3f), sy = y0 + 1.95f;
        for (float dz = 0.15f; dz < 0.95f; dz += 0.2f) put(Vector3{sx, sy + 0.5f, z1 + dz}, 0.3f, Color{90, 90, 98, 255}, kBeam);   // potence de fer
        put(Vector3{sx, sy, z1 + 0.9f}, 1.0f, Color{58, 40, 26, 255}, kBlock);          // panneau
        put(Vector3{sx, sy + 0.03f, z1 + 0.96f}, 0.8f, signColor, signGlyph);
    }
    if (p.doorSouth && !chapel && !forge && !stable && !tomb) {
        const float zf = z1 + 0.55f;
        if (trade == world::Trade::Inn || cellRandom(2, 0, 109U) < 0.6f) {
            const float bx = x0 + doorU + (cellRandom(3, 0, 113U) < 0.5f ? -1.1f : 1.1f);
            put(Vector3{bx, y0 + 0.32f, zf}, 0.6f, tinted(doorWood, 1.3f), kBarrel);
            put(Vector3{bx + 0.45f, y0 + 0.28f, zf + 0.15f}, 0.52f, tinted(doorWood, 1.1f), kBarrel);
        }
        if (cellRandom(4, 0, 127U) < 0.4f) {
            put(Vector3{x0 + 0.5f, y0 + 0.28f, zf}, 0.5f, tinted(doorWood, 1.4f), kCross);
        }
        if (trade == world::Trade::Inn || cellRandom(5, 0, 131U) < 0.5f) {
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

// Tronçon d'enceinte (PropKind::Wall) : la face tournée vers la caméra en
// pierre (assises de blocs comme les maisons, continues d'un tronçon à
// l'autre, plus sombres au pied), meurtrières sur la face extérieure,
// chemin de ronde dallé, merlons du côté extérieur ; silhouette pleine et
// ombre. Mur de clôture (plain) : la face, un chaperon de pierre dessus.
void buildGlyphWall(const world::Prop& p, const std::vector<int>& sym, float k, int lod, std::vector<GlyphInstance>& out,
                    PropGeometry& fill, PropGeometry& shadow) {
    if (sym.size() < static_cast<size_t>(kHouseGlyphCount)) return;
    const Color stone = kStones[p.species % 4U];
    const std::uint32_t seed = 0x5bd1e995U * (static_cast<std::uint32_t>(p.species) + 1U);
    auto cellRandom = [&](int a, int b, std::uint32_t salt) { return world::unitFloat(world::hash2(a, b, seed + salt)); };
    const float s = lod == 0 ? 1.0f : (lod == 1 ? 1.6f : 2.5f);
    const float cw = 0.15f * s, ch = 0.22f * s, cell = ch * 1.15f;
    const float ox = std::cos(p.yaw), oz = std::sin(p.yaw);   // vers l'extérieur de la ville
    const float ax = -oz, az = ox;                              // le long du mur
    const bool outerSeen = oz >= 0.0f;                          // la face extérieure regarde le sud (la caméra)
    const float fx = outerSeen ? ox : -ox, fz = outerSeen ? oz : -oz;
    const float L = 2.0f * p.halfX, T = p.halfZ, H = p.height;
    const float base = p.y - 0.5f, top = p.y + H;
    const float u0 = static_cast<float>(p.model) * (L - 0.08f);   // le long de l'enceinte
    auto at = [&](float u, float w, float y) { return Vector3{p.x + ax * (u - 0.5f * L) + fx * w, y, p.z + az * (u - 0.5f * L) + fz * w}; };
    auto put = [&](Vector3 at, float size, Color c, int glyph) { emitUpright(out, at, size, c, sym[static_cast<size_t>(glyph)]); };
    auto towardCamera = [&](Vector3 v, float d) { return Vector3{v.x, v.y + d, v.z + d * k}; };
    auto stoneAt = [&](float u, float v) {
        constexpr float kCourse = 0.34f;
        const int row = static_cast<int>(std::floor(v / kCourse));
        const float bw = 0.5f + 0.35f * cellRandom(row, 1, 43U);
        const float uu = u + cellRandom(row, 0, 41U) * 0.6f;
        const int col = static_cast<int>(std::floor(uu / bw));
        const float fu = uu - static_cast<float>(col) * bw, fv = v - static_cast<float>(row) * kCourse;
        if (fu < 0.06f || fv < 0.05f) return HouseCell{kPlaster, tinted(stone, 0.4f)};
        const float tone = 0.68f + 0.45f * cellRandom(col, row, 47U);
        return HouseCell{cellRandom(col, row, 53U) < 0.2f ? kStone : kDark, tinted(stone, tone)};
    };
    // Bouts gauche et droit à l'écran (x croissant) : même sens que les maisons.
    const float uLeft = ax >= 0.0f ? 0.0f : L, uRight = L - uLeft;

    if (p.palisade) {
        // Palissade : pieux de bois serrés (0,26 m), hauteurs inégales, bout
        // taillé en pointe, deux liens de corde ; silhouette par pieu, ombre.
        static const Color kWoods[] = {{104, 76, 50, 255}, {92, 70, 52, 255}, {112, 86, 58, 255}, {86, 64, 44, 255}};
        const Color wood = kWoods[p.species % 4U], rope{150, 128, 88, 255};
        constexpr float kStake = 0.26f;
        for (int g = static_cast<int>(std::ceil(u0 / kStake)); static_cast<float>(g) * kStake < u0 + L; ++g) {
            const float u = (static_cast<float>(g) + 0.5f) * kStake - u0;
            if (u < 0.0f || u > L) continue;
            const float hs = H * (0.86f + 0.2f * cellRandom(g, 0, 67U));
            const float shade = (g & 1) ? 0.8f : 1.0f;
            for (float v = -0.3f; v < hs; v += ch) {
                const bool tie = std::fabs(v - 0.3f * H) < 0.5f * ch || std::fabs(v - 0.75f * H) < 0.5f * ch;
                const float tone = shade * (0.75f + 0.35f * cellRandom(g, static_cast<int>(v / ch) + 9, 71U)) * (v < 0.6f ? 0.75f : 1.0f);
                put(at(u, T, p.y + v), cell, tie ? rope : tinted(wood, tone), tie ? kBeam : (cellRandom(g, static_cast<int>(v / ch), 73U) < 0.7f ? kPipe : kBlock));
            }
            put(towardCamera(at(u, T, p.y + hs + 0.08f), 0.03f), cell, tinted(wood, 1.4f * shade), kTile);   // pointe
            const float a = u - 0.45f * kStake, b = u + 0.45f * kStake;
            quad(fill, at(a, T - 0.01f, base), at(b, T - 0.01f, base), at(b, T - 0.01f, p.y + hs), at(a, T - 0.01f, p.y + hs), tinted(wood, 0.3f));
        }
        quad(shadow, at(uLeft, T, base), at(uRight, T, base), at(uRight, T, top), at(uLeft, T, top), WHITE);
        return;
    }
    // Mur écroulé (broken) : crête de 20 % à 100 % de la hauteur, continue
    // d'un tronçon à l'autre (bruit sur la position au sol, maille 1,6 m),
    // pierres en dents de scie.
    auto crest = [&](float u) {
        if (!p.broken) return H;
        const Vector3 g = at(u, 0.0f, 0.0f);
        const float gx = g.x / 1.6f, gz = g.z / 1.6f;
        const int ix = static_cast<int>(std::floor(gx)), iz = static_cast<int>(std::floor(gz));
        const float tx = gx - static_cast<float>(ix), tz = gz - static_cast<float>(iz);
        auto n = [&](int a, int b) { return world::unitFloat(world::hash2(a, b, 977U)); };
        const float v = (n(ix, iz) * (1.0f - tx) + n(ix + 1, iz) * tx) * (1.0f - tz) + (n(ix, iz + 1) * (1.0f - tx) + n(ix + 1, iz + 1) * tx) * tz;
        const float jag = 0.25f * cellRandom(static_cast<int>(std::floor((u0 + u) / 0.3f)), 7, 79U);
        return std::min(H * (0.2f + 0.8f * v * v) + jag, H);
    };

    // Face vue : du pied (sous le sol) au chemin de ronde.
    const int columns = std::max(1, static_cast<int>(std::lround(L / cw)));
    const int rows = std::max(1, static_cast<int>(std::lround((H + 0.5f) / ch)));
    for (int j = 0; j < rows; ++j) {
        const float v = (static_cast<float>(j) + 0.5f) * (H + 0.5f) / static_cast<float>(rows) - 0.5f;   // depuis le sol
        for (int i = 0; i < columns; ++i) {
            const float u = (static_cast<float>(i) + 0.5f) * L / static_cast<float>(columns);
            const float h = crest(u);
            if (v > h) continue;
            HouseCell c = stoneAt(u0 + u, v + 0.5f);
            const float slit = std::fmod(u0 + u, 3.2f);
            if (outerSeen && !p.plain && std::fabs(slit - 1.6f) < 0.09f && v > 0.45f * H && v < 0.45f * H + 0.8f) {
                c = HouseCell{kBlock, Color{18, 16, 14, 255}};   // meurtrière
            } else if (v < 1.0f) {
                c.color = tinted(c.color, 0.72f + 0.28f * std::max(v, 0.0f));   // pied plus sombre
            }
            if (p.broken && v > h - ch) c = HouseCell{kBlock, tinted(stone, 1.15f)};   // pierres de la cassure
            else if (v > H - ch) c = HouseCell{kBeam, tinted(stone, 0.85f)};          // cordon sous le chemin de ronde
            put(at(u, T, p.y + v), cell, c.color, c.glyph);
        }
    }
    if (p.plain) {
        // Mur de clôture : chaperon de pierre claire sur toute l'épaisseur,
        // joints tous les 0,6 m ; mur écroulé : dessus de pierres brutes à
        // la hauteur de la crête. Silhouette pleine et ombre.
        const int across = std::max(1, static_cast<int>(std::lround(2.0f * T / ch)));
        for (int j = 0; j < across; ++j) {
            const float w = -T + (static_cast<float>(j) + 0.5f) * 2.0f * T / static_cast<float>(across);
            for (int i = 0; i < columns; ++i) {
                const float u = (static_cast<float>(i) + 0.5f) * L / static_cast<float>(columns);
                const int capstone = static_cast<int>(std::floor((u0 + u) / 0.6f));
                const bool joint = !p.broken && u0 + u - static_cast<float>(capstone) * 0.6f < 0.07f;
                const float tone = joint ? 0.6f : (p.broken ? 0.9f : 1.25f) + 0.3f * cellRandom(capstone + i, j, 65U);
                put(towardCamera(at(u, w, p.y + crest(u) + 0.08f), 0.04f), cell, tinted(stone, tone),
                    joint ? kPlaster : (p.broken && cellRandom(i, j, 69U) < 0.4f ? kStone : kBlock));
            }
        }
        const Color dark = tinted(stone, 0.3f);
        if (p.broken) {   // silhouette et ombre colonne par colonne, sous la crête
            for (int i = 0; i < columns; ++i) {
                const float a = static_cast<float>(i) * L / static_cast<float>(columns), b = a + L / static_cast<float>(columns);
                const float l = ax >= 0.0f ? a : b, r = ax >= 0.0f ? b : a, ht = p.y + crest(0.5f * (a + b));
                quad(fill, at(l, T, base), at(r, T, base), at(r, T, ht), at(l, T, ht), dark);
                quad(fill, at(l, T, ht), at(r, T, ht), at(r, -T, ht), at(l, -T, ht), dark);
                quad(shadow, at(l, T, base), at(r, T, base), at(r, T, ht), at(l, T, ht), WHITE);
                quad(shadow, at(l, -T, base), at(r, -T, base), at(r, -T, ht), at(l, -T, ht), WHITE);
            }
            return;
        }
        quad(fill, at(uLeft, T, base), at(uRight, T, base), at(uRight, T, top), at(uLeft, T, top), dark);
        quad(fill, at(uLeft, T, top), at(uRight, T, top), at(uRight, -T, top), at(uLeft, -T, top), dark);
        quad(shadow, at(uLeft, T, base), at(uRight, T, base), at(uRight, T, top), at(uLeft, T, top), WHITE);
        quad(shadow, at(uLeft, -T, base), at(uRight, -T, base), at(uRight, -T, top), at(uLeft, -T, top), WHITE);
        return;
    }
    // Dessus, de l'extérieur vers l'intérieur : merlons (0,5 m), chemin de
    // ronde dallé, bordure (0,25 m). Vu d'en haut : un pointillé de merlons
    // clairs, des dalles, un liseré ; w > 0 : côté vu.
    const float side = outerSeen ? 1.0f : -1.0f;      // signe de l'extérieur en w
    const float wOut = side * T, merlonD = 0.5f, curbD = 0.25f, merlonH = 0.65f, curbH = 0.3f;
    const float walkA = wOut - side * merlonD, walkB = -wOut + side * curbD;   // bords du chemin de ronde
    const Color lit = tinted(stone, 1.45f);   // dessus éclairé par la lune
    // Dalles de 0,7 m, deux rangées décalées ; joints sombres ; plus sombres
    // au pied du parapet.
    const int across = std::max(2, static_cast<int>(std::lround(std::fabs(walkB - walkA) / ch)));
    for (int j = 0; j < across; ++j) {
        const float t = (static_cast<float>(j) + 0.5f) / static_cast<float>(across);
        const float w = walkA + (walkB - walkA) * t;
        const int lane = t < 0.5f ? 0 : 1;
        for (int i = 0; i < columns; ++i) {
            const float u = (static_cast<float>(i) + 0.5f) * L / static_cast<float>(columns);
            const float along = u0 + u + 0.35f * static_cast<float>(lane);
            const int flag = static_cast<int>(std::floor(along / 0.7f));
            const bool joint = along - static_cast<float>(flag) * 0.7f < 0.08f || (j > 0 && j == across / 2);
            const float tone = joint ? 0.55f : (1.1f + 0.3f * cellRandom(flag, lane, 59U)) * (j == 0 ? 0.8f : 1.0f);
            put(towardCamera(at(u, w, top), 0.04f), cell, tinted(stone, tone), joint ? kPlaster : (cellRandom(flag, lane, 61U) < 0.3f ? kStone : kDark));
        }
    }
    // Bordure côté ville : dessus clair, face vue si l'intérieur regarde la caméra.
    const int curbRows = std::max(1, static_cast<int>(std::lround(curbD / ch)));
    for (int i = 0; i < columns; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) * L / static_cast<float>(columns);
        for (int j = 0; j < curbRows; ++j) {
            const float w = -wOut + side * (static_cast<float>(j) + 0.5f) * curbD / static_cast<float>(curbRows);
            put(towardCamera(at(u, w, top + curbH), 0.05f), cell, tinted(lit, 0.8f), kBeam);
        }
        if (!outerSeen) put(towardCamera(at(u, T, top + 0.5f * curbH), 0.05f), cell, tinted(stone, 0.75f), kStone);
    }
    // Merlons : 0,55 m sur 1 m, 0,65 m de haut ; face vue (dans le plan du
    // mur côté dehors, en retrait côté ville), dessus clair.
    auto merlon = [&](float u) { return std::fmod(u0 + u + 64.0f, 1.0f) < 0.55f; };
    const float faceW = outerSeen ? T : walkA;
    const int merlonRows = std::max(1, static_cast<int>(std::lround(merlonH / ch)));
    const int capRows = std::max(1, static_cast<int>(std::lround(merlonD / ch)));
    for (int i = 0; i < columns; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) * L / static_cast<float>(columns);
        if (!merlon(u)) continue;
        for (int j = 0; j < merlonRows; ++j) {
            const float v = (static_cast<float>(j) + 0.5f) * merlonH / static_cast<float>(merlonRows);
            const HouseCell c = stoneAt(u0 + u, H + 0.5f + v);
            put(towardCamera(at(u, faceW, top + v), 0.06f), cell, c.color, c.glyph);
        }
        for (int j = 0; j < capRows; ++j) {
            const float w = wOut - side * (static_cast<float>(j) + 0.5f) * merlonD / static_cast<float>(capRows);
            put(towardCamera(at(u, w, top + merlonH), 0.07f), cell, tinted(lit, 0.9f + 0.2f * cellRandom(i, j, 63U)), kBlock);
        }
    }
    // Silhouettes des merlons et de la bordure (bouchent les trous entre glyphes).
    for (float m = std::floor(u0) - u0; m < L; m += 1.0f) {
        const float ma = std::max(m, 0.0f), mb = std::min(m + 0.55f, L);
        if (mb <= ma) continue;
        const float l = ax >= 0.0f ? ma : mb, r = ax >= 0.0f ? mb : ma;
        quad(fill, at(l, faceW, top), at(r, faceW, top), at(r, faceW, top + merlonH), at(l, faceW, top + merlonH), tinted(stone, 0.3f));
        quad(fill, at(l, wOut, top + merlonH), at(r, wOut, top + merlonH), at(r, walkA, top + merlonH), at(l, walkA, top + merlonH), tinted(stone, 0.4f));
    }
    quad(fill, at(uLeft, -wOut, top + curbH), at(uRight, -wOut, top + curbH), at(uRight, walkB, top + curbH), at(uLeft, walkB, top + curbH), tinted(stone, 0.4f));
    // Silhouette pleine (face, dessus) et ombre.
    const Color dark = tinted(stone, 0.3f);
    quad(fill, at(uLeft, T, base), at(uRight, T, base), at(uRight, T, top), at(uLeft, T, top), dark);
    quad(fill, at(uLeft, T, top), at(uRight, T, top), at(uRight, -T, top), at(uLeft, -T, top), dark);
    quad(shadow, at(uLeft, T, base), at(uRight, T, base), at(uRight, T, top), at(uLeft, T, top), WHITE);
    quad(shadow, at(uLeft, -T, base), at(uRight, -T, base), at(uRight, -T, top), at(uLeft, -T, top), WHITE);
}

// Tombe (PropKind::Grave) : stèle debout face au sud (la caméra), arrondie,
// en croix ou en ogive, parfois cassée, une croix gravée ; devant elle, un
// tertre de terre ou une dalle de pierre bordée. Monument (halfZ = 0) :
// grande stèle ou obélisque sur un socle à deux marches, gravé de lignes de
// signes que personne ne sait lire. Silhouette pleine et ombre.
void buildGlyphGrave(const world::Prop& p, const std::vector<int>& sym, float k, int lod, std::vector<GlyphInstance>& out,
                     PropGeometry& fill, PropGeometry& shadow) {
    if (sym.size() < static_cast<size_t>(kHouseGlyphCount)) return;
    static const Color kSteles[] = {{150, 146, 136, 255}, {128, 128, 124, 255}, {142, 134, 116, 255}, {120, 122, 128, 255}};
    const Color stone = kSteles[world::hash32(p.seed + 3U) % 4U], earth{72, 58, 44, 255};
    auto cellRandom = [&](int a, int b, std::uint32_t salt) { return world::unitFloat(world::hash2(a, b, p.seed + salt)); };
    const float s = lod == 0 ? 1.0f : (lod == 1 ? 1.6f : 2.5f);
    const float cw = 0.12f * s, ch = 0.18f * s, cell = ch * 1.15f;
    auto put = [&](Vector3 at, float size, Color c, int glyph) { emitUpright(out, at, size, c, sym[static_cast<size_t>(glyph)]); };
    auto towardCamera = [&](Vector3 v, float d) { return Vector3{v.x, v.y + d, v.z + d * k}; };
    const bool monument = p.halfZ <= 0.0f;
    const float r = p.halfX, W = 2.0f * r, x0 = p.x - r, ground = p.y, zf = p.z + 0.08f;
    const float y0 = ground + (monument ? 0.6f : 0.0f);   // pied de la stèle (sur le socle)
    // Hauteur de la stèle cassée : cassure en biais, dentelée.
    const float H = p.height;
    auto top = [&](float u) {
        if (p.broken) return H * (0.45f + 0.25f * u / W) + 0.08f * cellRandom(static_cast<int>(u / cw), 0, 5U);
        return H;
    };
    // Forme : la case (u, v) est-elle dans la stèle ?
    auto inside = [&](float u, float v) {
        if (v > top(u)) return false;
        const float du = std::fabs(u - r);
        switch (p.species) {
            case 1:   // croix : fût étroit, traverse aux deux tiers
                return du < 0.3f * r || (v > 0.55f * H && v < 0.78f * H);
            case 2:   // ogive : deux arcs qui se rejoignent en pointe
                return v < H - 1.2f * r || std::hypot(du + 0.4f * r, v - (H - 1.2f * r)) < 1.4f * r;
            case 3: {   // obélisque : fût qui s'amincit, pyramidion
                const float w = r * (1.0f - 0.3f * v / H), tip = H - 1.1f * r;
                return v < tip ? du < w : du < w * (H - v) / (H - tip);
            }
            default:  // arrondie
                return v < H - r || std::hypot(du, v - (H - r)) < r;
        }
    };
    // Stèle : pierre en blocs, plus claire en haut (lune), lichen sombre au pied ; croix gravée.
    const int columns = std::max(2, static_cast<int>(std::lround(W / cw)));
    const int rows = std::max(2, static_cast<int>(std::lround(H / ch)));
    for (int j = 0; j < rows; ++j) {
        const float v = (static_cast<float>(j) + 0.5f) * H / static_cast<float>(rows);
        for (int i = 0; i < columns; ++i) {
            const float u = (static_cast<float>(i) + 0.5f) * W / static_cast<float>(columns);
            if (!inside(u, v)) continue;
            const bool edge = !inside(u, v + ch);   // bord du haut, éclairé
            float tone = 0.75f + 0.35f * cellRandom(i, j, 7U) + 0.35f * v / H;
            if (v < 0.2f) tone *= 0.7f;
            int glyph = cellRandom(i, j, 11U) < 0.25f ? kStone : kDark;
            if (edge) glyph = kBlock, tone += 0.3f;
            put(Vector3{x0 + u, y0 + v, zf}, cell, tinted(stone, tone), glyph);
        }
    }
    if (monument) {
        // Inscription : lignes de signes gravés (sombres), mots séparés par
        // des blancs, du tiers au trois quarts de la hauteur.
        for (float v = 0.3f * H; v < 0.74f * H && lod < 2; v += 0.3f) {
            for (float u = 0.2f; u < W - 0.15f; u += 0.22f) {
                if (!inside(u - 0.15f, v) || !inside(u + 0.15f, v)) continue;
                const int a = static_cast<int>(u / 0.22f), b = static_cast<int>(v / 0.3f);
                if (cellRandom(a, b, 29U) < 0.16f) continue;
                const int rune = kRunes + static_cast<int>(world::hash2(a, b, p.seed + 31U) % static_cast<std::uint32_t>(kRuneCount));
                put(Vector3{x0 + u, y0 + v, zf + 0.03f}, 0.26f, tinted(stone, 0.3f), rune);
            }
        }
        // Socle : deux marches (face vue, dessus éclairé), plus étroites en montant.
        for (int step = 0; step < 2; ++step) {
            const float half = r + 0.7f - 0.35f * static_cast<float>(step), front = p.z + 0.7f - 0.3f * static_cast<float>(step), back = p.z - 0.5f;
            const float ya = ground + 0.3f * static_cast<float>(step), yb = ya + 0.3f;
            for (float u = -half + 0.5f * cw; u < half; u += cw) {
                for (float y = ya + 0.5f * ch; y < yb; y += ch) {
                    put(Vector3{p.x + u, y, front}, cell, tinted(stone, 0.7f + 0.25f * cellRandom(static_cast<int>(u / cw), step, 37U)), kDark);
                }
                for (float z = back + 0.5f * ch; z < front; z += ch) {
                    const bool edge = z > front - ch;
                    put(towardCamera(Vector3{p.x + u, yb, z}, 0.02f), cell, tinted(stone, edge ? 1.4f : 1.1f), edge ? kBeam : kBlock);
                }
            }
            const Color dark = tinted(stone, 0.3f);
            quad(fill, {p.x - half, ya, front}, {p.x + half, ya, front}, {p.x + half, yb, front}, {p.x - half, yb, front}, dark);
            quad(fill, {p.x - half, yb, front}, {p.x + half, yb, front}, {p.x + half, yb, back}, {p.x - half, yb, back}, dark);
            quad(shadow, {p.x - half, ya, front}, {p.x + half, ya, front}, {p.x + half, yb, front}, {p.x - half, yb, front}, WHITE);
        }
    } else if (p.species != 1 && !p.broken) {
        put(Vector3{p.x, y0 + 0.62f * H, zf + 0.03f}, 0.38f * s, tinted(stone, 0.45f), kCrucifix);
    }
    // Tombe : tertre bombé de terre (herbes rares) ou dalle bordée.
    const bool slab = world::hash32(p.seed + 13U) % 3U == 0U;
    const float za = p.z + 0.15f, zb = p.z + p.halfZ, xa = x0 - 0.05f, xb = x0 + W + 0.05f;
    const int across = std::max(2, static_cast<int>(std::lround((xb - xa) / cw)));
    const int along = monument ? 0 : std::max(2, static_cast<int>(std::lround((zb - za) / ch)));
    for (int j = 0; j < along; ++j) {
        const float t = (static_cast<float>(j) + 0.5f) / static_cast<float>(along);
        const float z = za + (zb - za) * t;
        for (int i = 0; i < across; ++i) {
            const float q = (static_cast<float>(i) + 0.5f) / static_cast<float>(across);
            const float x = xa + (xb - xa) * q;
            if (slab) {
                const bool border = i == 0 || i == across - 1 || j == 0 || j == along - 1;
                const float tone = border ? 1.25f : 0.8f + 0.25f * cellRandom(i, j, 17U);
                put(towardCamera(Vector3{x, y0 + 0.12f, z}, 0.02f), cell * 0.9f, tinted(stone, tone), border ? kBeam : kStone);
            } else {
                const float hump = 0.16f * std::sin(PI * q) * std::sin(PI * std::min(t * 1.3f, 1.0f));
                const float tone = 0.8f + 0.45f * cellRandom(i, j, 19U) + 1.2f * hump;
                const bool weed = cellRandom(i, j, 23U) < 0.12f;
                put(towardCamera(Vector3{x, y0 + 0.04f + hump, z}, 0.02f), cell * 0.9f,
                    weed ? Color{70, 98, 56, 255} : tinted(earth, tone), weed ? kQuote : kComma);
            }
        }
    }
    // Silhouettes pleines (bouchent les trous entre les glyphes) et ombre de la stèle.
    const float body = p.broken ? 0.45f * H : (p.species == 1 ? H : p.species == 3 ? H - 1.1f * r : H - 0.6f * r);
    const float shaftL = p.species == 1 ? p.x - 0.3f * r : x0, shaftR = p.species == 1 ? p.x + 0.3f * r : x0 + W;
    const Color dark = tinted(stone, 0.3f);
    quad(fill, {shaftL, y0, zf - 0.01f}, {shaftR, y0, zf - 0.01f}, {shaftR, y0 + body, zf - 0.01f}, {shaftL, y0 + body, zf - 0.01f}, dark);
    if (p.species == 1 && !p.broken) quad(fill, {x0, y0 + 0.57f * H, zf - 0.01f}, {x0 + W, y0 + 0.57f * H, zf - 0.01f}, {x0 + W, y0 + 0.76f * H, zf - 0.01f}, {x0, y0 + 0.76f * H, zf - 0.01f}, dark);
    const float lid = slab ? 0.1f : 0.03f;
    if (!monument) quad(fill, {xa, y0 + lid, zb}, {xb, y0 + lid, zb}, {xb, y0 + lid, za}, {xa, y0 + lid, za}, slab ? tinted(stone, 0.35f) : tinted(earth, 0.45f));
    quad(shadow, {x0, y0, zf}, {x0 + W, y0, zf}, {x0 + W, y0 + body, zf}, {x0, y0 + body, zf}, WHITE);
}

// Lampadaire : poteau (|), potence (-), lanterne (# éclairé sous un
// chapeau ^). Sa lumière vient de la carte de lumière (LightPoint).
void buildLampPost(const world::Prop& p, const std::vector<int>& sym, std::vector<GlyphInstance>& out, PropGeometry& shadow) {
    if (sym.size() < static_cast<size_t>(kHouseGlyphCount)) return;
    using world::LampStyle;
    // Glyphe debout en (x, y, z) relatifs au pied ; flex > 0 : plie au vent
    // (flammes).
    auto put = [&](float x, float y, float z, float size, Color c, int glyph, float flex = 0.0f) {
        emitUpright(out, Vector3{p.x + x, p.y + y, p.z + z}, size, c, sym[static_cast<size_t>(glyph)], flex);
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
    int count = 0;
    int* codepoints = LoadCodepoints(symbols.c_str(), &count);
    std::vector<int> indices;
    for (int i = 0; i < count; ++i) {
        const int index = atlas.indexOf(codepoints[i]);
        if (index >= 0) indices.push_back(index);
        else TraceLog(LOG_WARNING, "GLYPHS: U+%04X not in atlas", codepoints[i]);
    }
    UnloadCodepoints(codepoints);
    return indices;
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
        // Maison : tout son rectangle ; tombe : de la stèle au bout du tertre.
        if (p.kind == world::PropKind::Building || p.kind == world::PropKind::Grave) {
            const bool grave = p.kind == world::PropKind::Grave;
            for (int j = 0; j < occupancySide; ++j) {
                for (int i = 0; i < occupancySide; ++i) {
                    const float x = x0 + (static_cast<float>(i) + 0.5f) * kOccupancyCell;
                    const float z = z0 + (static_cast<float>(j) + 0.5f) * kOccupancyCell;
                    const bool inside = grave ? std::fabs(x - p.x) < p.halfX + 0.15f && z > p.z - 0.15f && z < p.z + p.halfZ
                                              : world::insideBuilding(p, x, z, 0.1f);
                    if (inside) occupied[static_cast<size_t>(j) * occupancySide + i] = 1;
                }
            }
            continue;
        }
        // Seulement 70 % du rayon des rochers : à leur pied (plus étroits au
        // ras du sol), l'herbe pousse.
        const float r = p.kind == world::PropKind::Tree                                          ? p.trunk * 1.3f
                        : p.kind == world::PropKind::Stump || p.kind == world::PropKind::Wall ? p.radius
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
    // Brins debout : seulement au niveau 0 (en vue 3D, le shader les efface en
    // fondu entre 28 et 42 m, avant la frontière avec le niveau 1).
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
        return shade * (1.0f + 0.07f * std::min(h, 3.0f));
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
        bool paved = false;  // (path) pavés : rues des capitales seulement ; terre battue : ailleurs
    };
    const Layer layers[] = {
        {world::Ground::Sand, &ctx.materials.sand, &ctx.sandGlyphs, 0},
        {world::Ground::Snow, &ctx.materials.snow, &ctx.snowGlyphs, 0},
        {world::Ground::Grass, &ctx.materials.grass, &ctx.grassGlyphs, 0},
        {world::Ground::Grass, &ctx.materials.blades, &ctx.bladeGlyphs, 1},
        {world::Ground::Grass, &ctx.materials.path.ground, &ctx.pathGlyphs, 2, true},
        {world::Ground::Grass, &ctx.materials.path.paving, &ctx.pavingGlyphs, 3, true, true},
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
                    if (island.pavedAt(x, z) != layer.paved) continue;
                } else {
                    // Bord des plages en dégradé : ± 20 % de leur largeur.
                    if (island.groundAt(x, z, node.biome, (caseRandom(h, 11) - 0.5f) * 0.4f) != ground) continue;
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
                                  Vector3Normalize(ctx.materials.light.moonDirection), ctx.viewHeightScale, ctx.textLeaves};
                const size_t first = result.trees.size();
                const size_t firstFill = result.treeFill.colors.size();
                buildTree(p, ctx.materials.trees[species], kit, lod, result.trees, result.treeShadow, result.treeFill);
                for (size_t i = first; i < result.trees.size(); ++i) result.trees[i].y += p.y;   // sur le relief
                // Masses de feuillage : la hauteur au-dessus du pied, dans la
                // longueur de la normale (balancement, shaders/tree_fill.vs).
                for (size_t i = firstFill; i < result.treeFill.colors.size(); ++i) {
                    if (result.treeFill.colors[i].a == 255) continue;
                    Vector3& n = result.treeFill.normals[i];
                    n = Vector3Scale(n, 1.0f + std::max(result.treeFill.positions[i].y - p.y, 0.0f));
                }
                const Vector3 t = treeTint(p.x, p.z);
                if (!isPlain(t)) {
                    for (size_t i = first; i < result.trees.size(); ++i) tint(result.trees[i], t);
                    for (size_t i = firstFill; i < result.treeFill.colors.size(); ++i) tint(result.treeFill.colors[i], t);
                }
            } else if (p.kind == world::PropKind::Lamp) {
                buildLampPost(p, ctx.houseGlyphs, result.trees, result.treeShadow);
            } else if (p.kind == world::PropKind::Building && ctx.materials.map.houseStyle == MapStyle::HouseStyle::Glyphs) {
                buildGlyphHouse(p, ctx.houseGlyphs, ctx.viewHeightScale, lod, result.trees, result.treeFill, result.treeShadow);
            } else if (p.kind == world::PropKind::Wall) {
                buildGlyphWall(p, ctx.houseGlyphs, ctx.viewHeightScale, lod, result.trees, result.treeFill, result.treeShadow);
            } else if (p.kind == world::PropKind::Grave) {
                buildGlyphGrave(p, ctx.houseGlyphs, ctx.viewHeightScale, lod, result.trees, result.treeFill, result.treeShadow);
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
