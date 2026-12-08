#pragma once

#include "world/island.h"

#include <cstdint>
#include <string>
#include <vector>

namespace world {

// Zones explorées de la carte (brouillard de la carte du jeu) : grille de
// cases de 16 m, chaque case de 0 (jamais vue) à 255 (vue). Le joueur
// découvre un disque autour de lui en marchant ; le bord du disque est
// progressif (la carte s'y estompe en douceur). Sauvegardée sur disque.
class Exploration {
public:
    static constexpr float kCell = 16.0f;   // m

    void init(const Bounds& bounds);
    bool empty() const { return cells_.empty(); }

    // Découvre un disque de rayon `radius` (m) autour de (x, z).
    void reveal(float x, float z, float radius);
    void revealAll();
    float valueAt(float x, float z) const;   // 0..1

    bool load(const std::string& path);   // false : fichier absent ou d'une autre carte
    bool save(const std::string& path) const;

    // Pour la texture de la carte : cases (lignes du nord au sud).
    int width() const { return w_; }
    int height() const { return h_; }
    const std::uint8_t* data() const { return cells_.data(); }
    Bounds bounds() const { return bounds_; }
    // Changée depuis le dernier appel à clearDirty (texture à renvoyer).
    bool dirty() const { return dirty_; }
    void clearDirty() { dirty_ = false; }

private:
    Bounds bounds_;
    int w_ = 0, h_ = 0;
    std::vector<std::uint8_t> cells_;
    bool dirty_ = false;
    float lastX_ = 1e9f, lastZ_ = 1e9f;   // dernier point révélé (on ne refait pas tout à chaque image)
};

}  // namespace world
