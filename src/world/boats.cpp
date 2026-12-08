#include "world/boats.h"

#include "world/island.h"
#include "world/noise.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace world {

namespace {

constexpr float kPi = 3.14159265f;

float angleDelta(float from, float to) {
    float d = std::fmod(to - from + kPi, 2.0f * kPi);
    if (d < 0.0f) d += 2.0f * kPi;
    return d - kPi;
}

float smoothFactor(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }

// Gradient de la distance à la côte (vers le large), normé ; false si plat.
bool coastGradient(const Island& island, float x, float z, float& gx, float& gz) {
    gx = island.coastDistance(x + 0.5f, z) - island.coastDistance(x - 0.5f, z);
    gz = island.coastDistance(x, z + 0.5f) - island.coastDistance(x, z - 0.5f);
    const float len = std::hypot(gx, gz);
    if (len < 1e-3f) return false;
    gx /= len;
    gz /= len;
    return true;
}

}  // namespace

bool BoatFleet::afloat(const Island& island, float x, float z, float heading) const {
    // Proue, poupe et les deux flancs dans l'eau (un peu de fond sous la coque).
    const float fx = std::sin(heading), fz = std::cos(heading);
    const float half = 0.5f * Boat::kLength - 0.15f, side = 0.5f * Boat::kWidth;
    const float pts[5][2] = {{0.0f, 0.0f}, {half, 0.0f}, {-half, 0.0f}, {0.0f, side}, {0.0f, -side}};
    for (const auto& p : pts) {
        const float px = x + fx * p[0] + fz * p[1], pz = z + fz * p[0] - fx * p[1];
        if (island.coastDistance(px, pz) < 0.4f) return false;
    }
    const Bounds b = island.bounds();
    return x > b.x0 + 4.0f && x < b.x1 - 4.0f && z > b.z0 + 4.0f && z < b.z1 - 4.0f;
}

void BoatFleet::place(const Island& island, const std::vector<Place>& places, const BoatSettings& s) {
    settings_ = s;
    boats_.clear();
    const Island::MapView g = island.mapView();
    if (g.w == 0 || g.water == nullptr || g.distance == nullptr) return;   // île de test : pas de barques

    // Une case sur deux (16 m) : la chance qu'une case de rive reçoive une
    // barque donne une barque tous les shoreSpacing m en moyenne.
    constexpr int kStep = 2;
    const float baseChance = g.cell * static_cast<float>(kStep) / std::max(s.shoreSpacing, 20.0f);
    std::vector<const Place*> ports;
    for (const Place& p : places) {
        if (p.port) ports.push_back(&p);
    }
    // Écart minimal : voisins rangés par cases de minSpacing.
    const float bucket = std::max(s.minSpacing, 5.0f);
    std::unordered_map<long long, std::vector<size_t>> near;
    auto cellKey = [&](long long bx, long long bz) { return bx * 1000003LL + bz; };
    auto tooClose = [&](float x, float z) {
        const long long bx = static_cast<long long>(std::floor(x / bucket)), bz = static_cast<long long>(std::floor(z / bucket));
        for (long long dx = -1; dx <= 1; ++dx) {
            for (long long dz = -1; dz <= 1; ++dz) {
                const auto it = near.find(cellKey(bx + dx, bz + dz));
                if (it == near.end()) continue;
                for (size_t k : it->second) {
                    if (std::hypot(boats_[k].x - x, boats_[k].z - z) < s.minSpacing) return true;
                }
            }
        }
        return false;
    };

    for (int j = 0; j < g.h; j += kStep) {
        for (int i = 0; i < g.w; i += kStep) {
            const size_t k = static_cast<size_t>(j) * static_cast<size_t>(g.w) + static_cast<size_t>(i);
            if (g.water[k] == 0) continue;
            const float d = g.distance[k];
            if (d < 1.0f || d > 10.0f) continue;   // la rive, côté eau
            float x = g.x0 + (static_cast<float>(i) + 0.5f) * g.cell;
            float z = g.z0 + (static_cast<float>(j) + 0.5f) * g.cell;
            float chance = baseChance;
            for (const Place* p : ports) {
                if (std::hypot(p->x - x, p->z - z) < s.portRadius) {
                    chance *= s.portFactor;
                    break;
                }
            }
            const std::uint32_t h = hash32(static_cast<std::uint32_t>(i) * 73856093U ^ static_cast<std::uint32_t>(j) * 19349663U ^ 0xb0a75eedU);
            if (unitFloat(h) >= chance) continue;
            // À ~2,2 m du bord (côte du moteur, au bord ondulé), en glissant
            // le long du gradient de la distance à la côte.
            float gx = 0.0f, gz = 0.0f;
            bool ok = true;
            for (int it = 0; it < 4 && ok; ++it) {
                ok = coastGradient(island, x, z, gx, gz);
                const float move = 2.2f - island.coastDistance(x, z);
                x += gx * move;
                z += gz * move;
            }
            const float c = island.coastDistance(x, z);
            if (!ok || c < 1.4f || c > 3.5f || !coastGradient(island, x, z, gx, gz)) continue;
            // Cap : le long de la rive, dans un sens ou l'autre.
            float heading = std::atan2(-gz, gx);
            if (hash32(h) & 1U) heading += kPi;
            if (!afloat(island, x, z, heading) || tooClose(x, z)) continue;
            Boat b;
            b.x = x;
            b.z = z;
            b.heading = heading;
            b.seed = hash32(h ^ 0x5eedU);
            near[cellKey(static_cast<long long>(std::floor(x / bucket)), static_cast<long long>(std::floor(z / bucket)))].push_back(boats_.size());
            boats_.push_back(b);
        }
    }
}

