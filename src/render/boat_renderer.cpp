#include "render/boat_renderer.h"

#include "render/glyph_atlas.h"
#include "render/glyph_renderer.h"
#include "world/island.h"
#include "world/noise.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace render {

namespace {

Color scaled(Color c, float m) {
    return Color{static_cast<unsigned char>(std::min(255.0f, c.r * m)), static_cast<unsigned char>(std::min(255.0f, c.g * m)),
                 static_cast<unsigned char>(std::min(255.0f, c.b * m)), 255};
}

Color mixed(Color a, Color b, float t) {
    return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
                 static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}

// Demi-largeur de la coque à la position s (-1 poupe, 1 proue) : arrière
// carré (tableau), avant effilé.
float halfWidth(float s) {
    const float w = 0.5f * world::Boat::kWidth;
    if (s >= 0.0f) return w * std::pow(std::max(0.0f, 1.0f - std::pow(s, 2.2f)), 0.6f);
    return w * (1.0f - 0.3f * s * s);
}

// Couleurs de peinture du haut des bordés (une tirée par barque ; la
// dernière : bois nu).
const Color kPaints[] = {{58, 78, 108, 255}, {126, 52, 40, 255}, {62, 92, 62, 255}, {150, 128, 70, 255}, {0, 0, 0, 0}};

}  // namespace

void BoatRenderer::setup(const GlyphAtlas& atlas, Color woodDark, Color woodLight) {
    auto idx = [&](int cp) {
        const int i = atlas.indexOf(cp);
        return i >= 0 ? i : std::max(atlas.indexOf('#'), 0);
    };
    const int block = idx(0x2588), floorBoards = idx(0x2592), plank = idx('='), bow = idx('^'), lock = idx('o'), post = idx('|');
    line_[0] = idx('|');
    line_[1] = idx('/');
    line_[2] = idx('-');
    line_[3] = idx('\\');
    blade_ = block;
    oarRest_ = plank;
    hull_.clear();
    const float L = world::Boat::kLength;
    const float step = 0.15f;
    // Bordés : trois rangs, plus larges et plus clairs vers le haut.
    for (int row = 0; row < 3; ++row) {
        const float y = -0.06f + 0.15f * static_cast<float>(row);
        const float flare = 0.8f + 0.1f * static_cast<float>(row);
        const Color c = scaled(mixed(woodDark, woodLight, 0.25f + 0.2f * static_cast<float>(row)), 0.95f);
        const bool paint = row == 2;
        for (float lz = -0.5f * L; lz <= 0.5f * L + 1e-3f; lz += step) {
            const float x = halfWidth(lz / (0.5f * L)) * flare;
            hull_.push_back({{x, y, lz}, 0.26f, false, c, block, paint});
            if (x > 0.04f) hull_.push_back({{-x, y, lz}, 0.26f, false, c, block, paint});
        }
        const float tx = halfWidth(-1.0f) * flare;
        for (float x = -tx + step; x < tx - 0.5f * step; x += step) hull_.push_back({{x, y, -0.5f * L}, 0.26f, false, c, block, paint});
    }
    // Plat-bord : liseré clair sur le haut des bordés.
    for (float lz = -0.5f * L; lz <= 0.5f * L - 0.1f; lz += 0.13f) {
        const float x = halfWidth(lz / (0.5f * L));
        const Color c = scaled(woodLight, 1.15f);
        hull_.push_back({{x, 0.34f, lz}, 0.22f, false, c, plank, false});
        hull_.push_back({{-x, 0.34f, lz}, 0.22f, false, c, plank, false});
    }
    // Fond (planches couchées) et bancs (en travers).
    for (float lz = -0.5f * L + 0.18f; lz <= 0.5f * L - 0.4f; lz += 0.17f) {
        const float w = halfWidth(lz / (0.5f * L)) * 0.72f;
        for (float x = -w; x <= w + 1e-3f; x += 0.17f) hull_.push_back({{x, 0.0f, lz}, 0.32f, true, scaled(woodDark, 0.85f), floorBoards, false});
    }
    for (float bench : {-0.65f * 0.5f * L * 0.75f, kSeatZ, 0.42f * 0.5f * L}) {
        const float w = halfWidth(bench / (0.5f * L)) * 0.86f;
        for (float x = -w; x <= w + 1e-3f; x += 0.12f) hull_.push_back({{x, 0.2f, bench}, 0.2f, true, scaled(woodLight, 0.95f), plank, false});
    }
    // Étrave et tolets.
    hull_.push_back({{0.0f, 0.42f, 0.5f * L - 0.06f}, 0.3f, false, scaled(woodLight, 1.2f), bow, false});
    hull_.push_back({{0.0f, 0.2f, 0.5f * L - 0.08f}, 0.3f, false, scaled(woodDark, 1.1f), post, false});
    const float lockZ = kSeatZ - 0.3f;
    const float lockX = halfWidth(lockZ / (0.5f * L));
    for (float side : {-1.0f, 1.0f}) hull_.push_back({{side * lockX, 0.42f, lockZ}, 0.14f, false, scaled(woodLight, 0.7f), lock, false});
}

