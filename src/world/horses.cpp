#include "world/horses.h"

#include "world/angles.h"
#include "world/island.h"
#include "world/noise.h"
#include "world/prop_grid.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

// Corps du cheval au sol : trois disques sur son axe (croupe, ventre,
// poitrail), pour un animal de kBodyLength m de long et ~0,8 m de large.
constexpr float kBodyLength = 2.3f;
constexpr float kBodyOffsets[3] = {-0.75f, 0.0f, 0.75f};
constexpr float kBodyRadius = 0.42f;

struct Push {
    float x = 0.0f, z = 0.0f;
};

// Repousse le cheval (tout le corps) hors des rochers, troncs et maisons,
// comme le joueur : un disque du corps entré dans une emprise ressort par
// le chemin le plus court. Renvoie la direction de la poussée (somme des
// normales sortantes ; nulle : aucun contact).
Push pushOutOfProps(float& x, float& z, float heading, float length, const PropGrid& props) {
    Push pushed;
    const float size = length / kBodyLength, radius = kBodyRadius * size;
    const float sx = std::sin(heading), sz = std::cos(heading);
    for (int pass = 0; pass < 2; ++pass) {
        for (float off : kBodyOffsets) {
            const float cx = x + sx * off * size, cz = z + sz * off * size;
            float mx = 0.0f, mz = 0.0f;   // déplacement de ce disque
            props.forEachNear(cx, cz, radius + 0.5f, [&](const Prop& p) {
                const float px = cx + mx, pz = cz + mz;
                const float dx = px - p.x, dz = pz - p.z;
                if (p.kind == PropKind::Building) {
                    const float ex = p.halfX + radius, ez = p.halfZ + radius;
                    if (std::fabs(dx) >= ex || std::fabs(dz) >= ez) return;
                    if (ex - std::fabs(dx) < ez - std::fabs(dz)) {
                        const float out = (dx < 0.0f ? -ex : ex) - dx;
                        mx += out;
                        pushed.x += out > 0.0f ? 1.0f : -1.0f;
                    } else {
                        const float out = (dz < 0.0f ? -ez : ez) - dz;
                        mz += out;
                        pushed.z += out > 0.0f ? 1.0f : -1.0f;
                    }
                    return;
                }
                const float r = collisionRadius(p);
                if (r <= 0.0f) return;   // tronc couché : il l'enjambe
                const float minDist = r + radius;
                const float dist2 = dx * dx + dz * dz;
                if (dist2 >= minDist * minDist) return;
                const float dist = std::sqrt(dist2);
                const float nx = dist > 1e-4f ? dx / dist : -sx, nz = dist > 1e-4f ? dz / dist : -sz;
                mx += nx * (minDist - dist);
                mz += nz * (minDist - dist);
                pushed.x += nx;
                pushed.z += nz;
            });
            x += mx;
            z += mz;
        }
    }
    return pushed;
}

// Pays des chevaux (numéros de biome d'Azgaar) : 1 = prairies et savanes,
// partout hors forêt ; 2 = forêts tempérées et taïga, dans les clairières ;
// 0 = ailleurs (déserts, toundra, glaciers, marais, forêts tropicales).
int horseCountry(int biome) {
    if (biome == 3 || biome == 4) return 1;
    if (biome == 6 || biome == 8 || biome == 9) return 2;
    return 0;
}

}  // namespace

bool HorseHerds::walkable(const Island& island, float x, float z, float wade) const {
    const Bounds b = island.bounds();
    if (x < b.x0 + 4.0f || x > b.x1 - 4.0f || z < b.z0 + 4.0f || z > b.z1 - 4.0f) return false;
    return (island.coastDistance(x, z) <= wade && island.slopeAt(x, z) <= 0.8f * kMaxWalkSlope) || island.bridgeAt(x, z, nullptr);
}

