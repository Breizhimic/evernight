#include "world/enemies.h"

#include "world/island.h"
#include "world/noise.h"
#include "world/prop_grid.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

constexpr float kPi = 3.14159265f;

float angleDelta(float from, float to) {
    float d = std::fmod(to - from + kPi, 2.0f * kPi);
    if (d < 0.0f) d += 2.0f * kPi;
    return d - kPi;
}

float smoothFactor(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }

// Repousse un disque (x, z, r) hors des rochers, troncs et maisons (comme
// le joueur). Renvoie vrai s'il touchait quelque chose.
bool pushOut(float& x, float& z, float r, const PropGrid& props) {
    bool touched = false;
    for (int pass = 0; pass < 2; ++pass) {
        props.forEachNear(x, z, r + 0.5f, [&](const Prop& p) {
            const float dx = x - p.x, dz = z - p.z;
            if (p.kind == PropKind::Building) {
                const float ex = p.halfX + r, ez = p.halfZ + r;
                if (std::fabs(dx) >= ex || std::fabs(dz) >= ez) return;
                if (ex - std::fabs(dx) < ez - std::fabs(dz)) x = p.x + (dx < 0.0f ? -ex : ex);
                else z = p.z + (dz < 0.0f ? -ez : ez);
                touched = true;
                return;
            }
            const float pr = collisionRadius(p);
            if (pr <= 0.0f) return;
            const float minDist = pr + r, dist2 = dx * dx + dz * dz;
            if (dist2 >= minDist * minDist) return;
            const float dist = std::sqrt(dist2);
            x = p.x + (dist > 1e-4f ? dx / dist : 1.0f) * minDist;
            z = p.z + (dist > 1e-4f ? dz / dist : 0.0f) * minDist;
            touched = true;
        });
    }
    return touched;
}

}  // namespace

const EnemyKindInfo& EnemyCamps::info(EnemyKind kind) {
    // Squelette de base (lame), guerrier (hache et bouclier : solide, lent),
    // vagabond (lame : vif, fragile) ; loup (rapide, morsures vives, fragile),
    // araignée (lente, robuste, grosse).
    static const EnemyKindInfo kInfo[kEnemyKinds] = {
        // nom, vie, dégâts, portée, vitesse, rayon, durée d'un coup, hauteur, vue, venin
        {"Squelette", 24, 6, 1.35f, 1.0f, 0.35f, 0.95f, 1.9f, 1.0f, false},
        {"Squelette guerrier", 40, 10, 1.45f, 0.85f, 0.35f, 0.95f, 1.9f, 1.0f, false},
        {"Squelette vagabond", 18, 8, 1.35f, 1.15f, 0.35f, 0.95f, 1.9f, 1.0f, false},
        {"Loup", 20, 5, 1.5f, 1.76f, 0.45f, 0.7f, 1.1f, 1.45f, false},
        {"Araignée", 30, 8, 1.6f, 0.74f, 0.6f, 0.9f, 1.0f, 0.75f, true},
    };
    return kInfo[std::clamp(static_cast<int>(kind), 0, kEnemyKinds - 1)];
}

bool EnemyCamps::walkable(const Island& island, float x, float z) const {
    const Bounds b = island.bounds();
    if (x < b.x0 + 4.0f || x > b.x1 - 4.0f || z < b.z0 + 4.0f || z > b.z1 - 4.0f) return false;
    // Pas dans l'eau (au plus un pas sur la rive) ni sur une pente raide.
    return island.coastDistance(x, z) <= 0.3f && island.slopeAt(x, z) <= 0.8f * kMaxWalkSlope;
}

