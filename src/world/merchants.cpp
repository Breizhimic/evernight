#include "world/merchants.h"

#include "world/island.h"
#include "world/noise.h"
#include "world/prop_grid.h"

#include <cmath>

namespace world {

namespace {

// Place libre pour un marchand : terre ferme, pente douce, ni maison, ni
// tronc, ni rocher à moins de 0,6 m.
bool freeSpot(const Island& island, const PropGrid* props, float x, float z) {
    if (island.coastDistance(x, z) > -1.0f || island.slopeAt(x, z) > 0.6f * kMaxWalkSlope) return false;
    if (props == nullptr) return true;
    constexpr float kClear = 0.6f;
    bool free = true;
    props->forEachNear(x, z, kClear + 0.5f, [&](const Prop& p) {
        if (!free) return;
        if (p.kind == PropKind::Building) {
            free = std::fabs(x - p.x) >= p.halfX + kClear || std::fabs(z - p.z) >= p.halfZ + kClear;
            return;
        }
        const float r = collisionRadius(p);
        if (r > 0.0f && std::hypot(x - p.x, z - p.z) < r + kClear) free = false;
    });
    return free;
}

}  // namespace

void Merchants::place(const Island& island, const PropGrid* props, const std::vector<Place>& places, int looks) {
    merchants_.clear();
    if (!island.hasMap()) return;
    for (const Place& p : places) {
        if (p.kind != "capital" && p.kind != "city" && p.kind != "merchant-houses") continue;
        // Anneaux de plus en plus larges autour du centre (le centre lui-même
        // est souvent une maison ou un puits), 12 directions par anneau.
        float x = 0.0f, z = 0.0f;
        bool found = false;
        for (float r = 2.0f; r <= 30.0f && !found; r += 1.5f) {
            for (int a = 0; a < 12 && !found; ++a) {
                const float angle = (static_cast<float>(a) + 0.5f * std::fmod(r, 2.0f)) * 0.5236f;
                x = p.x + std::cos(angle) * r;
                z = p.z + std::sin(angle) * r;
                found = freeSpot(island, props, x, z);
            }
        }
        if (!found) continue;
        Merchant m;
        m.place = p.name;
        m.x = x;
        m.z = z;
        m.heading = 0.0f;   // vers le sud : face à la caméra
        m.seed = hash32(static_cast<std::uint32_t>(std::lround(p.x * 7.0f)) ^ static_cast<std::uint32_t>(std::lround(p.z * 13.0f)) * 2654435761U);
        m.look = looks > 0 ? static_cast<int>(m.seed % static_cast<std::uint32_t>(looks)) : 0;
        merchants_.push_back(std::move(m));
    }
}

int Merchants::nearest(float x, float z, float reach) const {
    int best = -1;
    float bestDistance = reach;
    for (size_t i = 0; i < merchants_.size(); ++i) {
        const float d = std::hypot(merchants_[i].x - x, merchants_[i].z - z);
        if (d < bestDistance) {
            bestDistance = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

}  // namespace world
