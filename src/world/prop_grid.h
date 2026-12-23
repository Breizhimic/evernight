#pragma once

#include "world/props.h"

#include <cmath>
#include <cstdint>
#include <memory>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace world {

// Grille spatiale des objets : le monde est découpé en cases carrées de 8 m.
// Le contenu d'une case est calculé à la demande (PropPlacement), la première
// fois qu'on la consulte, puis gardé en mémoire. Pour trouver les objets
// proches d'un point, on ne regarde que quelques cases : ni le coût ni le
// temps de chargement ne dépendent de la taille de la carte.
//
// Peut être consultée par plusieurs fils en même temps (génération des zones
// de sol en arrière-plan).
class PropGrid {
public:
    void build(const Island& island, const PropSettings& settings, float spawnX, float spawnZ);

    // Appelle f(prop) pour chaque objet dont l'emprise peut toucher le disque
    // (x, z, radius). Peut renvoyer quelques objets un peu plus loin : à
    // l'appelant de faire le test exact.
    template <class F>
    void forEachNear(float x, float z, float radius, F&& f) const {
        if (!placement_) return;
        const float reach = radius + placement_->maxRadius();
        const int x0 = cellOf(x - reach), x1 = cellOf(x + reach);
        const int z0 = cellOf(z - reach), z1 = cellOf(z + reach);
        for (int cz = z0; cz <= z1; ++cz) {
            for (int cx = x0; cx <= x1; ++cx) {
                const std::shared_ptr<const std::vector<Prop>> cell = cellProps(cx, cz);
                for (const Prop& p : *cell) f(p);
            }
        }
    }

    // Vrai si (x, z) est dans l'emprise d'un objet (arbres : leur tronc).
    bool inside(float x, float z) const;

    const std::vector<Prop>& landmarks() const;   // ruine (colonnes, brasier)
    const std::vector<LightPoint>& lights() const;   // fenêtres, lanternes
    const std::vector<PropPlacement::NamedBuilding>& named() const;   // bâtiments des lieux d'Azgaar
    const std::vector<Prop>& workshops() const;   // bâtiments de métier des villes
    std::vector<Prop> structures() const { return placement_ ? placement_->structures() : std::vector<Prop>{}; }
    float forestAt(float x, float z) const { return placement_ ? placement_->forestAt(x, z) : 0.0f; }
    int cachedCells() const;

private:
    static int cellOf(float v) { return static_cast<int>(std::floor(v / PropPlacement::kCellSize)); }
    static std::uint64_t key(int cx, int cz) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) | static_cast<std::uint32_t>(cz);
    }
    std::shared_ptr<const std::vector<Prop>> cellProps(int cx, int cz) const;

    std::unique_ptr<PropPlacement> placement_;
    mutable std::shared_mutex mutex_;
    mutable std::unordered_map<std::uint64_t, std::shared_ptr<const std::vector<Prop>>> cache_;
};

}  // namespace world
