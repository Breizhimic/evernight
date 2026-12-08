#include "render/terrain_map.h"

#include "world/island.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

namespace render {

TerrainMap::~TerrainMap() { unload(); }

void TerrainMap::unload() {
    if (texture_.id != 0) UnloadTexture(texture_);
    texture_ = Texture2D{};
    rect_ = Vector4{};
}

void TerrainMap::build(const world::Island& island) {
    unload();
    const world::Bounds b = island.terrainBounds();
    if (b.empty()) return;
    // ~10 cm par texel (colline de test), au plus 4096 texels de côté (carte :
    // ~6 m). Le bord de la texture est hors du relief : lu au-delà, il redonne 0.
    const float w = b.x1 - b.x0, d = b.z1 - b.z0;
    const float texel = std::max(0.1f, std::max(w, d) / 4096.0f);
    const int nx = std::clamp(static_cast<int>(std::ceil(w / texel)), 2, 4096);
    const int nz = std::clamp(static_cast<int>(std::ceil(d / texel)), 2, 4096);
    std::vector<float> heights(static_cast<size_t>(nx) * nz);
    // Plusieurs millions de hauteurs pour une carte : calcul réparti sur les
    // cœurs du processeur (lignes entrelacées).
    const int threads = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, 16);
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&, t] {
            for (int j = t; j < nz; j += threads) {
                const float z = b.z0 + (static_cast<float>(j) + 0.5f) / static_cast<float>(nz) * d;
                for (int i = 0; i < nx; ++i) {
                    const float x = b.x0 + (static_cast<float>(i) + 0.5f) / static_cast<float>(nx) * w;
                    heights[static_cast<size_t>(j) * nx + i] = island.heightAt(x, z);
                }
            }
        });
    }
    for (std::thread& th : pool) th.join();
    texture_.id = rlLoadTexture(heights.data(), nx, nz, PIXELFORMAT_UNCOMPRESSED_R32, 1);
    texture_.width = nx;
    texture_.height = nz;
    texture_.mipmaps = 1;
    texture_.format = PIXELFORMAT_UNCOMPRESSED_R32;
    SetTextureFilter(texture_, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(texture_, TEXTURE_WRAP_CLAMP);
    rect_ = Vector4{b.x0, b.z0, w, d};
}

}  // namespace render
