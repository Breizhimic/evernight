#include "world/villagers.h"

#include "world/angles.h"
#include "world/island.h"
#include "world/noise.h"
#include "world/prop_grid.h"
#include "world/roads.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

constexpr float kArrived = 1.5f;   // m : un voyageur est arrivé au point visé de sa route
constexpr float kVain = 8.0f;      // s : il renonce à un but dont il n'approche plus

void aim(Villager& v, float x, float z) {
    v.targetX = x;
    v.targetZ = z;
    v.nearest = 1e9f;
    v.vain = 0.0f;
}

}  // namespace

bool clearSpot(const Island& island, const PropGrid* props, float x, float z, float clear) {
    if (island.coastDistance(x, z) > -1.0f || island.slopeAt(x, z) > 0.6f * kMaxWalkSlope) return false;
    if (props == nullptr) return true;
    bool free = true;
    props->forEachNear(x, z, clear + 0.5f, [&](const Prop& p) {
        if (!free) return;
        if (p.kind == PropKind::Building) {
            free = std::fabs(x - p.x) >= p.halfX + clear || std::fabs(z - p.z) >= p.halfZ + clear;
            return;
        }
        const float r = collisionRadius(p);
        if (r > 0.0f && std::hypot(x - p.x, z - p.z) < r + clear) free = false;
    });
    return free;
}

void Villagers::place(const Island& island, const PropGrid* props, const std::vector<Place>& places, const PropSettings& settings, int looks,
                      float roadTravelers) {
    villagers_.clear();
    if (!island.hasMap()) return;
    for (size_t pi = 0; pi < places.size(); ++pi) {
        const Place& p = places[pi];
        int townsfolk = 0, guards = 0, travelers = 0;
        float roam = 12.0f;
        std::uint32_t h = hash32(static_cast<std::uint32_t>(std::lround(p.x * 3.0f)) * 73856093U ^ static_cast<std::uint32_t>(std::lround(p.z * 3.0f)) * 19349663U);
        auto roll = [&](int lo, int hi) {
            h = hash32(h + 0x9e3779b9U);
            return lo + static_cast<int>(h % static_cast<std::uint32_t>(hi - lo + 1));
        };
        if (p.tier >= 0 && p.tier < 4) {   // ville (hameau, bourg, grande ville) ou fort
            static constexpr float kRoam[4] = {10.0f, 15.0f, 20.0f, 12.0f};
            const PropSettings::TownBuildings& t = settings.townBuildings[p.tier];
            townsfolk = t.folkMax > 0 ? roll(t.folkMin, t.folkMax) : 0;
            guards = p.kind == "capital" ? std::max(t.guards, 2) : t.guards;
            roam = kRoam[p.tier];
        } else if (p.kind == "merchant-houses") {
            townsfolk = 3;
        } else if (p.kind == "inns") {
            travelers = roll(2, 3);
            roam = 8.0f;
        } else {
            continue;
        }
        const int count = townsfolk + guards + travelers;
        for (int i = 0; i < count; ++i) {
            Villager v;
            v.role = i < townsfolk ? VillagerRole::Townsfolk : (i < townsfolk + guards ? VillagerRole::Guard : VillagerRole::Traveler);
            v.place = static_cast<int>(pi);
            v.seed = hash32(h + 977U * static_cast<std::uint32_t>(i + 1));
            v.roam = v.role == VillagerRole::Guard ? 9.0f : roam;
            // Une place libre au hasard autour du centre (quelques essais).
            bool found = false;
            for (std::uint32_t attempt = 0; attempt < 12 && !found; ++attempt) {
                const float a = unitFloat(hash32(v.seed + 7U * attempt)) * 2.0f * kPi;
                const float r = (0.25f + 0.75f * unitFloat(hash32(v.seed + 7U * attempt + 1U))) * v.roam;
                v.x = p.x + std::cos(a) * r;
                v.z = p.z + std::sin(a) * r;
                found = clearSpot(island, props, v.x, v.z, 0.5f);
            }
            if (!found) continue;
            v.homeX = v.x;
            v.homeZ = v.z;
            if (v.role != VillagerRole::Guard) {   // ils flânent autour du centre du lieu
                v.homeX = p.x;
                v.homeZ = p.z;
            }
            v.look = v.role == VillagerRole::Guard ? 0 : 1 + static_cast<int>(hash32(v.seed + 3U) % static_cast<std::uint32_t>(std::max(looks - 1, 1)));
            v.heading = unitFloat(hash32(v.seed + 4U)) * 2.0f * kPi;
            v.timer = 1.0f + 6.0f * unitFloat(hash32(v.seed + 5U));
            v.idleTime = 3.0f * unitFloat(hash32(v.seed + 6U));
            v.walkSpeed = v.role == VillagerRole::Guard ? 1.0f : 0.95f + 0.35f * unitFloat(hash32(v.seed + 8U));
            v.targetX = v.x;
            v.targetZ = v.z;
            villagers_.push_back(v);
        }
    }
    // Voyageurs des routes et chemins (pas les rues) : un tous les ~1 /
    // road_travelers km, qui part dans un sens au hasard.
    const RoadNetwork* roads = island.roads();
    if (roads == nullptr || roadTravelers <= 0.0f) return;
    const float spacing = 1000.0f / roadTravelers;
    float walked = 0.0f, next = 0.5f * spacing;
    for (size_t r = 0; r < roads->routes().size(); ++r) {
        const RoadNetwork::Route& route = roads->routes()[r];
        if (route.kind > 2 || route.x.size() < 2) continue;
        for (size_t i = 1; i < route.x.size(); ++i) {
            walked += std::hypot(route.x[i] - route.x[i - 1], route.z[i] - route.z[i - 1]);
            if (walked < next) continue;
            Villager v;
            v.seed = hash32(static_cast<std::uint32_t>(r) * 2654435761U ^ static_cast<std::uint32_t>(i) * 40503U ^ 0x7a11e5U);
            next = walked + spacing * (0.5f + unitFloat(v.seed));
            v.x = route.x[i];
            v.z = route.z[i];
            if (!clearSpot(island, props, v.x, v.z, 0.5f)) continue;
            v.role = VillagerRole::Traveler;
            v.route = static_cast<int>(r);
            v.routeAt = static_cast<int>(i);
            v.routeDir = (v.seed & 1U) != 0U ? 1 : -1;
            v.homeX = v.x;
            v.homeZ = v.z;
            v.look = 1 + static_cast<int>(hash32(v.seed + 3U) % static_cast<std::uint32_t>(std::max(looks - 1, 1)));
            v.heading = unitFloat(hash32(v.seed + 4U)) * 2.0f * kPi;
            v.idleTime = 3.0f * unitFloat(hash32(v.seed + 6U));
            v.walkSpeed = 1.1f + 0.3f * unitFloat(hash32(v.seed + 8U));
            pickTarget(v, island, props);
            villagers_.push_back(v);
        }
    }
}

