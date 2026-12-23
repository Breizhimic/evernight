#include "world/enemies.h"

#include "world/angles.h"
#include "world/island.h"
#include "world/noise.h"
#include "world/prop_grid.h"
#include "world/roads.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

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
    // fidèle de l'Oracle (dague : vif, voit loin), araignée (lente, robuste,
    // grosse) ; sanglier (charge), ours (lent à la colère, coups terribles),
    // panthère (la plus rapide, bondit).
    static const EnemyKindInfo kInfo[kEnemyKinds] = {
        // nom, clé, vie, dégâts, portée, vitesse, rayon, durée d'un coup, élan, hauteur, vue, venin
        {"Squelette", "skeleton", 24, 6, 1.35f, 1.0f, 0.35f, 0.95f, 0.65f, 1.9f, 1.0f, false},
        {"Squelette guerrier", "skeleton", 40, 10, 1.45f, 0.85f, 0.35f, 0.95f, 0.8f, 1.9f, 1.0f, false},
        {"Squelette vagabond", "skeleton", 18, 8, 1.35f, 1.15f, 0.35f, 0.95f, 0.6f, 1.9f, 1.0f, false},
        {"Fidèle de l'Oracle", "cultist", 30, 8, 1.35f, 1.1f, 0.35f, 0.8f, 0.6f, 1.9f, 1.2f, false},
        {"Loup", "wolf", 20, 5, 1.5f, 1.76f, 0.45f, 0.7f, 0.5f, 1.1f, 1.45f, false},
        {"Araignée", "spider", 30, 8, 1.6f, 0.74f, 0.6f, 0.9f, 0.65f, 1.0f, 0.75f, true},
        {"Sanglier", "boar", 36, 10, 1.4f, 1.2f, 0.5f, 0.7f, 0.55f, 1.1f, 0.8f, false},
        {"Ours", "bear", 90, 18, 1.9f, 1.3f, 0.75f, 0.9f, 0.8f, 1.5f, 0.65f, false},
        {"Panthère", "panther", 34, 10, 1.6f, 1.8f, 0.45f, 0.7f, 0.5f, 1.1f, 1.1f, false},
    };
    return kInfo[std::clamp(static_cast<int>(kind), 0, kEnemyKinds - 1)];
}

float EnemyCamps::strikeIn(const Enemy& e) {
    if (e.mode == Enemy::Mode::Leap) return kLeapTime - e.stateTime;
    if (e.mode == Enemy::Mode::Charge) return e.timer < -0.15f ? -1.0f : std::max(e.timer, 0.0f);   // négatif : il a manqué le joueur
    if (e.mode == Enemy::Mode::Attack && !e.struck) return std::max(info(e.kind).windup - e.stateTime, 0.0f);
    return -1.0f;
}

