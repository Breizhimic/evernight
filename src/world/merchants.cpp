#include "world/merchants.h"

#include "world/island.h"
#include "world/noise.h"
#include "world/prop_grid.h"
#include "world/villagers.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

// Terre (île, continent) de chaque point : remplissage d'une grille de
// `cell` m que la mer et les lacs arrêtent (pas les rivières). Même numéro :
// on va de l'un à l'autre à pied. label : le numéro de chaque case.
std::vector<int> landmasses(const Island& island, const std::vector<std::pair<float, float>>& points, float cell, std::vector<int>& label) {
    const Bounds b = island.bounds();
    const int w = static_cast<int>(std::ceil((b.x1 - b.x0) / cell)), h = static_cast<int>(std::ceil((b.z1 - b.z0) / cell));
    label.assign(static_cast<size_t>(w) * static_cast<size_t>(h), -1);   // -1 : pas vu, -2 : eau
    std::vector<int> out(points.size(), -1), stack;
    int next = 0;
    for (size_t k = 0; k < points.size(); ++k) {
        // Le point est sur la rive : on part de la case la plus à l'intérieur
        // des terres autour de lui (la sienne peut avoir son centre dans l'eau).
        const int i0 = std::clamp(static_cast<int>((points[k].first - b.x0) / cell), 0, w - 1);
        const int j0 = std::clamp(static_cast<int>((points[k].second - b.z0) / cell), 0, h - 1);
        int start = j0 * w + i0;
        float inland = 1e9f;
        for (int j = std::max(j0 - 1, 0); j <= std::min(j0 + 1, h - 1); ++j) {
            for (int i = std::max(i0 - 1, 0); i <= std::min(i0 + 1, w - 1); ++i) {
                const float d = island.seaCoastDistance(b.x0 + (static_cast<float>(i) + 0.5f) * cell, b.z0 + (static_cast<float>(j) + 0.5f) * cell);
                if (d < inland) {
                    inland = d;
                    start = j * w + i;
                }
            }
        }
        if (label[static_cast<size_t>(start)] >= 0) {
            out[k] = label[static_cast<size_t>(start)];
            continue;
        }
        label[static_cast<size_t>(start)] = next;
        stack.push_back(start);
        while (!stack.empty()) {
            const int c = stack.back();
            stack.pop_back();
            const int ci = c % w, cj = c / w;
            const int around[4][2] = {{ci - 1, cj}, {ci + 1, cj}, {ci, cj - 1}, {ci, cj + 1}};
            for (const auto& [i, j] : around) {
                if (i < 0 || j < 0 || i >= w || j >= h) continue;
                int& l = label[static_cast<size_t>(j * w + i)];
                if (l != -1) continue;
                const float x = b.x0 + (static_cast<float>(i) + 0.5f) * cell, z = b.z0 + (static_cast<float>(j) + 0.5f) * cell;
                l = island.seaCoastDistance(x, z) < 0.0f ? next : -2;
                if (l == next) stack.push_back(j * w + i);
            }
        }
        out[k] = next++;
    }
    return out;
}

}  // namespace

