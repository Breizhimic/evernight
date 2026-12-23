#include "world/prop_grid.h"

#include <mutex>

namespace world {

namespace {
constexpr size_t kMaxCachedCells = 200000;   // ~ 13 km² visités : au-delà, on repart de zéro
}  // namespace

void PropGrid::build(const Island& island, const PropSettings& settings, float spawnX, float spawnZ) {
    std::unique_lock lock(mutex_);
    placement_ = std::make_unique<PropPlacement>(island, settings, spawnX, spawnZ);
    cache_.clear();
}

std::shared_ptr<const std::vector<Prop>> PropGrid::cellProps(int cx, int cz) const {
    const std::uint64_t k = key(cx, cz);
    {
        std::shared_lock lock(mutex_);
        const auto it = cache_.find(k);
        if (it != cache_.end()) return it->second;
    }
    // Calcul hors verrou (deux fils peuvent calculer la même case : même
    // résultat, le second est simplement jeté).
    auto props = std::make_shared<std::vector<Prop>>();
    placement_->cellProps(cx, cz, *props);
    std::unique_lock lock(mutex_);
    if (cache_.size() >= kMaxCachedCells) cache_.clear();
    return cache_.emplace(k, std::move(props)).first->second;
}

bool PropGrid::inside(float x, float z) const {
    bool hit = false;
    forEachNear(x, z, 0.0f, [&](const Prop& p) {
        const float dx = x - p.x, dz = z - p.z;
        const float r = p.kind == PropKind::Tree ? p.trunk : p.radius;
        if (dx * dx + dz * dz < r * r) hit = true;
    });
    return hit;
}

const std::vector<Prop>& PropGrid::landmarks() const {
    static const std::vector<Prop> kNone;
    return placement_ ? placement_->landmarks() : kNone;
}

const std::vector<PropPlacement::NamedBuilding>& PropGrid::named() const {
    static const std::vector<PropPlacement::NamedBuilding> kNone;
    return placement_ ? placement_->named() : kNone;
}

const std::vector<Prop>& PropGrid::workshops() const {
    static const std::vector<Prop> kNone;
    return placement_ ? placement_->workshops() : kNone;
}

const std::vector<LightPoint>& PropGrid::lights() const {
    static const std::vector<LightPoint> kNone;
    return placement_ ? placement_->lights() : kNone;
}

int PropGrid::cachedCells() const {
    std::shared_lock lock(mutex_);
    return static_cast<int>(cache_.size());
}

}  // namespace world
