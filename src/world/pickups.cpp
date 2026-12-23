#include "world/pickups.h"

#include "world/island.h"
#include "world/noise.h"
#include "world/rivers.h"

#include <algorithm>
#include <cmath>

namespace world {

void Pickups::placeHerbs(const Island& island, float perKm2, const std::string& herbItem) {
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [](const Pickup& p) { return p.kind == Pickup::Kind::Herb; }),
                   pickups_.end());
    if (!island.hasMap() || perKm2 <= 0.0f || herbItem.empty()) return;
    constexpr float kCell = 60.0f;
    const Bounds b = island.bounds();
    // Chance par case : perKm2 x surface ; la plupart des cases n'ont pas de
    // rive, la densité réelle se règle donc à l'œil.
    const float chance = std::clamp(perKm2 * kCell * kCell / 1.0e6f, 0.0f, 1.0f);
    const RiverNetwork* rivers = island.rivers();
    for (float cz = b.z0; cz < b.z1; cz += kCell) {
        for (float cx = b.x0; cx < b.x1; cx += kCell) {
            const std::uint32_t h = hash32(static_cast<std::uint32_t>(std::lround(cx)) * 2654435761U ^
                                           static_cast<std::uint32_t>(std::lround(cz)) * 40503U ^ 0x4e8b1U);
            if (unitFloat(h) >= chance) continue;
            for (std::uint32_t attempt = 0; attempt < 8; ++attempt) {
                const float x = cx + unitFloat(hash32(h + 1U + 5U * attempt)) * kCell;
                const float z = cz + unitFloat(hash32(h + 2U + 5U * attempt)) * kCell;
                const float c = island.coastDistance(x, z);
                if (c < -3.5f || c > -0.6f || island.pathAt(x, z) > 0.1f) continue;
                // Berge d'une rivière ou d'un lac (pas de la mer).
                bool river = false;
                if (rivers != nullptr) {
                    RiverHit hit;
                    river = rivers->query(x, z, 4.0f, hit) && hit.signedDistance > -3.6f;
                }
                if (!river && island.waterBodyAt(x, z) <= 0) continue;
                Pickup p;
                p.kind = Pickup::Kind::Herb;
                p.x = x;
                p.z = z;
                p.items.emplace_back(herbItem, 1 + static_cast<int>(unitFloat(hash32(h + 3U)) * 2.0f));   // 1 ou 2 brins
                p.seed = hash32(h + 4U);
                pickups_.push_back(std::move(p));
                break;
            }
        }
    }
}

void Pickups::clearLoot() {
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [](const Pickup& p) { return p.kind == Pickup::Kind::Loot; }),
                   pickups_.end());
}

void Pickups::addLoot(float x, float z, int gold, std::vector<std::pair<std::string, int>> items, float time, float life) {
    if (gold <= 0 && items.empty()) return;   // rien à laisser
    Pickup p;
    p.kind = Pickup::Kind::Loot;
    p.x = x;
    p.z = z;
    p.gold = gold;
    p.items = std::move(items);
    p.until = time + life;
    p.seed = hash32(static_cast<std::uint32_t>(std::lround(x * 31.0f)) ^ static_cast<std::uint32_t>(std::lround(z * 17.0f)) ^
                    static_cast<std::uint32_t>(time * 1000.0f));
    pickups_.push_back(std::move(p));
}

void Pickups::removeLoot(const std::string& item) {
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [&](const Pickup& p) { return p.kind == Pickup::Kind::Loot && p.holds(item); }),
                   pickups_.end());
}

void Pickups::clearChests() {
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [](const Pickup& p) { return p.kind == Pickup::Kind::Chest; }),
                   pickups_.end());
}

void Pickups::removeChest(std::uint32_t id) {
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [id](const Pickup& p) { return p.kind == Pickup::Kind::Chest && p.id == id; }),
                   pickups_.end());
}

void Pickups::addChest(float x, float z, int gold, std::vector<std::pair<std::string, int>> items, std::uint32_t id) {
    Pickup p;
    p.kind = Pickup::Kind::Chest;
    p.x = x;
    p.z = z;
    p.gold = gold;
    p.items = std::move(items);
    p.id = id;
    p.seed = hash32(id ^ 0xc0ffe7U);
    p.taken = gold <= 0 && p.items.empty();
    pickups_.push_back(std::move(p));
}

void Pickups::regrowLater(std::uint32_t seed, float time, float left) {
    for (Pickup& p : pickups_) {
        if (p.kind != Pickup::Kind::Herb || p.seed != seed) continue;
        p.taken = true;
        p.until = time + std::max(left, 0.0f);
        return;
    }
}

void Pickups::restoreChest(std::uint32_t id, int gold, std::vector<std::pair<std::string, int>> items) {
    for (Pickup& p : pickups_) {
        if (p.kind != Pickup::Kind::Chest || p.id != id) continue;
        p.opened = true;
        p.gold = std::max(gold, 0);
        p.items = std::move(items);
        p.taken = p.gold <= 0 && p.items.empty();
        return;
    }
}

void Pickups::update(float time) {
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(),
                                  [&](const Pickup& p) { return p.kind == Pickup::Kind::Loot && time >= p.until; }),
                   pickups_.end());
    for (Pickup& p : pickups_) {
        if (p.kind == Pickup::Kind::Herb && p.taken && time >= p.until) p.taken = false;   // a repoussé
    }
}

int Pickups::nearest(float x, float z, float reach) const {
    int best = -1;
    float bestDistance = reach;
    for (size_t i = 0; i < pickups_.size(); ++i) {
        const Pickup& p = pickups_[i];
        if (p.taken) continue;
        const float d = std::hypot(p.x - x, p.z - z);
        if (d < bestDistance) {
            bestDistance = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

void Pickups::taken(int index, float time) {
    if (index < 0 || static_cast<size_t>(index) >= pickups_.size()) return;
    Pickup& p = pickups_[static_cast<size_t>(index)];
    if (p.kind == Pickup::Kind::Herb) {
        p.taken = true;
        p.until = time + kRegrowTime;
        return;
    }
    if (p.kind == Pickup::Kind::Chest) {
        p.opened = true;
        p.taken = p.gold <= 0 && p.items.empty();   // vidé : il reste là, ouvert
        return;
    }
    if (p.gold <= 0 && p.items.empty()) pickups_.erase(pickups_.begin() + index);   // sac vidé
}

}  // namespace world