float EnemyCamps::attackProgress(const Enemy& e) {
    const EnemyKindInfo& k = info(e.kind);
    const float u = e.stateTime / k.windup;
    if (u >= 1.0f) return 0.5f + (e.stateTime - k.windup) / k.attackTime;
    return u < 0.4f ? 0.25f * u / 0.4f : (u < 0.7f ? 0.25f : 0.25f + 0.25f * (u - 0.7f) / 0.3f);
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
    shocks_.clear();
    omens_.clear();
    if (!island.hasMap() || !s.enabled) return;   // île de test : personne
    // Grille de 400 m : chaque case a une chance d'avoir un camp, à un point
    // tiré au hasard (six essais pour tomber sur une terre ferme, loin des
    // lieux et des routes).
    constexpr float kCell = 400.0f;
    const Bounds b = island.bounds();
    const float chance = std::clamp(s.campsPerKm2 * kCell * kCell / 1.0e6f, 0.0f, 1.0f);
    std::uint32_t n = 0;
    // Un camp de `count` ennemis autour de (x, z) ; rogues : squelettes, plutôt des vagabonds.
    const auto addCamp = [&](float x, float z, int group, std::uint32_t h, int count, bool rogues) {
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
            e.kind = group == kWolfCamp      ? EnemyKind::Wolf
                     : group == kSpiderCamp  ? EnemyKind::Spider
                     : group == kBoarCamp    ? EnemyKind::Boar
                     : group == kBearCamp    ? EnemyKind::Bear
                     : group == kPantherCamp ? EnemyKind::Panther
                     : group != kSkeletonCamp ? EnemyKind::Cultist
                     : rogues     ? (pick < 0.7f ? EnemyKind::Rogue : EnemyKind::Minion)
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
    };
    // Gardiens des lieux remarquables (nécropole, donjon, repaire...) :
    // squelettes au milieu du décor ; brigands : des vagabonds.
    for (const Place& p : places) {
        const int count = guards(p.kind);
        // (pas de gardiens dans une ville : repaire, mine... de la ville)
        if (count <= 0 || nearTown(places, p.x, p.z, 30.0f)) continue;
        // Au milieu du décor, ou à côté s'il est au bord de l'eau.
        float cx = p.x, cz = p.z + 3.0f;
        for (int i = 0; i < 16 && island.coastDistance(cx, cz) > -2.0f; ++i) {
            const float a = static_cast<float>(i % 8) * kPi / 4.0f, r = i < 8 ? 8.0f : 14.0f;
            cx = p.x + std::cos(a) * r;
            cz = p.z + std::sin(a) * r;
        }
        if (island.coastDistance(cx, cz) > -2.0f) continue;
        const std::uint32_t h = hash32(static_cast<std::uint32_t>(std::lround(p.x)) * 2246822519U ^
                                       static_cast<std::uint32_t>(std::lround(p.z)) * 3266489917U ^ 0x9a4d5U);
        addCamp(cx, cz, kSkeletonCamp, h, count, p.kind == "brigands");
    }
    // Fidèles de l'Oracle : un camp à 25 m au nord-est de chacun de leurs
    // lieux (à l'écart d'éventuels gardiens), sur la terre ferme.
    for (const std::string& name : s.cultPlaces) {
        const Place* p = findPlace(places, name);
        if (p == nullptr) continue;   // App le signale (ENEMIES: ... cult camps)
        float cx = p->x + 18.0f, cz = p->z - 18.0f;
        for (int i = 0; i < 16 && !walkable(island, cx, cz); ++i) {
            const float a = static_cast<float>(i % 8) * kPi / 4.0f, r = i < 8 ? 25.0f : 40.0f;
            cx = p->x + std::cos(a) * r;
            cz = p->z + std::sin(a) * r;
        }
        addCamp(cx, cz, kCultCamp,
                hash32(static_cast<std::uint32_t>(std::lround(p->x)) * 2246822519U ^ static_cast<std::uint32_t>(std::lround(p->z)) * 3266489917U ^ 0xc017U),
                s.cultSize, false);
    }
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
                bool far = true;   // loin des lieux habités (les autres : on y croise des ennemis)
                for (const Place& p : places) far = far && (!inhabited(siteOf(p.kind)) || std::hypot(p.x - x, p.z - z) > s.placeDistance);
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
            int group = kSkeletonCamp;
            if (spiderCountry && roll < 0.55f) group = kSpiderCamp;
            else if (wolfCountry && roll < 0.6f) group = kWolfCamp;
            const int fewest = group == kWolfCamp ? 3 : (group == kSpiderCamp ? 1 : s.groupMin), most = group == kWolfCamp ? 5 : (group == kSpiderCamp ? 2 : s.groupMax);
            const int count = fewest + static_cast<int>(unitFloat(hash32(h + 3U)) * static_cast<float>(most - fewest + 1));
            addCamp(x, z, group, h, count, false);
        }
    }
    // Sangliers (deux ou trois), ours et panthères (seuls) : une grille à
    // part, pour ne rien déplacer des autres camps ; à l'écart de ceux-ci,
    // des chemins, et deux fois plus loin des lieux habités.
    const float beastChance = std::clamp(s.beastsPerKm2 * kCell * kCell / 1.0e6f, 0.0f, 1.0f);
    const size_t others = camps_.size();
    for (float cz = b.z0; cz < b.z1; cz += kCell) {
        for (float cx = b.x0; cx < b.x1; cx += kCell) {
            const std::uint32_t h = hash32(static_cast<std::uint32_t>(std::lround(cx)) * 73856093U ^
                                           static_cast<std::uint32_t>(std::lround(cz)) * 19349663U ^ 0xbea57U);
            if (unitFloat(h) >= beastChance) continue;
            const float x = cx + unitFloat(hash32(h + 1U)) * kCell, z = cz + unitFloat(hash32(h + 2U)) * kCell;
            if (island.coastDistance(x, z) > -12.0f || !walkable(island, x, z) || island.pathAt(x, z) > 0.05f) continue;
            const int biome = island.biomeAt(x, z);
            const bool panthers = biome == 1 || biome == 3 || biome == 5 || biome == 7;   // désert chaud, savane, jungles
            const bool bears = biome == 6 || (biome >= 8 && biome <= 11);                 // forêts, taïga, toundra, glacier
            const bool boars = (biome >= 4 && biome <= 6) || biome == 8 || biome == 9 || biome == 12;   // prairies, forêts, marais
            const float roll = unitFloat(hash32(h + 3U));
            const int group = panthers && roll < 0.65f ? kPantherCamp : bears && roll < 0.45f ? kBearCamp : boars ? kBoarCamp : -1;
            if (group < 0) continue;
            bool far = true;
            for (const Place& p : places) far = far && (!inhabited(siteOf(p.kind)) || std::hypot(p.x - x, p.z - z) > 2.0f * s.placeDistance);
            for (size_t c = 0; c < others && far; ++c) far = std::hypot(camps_[c].x - x, camps_[c].z - z) > 90.0f;
            if (far) addCamp(x, z, group, h, group == kBoarCamp ? 2 + static_cast<int>(hash32(h + 4U) % 2U) : 1, false);
        }
    }
    // Patrouilles de fidèles sur les routes et chemins (après les autres
    // camps : leurs graines ne changent pas). Une tous les ~1 / (road_patrols +
    // dusk_patrols) km, sur un tronçon loin des lieux habités.
    const RoadNetwork* roads = island.roads();
    const float perKm = s.roadPatrols + s.duskPatrols;
    if (roads == nullptr || perKm <= 0.0f) return;
    const auto clear = [&](float x, float z) {
        for (const Place& p : places) {
            if (inhabited(siteOf(p.kind)) && std::hypot(p.x - x, p.z - z) < 250.0f) return false;
        }
        return walkable(island, x, z);
    };
    const float spacing = 1000.0f / perKm;
    float walked = 0.0f, next = 0.5f * spacing;
    for (size_t r = 0; r < roads->routes().size(); ++r) {
        const RoadNetwork::Route& route = roads->routes()[r];
        if (route.kind > 2 || route.x.size() < 2) continue;   // routes et chemins, pas les rues
        const int last = static_cast<int>(route.x.size()) - 1;
        const auto step = [&](int i) { return std::hypot(route.x[static_cast<size_t>(i + 1)] - route.x[static_cast<size_t>(i)],
                                                         route.z[static_cast<size_t>(i + 1)] - route.z[static_cast<size_t>(i)]); };
        for (int i = 1; i <= last; ++i) {
            walked += step(i - 1);
            if (walked < next) continue;
            const std::uint32_t h = hash32(static_cast<std::uint32_t>(r) * 2654435761U ^ static_cast<std::uint32_t>(i) * 40503U ^ 0x9a7e01U);
            next = walked + spacing * (0.5f + unitFloat(h));
            const float x = route.x[static_cast<size_t>(i)], z = route.z[static_cast<size_t>(i)];
            if (!clear(x, z)) continue;
            // Le tronçon : jusqu'à 600 m de chaque côté, tant qu'on reste loin des lieux.
            int lo = i, hi = i;
            float length = 0.0f, side = 0.0f;
            while (lo > 0 && side < 600.0f && clear(route.x[static_cast<size_t>(lo - 1)], route.z[static_cast<size_t>(lo - 1)])) side += step(--lo);
            length += side;
            side = 0.0f;
            while (hi < last && side < 600.0f && clear(route.x[static_cast<size_t>(hi + 1)], route.z[static_cast<size_t>(hi + 1)])) side += step(hi++);
            length += side;
            if (length < 200.0f) continue;
            const size_t camp = camps_.size();
            addCamp(x, z, kPatrolCamp, h, s.patrolSize, false);
            EnemyCamp& c = camps_[camp];
            c.route = static_cast<int>(r);
            c.lo = lo;
            c.hi = hi;
            c.at = static_cast<float>(i);
            c.dir = (h & 1U) != 0U ? 1.0f : -1.0f;
            c.dusk = unitFloat(hash32(h + 1U)) < s.duskPatrols / perKm;
            if (!c.dusk) continue;
            for (Enemy& e : enemies_) {   // absents jusqu'au crépuscule
                if (e.camp != static_cast<int>(camp)) continue;
                e.mode = Enemy::Mode::Dead;
                e.stateTime = 1.0e6f;
            }
        }
    }
}