void Merchants::place(const Island& island, const PropGrid* props, const std::vector<Place>& places) {
    merchants_.clear();
    lands_.clear();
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
                found = clearSpot(island, props, x, z, 0.6f);
            }
        }
        if (!found) continue;
        Merchant m;
        m.place = p.name;
        m.x = x;
        m.z = z;
        m.heading = 0.0f;   // vers le sud : face à la caméra
        m.seed = hash32(static_cast<std::uint32_t>(std::lround(p.originX * 7.0f)) ^ static_cast<std::uint32_t>(std::lround(p.originZ * 13.0f)) * 2654435761U);
        // Une maison de marchands a le même point d'Azgaar que sa ville : sans
        // graine à elle, son stock et ses quêtes se mêlaient à ceux du marchand.
        for (const Merchant& other : merchants_) {
            if (other.seed != m.seed) continue;
            m.seed = hash32(m.seed);
            break;
        }
        merchants_.push_back(std::move(m));
    }
    // Passeurs : au bout de chaque quai sur la mer (pas les pontons de
    // rivière ni de lac), sur la rive derrière le quai, sinon à côté.
    const size_t firstFerry = merchants_.size();
    std::vector<std::pair<float, float>> docks;
    for (const Bridge& b : island.bridges()) {
        if (!b.pier || island.seaCoastDistance(b.bx, b.bz) <= 0.0f || island.waterBodyAt(b.bx, b.bz) != 0) continue;
        const Place* town = nullptr;
        for (const Place& p : places) {
            if (p.port && std::hypot(p.x - b.ax, p.z - b.az) < p.radius + 80.0f &&
                (town == nullptr || std::hypot(p.x - b.ax, p.z - b.az) < std::hypot(town->x - b.ax, town->z - b.az))) {
                town = &p;
            }
        }
        if (town == nullptr) continue;
        const float len = std::max(b.length(), 0.1f), dx = (b.bx - b.ax) / len, dz = (b.bz - b.az) / len;
        // De plus en plus loin de l'eau : derrière le quai, puis de chaque côté.
        float x = 0.0f, z = 0.0f;
        bool found = false;
        for (float back = 1.5f; back <= 6.0f && !found; back += 1.5f) {
            for (const float side : {0.0f, 2.0f, -2.0f}) {
                x = b.ax - dx * back + dz * side;
                z = b.az - dz * back - dx * side;
                if ((found = clearSpot(island, props, x, z, 0.6f))) break;
            }
        }
        if (!found) continue;
        Merchant m;
        m.place = town->name;
        m.kind = "ferry";
        m.x = x;
        m.z = z;
        m.heading = std::atan2(-dx, -dz);   // dos à l'eau, face à qui arrive
        m.seed = hash32(static_cast<std::uint32_t>(std::lround(b.bx * 7.0f)) * 2246822519U ^
                        static_cast<std::uint32_t>(std::lround(b.bz * 13.0f)) * 3266489917U ^ 0xFE77U);
        docks.emplace_back(m.x, m.z);
        merchants_.push_back(std::move(m));
    }
    const std::vector<int> land = landmasses(island, docks, kLandCell, lands_);
    landX0_ = island.bounds().x0;
    landZ0_ = island.bounds().z0;
    landW_ = static_cast<int>(std::ceil((island.bounds().x1 - landX0_) / kLandCell));
    for (size_t k = 0; k < land.size(); ++k) merchants_[firstFerry + k].land = land[k];
    if (props == nullptr) return;
    // Marchands de métier : à leur bâtiment, dans la ville qui le contient.
    for (const Prop& w : props->workshops()) {
        const float x0 = w.x - w.halfX, z1 = w.z + w.halfZ;
        float spots[2][2];   // place voulue, puis l'autre côté
        switch (w.trade) {
            case Trade::Forge:   // à côté de l'enclume
                spots[0][0] = x0 + forgeBayOffset(w) + 0.8f, spots[0][1] = z1 + 1.1f;
                spots[1][0] = x0 + forgeBayOffset(w) - 0.8f, spots[1][1] = z1 + 1.1f;
                break;
            case Trade::Inn:
            case Trade::Chapel:   // devant la porte
                spots[0][0] = x0 + doorOffset(w), spots[0][1] = z1 + 1.2f;
                spots[1][0] = x0 + doorOffset(w), spots[1][1] = z1 + 1.9f;
                break;
            case Trade::Stall:   // au bout de l'étal
                spots[0][0] = w.x + w.halfX + 0.7f, spots[0][1] = w.z + 0.2f;
                spots[1][0] = w.x - w.halfX - 0.7f, spots[1][1] = w.z + 0.2f;
                break;
            default:
                continue;
        }
        const Place* town = nullptr;
        for (const Place& p : places) {
            if (p.tier >= 0 && std::hypot(p.x - w.x, p.z - w.z) < p.radius + 5.0f &&
                (town == nullptr || std::hypot(p.x - w.x, p.z - w.z) < std::hypot(town->x - w.x, town->z - w.z))) {
                town = &p;
            }
        }
        if (town == nullptr) continue;
        int spot = 0;
        while (spot < 2 && !clearSpot(island, props, spots[spot][0], spots[spot][1], 0.6f)) ++spot;
        if (spot == 2) continue;
        Merchant m;
        m.place = town->name;
        m.trade = w.trade;
        m.x = spots[spot][0];
        m.z = spots[spot][1];
        m.seed = hash32(static_cast<std::uint32_t>(std::lround(w.x * 7.0f)) * 2246822519U ^
                        static_cast<std::uint32_t>(std::lround(w.z * 13.0f)) * 3266489917U ^ static_cast<std::uint32_t>(w.trade));
        merchants_.push_back(std::move(m));
    }
}

int Merchants::landAt(float x, float z) const {
    if (lands_.empty()) return -1;
    const int i0 = static_cast<int>(std::floor((x - landX0_) / kLandCell)), j0 = static_cast<int>(std::floor((z - landZ0_) / kLandCell));
    const int h = static_cast<int>(lands_.size()) / landW_;
    // Sa case, sinon une voisine : sur la rive, le centre de la case peut être dans l'eau.
    constexpr int kAround[9][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (const auto& [di, dj] : kAround) {
        const int i = i0 + di, j = j0 + dj;
        if (i < 0 || j < 0 || i >= landW_ || j >= h) continue;
        if (const int l = lands_[static_cast<size_t>(j * landW_ + i)]; l >= 0) return l;
    }
    return -1;
}

int Merchants::ferryToward(float x, float z, float goalX, float goalZ, int& quay) const {
    const int from = landAt(x, z), to = landAt(goalX, goalZ);
    if (from < 0 || to < 0 || from == to) return -1;
    // Le quai le plus près du but, puis le passeur d'ici le plus commode. À vol
    // d'oiseau ; la traversée (un fondu au noir) compte peu : son prix.
    const auto best = [this](int land, float ax, float az, float bx, float bz) {
        int found = -1;
        float least = 1e9f;
        for (size_t i = 0; i < merchants_.size(); ++i) {
            const Merchant& m = merchants_[i];
            if (m.land != land) continue;
            const float c = std::hypot(m.x - ax, m.z - az) + 0.25f * std::hypot(m.x - bx, m.z - bz);
            if (c < least) {
                least = c;
                found = static_cast<int>(i);
            }
        }
        return found;
    };
    quay = best(to, goalX, goalZ, x, z);
    const Merchant& arrival = merchants_[static_cast<size_t>(quay)];
    return best(from, x, z, arrival.x, arrival.z);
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
