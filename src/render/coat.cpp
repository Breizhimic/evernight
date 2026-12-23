#include "render/coat.h"

#include "world/noise.h"

#include <algorithm>

namespace render {

const Coat* pickCoat(const std::vector<Coat>& coats, std::uint32_t seed, int biome) {
    const auto lives = [biome](const Coat& c) { return biome < 0 || c.biomes.empty() || std::find(c.biomes.begin(), c.biomes.end(), biome) != c.biomes.end(); };
    float total = 0.0f;
    for (const Coat& c : coats) total += lives(c) ? c.share : 0.0f;
    float roll = world::unitFloat(world::hash32(seed + 61U)) * total;
    const Coat* last = nullptr;
    for (const Coat& c : coats) {
        if (!lives(c) || c.share <= 0.0f) continue;
        last = &c;
        if ((roll -= c.share) < 0.0f) break;
    }
    return last;
}

Dyes folkDyes(const FolkStyle& style, FolkLook look, std::uint32_t seed, bool clothes, std::uint32_t town) {
    Dyes dyes{};
    const auto dye = [&dyes](std::initializer_list<int> cells, const std::vector<Color>& colors, std::uint32_t draw, float contrast) {
        if (colors.empty()) return;
        const Color c = colors[world::hash32(draw) % colors.size()];
        for (int cell : cells) {
            dyes[static_cast<size_t>(cell)] = Vector4{static_cast<float>(c.r) / 255.0f, static_cast<float>(c.g) / 255.0f, static_cast<float>(c.b) / 255.0f, contrast};
        }
    };
    dye({0}, style.skins, seed + 41U, 0.3f);
    if (look == FolkLook::Mage) dye({23}, style.skins, seed + 41U, 0.3f);   // ses mains
    dye({1}, style.hairs, seed + 42U, 1.0f);
    if (look == FolkLook::Knight) {
        dye({8}, style.capes, town, 1.0f);
        return dyes;
    }
    if (!clothes) return dyes;
    dye({19}, style.trousers, seed + 43U, 1.0f);
    switch (look) {
        case FolkLook::Barbarian: dye({7}, style.furs, seed + 44U, 1.0f); break;
        case FolkLook::Ranger:
            dye({8}, style.cloths, seed + 45U, 1.0f);
            dye({5, 6}, style.shirts, seed + 46U, 1.0f);
            break;
        case FolkLook::Mage:
            dye({8, 9}, style.cloths, seed + 45U, 1.0f);
            dye({10}, style.cloths, seed + 47U, 1.0f);
            break;
        default:   // voleurs : tunique et cape
            dye({8}, style.cloths, seed + 45U, 1.0f);
            dye({9}, style.cloths, seed + 47U, 1.0f);
            break;
    }
    return dyes;
}

}  // namespace render