void HorseHerds::place(const Island& island, const PropGrid* forest, const std::vector<Place>& places, const HorseSettings& s) {
    settings_ = s;
    horses_.clear();
    herdCenters_.clear();
    if (!island.hasMap()) return;   // île de test : pas de chevaux
    const auto country = [&s](int biome) {
        return s.biomes.empty() ? horseCountry(biome) : (std::find(s.biomes.begin(), s.biomes.end(), biome) != s.biomes.end() ? 1 : 0);
    };
    // Forêt (zones où poussent les arbres) : un pré dégagé, sans forêt au
    // centre ni autour (sinon le troupeau broute sous les arbres, caché).
    const auto open = [&](float x, float z) {
        if (forest == nullptr) return true;
        bool clear = forest->forestAt(x, z) < 0.05f;
        for (int a = 0; a < 8 && clear; ++a) {
            const float t = static_cast<float>(a) * kPi / 4.0f;
            clear = forest->forestAt(x + std::cos(t) * s.clearing, z + std::sin(t) * s.clearing) < 0.05f;
        }
        return clear;
    };
    // Bêtes de ferme : dans un pré à moins de 90 m du bord d'une ville ou d'un village.
    if (s.farms > 0.0f) {
        for (const Place& p : places) {
            if (p.radius <= 0.0f || p.tier < 0) continue;
            const std::uint32_t seed = hash32(static_cast<std::uint32_t>(std::lround(p.originX)) * 73856093U ^
                                              static_cast<std::uint32_t>(std::lround(p.originZ)) * 19349663U ^ s.salt);
            const int herds = static_cast<int>(s.farms + unitFloat(seed));
            for (int k = 0; k < herds; ++k) {
                const std::uint32_t h = hash32(seed + 101U * static_cast<std::uint32_t>(k + 1));
                for (std::uint32_t attempt = 0; attempt < 12; ++attempt) {
                    const float a = unitFloat(hash32(h + 1U + 7U * attempt)) * 2.0f * kPi;
                    const float r = p.radius + 20.0f + 70.0f * unitFloat(hash32(h + 2U + 7U * attempt));
                    const float x = p.x + std::cos(a) * r, z = p.z + std::sin(a) * r;
                    if (country(island.biomeAt(x, z)) == 0 || island.coastDistance(x, z) > -10.0f || !walkable(island, x, z, 0.0f) ||
                        island.pathAt(x, z) > 0.05f || nearTown(places, x, z, 10.0f) || !open(x, z)) continue;
                    addHerd(island, forest, x, z, h);
                    break;
                }
            }
        }
        return;
    }
    // Grille de 250 m : chaque case a une chance d'avoir un troupeau
    // (herdsPerKm2 x 0,0625 km², moins dans les clairières), à un point tiré
    // au hasard (six essais pour tomber sur un pré).
    constexpr float kCell = 250.0f;
    const Bounds b = island.bounds();
    const float chance = std::clamp(s.herdsPerKm2 * kCell * kCell / 1.0e6f, 0.0f, 1.0f);
    for (float cz = b.z0; cz < b.z1; cz += kCell) {
        for (float cx = b.x0; cx < b.x1; cx += kCell) {
            const std::uint32_t h = hash32(static_cast<std::uint32_t>(std::lround(cx)) * 73856093U ^
                                           static_cast<std::uint32_t>(std::lround(cz)) * 19349663U ^ s.salt);
            const float roll = unitFloat(h);
            if (roll >= chance) continue;
            for (std::uint32_t attempt = 0; attempt < 6; ++attempt) {
                const float x = cx + unitFloat(hash32(h + 1U + 7U * attempt)) * kCell;
                const float z = cz + unitFloat(hash32(h + 2U + 7U * attempt)) * kCell;
                const int where = country(island.biomeAt(x, z));
                if (where == 0 || island.coastDistance(x, z) > -15.0f || !walkable(island, x, z, 0.0f) || !open(x, z)) continue;
                if (!s.biomes.empty() && nearTown(places, x, z, 40.0f)) continue;   // bêtes sauvages : loin des villes
                if (where == 2 && roll >= chance * s.clearingHerds) continue;   // moins souvent dans les biomes boisés
                addHerd(island, forest, x, z, h);
                break;
            }
        }
    }
}

