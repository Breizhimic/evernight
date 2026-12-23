#include "world/exploration.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace world {

void Exploration::init(const Bounds& bounds) {
    bounds_ = bounds;
    w_ = std::max(1, static_cast<int>(std::ceil((bounds.x1 - bounds.x0) / kCell)));
    h_ = std::max(1, static_cast<int>(std::ceil((bounds.z1 - bounds.z0) / kCell)));
    cells_.assign(static_cast<size_t>(w_) * h_, 0);
    dirty_ = true;
    lastX_ = lastZ_ = 1e9f;
}

void Exploration::reveal(float x, float z, float radius) {
    if (cells_.empty()) return;
    // Rien de neuf tant qu'on n'a pas bougé d'une demi-case.
    if (std::hypot(x - lastX_, z - lastZ_) < 0.5f * kCell) return;
    lastX_ = x;
    lastZ_ = z;
    const int i0 = std::max(0, static_cast<int>((x - radius - bounds_.x0) / kCell));
    const int i1 = std::min(w_ - 1, static_cast<int>((x + radius - bounds_.x0) / kCell));
    const int j0 = std::max(0, static_cast<int>((z - radius - bounds_.z0) / kCell));
    const int j1 = std::min(h_ - 1, static_cast<int>((z + radius - bounds_.z0) / kCell));
    for (int j = j0; j <= j1; ++j) {
        for (int i = i0; i <= i1; ++i) {
            const float cx = bounds_.x0 + (static_cast<float>(i) + 0.5f) * kCell;
            const float cz = bounds_.z0 + (static_cast<float>(j) + 0.5f) * kCell;
            // Plein jusqu'à 70 % du rayon, puis bord progressif.
            const float t = std::clamp((std::hypot(cx - x, cz - z) - 0.7f * radius) / (0.3f * radius), 0.0f, 1.0f);
            const auto v = static_cast<std::uint8_t>(std::lround(255.0f * (1.0f - t * t * (3.0f - 2.0f * t))));
            std::uint8_t& cell = cells_[static_cast<size_t>(j) * w_ + i];
            if (v > cell) {
                cell = v;
                dirty_ = true;
            }
        }
    }
}

void Exploration::revealAll() {
    std::fill(cells_.begin(), cells_.end(), static_cast<std::uint8_t>(255));
    dirty_ = true;
}

float Exploration::valueAt(float x, float z) const {
    if (cells_.empty()) return 0.0f;
    const int i = static_cast<int>(std::floor((x - bounds_.x0) / kCell));
    const int j = static_cast<int>(std::floor((z - bounds_.z0) / kCell));
    if (i < 0 || j < 0 || i >= w_ || j >= h_) return 0.0f;
    return cells_[static_cast<size_t>(j) * w_ + i] / 255.0f;
}

// Fichier : "GEXP", uint32 version (2), uint32 largeur, hauteur, float32 x, z
// du coin nord-ouest (m ; absents en version 1 : même coin que la carte),
// puis les cases. Si la grille de la carte a changé de taille (carte
// réimportée, bord prolongé), la partie commune est reprise.
bool Exploration::load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    char magic[4] = {};
    std::uint32_t version = 0, w = 0, h = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&version), 4);
    in.read(reinterpret_cast<char*>(&w), 4);
    in.read(reinterpret_cast<char*>(&h), 4);
    if (!in || std::memcmp(magic, "GEXP", 4) != 0 || (version != 1 && version != 2) || w == 0 || h == 0 || w > 20000 || h > 20000) return false;
    float x0 = bounds_.x0, z0 = bounds_.z0;
    if (version == 2) {
        in.read(reinterpret_cast<char*>(&x0), 4);
        in.read(reinterpret_cast<char*>(&z0), 4);
    }
    std::vector<std::uint8_t> saved(static_cast<size_t>(w) * h);
    in.read(reinterpret_cast<char*>(saved.data()), static_cast<std::streamsize>(saved.size()));
    if (!in) return false;
    // Décalage (en cases) de l'ancienne grille dans la nouvelle.
    const int di = static_cast<int>(std::lround((x0 - bounds_.x0) / kCell));
    const int dj = static_cast<int>(std::lround((z0 - bounds_.z0) / kCell));
    for (int j = 0; j < static_cast<int>(h); ++j) {
        const int nj = j + dj;
        if (nj < 0 || nj >= h_) continue;
        for (int i = 0; i < static_cast<int>(w); ++i) {
            const int ni = i + di;
            if (ni < 0 || ni >= w_) continue;
            cells_[static_cast<size_t>(nj) * w_ + ni] = saved[static_cast<size_t>(j) * w + i];
        }
    }
    dirty_ = true;
    return true;
}

bool Exploration::save(const std::string& path) const {
    if (cells_.empty()) return false;
    std::error_code ignored;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ignored);
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    const std::uint32_t version = 2, w = static_cast<std::uint32_t>(w_), h = static_cast<std::uint32_t>(h_);
    out.write("GEXP", 4);
    out.write(reinterpret_cast<const char*>(&version), 4);
    out.write(reinterpret_cast<const char*>(&w), 4);
    out.write(reinterpret_cast<const char*>(&h), 4);
    out.write(reinterpret_cast<const char*>(&bounds_.x0), 4);
    out.write(reinterpret_cast<const char*>(&bounds_.z0), 4);
    out.write(reinterpret_cast<const char*>(cells_.data()), static_cast<std::streamsize>(cells_.size()));
    out.close();
    return static_cast<bool>(out);
}

}  // namespace world