void EnemyCamps::place(const Island& island, const PropGrid* props, const std::vector<Place>& places, const EnemySettings& s) {
    settings_ = s;
    enemies_.clear();
    campSize_.clear();
    camps_.clear();
    if (!island.hasMap() || !s.enabled) return;   // île de test : personne
    // Grille de 400 m : chaque case a une chance d'avoir un camp, à un point
    // tiré au hasard (six essais pour tomber sur une terre ferme, loin des
    // lieux et des routes).
    constexpr float kCell = 400.0f;
    const Bounds b = island.bounds();
    const float chance = std::clamp(s.campsPerKm2 * kCell * kCell / 1.0e6f, 0.0f, 1.0f);
    std::uint32_t n = 0;
    for (float cz = b.z0; cz < b.z1; cz += kCell) {
        for (float cx = b.x0; cx < b.x1; cx += kCell) {
            const std::uint32_t h = hash32(static_cast<std::uint32_t>(std::lround(cx)) * 83492791U ^
                                           static_cast<std::uint32_t>(std::lround(cz)) * 2971215073U ^ 0x5ce1e7U);
            if (unitFloat(h) >= chance) continue;
            float x = 0.0f, z = 0.0f;
            bool found = false;
            for (std::uint32_t attempt = 0; attempt < 6 && !found; ++attempt) {
                x = cx + unitFloat(hash32(h + 1U + 7U * attempt)) * kCell;
                z = cz + unitFloat(hash32(h + 2U + 7U * attempt)) * kCell;
                if (island.coastDistance(x, z) > -12.0f || !walkable(island, x, z) || island.pathAt(x, z) > 0.05f) continue;
                bool far = true;
                for (const Place& p : places) far = far && std::hypot(p.x - x, p.z - z) > s.placeDistance;
                found = far;
            }
            if (!found) continue;
            // Qui vit là : selon le biome d'Azgaar et la densité de la forêt.
            // Loups : prairies (4), forêts tempérées (6, 8), taïga (9),
            // toundra (10). Araignées : bois denses (forêt > 0,5) des forêts
            // (5 à 8), marais (12). Squelettes : partout ailleurs, et parfois
            // aussi dans ces pays.
            const int biome = island.biomeAt(x, z);
            const float forest = props != nullptr ? props->forestAt(x, z) : 0.0f;
            const bool wolfCountry = biome == 4 || biome == 6 || biome == 8 || biome == 9 || biome == 10;
            const bool spiderCountry = (forest > 0.5f && biome >= 5 && biome <= 8) || biome == 12;
            const float roll = unitFloat(hash32(h + 9U));
            int group = 0;   // 0 squelettes, 1 loups, 2 araignées
            if (spiderCountry && roll < 0.55f) group = 2;
            else if (wolfCountry && roll < 0.6f) group = 1;
            const int fewest = group == 1 ? 3 : (group == 2 ? 1 : s.groupMin), most = group == 1 ? 5 : (group == 2 ? 2 : s.groupMax);
            const int count = fewest + static_cast<int>(unitFloat(hash32(h + 3U)) * static_cast<float>(most - fewest + 1));
            const int camp = static_cast<int>(campSize_.size());
            campSize_.push_back(0);
            EnemyCamp spot{x, z, group, h, x, z};
            if (props != nullptr) pushOut(spot.chestX, spot.chestZ, 0.6f, *props);
            camps_.push_back(spot);
            for (int i = 0; i < count; ++i) {
                const std::uint32_t hi32 = hash32(h + 31U * static_cast<std::uint32_t>(i + 5));
                Enemy e;
                const float a = unitFloat(hi32) * 2.0f * kPi, r = 1.5f + 3.5f * unitFloat(hash32(hi32));
                e.x = x + std::cos(a) * r;
                e.z = z + std::sin(a) * r;
                const float pick = unitFloat(hash32(hi32 + 4U));
                e.kind = group == 1   ? EnemyKind::Wolf
                         : group == 2 ? EnemyKind::Spider
                                      : (pick < 0.5f ? EnemyKind::Minion : (pick < 0.8f ? EnemyKind::Rogue : EnemyKind::Warrior));
                if (props != nullptr) pushOut(e.x, e.z, info(e.kind).radius, *props);   // pas dans un arbre
                if (!walkable(island, e.x, e.z)) continue;
                const std::uint32_t hi = hi32;
                e.health = e.healthMax = info(e.kind).health;
                e.homeX = x;
                e.homeZ = z;
                e.heading = unitFloat(hash32(hi + 5U)) * 2.0f * kPi;
                e.timer = 1.0f + 5.0f * unitFloat(hash32(hi + 6U));
                e.idleTime = 3.0f * unitFloat(hash32(hi + 7U));
                e.seed = hash32(hi + 8U) ^ ++n;
                e.camp = camp;
                ++campSize_[static_cast<size_t>(camp)];
                enemies_.push_back(e);
            }
        }
    }
}