void HorseHerds::addHerd(const Island& island, const PropGrid* forest, float x, float z, std::uint32_t h) {
    const HorseSettings& s = settings_;
    const int herd = static_cast<int>(herdCenters_.size() / 2), biome = island.biomeAt(x, z);
    herdCenters_.push_back(x);
    herdCenters_.push_back(z);
    const int count = s.herdMin + static_cast<int>(unitFloat(hash32(h + 3U)) * static_cast<float>(s.herdMax - s.herdMin + 1));
    for (int i = 0; i < count; ++i) {
        const std::uint32_t hi = hash32(h + 17U * static_cast<std::uint32_t>(i + 4));
        Horse horse;
        const float a = unitFloat(hi) * 2.0f * kPi, r = 3.0f + 9.0f * unitFloat(hash32(hi));
        horse.x = x + std::cos(a) * r;
        horse.z = z + std::sin(a) * r;
        horse.heading = unitFloat(hash32(hi + 5U)) * 2.0f * kPi;
        if (forest != nullptr) pushOutOfProps(horse.x, horse.z, horse.heading, s.length, *forest);   // pas dans un arbre
        if (!walkable(island, horse.x, horse.z, 0.0f)) continue;
        horse.herd = herd;
        horse.biome = biome;
        horse.timer = 2.0f + 8.0f * unitFloat(hash32(hi + 7U));
        horse.restTime = 10.0f * unitFloat(hash32(hi + 8U));
        horse.seed = hash32(hi + 9U) ^ static_cast<std::uint32_t>(horses_.size() + 1);
        horses_.push_back(horse);
    }
}

