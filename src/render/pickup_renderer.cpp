#include "render/pickup_renderer.h"

#include "render/glyph_atlas.h"
#include "render/glyph_renderer.h"
#include "world/island.h"
#include "world/noise.h"

#include <algorithm>
#include <cmath>

namespace render {

void PickupRenderer::setup(const GlyphAtlas& atlas) {
    auto idx = [&](int cp) {
        const int i = atlas.indexOf(cp);
        return i >= 0 ? i : std::max(atlas.indexOf('*'), 0);
    };
    herbGlyphs_[0] = idx(0x03C8);   // ψ
    herbGlyphs_[1] = idx(0x2663);   // ♣
    herbGlyphs_[2] = idx('Y');
    block_ = idx(0x2588);           // █
    tie_ = idx('^');
    glint_ = idx(0x2022);           // •
    band_ = idx('|');
    lock_ = idx('o');
}

void PickupRenderer::add(float x, float y, float z, float size, Color c, int glyph, unsigned char flex) {
    // Avance le long du rayon de vue : +t en hauteur, +k t vers le sud (k y - z
    // inchangé), donc plus près en profondeur de k t.
    constexpr float kToCamera = 0.7f;
    GlyphInstance g;
    g.x = x;
    g.y = y + kToCamera;
    g.z = z + k_ * kToCamera;
    g.size = size;
    g.r = c.r;
    g.g = c.g;
    g.b = c.b;
    g.a = flex;   // souplesse au vent (0 : rigide)
    g.glyph = static_cast<float>(glyph);
    instances_.push_back(g);
}

void PickupRenderer::build(const std::vector<world::Pickup>& pickups, const world::Island& island, Rectangle area, float time,
                           int highlight, float heightScale) {
    instances_.clear();
    k_ = heightScale;
    for (size_t i = 0; i < pickups.size(); ++i) {
        const world::Pickup& p = pickups[i];
        if (p.taken && p.kind != world::Pickup::Kind::Chest) continue;   // un coffre vidé reste là, ouvert
        if (p.x < area.x - 2.0f || p.x > area.x + area.width + 2.0f || p.z < area.y - 2.0f || p.z > area.y + area.height + 2.0f) continue;
        const float ground = island.heightAt(p.x, p.z);
        const float lift = static_cast<int>(i) == highlight ? 1.25f : 1.0f;   // éclairci quand on peut le prendre
        if (p.kind == world::Pickup::Kind::Herb) {
            // Touffe : 9 brins vert pâle sur un disque de 0,45 m, plus hauts au
            // milieu, et deux petites fleurs crème au-dessus (on la repère de
            // nuit dans l'herbe sombre).
            for (int k = 0; k < 9; ++k) {
                const std::uint32_t h = world::hash32(p.seed + 977U * static_cast<std::uint32_t>(k + 1));
                const float a = world::unitFloat(h) * 6.283f, r = 0.45f * std::sqrt(world::unitFloat(world::hash32(h)));
                const float size = (0.34f + 0.16f * world::unitFloat(world::hash32(h + 1U))) * (1.0f - 0.3f * r / 0.45f);
                const float tone = (0.85f + 0.3f * world::unitFloat(world::hash32(h + 2U))) * lift;
                const Color c{static_cast<unsigned char>(std::min(255.0f, 150.0f * tone)), static_cast<unsigned char>(std::min(255.0f, 214.0f * tone)),
                              static_cast<unsigned char>(std::min(255.0f, 128.0f * tone)), 255};
                add(p.x + std::cos(a) * r, ground + 0.4f * size, p.z + std::sin(a) * r, size, c, herbGlyphs_[h % 3], 170);
            }
            for (int k = 0; k < 2; ++k) {
                const std::uint32_t h = world::hash32(p.seed + 4099U * static_cast<std::uint32_t>(k + 1));
                const float a = world::unitFloat(h) * 6.283f, r = 0.2f * world::unitFloat(world::hash32(h));
                const Color c{static_cast<unsigned char>(std::min(255.0f, 236.0f * lift)), static_cast<unsigned char>(std::min(255.0f, 226.0f * lift)),
                              static_cast<unsigned char>(std::min(255.0f, 170.0f * lift)), 255};
                add(p.x + std::cos(a) * r, ground + 0.42f + 0.06f * static_cast<float>(k), p.z + std::sin(a) * r, 0.16f, c, glint_, 170);
            }
            continue;
        }
        if (p.kind == world::Pickup::Kind::Chest) {
            buildChest(p, ground, time, lift);
            continue;
        }
        // Sac : deux rangs de toile (3 puis 2), le nœud, un éclat d'or qui
        // scintille. Toile claire, plus gros que nature (0,6 m) : on le voit de
        // nuit au bord de la lumière.
        const Color cloth{static_cast<unsigned char>(std::min(255.0f, 214.0f * lift)), static_cast<unsigned char>(std::min(255.0f, 184.0f * lift)),
                          static_cast<unsigned char>(std::min(255.0f, 132.0f * lift)), 255};
        const Color dark{static_cast<unsigned char>(cloth.r * 0.72f), static_cast<unsigned char>(cloth.g * 0.72f), static_cast<unsigned char>(cloth.b * 0.72f), 255};
        // Blocs serrés (ils se chevauchent) : une masse ronde, pas un damier.
        for (int c = -1; c <= 1; ++c) add(p.x + 0.14f * static_cast<float>(c), ground + 0.12f, p.z, 0.26f, c == 0 ? cloth : dark, block_, 0);
        for (float c : {-0.08f, 0.08f}) add(p.x + c, ground + 0.25f, p.z + 0.01f, 0.24f, cloth, block_, 0);
        add(p.x, ground + 0.36f, p.z + 0.02f, 0.18f, dark, block_, 0);   // col
        add(p.x, ground + 0.47f, p.z + 0.03f, 0.22f, dark, tie_, 0);
        const float sparkle = 0.5f + 0.5f * std::sin(time * 3.0f + world::unitFloat(p.seed) * 6.0f);
        if (p.gold > 0) {
            add(p.x + 0.22f, ground + 0.12f, p.z + 0.05f, 0.2f + 0.06f * sparkle,
                Color{static_cast<unsigned char>(205 + 50 * sparkle), static_cast<unsigned char>(175 + 45 * sparkle), 80, 255}, glint_, 0);
        }
    }
    batch_.upload(instances_);
}

void PickupRenderer::buildChest(const world::Pickup& p, float ground, float time, float lift) {
    // Coffre de camp (1 m de large), face au sud (vers la caméra) : deux rangs
    // de planches, coins et bandes de fer, plaque de serrure. Fermé : le
    // couvercle bombé par-dessus. Ouvert : l'intérieur sombre, le couvercle
    // basculé en arrière (deux rangs qui reculent), et de l'or qui déborde
    // tant qu'il reste quelque chose.
    auto tone = [&](Color c, float m) {
        return Color{static_cast<unsigned char>(std::min(255.0f, c.r * m * lift)), static_cast<unsigned char>(std::min(255.0f, c.g * m * lift)),
                     static_cast<unsigned char>(std::min(255.0f, c.b * m * lift)), 255};
    };
    const Color wood{132, 92, 58, 255};     // chêne sombre
    const Color metal{150, 152, 160, 255};  // fer
    const Color light = tone(wood, 1.0f), dark = tone(wood, 0.76f), lidColor = tone(wood, 0.66f), iron = tone(metal, 1.0f);
    const Color gold = tone(Color{232, 192, 90, 255}, 1.0f);
    const bool opened = p.opened;
    const float front = p.z + 0.18f;
    // Planches : blocs serrés (ils se chevauchent), clairs et sombres en quinconce.
    for (int row = 0; row < 2; ++row) {
        for (int c = 0; c < 5; ++c) {
            const float x = p.x - 0.36f + 0.18f * static_cast<float>(c);
            add(x, ground + 0.14f + 0.18f * static_cast<float>(row), front, 0.33f, (row + c) % 2 == 0 ? light : dark, block_, 0);
        }
    }
    // Fer : deux bandes, quatre coins, la plaque de serrure.
    for (float x : {-0.2f, 0.2f}) add(p.x + x, ground + 0.24f, front + 0.02f, 0.5f, iron, band_, 0);
    for (float x : {-0.42f, 0.42f}) {
        for (float y : {0.04f, 0.36f}) add(p.x + x, ground + y, front + 0.03f, 0.14f, iron, block_, 0);
    }
    // Rangs espacés d'environ 0,16 m à l'écran (haut de l'écran = k y - z,
    // k ~ 0,77) : ils se touchent, pas de jour entre eux.
    if (!opened) {
        for (int c = 0; c < 5; ++c) add(p.x - 0.34f + 0.17f * static_cast<float>(c), ground + 0.39f, p.z + 0.06f, 0.33f, lidColor, block_, 0);
        for (int c = 0; c < 4; ++c) add(p.x - 0.26f + 0.173f * static_cast<float>(c), ground + 0.44f, p.z - 0.06f, 0.3f, dark, block_, 0);   // bombé
        for (float x : {-0.2f, 0.2f}) add(p.x + x, ground + 0.42f, p.z + 0.08f, 0.3f, iron, band_, 0);
        add(p.x, ground + 0.33f, front + 0.04f, 0.2f, iron, block_, 0);   // plaque
        add(p.x, ground + 0.32f, front + 0.06f, 0.15f, gold, lock_, 0);
        return;
    }
    // Ouvert : le fond sombre sur toute la profondeur de la caisse (deux rangs)...
    const Color inside = tone(Color{40, 28, 20, 255}, 1.0f);
    for (int row = 0; row < 2; ++row) {
        for (int c = 0; c < 5; ++c) {
            add(p.x - 0.34f + 0.17f * static_cast<float>(c), ground + 0.27f, p.z - 0.02f - 0.13f * static_cast<float>(row), 0.31f, inside, block_, 0);
        }
    }
    // ... le couvercle basculé en arrière depuis la charnière : deux rangs, le
    // second plus haut et plus en arrière ; sa face intérieure, plus sombre.
    for (int row = 0; row < 2; ++row) {
        for (int c = 0; c < 5; ++c) {
            add(p.x - 0.34f + 0.17f * static_cast<float>(c), ground + 0.45f + 0.12f * static_cast<float>(row),
                p.z - 0.24f - 0.08f * static_cast<float>(row), 0.33f, tone(wood, 0.7f - 0.1f * static_cast<float>(row)), block_, 0);
        }
    }
    for (float x : {-0.2f, 0.2f}) add(p.x + x, ground + 0.51f, p.z - 0.22f, 0.36f, iron, band_, 0);
    add(p.x, ground + 0.33f, front + 0.04f, 0.2f, iron, block_, 0);   // plaque (serrure ouverte)
    // ... et l'or qui déborde, tant qu'il reste quelque chose : pièces (o) et
    // éclats (•) qui scintillent chacun à son rythme.
    if (!p.taken) {
        for (int k = 0; k < 9; ++k) {
            const std::uint32_t h = world::hash32(p.seed + 131U * static_cast<std::uint32_t>(k + 1));
            const float sparkle = 0.5f + 0.5f * std::sin(time * (2.5f + world::unitFloat(h)) + world::unitFloat(world::hash32(h)) * 6.28f);
            const float x = p.x - 0.32f + 0.64f * world::unitFloat(world::hash32(h + 1U));
            const float back = 0.18f * world::unitFloat(world::hash32(h + 2U));
            const Color c{static_cast<unsigned char>(std::min(255.0f, (225.0f + 30.0f * sparkle) * lift)),
                          static_cast<unsigned char>(std::min(255.0f, (185.0f + 50.0f * sparkle) * lift)),
                          static_cast<unsigned char>(std::min(255.0f, (70.0f + 90.0f * sparkle) * lift)), 255};
            add(x, ground + 0.33f + 0.05f * static_cast<float>(k % 2), p.z + 0.02f - back, (k % 3 == 0 ? 0.22f : 0.17f) + 0.05f * sparkle, c,
                k % 3 == 0 ? lock_ : glint_, 0);
        }
    }
}

void PickupRenderer::draw(const GlyphRenderer& renderer, const GlyphAtlas& atlas, float time) const {
    if (batch_.count() > 0) renderer.draw(batch_, atlas, time);
}

}  // namespace render