void EnemyCamps::move(Enemy& e, float dt, const Island& island, const PropGrid* props) {
    float nx = e.x + std::sin(e.heading) * e.speed * dt, nz = e.z + std::cos(e.heading) * e.speed * dt;
    if (props != nullptr) pushOut(nx, nz, info(e.kind).radius, *props);
    if (walkable(island, nx, nz)) {
        e.stride += std::hypot(nx - e.x, nz - e.z);
        e.x = nx;
        e.z = nz;
    } else {
        // Bord de l'eau, pente : il s'arrête et se détourne.
        e.speed *= 0.3f;
        e.heading += 2.0f * dt * (static_cast<float>(e.seed & 2U) - 1.0f);
    }
}

void EnemyCamps::update(float dt, float time, const Island& island, const PropGrid* props, float px, float pz, bool targetable,
                        float radius, std::vector<EnemyStrike>& strikes) {
    (void)time;
    const EnemySettings& s = settings_;
    std::vector<int> active;
    // Membres encore debout de chaque groupe (une meute décimée s'enfuit).
    std::vector<int> standing(campSize_.size(), 0);
    for (const Enemy& e : enemies_) {
        if (e.alive() && e.camp >= 0 && static_cast<size_t>(e.camp) < standing.size()) ++standing[static_cast<size_t>(e.camp)];
    }
    for (size_t i = 0; i < enemies_.size(); ++i) {
        Enemy& e = enemies_[i];
        const float dx = px - e.x, dz = pz - e.z, d = std::hypot(dx, dz);
        // Mort : le corps reste un moment ; bien plus tard, il revient à son
        // camp (seulement si le joueur est loin : on ne le voit pas revenir).
        if (e.mode == Enemy::Mode::Dead) {
            e.stateTime += dt;
            if (e.stateTime > s.respawnTime && std::hypot(px - e.homeX, pz - e.homeZ) > 80.0f) {
                e.mode = Enemy::Mode::Idle;
                e.x = e.homeX;
                e.z = e.homeZ;
                e.health = e.healthMax;
                e.speed = 0.0f;
                e.timer = 3.0f;
                e.stateTime = 0.0f;
            }
            continue;
        }
        if (d > radius) continue;   // loin : immobile (personne ne regarde)
        active.push_back(static_cast<int>(i));
        const EnemyKindInfo& k = info(e.kind);
        e.idleTime += dt;
        e.stateTime += dt;
        e.timer -= dt;
        e.cooldown = std::max(e.cooldown - dt, 0.0f);
        const float sight = s.sightDistance * k.sight;
        const bool sees = targetable && d < sight;
        // Loup : s'enfuit gravement blessé, ou quand sa meute a perdu la moitié des siens.
        const bool campBroken = e.camp >= 0 && static_cast<size_t>(e.camp) < standing.size() &&
                                2 * standing[static_cast<size_t>(e.camp)] <= campSize_[static_cast<size_t>(e.camp)];
        const bool afraid = e.kind == EnemyKind::Wolf && (e.health < 0.35f * static_cast<float>(e.healthMax) || campBroken);
        const float fromHome = std::hypot(e.x - e.homeX, e.z - e.homeZ);
        const float toPlayer = std::atan2(dx, dz);

        float want = 0.0f;       // vitesse voulue
        bool steer = false;      // tourner vers la cible
        float turnRate = 2.5f;   // rad/s
        switch (e.mode) {
            case Enemy::Mode::Hurt:
                // Sonné : repoussé (vitesse négative, freinée), puis il revient à la charge.
                e.speed += (0.0f - e.speed) * smoothFactor(5.0f, dt);
                if (std::fabs(e.speed) > 0.02f) move(e, dt, island, props);
                if (e.stateTime >= kHurtTime) {
                    e.mode = afraid ? Enemy::Mode::Flee : Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                }
                continue;
            case Enemy::Mode::Flee:
                // Fuite : à toute allure, dos au joueur ; puis retour au camp.
                e.targetX = e.x - dx / std::max(d, 0.1f) * 10.0f;
                e.targetZ = e.z - dz / std::max(d, 0.1f) * 10.0f;
                steer = true;
                turnRate = 6.0f;
                want = s.runSpeed * k.speed;
                if (e.stateTime >= kFleeTime) {
                    e.mode = Enemy::Mode::Return;
                    e.stateTime = 0.0f;
                }
                break;
            case Enemy::Mode::Leap:
                // Bond : droit sur l'endroit où était le joueur ; la morsure
                // porte à l'arrivée s'il y est encore.
                move(e, dt, island, props);
                if (e.stateTime >= kLeapTime) {
                    // Atterrissage : morsure si le joueur est encore là.
                    const float landed = std::hypot(px - e.x, pz - e.z);
                    if (targetable && landed <= k.reach + 0.6f) strikes.push_back(EnemyStrike{static_cast<int>(i), k.damage, e.x, e.z, k.venom});
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                    e.speed = 0.0f;
                    e.cooldown = 1.6f;
                }
                continue;
            case Enemy::Mode::Attack:
                // Coup : face au joueur ; il porte une fois, au milieu du geste,
                // si le joueur est encore à portée et devant lui.
                e.heading += std::clamp(angleDelta(e.heading, toPlayer), -4.0f * dt, 4.0f * dt);
                e.speed += (0.0f - e.speed) * smoothFactor(8.0f, dt);
                if (!e.struck && e.stateTime >= kAttackHitAt * k.attackTime) {
                    e.struck = true;
                    if (targetable && d <= k.reach + 0.45f && std::fabs(angleDelta(e.heading, toPlayer)) < 1.2f) {
                        strikes.push_back(EnemyStrike{static_cast<int>(i), k.damage, e.x, e.z, k.venom});
                    }
                }
                if (e.stateTime >= k.attackTime) {
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                    e.cooldown = 0.6f + 0.6f * unitFloat(hash32(e.seed + static_cast<std::uint32_t>(e.idleTime * 10.0f)));
                }
                continue;
            case Enemy::Mode::Chase:
                if (!targetable || d > sight * 1.8f || fromHome > s.leashDistance) {
                    e.mode = Enemy::Mode::Return;   // perdu de vue, ou trop loin du camp
                    break;
                }
                if (afraid) {
                    e.mode = Enemy::Mode::Flee;
                    e.stateTime = 0.0f;
                    break;
                }
                // Araignée : de 2,4 à 4,8 m, face au joueur, elle bondit
                // (en moyenne au bout d'une demi-seconde).
                if (e.kind == EnemyKind::Spider && e.cooldown <= 0.0f && d >= kLeapMin && d <= kLeapMax &&
                    std::fabs(angleDelta(e.heading, toPlayer)) < 0.5f &&
                    unitFloat(hash32(e.seed ^ static_cast<std::uint32_t>(e.idleTime * 60.0f))) < 2.0f * dt) {
                    e.mode = Enemy::Mode::Leap;
                    e.stateTime = 0.0f;
                    e.struck = false;
                    e.heading = toPlayer;
                    e.speed = std::max(d - 0.8f * k.reach, 0.5f) / kLeapTime;
                    continue;
                }
                e.targetX = px;
                e.targetZ = pz;
                steer = true;
                turnRate = 5.0f;
                if (d <= k.reach) {
                    // À portée : il s'arrête face au joueur et frappe dès qu'il peut.
                    if (e.cooldown <= 0.0f && std::fabs(angleDelta(e.heading, toPlayer)) < 0.6f) {
                        e.mode = Enemy::Mode::Attack;
                        e.stateTime = 0.0f;
                        e.struck = false;
                    }
                } else {
                    want = s.runSpeed * k.speed;
                }
                break;
            case Enemy::Mode::Return:
                e.targetX = e.homeX;
                e.targetZ = e.homeZ;
                steer = true;
                want = s.walkSpeed * 1.8f * k.speed;
                if (sees && !afraid && fromHome < 0.7f * s.leashDistance) {
                    e.mode = Enemy::Mode::Chase;
                } else if (fromHome < 2.0f) {
                    e.mode = Enemy::Mode::Idle;   // rentré : il se remet de ses blessures
                    e.timer = 3.0f;
                    e.health = e.healthMax;
                }
                break;
            case Enemy::Mode::Wander:
            case Enemy::Mode::Idle:
                if (sees && !afraid) {
                    e.mode = Enemy::Mode::Chase;
                    break;
                }
                if (e.timer <= 0.0f) {
                    // Nouvelle occupation : rester là (souvent), ou errer près du camp.
                    const float pick = unitFloat(hash32(e.seed + static_cast<std::uint32_t>(e.idleTime * 7.0f)));
                    if (pick < 0.6f) {
                        e.mode = Enemy::Mode::Idle;
                        e.timer = 3.0f + 6.0f * pick;
                    } else {
                        e.mode = Enemy::Mode::Wander;
                        e.timer = 10.0f;
                        const float a = pick * 37.7f, r = 2.0f + 7.0f * unitFloat(hash32(e.seed ^ static_cast<std::uint32_t>(e.idleTime)));
                        e.targetX = e.homeX + std::cos(a) * r;
                        e.targetZ = e.homeZ + std::sin(a) * r;
                    }
                }
                if (e.mode == Enemy::Mode::Wander) {
                    steer = true;
                    want = s.walkSpeed * k.speed;
                    if (std::hypot(e.targetX - e.x, e.targetZ - e.z) < 1.0f) {
                        e.mode = Enemy::Mode::Idle;
                        e.timer = 4.0f;
                    }
                }
                break;
            case Enemy::Mode::Dead:
                break;
        }
        if (steer) {
            const float tx = e.targetX - e.x, tz = e.targetZ - e.z;
            if (std::hypot(tx, tz) > 0.3f) e.heading += std::clamp(angleDelta(e.heading, std::atan2(tx, tz)), -turnRate * dt, turnRate * dt);
        }
        e.speed += (want - e.speed) * smoothFactor(want > e.speed ? 4.0f : 6.0f, dt);
        if (std::fabs(e.speed) > 0.02f) move(e, dt, island, props);
    }
    // Les squelettes proches ne se marchent pas dessus.
    for (size_t a = 0; a < active.size(); ++a) {
        for (size_t b = a + 1; b < active.size(); ++b) {
            Enemy& p = enemies_[static_cast<size_t>(active[a])];
            Enemy& q = enemies_[static_cast<size_t>(active[b])];
            const float dx = q.x - p.x, dz = q.z - p.z, d = std::hypot(dx, dz);
            const float minD = info(p.kind).radius + info(q.kind).radius + 0.15f;
            if (d >= minD || d < 1e-4f) continue;
            const float push = 0.5f * (minD - d);
            p.x -= dx / d * push;
            p.z -= dz / d * push;
            q.x += dx / d * push;
            q.z += dz / d * push;
        }
    }
}

bool EnemyCamps::hurt(int index, int damage, float fromX, float fromZ, float time) {
    if (index < 0 || static_cast<size_t>(index) >= enemies_.size()) return false;
    Enemy& e = enemies_[static_cast<size_t>(index)];
    if (!e.alive()) return false;
    e.health -= damage;
    e.lastHit = time;
    e.heading = std::atan2(fromX - e.x, fromZ - e.z);   // il se tourne vers celui qui frappe
    e.stateTime = 0.0f;
    if (e.health <= 0) {
        e.health = 0;
        e.mode = Enemy::Mode::Dead;
        e.speed = 0.0f;
        return true;
    }
    e.mode = Enemy::Mode::Hurt;
    e.speed = -2.2f;   // repoussé en arrière
    e.cooldown = std::max(e.cooldown, 0.3f);
    return false;
}

}  // namespace world