void Villagers::pickTarget(Villager& v, const Island& island, const PropGrid* props) {
    if (v.route >= 0 && island.roads() != nullptr) {
        // Voyageur des routes : le point suivant ; au bout, demi-tour (après
        // la pause d'arrivée). Arrêté ou écarté en chemin : il reprend au
        // point le plus proche de lui.
        const RoadNetwork::Route& r = island.roads()->routes()[static_cast<size_t>(v.route)];
        const int last = static_cast<int>(r.x.size()) - 1;
        const auto away = [&](int i) { return std::hypot(r.x[static_cast<size_t>(i)] - v.x, r.z[static_cast<size_t>(i)] - v.z); };
        if (away(v.routeAt) >= kArrived) {
            const int from = std::max(v.routeAt - 8, 0), to = std::min(v.routeAt + 8, last);
            for (int i = from; i <= to; ++i) {
                if (away(i) < away(v.routeAt)) v.routeAt = i;
            }
        }
        if (v.routeAt <= 0 || v.routeAt >= last) v.routeDir = v.routeAt <= 0 ? 1 : -1;
        v.routeAt = std::clamp(v.routeAt + v.routeDir, 0, last);
        aim(v, r.x[static_cast<size_t>(v.routeAt)], r.z[static_cast<size_t>(v.routeAt)]);
        return;
    }
    if (v.role == VillagerRole::Guard) {
        // Ronde : de son poste à un point à 8 m, et retour.
        if (v.patrolOut) {
            const float a = unitFloat(v.seed) * 2.0f * kPi;
            aim(v, v.homeX + std::cos(a) * 8.0f, v.homeZ + std::sin(a) * 8.0f);
        } else {
            aim(v, v.homeX, v.homeZ);
        }
        v.patrolOut = !v.patrolOut;
        if (!clearSpot(island, props, v.targetX, v.targetZ, 0.4f)) aim(v, v.homeX, v.homeZ);
        return;
    }
    for (int attempt = 0; attempt < 6; ++attempt) {
        random_ = hash32(random_ + v.seed);
        const float a = unitFloat(random_) * 2.0f * kPi;
        const float r = std::sqrt(unitFloat(hash32(random_))) * v.roam;
        const float x = v.homeX + std::cos(a) * r, z = v.homeZ + std::sin(a) * r;
        if (std::hypot(x - v.x, z - v.z) < 2.0f || !clearSpot(island, props, x, z, 0.5f)) continue;
        aim(v, x, z);
        return;
    }
    aim(v, v.x, v.z);
}