void BoatRenderer::build(const std::vector<world::Boat>& boats, const world::Island& island, Rectangle area, float time,
                         int rowed, float k) {
    instances_.clear();
    const Quaternion lieFlat = QuaternionFromAxisAngle(Vector3{1.0f, 0.0f, 0.0f}, -PI / 2.0f);
    const float L = world::Boat::kLength;
    auto setRot = [](GlyphInstance& g, Quaternion q) {
        g.qx = q.x;
        g.qy = q.y;
        g.qz = q.z;
        g.qw = q.w;
    };
    for (size_t bi = 0; bi < boats.size(); ++bi) {
        const world::Boat& b = boats[bi];
        if (b.x < area.x - 6.0f || b.x > area.x + area.width + 6.0f || b.z < area.y - 6.0f || b.z > area.y + area.height + 6.0f) continue;
        const float ch = std::cos(b.heading), sh = std::sin(b.heading);
        const float level = island.waterLevelAt(b.x, b.z);
        const float p1 = world::unitFloat(b.seed) * 6.28f, p2 = world::unitFloat(world::hash32(b.seed)) * 6.28f;
        // Balancement : monte et descend, roule, tangue un peu ; penche en tournant.
        const float bob = 0.03f * std::sin(1.3f * time + p1);
        const float roll = 0.035f * std::sin(1.1f * time + p2) + 0.05f * b.turning;
        const float pitch = 0.02f * std::sin(0.9f * time + p1 + p2) + 0.01f * b.speed;
        auto toWorld = [&](Vector3 p) {
            return Vector3{b.x + ch * p.x + sh * p.z, level - 0.1f + p.y + bob + roll * p.x + pitch * p.z, b.z - sh * p.x + ch * p.z};
        };
        const Color paint = kPaints[world::hash32(b.seed ^ 0x9a1fU) % (sizeof(kPaints) / sizeof(kPaints[0]))];
        const Quaternion lying = QuaternionMultiply(QuaternionFromAxisAngle(Vector3{0.0f, 1.0f, 0.0f}, b.heading), lieFlat);
        for (const Piece& piece : hull_) {
            GlyphInstance g;
            const Vector3 w = toWorld(piece.p);
            g.x = w.x;
            g.y = w.y;
            g.z = w.z;
            g.size = piece.size;
            setRot(g, piece.lying ? lying : QuaternionIdentity());
            const Color c = piece.paint && paint.a > 0 ? mixed(piece.color, paint, 0.75f) : piece.color;
            g.r = c.r;
            g.g = c.g;
            g.b = c.b;
            g.a = 0;
            g.glyph = static_cast<float>(piece.glyph);
            instances_.push_back(g);
        }
        // Rames.
        const Color oarColor = Color{140, 112, 76, 255};
        const float lockZ = kSeatZ - 0.3f;
        const float lockX = halfWidth(lockZ / (0.5f * L));
        const bool rowing = static_cast<int>(bi) == rowed && b.effort + std::fabs(b.turning) > 0.02f;
        auto addGlyph = [&](Vector3 local, float size, Quaternion q, Color c, int glyph) {
            GlyphInstance g;
            const Vector3 w = toWorld(local);
            g.x = w.x;
            g.y = w.y;
            g.z = w.z;
            g.size = size;
            setRot(g, q);
            g.r = c.r;
            g.g = c.g;
            g.b = c.b;
            g.a = 0;
            g.glyph = static_cast<float>(glyph);
            instances_.push_back(g);
        };
        if (!rowing) {
            // Rangées dans la barque, le long des flancs, posées sur les bancs.
            const Quaternion along = QuaternionMultiply(QuaternionFromAxisAngle(Vector3{0.0f, 1.0f, 0.0f}, b.heading + PI / 2.0f), lieFlat);
            for (float side : {-0.28f, 0.28f}) {
                for (float lz = -1.1f; lz <= 1.1f; lz += 0.14f) addGlyph({side, 0.27f, lz}, 0.2f, along, oarColor, oarRest_);
            }
            continue;
        }
        // Coup de rame : en tirant (pale dans l'eau), la pale va de l'avant
        // vers l'arrière ; au retour, elle revient levée.
        const float t = b.strokePhase - std::floor(b.strokePhase);
        const bool drive = t < 0.55f;
        const float u = drive ? t / 0.55f : (t - 0.55f) / 0.45f;
        const float sweep = (drive ? 40.0f - 75.0f * u : -35.0f + 75.0f * u) * DEG2RAD;
        const float bladeY = drive ? -0.04f : 0.22f + 0.08f * std::sin(u * PI);
        for (float side : {-1.0f, 1.0f}) {
            const Vector3 pivot{side * lockX, 0.42f, lockZ};
            const Vector3 out{side * std::cos(sweep), 0.0f, std::sin(sweep)};
            const Vector3 handle{pivot.x - out.x * 0.55f, 0.5f, pivot.z - out.z * 0.55f};
            const Vector3 tip{pivot.x + out.x * 1.75f, bladeY, pivot.z + out.z * 1.75f};
            // Symbole du manche selon sa direction à l'écran (haut = k y - z).
            const Vector3 a = toWorld(handle), c = toWorld(tip);
            float ang = std::atan2(k * (c.y - a.y) - (c.z - a.z), c.x - a.x);
            if (ang < 0.0f) ang += PI;
            const int sector = ang < PI / 8.0f || ang >= 7.0f * PI / 8.0f ? 2 : ang < 3.0f * PI / 8.0f ? 1 : ang < 5.0f * PI / 8.0f ? 0 : 3;
            const int steps = 18;
            for (int i = 0; i <= steps; ++i) {
                const float s = static_cast<float>(i) / static_cast<float>(steps);
                const Vector3 p = Vector3Lerp(handle, tip, s);
                const bool isBlade = s > 0.82f;
                addGlyph(p, isBlade ? 0.24f : 0.2f, QuaternionIdentity(), isBlade ? scaled(oarColor, 0.8f) : oarColor,
                         isBlade ? blade_ : line_[sector]);
            }
        }
    }
    batch_.upload(instances_);
}

void BoatRenderer::draw(const GlyphRenderer& renderer, const GlyphAtlas& atlas, float time) const {
    if (batch_.count() > 0) renderer.draw(batch_, atlas, time);
}

}  // namespace render