int HorseHerds::nearest(float x, float z, float maxDistance) const {
    int best = -1;
    float bestDistance = maxDistance;
    for (size_t i = 0; i < horses_.size(); ++i) {
        const float d = std::hypot(horses_[i].x - x, horses_[i].z - z) - 0.6f;
        if (d < bestDistance) {
            bestDistance = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool HorseHerds::move(Horse& h, float dt, const Island& island, const PropGrid* props, float wade) {
    float nx = h.x + std::sin(h.heading) * h.speed * dt, nz = h.z + std::cos(h.heading) * h.speed * dt;
    bool bumped = false;
    if (props != nullptr) {
        // Rochers, troncs, maisons : repoussé hors de leur emprise. Il glisse
        // le long en les frôlant ; de face, il freine (la part de vitesse
        // dirigée vers l'objet est perdue).
        const Push n = pushOutOfProps(nx, nz, h.heading, settings_.length, *props);
        const float len = std::hypot(n.x, n.z);
        if (len > 1e-4f) {
            bumped = true;
            const float into = -(std::sin(h.heading) * n.x + std::cos(h.heading) * n.z) / len;
            if (into > 0.0f) h.speed *= 1.0f - std::min(into * 12.0f * dt, 1.0f);
        }
    }
    // Un pas qui ramène vers la rive est toujours permis : laissé, ou venu à
    // la nage, là où il n'a plus pied, il en sort.
    const float depth = island.coastDistance(h.x, h.z);
    const auto free = [&](float x, float z) { return walkable(island, x, z, wade) || (depth > wade && island.coastDistance(x, z) < depth); };
    if (free(nx, nz)) {
        h.stride += std::hypot(nx - h.x, nz - h.z);
        h.x = nx;
        h.z = nz;
    } else {
        // Bord de l'eau, d'un pont, pente : il glisse le long, en tournant
        // vers le côté libre ; sans issue, il ralentit et se détourne.
        for (const float turn : {0.3f, -0.3f, 0.6f, -0.6f, 0.9f, -0.9f}) {
            const float sx = h.x + std::sin(h.heading + turn) * h.speed * dt, sz = h.z + std::cos(h.heading + turn) * h.speed * dt;
            if (!free(sx, sz)) continue;
            h.stride += h.speed * dt;
            h.x = sx;
            h.z = sz;
            h.heading += turn * std::min(4.0f * dt, 1.0f);
            return bumped;
        }
        h.speed *= 0.4f;
        h.heading += 1.2f * dt * (static_cast<float>(h.seed & 1U) * 2.0f - 1.0f) * 3.0f;
    }
    return bumped;
}

void HorseHerds::update(float dt, const Island& island, const PropGrid* props, float px, float pz, float playerSpeed, int ridden,
                        float radius) {
    const HorseSettings& s = settings_;
    for (size_t i = 0; i < horses_.size(); ++i) {
        Horse& h = horses_[i];
        if (static_cast<int>(i) == ridden) continue;
        const float dx = h.x - px, dz = h.z - pz, d = std::hypot(dx, dz);
        if (d > radius && h.mode != Horse::Mode::Come) continue;   // loin : immobile (personne ne regarde)
        h.restTime += dt;
        h.timer -= dt;

        // Sauvage : on s'enfuit devant quelqu'un qui arrive en courant, ou qui
        // surgit tout près.
        if (h.beingTamed) {   // on l'apprivoise : il reste là, tourné vers le joueur
            h.mode = Horse::Mode::Rest;
            h.timer = 2.0f;
            h.speed += (0.0f - h.speed) * smoothFactor(4.0f, dt);
            h.heading += std::clamp(angleDelta(h.heading, std::atan2(-dx, -dz)), -1.5f * dt, 1.5f * dt);
            continue;
        }
        if (!h.tamed && h.mode != Horse::Mode::Flee && ((playerSpeed > 3.5f && d < s.fleeDistance) || d < s.startleDistance)) {
            h.mode = Horse::Mode::Flee;
            h.timer = 3.0f + 2.0f * unitFloat(h.seed ^ static_cast<std::uint32_t>(h.restTime * 10.0f));
            const float away = std::atan2(dx, dz) + 0.6f * (unitFloat(hash32(h.seed)) - 0.5f);
            h.targetX = h.x + std::sin(away) * 40.0f;
            h.targetZ = h.z + std::cos(away) * 40.0f;
        }
        if (h.mode == Horse::Mode::Come) {
            h.targetX = px;
            h.targetZ = pz;
            if (d < 3.0f) {
                h.mode = Horse::Mode::Rest;
                h.timer = 6.0f;
            }
        } else if (h.timer <= 0.0f) {
            // Nouvelle occupation : brouter (souvent), se reposer, marcher un peu.
            const float pick = unitFloat(hash32(h.seed + static_cast<std::uint32_t>(h.restTime * 7.0f)));
            if (pick < 0.5f) {
                h.mode = Horse::Mode::Graze;
                h.timer = 5.0f + 8.0f * pick;
            } else if (pick < 0.7f) {
                h.mode = Horse::Mode::Rest;
                h.timer = 4.0f + 6.0f * pick;
            } else {
                h.mode = Horse::Mode::Walk;
                h.timer = 12.0f;
                // Sauvage : autour du centre du troupeau ; apprivoisé : là où il est.
                const float cx = h.tamed ? h.x : herdCenters_[static_cast<size_t>(h.herd) * 2];
                const float cz = h.tamed ? h.z : herdCenters_[static_cast<size_t>(h.herd) * 2 + 1];
                const float a = pick * 31.4f, r = 4.0f + 16.0f * unitFloat(hash32(h.seed ^ static_cast<std::uint32_t>(h.restTime)));
                h.targetX = cx + std::cos(a) * r;
                h.targetZ = cz + std::sin(a) * r;
            }
        }

        // Vitesse voulue selon l'occupation, cap vers la cible.
        float want = 0.0f;
        const float tx = h.targetX - h.x, tz = h.targetZ - h.z, td = std::hypot(tx, tz);
        switch (h.mode) {
            case Horse::Mode::Walk:
                want = td > 1.5f ? s.walkSpeed : 0.0f;
                if (td <= 1.5f) {
                    h.mode = Horse::Mode::Graze;
                    h.timer = 6.0f;
                }
                break;
            case Horse::Mode::Flee:
                want = s.gallopSpeed * 0.85f;
                break;
            case Horse::Mode::Come:
                want = d > 25.0f ? s.gallopSpeed * 0.8f : (d > 6.0f ? s.trotSpeed : s.walkSpeed);
                if (island.coastDistance(h.x, h.z) > 2.0f && !island.bridgeAt(h.x, h.z, nullptr)) want = std::min(want, 0.6f * s.trotSpeed);   // il nage
                break;
            default:
                break;
        }
        if (want > 0.0f && td > 0.5f) {
            const float turn = want > s.trotSpeed ? 1.6f : 2.4f;
            h.heading += std::clamp(angleDelta(h.heading, std::atan2(tx, tz)), -turn * dt, turn * dt);
        }
        h.speed += (want - h.speed) * smoothFactor(want > h.speed ? 1.5f : 2.5f, dt);
        // Buté sur un rocher, un tronc, une maison : il se détourne pour le
        // contourner (toujours du même côté, selon le cheval). Appelé, il
        // traverse l'eau à la nage ; apprivoisé, il va où il porte son cavalier.
        const float wade = h.mode == Horse::Mode::Come ? 1.0e6f : (h.tamed ? kWade : 0.5f);
        if (h.speed > 0.02f && move(h, dt, island, props, wade)) {
            h.heading += 2.5f * dt * (static_cast<float>(h.seed & 2U) - 1.0f);
        }
    }
}

void HorseHerds::ride(int index, const MoveIntent& intent, float dt, const Island& island, const PropGrid* props, float wadeDistance) {
    if (index < 0 || static_cast<size_t>(index) >= horses_.size()) return;
    Horse& h = horses_[static_cast<size_t>(index)];
    h.mode = Horse::Mode::Ridden;
    h.restTime += dt;
    const float len = std::min(std::hypot(intent.x, intent.z), 1.0f);
    float want = 0.0f;
    if (len > 0.1f) {
        // Au trot, au galop avec la touche de course ; tourne vers la direction voulue.
        want = (intent.run ? settings_.gallopSpeed : settings_.trotSpeed) * len;
        const float error = angleDelta(h.heading, std::atan2(intent.x, intent.z));
        const float turn = h.speed > settings_.trotSpeed + 0.5f ? 1.8f : 3.2f;
        h.heading += std::clamp(error, -turn * dt, turn * dt);
        if (std::fabs(error) > 2.0f) want *= 0.3f;   // demi-tour : il ralentit
    }
    h.speed += (want - h.speed) * smoothFactor(want > h.speed ? 1.4f : 2.8f, dt);
    move(h, dt, island, props, std::min(wadeDistance, kWade));
}

void HorseHerds::call(int index, float px, float pz, const Island& island) {
    if (index < 0 || static_cast<size_t>(index) >= horses_.size()) return;
    Horse& h = horses_[static_cast<size_t>(index)];
    if (std::hypot(h.x - px, h.z - pz) > 120.0f) {
        // Trop loin : il arrive d'un point à 60 m, hors de vue, sur la terre.
        for (int a = 0; a < 16; ++a) {
            const float t = static_cast<float>(a) * 0.3927f + unitFloat(h.seed) * 6.28f;
            const float x = px + std::cos(t) * 60.0f, z = pz + std::sin(t) * 60.0f;
            if (walkable(island, x, z, 0.0f)) {
                h.x = x;
                h.z = z;
                break;
            }
        }
    }
    h.mode = Horse::Mode::Come;
}

}  // namespace world