void Villagers::update(float dt, const Island& island, const PropGrid* props, float px, float pz, float radius,
                       const std::vector<Threat>& threats, std::vector<GuardStrike>& strikes) {
    std::vector<Villager*> active;
    const auto free = [&](float x, float z) { return clearSpot(island, props, x, z, kRadius) || island.bridgeAt(x, z, nullptr); };
    // Marche vers un point, à une vitesse voulue : tout droit, sinon de biais
    // (il contourne un tronc, un pilier, une maison) ; renvoie faux s'il bute,
    // une fois tourné vers ce point (il pivote sur place : il sort d'un recoin).
    auto walkTo = [&](Villager& v, float tx, float tz, float wanted) {
        const float face = std::atan2(tx - v.x, tz - v.z);
        v.heading += std::clamp(angleDelta(v.heading, face), -6.0f * dt, 6.0f * dt);
        v.speed += (wanted - v.speed) * std::min(5.0f * dt, 1.0f);
        const float step = v.speed * dt;
        for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.7f, -1.7f}) {
            const float nx = v.x + std::sin(v.heading + turn) * step, nz = v.z + std::cos(v.heading + turn) * step;
            if (!free(nx, nz)) continue;
            v.heading += turn * std::min(8.0f * dt, 1.0f);
            v.stride += step;
            v.x = nx;
            v.z = nz;
            return true;
        }
        v.speed = 0.0f;
        return std::fabs(angleDelta(v.heading, face)) > 0.1f;
    };
    for (Villager& v : villagers_) {
        if (std::fabs(v.x - px) > radius || std::fabs(v.z - pz) > radius) continue;
        active.push_back(&v);
        // L'ennemi debout le plus proche.
        const Threat* threat = nullptr;
        float nearD = 1e9f;
        for (const Threat& t : threats) {
            const float d = std::hypot(t.x - v.x, t.z - v.z);
            if (d < nearD) {
                nearD = d;
                threat = &t;
            }
        }
        if (v.role == VillagerRole::Guard) {
            // Garde : il combat l'ennemi qui approche (sans quitter son poste de
            // plus de 35 m) ; un coup toutes les 1,3 s, qui porte à mi-geste.
            v.cooldown = std::max(v.cooldown - dt, 0.0f);
            if (v.swing >= 0.0f) {
                const float before = v.swing;
                v.swing += dt;
                if (before < 0.5f * kSwingTime && v.swing >= 0.5f * kSwingTime && threat != nullptr && nearD < 2.2f) {
                    strikes.push_back(GuardStrike{threat->enemy, kGuardDamage, v.x, v.z});
                }
                if (v.swing >= kSwingTime) v.swing = -1.0f;
            }
            const bool engage = threat != nullptr && nearD < kGuardSight && std::hypot(threat->x - v.homeX, threat->z - v.homeZ) < kGuardLeash;
            if (engage) {
                v.foe = threat->enemy;
                v.timer = 0.0f;
                if (nearD > 1.5f) {
                    walkTo(v, threat->x, threat->z, 3.0f);
                } else {
                    v.speed = std::max(v.speed - 6.0f * dt, 0.0f);
                    const float face = std::atan2(threat->x - v.x, threat->z - v.z);
                    v.heading += std::clamp(angleDelta(v.heading, face), -6.0f * dt, 6.0f * dt);
                    if (v.swing < 0.0f && v.cooldown <= 0.0f) {
                        v.swing = 0.0f;
                        v.cooldown = 1.3f;
                    }
                }
                continue;
            }
            if (v.foe >= 0) {   // plus d'ennemi : retour au poste, puis la ronde reprend
                v.foe = -1;
                v.patrolOut = false;
                aim(v, v.homeX, v.homeZ);
            }
        } else if (threat != nullptr && nearD < kFleeSight) {
            // Habitant : il court vers le centre du lieu (et y reste tant que l'ennemi est là).
            v.fleeing = true;
            v.timer = 0.0f;
            if (v.route >= 0) walkTo(v, 2.0f * v.x - threat->x, 2.0f * v.z - threat->z, 2.6f);   // voyageur : il s'éloigne
            else if (std::hypot(v.homeX - v.x, v.homeZ - v.z) > 2.5f) walkTo(v, v.homeX, v.homeZ, 2.6f);
            else v.speed = std::max(v.speed - 6.0f * dt, 0.0f);
            v.idleTime += dt;
            continue;
        } else if (v.fleeing) {
            v.fleeing = false;
            v.timer = 1.0f + 2.0f * unitFloat(hash32(v.seed + static_cast<std::uint32_t>(v.stride * 10.0f)));   // il souffle, puis repart
        }
        const float toPlayer = std::hypot(px - v.x, pz - v.z);
        // Le joueur tout près : il s'arrête et se tourne vers lui.
        if (toPlayer < 2.5f) {
            v.speed = 0.0f;
            v.idleTime += dt;
            const float face = std::atan2(px - v.x, pz - v.z);
            v.heading += std::clamp(angleDelta(v.heading, face), -3.0f * dt, 3.0f * dt);
            v.timer = std::max(v.timer, 1.5f);
            continue;
        }
        if (v.timer > 0.0f) {   // pause
            v.timer -= dt;
            v.speed = std::max(v.speed - 3.0f * dt, 0.0f);
            v.idleTime += dt;
            if (v.timer <= 0.0f) pickTarget(v, island, props);
            continue;
        }
        const float dx = v.targetX - v.x, dz = v.targetZ - v.z, d = std::hypot(dx, dz);
        if (v.route >= 0 && d < kArrived) {   // voyageur des routes : il continue ; au bout, une longue pause
            const int last = island.roads() != nullptr ? static_cast<int>(island.roads()->routes()[static_cast<size_t>(v.route)].x.size()) - 1 : 0;
            if (v.routeAt > 0 && v.routeAt < last) {
                pickTarget(v, island, props);
            } else {
                v.timer = 20.0f + 20.0f * unitFloat(hash32(v.seed + static_cast<std::uint32_t>(v.stride)));
                v.idleTime = 0.0f;
            }
            continue;
        }
        if (d < 0.4f) {   // arrivé : une pause
            random_ = hash32(random_ + v.seed);
            v.timer = (v.role == VillagerRole::Guard ? 2.0f : 3.0f) + 7.0f * unitFloat(random_);
            v.idleTime = 0.0f;
            continue;
        }
        if (d < v.nearest - 0.25f) {
            v.nearest = d;
            v.vain = 0.0f;
        } else {
            v.vain += dt;
        }
        // Bute, ou va et vient devant un creux, un mur : une pause, puis
        // ailleurs (voyageur : demi-tour).
        if (!walkTo(v, v.targetX, v.targetZ, v.walkSpeed) || v.vain > kVain) {
            v.timer = 1.0f;
            v.routeDir = -v.routeDir;
        }
    }
    // Ils s'écartent les uns des autres (deux emprises qui se chevauchent :
    // chacun recule de la moitié), sans entrer dans un obstacle.
    constexpr float kGap = 2.0f * kRadius + 0.1f;
    for (size_t i = 0; i < active.size(); ++i) {
        for (size_t j = i + 1; j < active.size(); ++j) {
            Villager& a = *active[i];
            Villager& b = *active[j];
            const float dx = b.x - a.x, dz = b.z - a.z;
            if (std::fabs(dx) > kGap || std::fabs(dz) > kGap) continue;
            const float d = std::hypot(dx, dz);
            if (d >= kGap) continue;
            const float ux = d > 1e-4f ? dx / d : 1.0f, uz = d > 1e-4f ? dz / d : 0.0f, push = 0.5f * (kGap - d);
            if (free(a.x - ux * push, a.z - uz * push)) {
                a.x -= ux * push;
                a.z -= uz * push;
            }
            if (free(b.x + ux * push, b.z + uz * push)) {
                b.x += ux * push;
                b.z += uz * push;
            }
        }
    }
}

}  // namespace world