void EnemyCamps::move(Enemy& e, float dt, const Island& island, const PropGrid* props, float towards) {
    float nx = e.x + std::sin(towards) * e.speed * dt, nz = e.z + std::cos(towards) * e.speed * dt;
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

void EnemyCamps::takeTurns(float px, float pz) {
    // Au plus `attackers` se battent : les plus proches, d'abord un chef, et
    // qui a commencé un coup le finit. Celui dont c'est le tour le garde
    // tant qu'un autre n'est pas plus près d'un bon mètre.
    std::vector<std::pair<float, Enemy*>> order;
    for (Enemy& e : enemies_) {
        const bool had = e.front;
        e.front = false;
        const float d = std::hypot(e.x - px, e.z - pz);
        if (d > 12.0f || !e.fighting()) continue;
        const bool busy = e.mode == Enemy::Mode::Attack || e.mode == Enemy::Mode::Leap || e.mode == Enemy::Mode::Charge || e.mode == Enemy::Mode::Cast;
        order.emplace_back(d - (had ? 1.2f : 0.0f) - (e.chief ? 100.0f : 0.0f) - (busy ? 50.0f : 0.0f) + (e.stun > 0.0f ? 5.0f : 0.0f), &e);
    }
    std::sort(order.begin(), order.end());
    for (size_t i = 0; i < order.size() && i < static_cast<size_t>(settings_.attackers); ++i) order[i].second->front = true;
}

void EnemyCamps::cast(int index, float dt, float px, float pz) {
    // Coup de chef : au bout de kCastTime, une ou plusieurs ondes, ou des
    // cercles posés l'un après l'autre là où est le joueur.
    Enemy& e = enemies_[static_cast<size_t>(index)];
    const bool voice = e.move == Enemy::Move::Voice, low = 2 * e.health < e.healthMax;
    const bool waves = e.move == Enemy::Move::Knell || (voice && e.casts % 2 == 1);
    const int count = waves ? (voice ? (low ? 3 : 2) : 1) : (voice ? 4 : 3);
    const float every = waves ? 0.8f : 0.45f;
    for (int n = 0; n < count; ++n) {
        const float at = kCastTime + every * static_cast<float>(n);
        if (e.stateTime < at || e.stateTime - dt >= at) continue;
        if (waves) shocks_.push_back(Shock{index, e.x, e.z});
        else omens_.push_back(Omen{index, px, pz, kOmenTime});
        if (e.move != Enemy::Move::Knell) continue;
        // Le glas relève deux des siens, tombés près de lui (pas ceux qu'une cloche a recouchés).
        int risen = 0;
        for (size_t i = 0; i < enemies_.size(); ++i) {
            const Enemy& m = enemies_[i];
            if (risen == 2 || m.camp != e.camp || m.alive() || m.laid || !isUndead(m.kind) || std::hypot(m.x - e.x, m.z - e.z) > 15.0f) continue;
            raise(static_cast<int>(i));
            ++risen;
        }
    }
    if (e.stateTime < kCastTime + every * static_cast<float>(count - 1) + 0.4f) return;
    e.mode = Enemy::Mode::Chase;
    e.stateTime = 0.0f;
}

void EnemyCamps::updateShocks(float dt, float px, float pz, bool targetable, std::vector<EnemyStrike>& strikes) {
    constexpr int kShockDamage = 12, kOmenDamage = 16;
    const auto over = [this](int from) { return !enemies_[static_cast<size_t>(from)].alive(); };   // le chef tombé, plus rien
    for (Shock& w : shocks_) {
        w.radius += kShockSpeed * dt;
        if (w.passed || std::hypot(px - w.x, pz - w.z) > w.radius) continue;
        w.passed = true;
        if (targetable) strikes.push_back(EnemyStrike{w.from, kShockDamage, w.x, w.z, false, true});
    }
    for (Omen& o : omens_) {
        const bool before = o.left > 0.0f;
        o.left -= dt;
        if (before && o.left <= 0.0f && targetable && !over(o.from) && std::hypot(px - o.x, pz - o.z) <= kOmenRadius) {
            strikes.push_back(EnemyStrike{o.from, kOmenDamage, o.x, o.z, false, true});
        }
    }
    shocks_.erase(std::remove_if(shocks_.begin(), shocks_.end(), [&](const Shock& w) { return w.radius > kShockRange || over(w.from); }), shocks_.end());
    omens_.erase(std::remove_if(omens_.begin(), omens_.end(), [&](const Omen& o) { return o.left < -kOmenGlow || over(o.from); }), omens_.end());
}

void EnemyCamps::update(float dt, const Island& island, const PropGrid* props, float px, float pz, bool targetable,
                        float radius, std::vector<EnemyStrike>& strikes) {
    const EnemySettings& s = settings_;
    std::vector<int> active;
    // Membres encore debout de chaque groupe (une meute décimée s'enfuit).
    std::vector<int> standing(campSize_.size(), 0);
    std::vector<char> busy(campSize_.size(), 0);   // un membre se bat, fuit ou revient
    for (const Enemy& e : enemies_) {
        if (!e.alive() || e.camp < 0 || static_cast<size_t>(e.camp) >= standing.size()) continue;
        ++standing[static_cast<size_t>(e.camp)];
        if (e.mode != Enemy::Mode::Idle && e.mode != Enemy::Mode::Wander) busy[static_cast<size_t>(e.camp)] = 1;
    }
    // Patrouilles proches et tranquilles : leur centre avance le long de la
    // route, un peu moins vite que le pas des fidèles ; demi-tour au bout du tronçon.
    if (const RoadNetwork* roads = island.roads(); roads != nullptr) {
        for (size_t c = 0; c < camps_.size(); ++c) {
            EnemyCamp& camp = camps_[c];
            if (camp.route < 0 || busy[c] || standing[c] == 0 || std::hypot(camp.x - px, camp.z - pz) > radius) continue;
            const RoadNetwork::Route& r = roads->routes()[static_cast<size_t>(camp.route)];
            float left = 0.85f * s.walkSpeed * info(EnemyKind::Cultist).speed * dt;
            for (int guard = 0; guard < 8 && left > 0.0f; ++guard) {
                const int i = std::clamp(camp.dir > 0.0f ? static_cast<int>(std::floor(camp.at)) : static_cast<int>(std::ceil(camp.at)) - 1, camp.lo, camp.hi - 1);
                const float seg = std::max(std::hypot(r.x[static_cast<size_t>(i + 1)] - r.x[static_cast<size_t>(i)], r.z[static_cast<size_t>(i + 1)] - r.z[static_cast<size_t>(i)]), 0.01f);
                const float t = camp.at - static_cast<float>(i);
                const float room = (camp.dir > 0.0f ? 1.0f - t : t) * seg;
                if (left < room) {
                    camp.at += camp.dir * left / seg;
                    left = 0.0f;
                } else {
                    camp.at = static_cast<float>(camp.dir > 0.0f ? i + 1 : i);
                    left -= room;
                    if (camp.at >= static_cast<float>(camp.hi) || camp.at <= static_cast<float>(camp.lo)) {
                        camp.dir = -camp.dir;
                        break;
                    }
                }
            }
            const int i = std::clamp(static_cast<int>(std::floor(camp.at)), camp.lo, camp.hi - 1);
            const float t = std::clamp(camp.at - static_cast<float>(i), 0.0f, 1.0f);
            camp.x = r.x[static_cast<size_t>(i)] + (r.x[static_cast<size_t>(i + 1)] - r.x[static_cast<size_t>(i)]) * t;
            camp.z = r.z[static_cast<size_t>(i)] + (r.z[static_cast<size_t>(i + 1)] - r.z[static_cast<size_t>(i)]) * t;
        }
    }
    takeTurns(px, pz);
    const auto strike = [&](size_t i) {   // le coup de l'ennemi i porte
        const Enemy& e = enemies_[i];
        const EnemyKindInfo& k = info(e.kind);
        strikes.push_back(EnemyStrike{static_cast<int>(i), e.chief ? k.damage * 3 / 2 : k.damage, e.x, e.z, k.venom});
    };
    for (size_t i = 0; i < enemies_.size(); ++i) {
        Enemy& e = enemies_[i];
        const float dx = px - e.x, dz = pz - e.z, d = std::hypot(dx, dz);
        const EnemyCamp* camp = e.camp >= 0 && static_cast<size_t>(e.camp) < camps_.size() ? &camps_[static_cast<size_t>(e.camp)] : nullptr;
        const bool patrol = camp != nullptr && camp->route >= 0;
        const bool away = camp != nullptr && camp->dusk && !dusk_;   // patrouille du crépuscule, hors du crépuscule
        if (patrol) {   // il suit le centre de sa patrouille, à sa place dans le groupe
            const float a = unitFloat(e.seed) * 2.0f * kPi, r = 1.2f + 1.3f * unitFloat(hash32(e.seed));
            e.homeX = camp->x + std::cos(a) * r;
            e.homeZ = camp->z + std::sin(a) * r;
        }
        // Mort : le corps reste un moment ; bien plus tard, il revient à son
        // camp (seulement si le joueur est loin : on ne le voit pas revenir).
        if (e.mode == Enemy::Mode::Dead) {
            e.stateTime += dt;
            if (!away && e.stateTime > s.respawnTime && std::hypot(px - e.homeX, pz - e.homeZ) > 80.0f) rise(static_cast<int>(i));
            continue;
        }
        if (away && d > 60.0f) {   // le crépuscule fini : il se retire, hors de vue
            e.mode = Enemy::Mode::Dead;
            e.stateTime = 1.0e6f;
            e.speed = 0.0f;
            continue;
        }
        if (d > radius) continue;   // loin : immobile (personne ne regarde)
        active.push_back(static_cast<int>(i));
        const EnemyKindInfo& k = info(e.kind);
        e.idleTime += dt;
        e.stateTime += dt;
        e.timer -= dt;
        e.cooldown = std::max(e.cooldown - dt, 0.0f);
        e.stun = std::max(e.stun - dt, 0.0f);
        e.flinchRest = std::max(e.flinchRest - dt, 0.0f);
        e.evadeRest = std::max(e.evadeRest - dt, 0.0f);
        e.castRest = std::max(e.castRest - dt, 0.0f);
        // Guerrier : bouclier levé dès que le joueur est près ; il l'ouvre pour frapper.
        const bool opening = e.mode == Enemy::Mode::Attack && (e.struck || e.stateTime > 0.4f * k.windup);
        const float up = e.kind == EnemyKind::Warrior && d < 5.0f && (e.mode == Enemy::Mode::Chase || e.mode == Enemy::Mode::Attack) && !opening ? 1.0f : 0.0f;
        e.guard += std::clamp(up - e.guard, -dt / 0.12f, dt / 0.2f);
        const float restless = isUndead(e.kind) ? restless_ : 1.0f;
        const float sight = s.sightDistance * k.sight * restless, leash = s.leashDistance * restless;
        const bool sees = targetable && d < sight;
        // Loup : s'enfuit gravement blessé, ou quand sa meute a perdu la moitié des siens.
        const bool campBroken = e.camp >= 0 && static_cast<size_t>(e.camp) < standing.size() &&
                                2 * standing[static_cast<size_t>(e.camp)] <= campSize_[static_cast<size_t>(e.camp)];
        // Porteur d'un éclat : toujours, dès qu'il voit le joueur.
        const bool runner = e.carrier && !e.chief;
        const bool afraid = runner || (e.kind == EnemyKind::Wolf && (e.health < 0.35f * static_cast<float>(e.healthMax) || campBroken));
        if (runner && sees && (e.mode == Enemy::Mode::Idle || e.mode == Enemy::Mode::Wander || e.mode == Enemy::Mode::Return)) {
            e.mode = Enemy::Mode::Flee;
            e.stateTime = 0.0f;
        }
        const float fromHome = std::hypot(e.x - e.homeX, e.z - e.homeZ);
        const float toPlayer = std::atan2(dx, dz);

        float want = 0.0f;       // vitesse voulue
        bool steer = false;      // tourner vers la cible
        float turnRate = 2.5f;   // rad/s
        switch (e.mode) {
            case Enemy::Mode::Hurt:
                // Sonné : repoussé (vitesse négative, freinée), puis il revient à la charge.
                e.speed += (0.0f - e.speed) * smoothFactor(5.0f, dt);
                if (std::fabs(e.speed) > 0.02f) move(e, dt, island, props, e.heading);
                if (e.stateTime >= kHurtTime && e.stun <= 0.0f) {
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
                want = s.runSpeed * k.speed * (runner && e.stateTime > kWinded ? 0.6f : 1.0f);   // essoufflé : on le rattrape, un coup le relance
                if (e.stateTime >= kFleeTime && (!runner || d > kLostDistance)) {
                    e.mode = Enemy::Mode::Return;
                    e.stateTime = 0.0f;
                }
                break;
            case Enemy::Mode::Evade:
                move(e, dt, island, props, e.heading);   // en arrière (vitesse négative), face au joueur
                if (e.stateTime >= kEvadeTime) {
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                    e.speed = 0.0f;
                }
                continue;
            case Enemy::Mode::Cast:
                e.heading += std::clamp(angleDelta(e.heading, toPlayer), -3.0f * dt, 3.0f * dt);
                e.speed = 0.0f;
                cast(static_cast<int>(i), dt, px, pz);
                continue;
            case Enemy::Mode::Rise:
                e.speed = 0.0f;
                if (e.stateTime >= kDeathTime) {
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                }
                continue;
            case Enemy::Mode::Leap:
                // Bond : droit sur l'endroit où était le joueur ; la morsure
                // porte à l'arrivée s'il y est encore.
                move(e, dt, island, props, e.heading);
                if (e.stateTime >= kLeapTime) {
                    // Atterrissage : morsure si le joueur est encore là.
                    const float landed = std::hypot(px - e.x, pz - e.z);
                    if (targetable && landed <= k.reach + 0.6f) strike(i);
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                    e.speed = 0.0f;
                    e.cooldown = 1.6f;
                }
                continue;
            case Enemy::Mode::Charge: {
                // Il gratte le sol en suivant le joueur des yeux, puis fonce
                // presque tout droit ; un tronc ou un rocher l'assomme.
                const float turn = (e.stateTime < kChargeWarn ? 4.0f : 0.6f) * dt;
                e.heading += std::clamp(angleDelta(e.heading, toPlayer), -turn, turn);
                if (e.stateTime < kChargeWarn) {
                    e.speed = 0.0f;
                    e.timer = kChargeWarn - e.stateTime + std::max(d - k.reach, 0.0f) / kChargeSpeed;
                    continue;
                }
                e.speed = kChargeSpeed;
                const float x0 = e.x, z0 = e.z, sx = std::sin(e.heading), sz = std::cos(e.heading);
                move(e, dt, island, props, e.heading);
                const bool hit = targetable && d <= k.reach && std::fabs(angleDelta(e.heading, toPlayer)) < 1.0f;
                if (hit) strike(i);
                if ((e.x - x0) * sx + (e.z - z0) * sz < 0.5f * kChargeSpeed * dt) {
                    stagger(static_cast<int>(i), kCrashStun);
                } else if (hit || e.stateTime >= kChargeWarn + kChargeRun) {
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                    e.cooldown = 1.5f;
                }
                continue;
            }
            case Enemy::Mode::Attack:
                // Coup : face au joueur ; il porte une fois, au bout de l'élan,
                // si le joueur est encore à portée et devant lui.
                e.heading += std::clamp(angleDelta(e.heading, toPlayer), -4.0f * dt, 4.0f * dt);
                e.speed += (0.0f - e.speed) * smoothFactor(8.0f, dt);
                if (!e.struck && e.stateTime >= k.windup) {
                    e.struck = true;
                    if (targetable && d <= k.reach + 0.45f && std::fabs(angleDelta(e.heading, toPlayer)) < 1.2f) strike(i);
                }
                if (e.stateTime >= k.windup + 0.5f * k.attackTime) {
                    e.mode = Enemy::Mode::Chase;
                    e.stateTime = 0.0f;
                    e.cooldown = (e.kind == EnemyKind::Warrior ? 1.4f : e.kind == EnemyKind::Panther ? 1.8f : 0.6f) + 0.6f * unitFloat(hash32(e.seed + static_cast<std::uint32_t>(e.idleTime * 10.0f)));
                }
                continue;
            case Enemy::Mode::Chase:
                if (!targetable || d > sight * 1.8f || fromHome > leash) {
                    e.mode = Enemy::Mode::Return;   // perdu de vue, ou trop loin du camp
                    break;
                }
                if (afraid) {
                    e.mode = Enemy::Mode::Flee;
                    e.stateTime = 0.0f;
                    break;
                }
                // Chef de l'histoire : son coup à lui, de temps en temps (la Voix, plus souvent à mi-vie).
                if (e.move != Enemy::Move::None && e.castRest <= 0.0f && d < kShockRange) {
                    e.mode = Enemy::Mode::Cast;
                    e.stateTime = 0.0f;
                    e.castRest = e.move == Enemy::Move::Voice && 2 * e.health < e.healthMax ? 5.5f : 8.0f;
                    ++e.casts;
                    continue;
                }
                // Pas son tour (ou panthère qui vient de mordre) : il tourne
                // autour du joueur, à distance, face à lui.
                if (const float hold = 2.9f + 0.8f * unitFloat(hash32(e.seed + 9U));
                    (!e.front || (e.kind == EnemyKind::Panther && e.cooldown > 0.0f)) && d < hold + 0.4f) {
                    e.heading += std::clamp(angleDelta(e.heading, toPlayer), -5.0f * dt, 5.0f * dt);
                    e.speed += (0.8f * s.walkSpeed * k.speed - e.speed) * smoothFactor(4.0f, dt);
                    const float inward = std::clamp((d - hold) / 0.8f, -0.8f, 0.8f);   // 0 : droit de côté
                    move(e, dt, island, props, toPlayer + ((e.seed & 1U) != 0U ? 0.5f : -0.5f) * kPi * (1.0f - inward));
                    continue;
                }
                // Sanglier : à bonne distance, face au joueur, il charge.
                if (e.kind == EnemyKind::Boar && e.front && e.cooldown <= 0.0f && d >= kChargeMin && d <= kChargeMax &&
                    std::fabs(angleDelta(e.heading, toPlayer)) < 0.5f) {
                    e.mode = Enemy::Mode::Charge;
                    e.stateTime = 0.0f;
                    e.timer = kChargeWarn;
                    continue;
                }
                // Araignée, panthère : de 2,4 à 4,8 m, face au joueur, elle
                // bondit (en moyenne au bout d'une demi-seconde ; la panthère, presque aussitôt).
                if ((e.kind == EnemyKind::Spider || e.kind == EnemyKind::Panther) && e.front && e.cooldown <= 0.0f && d >= kLeapMin && d <= kLeapMax &&
                    std::fabs(angleDelta(e.heading, toPlayer)) < 0.5f &&
                    unitFloat(hash32(e.seed ^ static_cast<std::uint32_t>(e.idleTime * 60.0f))) < (e.kind == EnemyKind::Panther ? 6.0f : 2.0f) * dt) {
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
                turnRate = e.guard > 0.0f ? 2.5f : 5.0f;   // derrière son bouclier, il pivote lentement : on peut le contourner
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
                if (sees && !afraid && fromHome < 0.7f * leash) {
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
                if (patrol) {   // en marche avec sa patrouille (plus vite s'il est en retard)
                    e.targetX = e.homeX;
                    e.targetZ = e.homeZ;
                    steer = true;
                    want = fromHome < 0.8f ? 0.0f : s.walkSpeed * k.speed * (fromHome > 4.0f ? 1.6f : 1.05f);
                    e.mode = want > 0.0f ? Enemy::Mode::Wander : Enemy::Mode::Idle;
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
        if (std::fabs(e.speed) > 0.02f) move(e, dt, island, props, e.heading);
    }
    // Les squelettes proches ne se marchent pas dessus.
    for (size_t a = 0; a < active.size(); ++a) {
        for (size_t b = a + 1; b < active.size(); ++b) {
            Enemy& p = enemies_[static_cast<size_t>(active[a])];
            Enemy& q = enemies_[static_cast<size_t>(active[b])];
            const float dx = q.x - p.x, dz = q.z - p.z, d = std::hypot(dx, dz);
            const float minD = info(p.kind).radius + info(q.kind).radius + 0.15f;
            if (d >= minD) continue;
            // Au même point (relevés ensemble à leur camp) : de côté. Jamais
            // poussé dans l'eau ni sur une pente raide : il y resterait.
            const float push = 0.5f * (minD - d), ux = (d > 1e-4f ? dx / d : 1.0f) * push, uz = (d > 1e-4f ? dz / d : 0.0f) * push;
            if (walkable(island, p.x - ux, p.z - uz)) {
                p.x -= ux;
                p.z -= uz;
            }
            if (walkable(island, q.x + ux, q.z + uz)) {
                q.x += ux;
                q.z += uz;
            }
        }
    }
    updateShocks(dt, px, pz, targetable, strikes);
}

void EnemyCamps::slip(float x, float z) {
    for (Shock& w : shocks_) {
        if (std::fabs(std::hypot(x - w.x, z - w.z) - w.radius) < 1.0f) w.passed = true;
    }
}

void EnemyCamps::swing(float x, float z, float facing) {
    for (Enemy& e : enemies_) {
        const bool free = e.mode == Enemy::Mode::Chase || (e.mode == Enemy::Mode::Attack && e.stateTime < 0.5f * info(e.kind).windup);
        if (e.kind != EnemyKind::Rogue || !free || e.evadeRest > 0.0f) continue;
        const float d = std::hypot(e.x - x, e.z - z);
        if (d > 2.8f || std::fabs(angleDelta(facing, std::atan2(e.x - x, e.z - z))) > 1.3f) continue;
        // Trois fois sur quatre, puis il lui faut souffler.
        const bool evades = unitFloat(hash32(e.seed ^ static_cast<std::uint32_t>(e.idleTime * 60.0f))) < 0.75f;
        e.evadeRest = evades ? 2.0f : 0.8f;
        if (!evades) continue;
        e.mode = Enemy::Mode::Evade;
        e.stateTime = 0.0f;
        e.heading = std::atan2(x - e.x, z - e.z);
        e.speed = -6.0f;
        e.cooldown = 0.2f;
    }
}

bool EnemyCamps::wards(int index, float fromX, float fromZ, bool heavy) {
    if (index < 0 || static_cast<size_t>(index) >= enemies_.size()) return false;
    Enemy& e = enemies_[static_cast<size_t>(index)];
    if (e.guard < 0.6f || std::fabs(angleDelta(e.heading, std::atan2(fromX - e.x, fromZ - e.z))) > 1.2f) return false;
    if (heavy) {
        e.blocked = 0;
        stagger(index, 1.5f);
        return false;
    }
    e.speed = -1.2f;
    if (++e.blocked >= 3) {
        e.blocked = 0;
        stagger(index, 1.5f);
    }
    return true;
}

bool EnemyCamps::hurt(int index, int damage, float fromX, float fromZ, float time) {
    if (index < 0 || static_cast<size_t>(index) >= enemies_.size()) return false;
    Enemy& e = enemies_[static_cast<size_t>(index)];
    if (!e.alive()) return false;
    e.health -= damage;
    e.lastHit = time;
    if (e.health <= 0) {
        e.health = 0;
        e.mode = Enemy::Mode::Dead;
        e.stateTime = 0.0f;
        e.speed = 0.0f;
        return true;
    }
    // Il ne sursaute pas à chaque coup, sinon on le tiendrait sonné en
    // frappant sans arrêt ; déjà sonné, il le reste le temps prévu.
    if (e.flinchRest > 0.0f || e.stun > 0.0f) return false;
    e.flinchRest = e.chief || e.kind == EnemyKind::Bear ? 3.5f : 1.6f;
    e.heading = std::atan2(fromX - e.x, fromZ - e.z);   // il se tourne vers celui qui frappe
    e.stateTime = 0.0f;
    e.mode = Enemy::Mode::Hurt;
    e.speed = -2.2f;   // repoussé en arrière
    e.cooldown = std::max(e.cooldown, e.kind == EnemyKind::Warrior ? 1.0f : 0.3f);   // le guerrier se remet en garde
    return false;
}

void EnemyCamps::stagger(int index, float seconds) {
    if (index < 0 || static_cast<size_t>(index) >= enemies_.size()) return;
    Enemy& e = enemies_[static_cast<size_t>(index)];
    if (!e.alive()) return;
    e.mode = Enemy::Mode::Hurt;
    e.stateTime = 0.0f;
    e.stun = seconds;
    e.speed = -2.6f;
}

bool EnemyCamps::rise(int index) {
    if (index < 0 || static_cast<size_t>(index) >= enemies_.size()) return false;
    Enemy& e = enemies_[static_cast<size_t>(index)];
    if (e.alive() || e.laid || e.camp < 0) return false;
    e.raised = false;
    e.mode = Enemy::Mode::Idle;
    e.x = e.homeX;
    e.z = e.homeZ;
    e.health = e.healthMax;
    e.speed = 0.0f;
    e.timer = 3.0f;
    e.stateTime = 0.0f;
    return true;
}

void EnemyCamps::raise(int index) {
    Enemy& e = enemies_[static_cast<size_t>(index)];
    e.mode = Enemy::Mode::Rise;
    e.stateTime = 0.0f;
    e.health = e.healthMax / 2;
    e.stun = e.guard = 0.0f;
    e.raised = true;
}

void EnemyCamps::dismiss() {
    while (!enemies_.empty() && enemies_.back().camp < 0) enemies_.pop_back();
}

int EnemyCamps::summon(EnemyKind kind, float x, float z, float toX, float toZ) {
    Enemy e;
    e.kind = kind;
    e.mode = Enemy::Mode::Rise;
    e.x = e.homeX = x;
    e.z = e.homeZ = z;
    e.heading = std::atan2(toX - x, toZ - z);
    e.health = e.healthMax = info(kind).health;
    e.raised = true;
    enemies_.push_back(e);
    return static_cast<int>(enemies_.size()) - 1;
}

bool EnemyCamps::layDown(int index) {
    if (index < 0 || static_cast<size_t>(index) >= enemies_.size()) return false;
    Enemy& e = enemies_[static_cast<size_t>(index)];
    e.laid = true;
    if (!e.alive()) return false;
    e.mode = Enemy::Mode::Dead;
    e.health = 0;
    e.speed = 0.0f;
    e.stateTime = 0.0f;
    return true;
}

}  // namespace world