int BoatFleet::nearest(float x, float z, float maxDistance) const {
    int best = -1;
    float bestDistance = maxDistance;
    for (size_t i = 0; i < boats_.size(); ++i) {
        const Boat& b = boats_[i];
        // Distance au bord : au segment proue-poupe, moins la demi-largeur.
        const float fx = std::sin(b.heading), fz = std::cos(b.heading);
        const float along = std::clamp((x - b.x) * fx + (z - b.z) * fz, -0.5f * Boat::kLength, 0.5f * Boat::kLength);
        const float d = std::hypot(x - (b.x + fx * along), z - (b.z + fz * along)) - 0.5f * Boat::kWidth;
        if (d < bestDistance) {
            bestDistance = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

void BoatFleet::steer(int index, const MoveIntent& intent, float dt, const Island& island) {
    if (index < 0 || static_cast<size_t>(index) >= boats_.size()) return;
    Boat& b = boats_[static_cast<size_t>(index)];
    const float len = std::min(std::hypot(intent.x, intent.z), 1.0f);
    float thrust = 0.0f, wantTurn = 0.0f;
    if (len > 0.1f) {
        // Tourne vers la direction voulue ; rame quand elle est à peu près
        // devant (on ne rame pas de travers).
        const float error = angleDelta(b.heading, std::atan2(intent.x, intent.z));
        wantTurn = std::clamp(error * 2.0f, -1.0f, 1.0f) * settings_.turnRate;
        thrust = len * std::max(0.0f, std::cos(error));
    }
    b.turning += (wantTurn - b.turning) * smoothFactor(4.0f, dt);
    b.effort += (thrust - b.effort) * smoothFactor(3.0f, dt);
    // Élan : on prend de la vitesse en ramant, on glisse longtemps ensuite.
    const float target = thrust * (intent.run ? settings_.fastSpeed : settings_.speed);
    b.speed += (target - b.speed) * smoothFactor(target > b.speed ? 0.8f : 0.3f, dt);
    // Coups de rame : plus rapides en forçant ; on rame aussi pour tourner sur place.
    b.strokePhase += (b.effort * (intent.run ? 1.1f : 0.8f) + 0.35f * std::fabs(b.turning) / std::max(settings_.turnRate, 0.1f)) * dt;

    const float heading = b.heading + b.turning * dt;
    if (afloat(island, b.x, b.z, heading)) {
        b.heading = heading;
    } else {
        b.turning = 0.0f;
    }
    const float nx = b.x + std::sin(b.heading) * b.speed * dt, nz = b.z + std::cos(b.heading) * b.speed * dt;
    if (afloat(island, nx, nz, b.heading)) {
        b.x = nx;
        b.z = nz;
    } else {
        b.speed *= -0.25f;   // la coque touche : petit recul
    }
}

void BoatFleet::drift(float dt, int skip, const Island& island) {
    for (size_t i = 0; i < boats_.size(); ++i) {
        Boat& b = boats_[i];
        if (static_cast<int>(i) == skip || (std::fabs(b.speed) < 0.01f && b.effort < 0.01f)) continue;
        b.effort += (0.0f - b.effort) * smoothFactor(3.0f, dt);
        b.turning = 0.0f;
        b.speed += (0.0f - b.speed) * smoothFactor(0.3f, dt);
        const float nx = b.x + std::sin(b.heading) * b.speed * dt, nz = b.z + std::cos(b.heading) * b.speed * dt;
        if (afloat(island, nx, nz, b.heading)) {
            b.x = nx;
            b.z = nz;
        } else {
            b.speed = 0.0f;
        }
    }
}

bool BoatFleet::landingSpot(const Boat& boat, const Island& island, float wadeDistance, float& x, float& z) const {
    // Points à 0,3 à 2,7 m du bord de la coque (flancs, proue, poupe) : la
    // terre ferme d'abord, sinon l'eau où l'on a pied ; le plus près possible.
    float best = 1e9f;
    const float fx = std::sin(boat.heading), fz = std::cos(boat.heading);
    for (float gap : {0.3f, 0.7f, 1.2f, 1.8f, 2.7f}) {
        for (int a = 0; a < 14; ++a) {
            float along = 0.0f, across = 0.0f;
            if (a < 10) {   // flancs : 5 points de chaque côté
                along = (static_cast<float>(a % 5) - 2.0f) * 0.35f * Boat::kLength;
                across = (a < 5 ? 1.0f : -1.0f) * (0.5f * Boat::kWidth + gap);
            } else {        // devant, derrière, en biais
                along = (a % 2 == 0 ? 1.0f : -1.0f) * (0.5f * Boat::kLength + gap);
                across = a < 12 ? 0.0f : (a == 12 ? 0.6f : -0.6f);
            }
            const float px = boat.x + fx * along + fz * across, pz = boat.z + fz * along - fx * across;
            const float d = island.coastDistance(px, pz);
            if (d > wadeDistance || island.slopeAt(px, pz) > kMaxWalkSlope) continue;
            const float score = gap + (d > 0.0f ? 1.5f + 0.2f * d : 0.0f);
            if (score < best) {
                best = score;
                x = px;
                z = pz;
            }
        }
    }
    if (best < 1e8f) return true;
    // Rien : à l'eau, à côté de la barque.
    x = boat.x + std::cos(boat.heading) * (0.5f * Boat::kWidth + 0.6f);
    z = boat.z - std::sin(boat.heading) * (0.5f * Boat::kWidth + 0.6f);
    return false;
}

}  // namespace world
