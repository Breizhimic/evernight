#include "world/props.h"

#include "world/angles.h"
#include "world/island.h"
#include "world/noise.h"
#include "world/rivers.h"
#include "world/roads.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

constexpr float kSpawnClearance = 3.0f;   // m libres autour du départ
constexpr float kGap = 0.4f;              // m minimum entre deux objets
constexpr float kRockSlot = 4.0f;         // m : places des rochers
constexpr float kTreeSlot = 2.0f;         // m : places des arbres
constexpr float kWoodSlot = 4.0f;         // m : places des souches et troncs couchés
constexpr float kTreeSpacing = 1.4f;      // m minimum entre deux troncs

// Suite de nombres pseudo-aléatoires reproductible (même graine = même île).
struct Random {
    std::uint32_t state;
    float next() {
        state = hash32(state + 0x9e3779b9U);
        return unitFloat(state);
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};

// Vrai si `free` l'est au centre et sur tout le tour d'une emprise (un point
// par mètre) : ses coins ne suffisent pas, un chemin ou un ruisseau plus
// étroit qu'elle passerait dessous.
template <typename Free>
bool clearAround(float x, float z, float halfX, float halfZ, Free free) {
    if (!free(x, z)) return false;
    const int nx = static_cast<int>(std::ceil(2.0f * halfX)), nz = static_cast<int>(std::ceil(2.0f * halfZ));
    for (const float side : {-1.0f, 1.0f}) {
        for (int i = 0; i <= nx; ++i) {
            if (!free(x + halfX * (2.0f * static_cast<float>(i) / static_cast<float>(nx) - 1.0f), z + side * halfZ)) return false;
        }
        for (int i = 1; i < nz; ++i) {
            if (!free(x + side * halfX, z + halfZ * (2.0f * static_cast<float>(i) / static_cast<float>(nz) - 1.0f))) return false;
        }
    }
    return true;
}

bool onLand(const Island& island, float x, float z, float radius) {
    // Centre et 8 points du pourtour sur la terre ferme.
    if (island.coastDistance(x, z) >= 0.0f) return false;
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * kPi / 4.0f;
        if (island.coastDistance(x + std::cos(a) * radius, z + std::sin(a) * radius) >= 0.0f) return false;
    }
    return true;
}

float distance(float ax, float az, float bx, float bz) {
    return std::hypot(ax - bx, az - bz);
}

// Devant la porte d'une forge, d'une auberge, d'une chapelle : la place de son
// marchand (Merchants::place), que ni maison ni lampadaire ne prend.
bool porchOf(const Prop& h, Prop& porch) {
    if (!h.doorSouth || h.building == BuildingType::Tower) return false;
    porch = Prop{};
    porch.kind = PropKind::Building;
    porch.z = h.z + h.halfZ + 1.5f;
    porch.halfZ = 1.3f;
    switch (h.trade) {
        case Trade::Forge:
            porch.x = h.x - h.halfX + forgeBayOffset(h);
            porch.halfX = 1.8f;
            return true;
        case Trade::Inn:
        case Trade::Chapel:
            porch.x = h.x - h.halfX + doorOffset(h);
            porch.halfX = 1.0f;
            return true;
        default:
            return false;
    }
}

int floorDiv(float v, float size) {
    return static_cast<int>(std::floor(v / size));
}

// « a passe avant b » : priorité (hasard), puis coordonnées pour départager.
bool before(std::uint32_t pa, int ax, int az, std::uint32_t pb, int bx, int bz) {
    if (pa != pb) return pa > pb;
    return ax != bx ? ax < bx : az < bz;
}

}  // namespace

struct PropPlacement::Candidate {
    Prop prop;
    std::uint32_t priority = 0;
};

PropPlacement::PropPlacement(const Island& island, const PropSettings& s, float spawnX, float spawnZ)
    : island_(island), settings_(s), spawnX_(spawnX), spawnZ_(spawnZ) {
    Random rng{hash32(s.seed * 2654435761U + island.seed())};
    const float r = island.radius();

    // Île de test : cercle de colonnes (ruine) et socle du brasier en son
    // centre, à mi-chemin entre le centre et le nord.
    if (s.columns > 0 && !island.hasMap()) {
        const float cx = rng.range(-0.2f, 0.2f) * r;
        const float cz = -0.35f * r;
        ruinX_ = cx;
        ruinZ_ = cz;
        ruinRadius_ = s.ringRadius + 1.5f;
        const float start = rng.range(0.0f, 2.0f * kPi);
        for (int i = 0; i < s.columns; ++i) {
            const float a = start + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(s.columns);
            Prop p;
            p.kind = PropKind::Column;
            p.x = cx + std::cos(a) * s.ringRadius;
            p.z = cz + std::sin(a) * s.ringRadius;
            p.radius = s.columnRadius * 1.35f;   // base plus large que le fût
            p.broken = rng.next() < s.brokenChance;
            p.height = rng.range(s.columnHeightMin, s.columnHeightMax) * (p.broken ? rng.range(0.35f, 0.7f) : 1.0f);
            p.yaw = rng.range(0.0f, 2.0f * kPi);
            p.seed = hash32(s.seed + static_cast<std::uint32_t>(i) * 7919U + 1U);
            if (onLand(island_, p.x, p.z, p.radius) && distance(p.x, p.z, spawnX, spawnZ) > p.radius + kSpawnClearance) {
                landmarks_.push_back(p);
            }
        }
        Prop b;
        b.kind = PropKind::Column;
        b.brazier = true;
        b.x = cx;
        b.z = cz;
        b.radius = 0.55f;
        b.height = 0.85f;
        b.yaw = rng.range(0.0f, 2.0f * kPi);
        b.seed = hash32(s.seed + 4242U);
        if (onLand(island_, b.x, b.z, b.radius) && distance(b.x, b.z, spawnX, spawnZ) > b.radius + kSpawnClearance) {
            landmarks_.push_back(b);
        }
    }

    for (Prop& l : landmarks_) l.y = island_.heightAt(l.x, l.z);

    // Lieux de la carte : une pierre levée (colonne intacte) au centre, en
    // attendant les vrais bâtiments. Rangées par case : chaque case ne lit
    // que les siennes.
    for (const PlaceArea& place : island_.places()) {
        if (place.marker <= 0.0f || island_.coastDistance(place.x, place.z) > -2.0f) continue;
        Prop p;
        p.kind = PropKind::Column;
        p.x = place.x;
        p.z = place.z;
        p.radius = 0.5f;
        p.height = place.marker;
        p.seed = hash32(static_cast<std::uint32_t>(std::lround(place.x * 7.0f)) ^ static_cast<std::uint32_t>(std::lround(place.z * 13.0f)));
        p.yaw = unitFloat(p.seed) * 2.0f * kPi;
        p.y = island_.heightAt(p.x, p.z);
        addMarker(p);

    }

    // Maisons, alignées sur les axes (façades au sud ou au nord, faîte
    // est-ouest). Lieu remarquable, fort : en couronne autour de la place.
    // Ville : d'abord autour de la place (façade vers elle), puis le long
    // des rues et des routes de la ville, du centre vers le bord, porte côté
    // rue. Un emplacement est sauté si la maison tomberait sur une rue, dans
    // l'eau, sur une pente, hors de la clairière, ou chevaucherait une
    // voisine.
    float houseRadius = 0.0f;
    const RoadNetwork* roads = island_.roads();
    struct Box {
        float x0, x1, z0, z1;
    };
    std::vector<Box> routeBoxes;
    if (roads) {
        for (const RoadNetwork::Route& route : roads->routes()) {
            Box b{route.x[0], route.x[0], route.z[0], route.z[0]};
            for (size_t i = 1; i < route.x.size(); ++i) {
                b.x0 = std::min(b.x0, route.x[i]);
                b.x1 = std::max(b.x1, route.x[i]);
                b.z0 = std::min(b.z0, route.z[i]);
                b.z1 = std::max(b.z1, route.z[i]);
            }
            routeBoxes.push_back(b);
        }
    }
    for (const PlaceArea& place : island_.places()) {
        if (place.houses <= 0) continue;
        const std::uint32_t placeSeed = hash32(static_cast<std::uint32_t>(std::lround(place.x * 3.0f)) * 0x9e3779b9U ^
                                               static_cast<std::uint32_t>(std::lround(place.z * 5.0f)));
        Random houseRng{placeSeed};
        // Emplacements : point d'appui, direction (unitaire) où la maison
        // s'en écarte, écart jusqu'à son bord.
        struct Slot {
            float ax, az, nx, nz, gap;
        };
        std::vector<Slot> slots;
        const bool town = place.site == Site::Town && place.kind != 3;
        const float start = houseRng.range(0.0f, 2.0f * kPi);
        // Couronnes autour de la place : une seule en ville (la suite le long
        // des rues), deux sinon si les maisons ne tiennent pas dans la première.
        const int perRing = town ? std::min(place.houses, std::max(4, static_cast<int>(2.0f * kPi * (place.plaza + 6.0f) / 9.0f)))
                                 : place.houses;
        for (int ring = 0; ring < (town ? 1 : 2); ++ring) {
            for (int k = 0; k < perRing; ++k) {
                const float angle = start + 2.0f * kPi * (static_cast<float>(k) + 0.5f * static_cast<float>(ring)) / static_cast<float>(perRing) +
                                    houseRng.range(-0.12f, 0.12f);
                const float reach = std::max(place.plaza, 4.0f) + 2.0f + static_cast<float>(ring) * 9.0f;
                slots.push_back(Slot{place.x, place.z, std::cos(angle), std::sin(angle), reach});
            }
        }
        if (town && roads) {
            // Le long des rues : un emplacement tous les ~3 m de chaque côté,
            // les plus proches du centre d'abord.
            std::vector<std::pair<float, Slot>> along;
            const auto& routes = roads->routes();
            for (size_t ri = 0; ri < routes.size(); ++ri) {
                const Box& b = routeBoxes[ri];
                if (b.x1 < place.x - place.radius || b.x0 > place.x + place.radius || b.z1 < place.z - place.radius ||
                    b.z0 > place.z + place.radius) {
                    continue;
                }
                const RoadNetwork::Route& route = routes[ri];
                float walked = 0.0f, nextSlot = 0.0f;
                for (size_t i = 1; i < route.x.size(); ++i) {
                    const float dx = route.x[i] - route.x[i - 1], dz = route.z[i] - route.z[i - 1];
                    const float len = std::hypot(dx, dz);
                    walked += len;
                    if (walked < nextSlot || len < 1e-3f) continue;
                    nextSlot = walked + 3.0f;
                    const float d = std::hypot(route.x[i] - place.x, route.z[i] - place.z);
                    if (d > place.radius || d < place.plaza) continue;
                    for (float side : {1.0f, -1.0f}) {
                        along.push_back({d + houseRng.range(0.0f, 4.0f),
                                         Slot{route.x[i], route.z[i], -dz / len * side, dx / len * side, route.halfWidth * 1.4f + 0.3f}});
                    }
                }
            }
            std::sort(along.begin(), along.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (const auto& [d, slot] : along) slots.push_back(slot);
        }
        // Bâtiments de métier (towns.ini) et lieux d'Azgaar de la ville (à
        // leur nom), dans l'ordre : chapelle, lieux d'Azgaar, auberges,
        // forges, écuries. Chacun prend le premier emplacement qui lui
        // convient, porte au sud (façade visible) : chapelle et auberge près
        // de la place, forge le long d'une rue, écurie vers le bord.
        struct Wanted {
            Trade trade;
            int place;   // lieu d'Azgaar (-1 : aucun)
        };
        std::vector<Wanted> wanted;
        const PropSettings::TownBuildings& trades = s.townBuildings[place.kind == 3 ? 3 : std::min<int>(place.tier, 2)];
        if (place.site == Site::Town) {
            int inns = trades.inns;
            for (int i = 0; i < trades.chapels; ++i) wanted.push_back({Trade::Chapel, -1});
            for (const auto& [index, trade] : place.halls) {
                wanted.push_back({trade, index});
                if (trade == Trade::Inn) --inns;
            }
            for (int i = 0; i < inns; ++i) wanted.push_back({Trade::Inn, -1});
            for (int i = 0; i < trades.forges; ++i) wanted.push_back({Trade::Forge, -1});
            for (int i = 0; i < trades.stables; ++i) wanted.push_back({Trade::Stable, -1});
        }
        const size_t ringSlots = static_cast<size_t>(perRing) * (town ? 1U : 2U);
        // Une chapelle, une auberge sans place près du centre (rivière, mer,
        // routes) va plus loin, même au bord d'une rue nord-sud.
        auto outlying = [&](Trade t, const Slot& slot, bool ring) {
            return (t == Trade::Chapel || t == Trade::Inn) && !ring && std::hypot(slot.ax - place.x, slot.az - place.z) >= 0.5f * place.radius;
        };
        auto fits = [&](Trade t, const Slot& slot, bool ring) {
            if (slot.nz > (outlying(t, slot, ring) ? 0.35f : -0.35f)) return false;   // porte au nord : cachée
            const float d = std::hypot(slot.ax - place.x, slot.az - place.z);
            switch (t) {
                case Trade::Forge: return !ring || !town;
                case Trade::Stable: return !town || d > 0.4f * place.radius;
                default: return true;
            }
        };
        std::vector<Prop> placed;
        const float apart = town ? 0.6f : 1.5f;   // en ville, des rangées presque jointives
        // Emprise libre : dans la clairière, au sec, hors des rues (ou
        // seulement hors des routes : étals sur la place), à plat, loin des
        // voisines. y : hauteur du sol au centre.
        auto roomFor = [&](const Prop& h, bool onPlaza, float& y) {
            // Ville fortifiée : rien à moins de 4,6 m du bord (l'enceinte, ses tours).
            if (std::hypot(h.x - place.x, h.z - place.z) + h.radius > place.radius - (place.walls ? 4.6f : 0.0f)) return false;
            y = island_.heightAt(h.x, h.z);
            for (const float cornerX : {-1.0f, 1.0f}) {
                for (const float cornerZ : {-1.0f, 1.0f}) {
                    if (std::fabs(island_.heightAt(h.x + cornerX * (h.halfX + 0.5f), h.z + cornerZ * (h.halfZ + 0.5f)) - y) >= 0.8f) return false;
                }
            }
            const auto free = [&](float x, float z) {
                const float onPath = onPlaza ? (roads ? roads->at(x, z) : 0.0f) : island_.pathAt(x, z);
                return onPath < 0.1f && island_.coastDistance(x, z) < -1.0f;
            };
            if (!clearAround(h.x, h.z, h.halfX + 0.5f, h.halfZ + 0.5f, free)) return false;
            for (const Prop& o : placed) {
                if (std::fabs(o.x - h.x) <= o.halfX + h.halfX + apart && std::fabs(o.z - h.z) <= o.halfZ + h.halfZ + apart) return false;
            }
            Prop porch;
            if (porchOf(h, porch)) {
                for (const Prop& o : placed) {
                    if (std::fabs(o.x - porch.x) <= o.halfX + porch.halfX && std::fabs(o.z - porch.z) <= o.halfZ + porch.halfZ) return false;
                }
            }
            return true;
        };
        auto commit = [&](const Prop& h) {
            if (h.trade != Trade::None && h.building != BuildingType::Tower) workshops_.push_back(h);
            Prop porch;
            if (porchOf(h, porch)) placed.push_back(porch);   // avant la maison : la chapelle doit rester la dernière (clocher)
            placed.push_back(h);
            houseRadius = std::max(houseRadius, h.radius);
            addMarker(h);
        };
        int houses = 0;
        bool towered = false;   // fort : sa tour est placée
        size_t from = 0;   // premier métier à essayer à cet emplacement
        for (size_t k = 0; k < slots.size() && houses < place.houses; ++k) {
            const Slot& slot = slots[k];
            Prop h;
            h.kind = PropKind::Building;
            h.seed = hash32(placeSeed + static_cast<std::uint32_t>(k) * 7919U);
            size_t want = wanted.size();
            for (size_t w = from; w < wanted.size() && want == wanted.size(); ++w) {
                if (fits(wanted[w].trade, slot, k < ringSlots)) want = w;
            }
            from = 0;
            h.trade = want < wanted.size() ? wanted[want].trade : Trade::None;
            // Sorte : une tour par fort (sa première maison), puis un
            // mélange ; repaire, mine : une cabane. Bâtiments de métier :
            // auberge en longère, guilde et maisons d'Azgaar en grande maison
            // de ville, forge, écurie et chapelle de plain-pied.
            const float pick = houseRng.next();
            switch (h.trade) {
                case Trade::Inn:
                    h.building = BuildingType::Longhouse;
                    h.halfX = houseRng.range(4.2f, 5.0f);
                    h.halfZ = houseRng.range(2.6f, 3.0f);
                    h.height = houseRng.range(4.8f, 5.2f);
                    h.roof = h.halfZ * 1.3f;
                    break;
                case Trade::Guild:
                case Trade::Market:
                case Trade::Customs:
                case Trade::Library:
                    h.building = BuildingType::Townhouse;
                    h.halfX = houseRng.range(2.8f, 3.2f);
                    h.halfZ = houseRng.range(3.6f, 4.2f);
                    h.height = houseRng.range(5.4f, 6.0f);
                    h.roof = h.halfX * 1.7f;
                    break;
                case Trade::Forge:
                    h.building = BuildingType::Cottage;
                    h.halfX = houseRng.range(2.8f, 3.2f);
                    h.halfZ = houseRng.range(2.2f, 2.5f);
                    h.height = houseRng.range(3.3f, 3.5f);   // murs hauts, toit bas : la baie se voit d'en haut
                    h.roof = h.halfZ * 1.0f;
                    break;
                case Trade::Stable:
                    h.building = BuildingType::Cottage;
                    h.halfX = houseRng.range(4.4f, 5.2f);
                    h.halfZ = houseRng.range(2.4f, 2.8f);
                    h.height = houseRng.range(3.2f, 3.4f);
                    h.roof = h.halfZ * 1.0f;
                    break;
                case Trade::Chapel:
                    h.building = BuildingType::Cottage;
                    h.halfX = houseRng.range(4.4f, 5.0f);
                    h.halfZ = houseRng.range(2.6f, 2.9f);
                    h.height = houseRng.range(4.4f, 4.8f);
                    h.roof = h.halfZ * 1.5f;
                    break;
                default:
                    if (place.site == Site::Camp || place.site == Site::Mine) {
                        h.building = BuildingType::Cottage;
                    } else if (place.kind == 3 && !towered) {
                        h.building = BuildingType::Tower;
                    } else {
                        h.building = pick < 0.4f ? BuildingType::Townhouse : pick < 0.75f ? BuildingType::Cottage : BuildingType::Longhouse;
                    }
                    switch (h.building) {
                        case BuildingType::Cottage:
                            h.halfX = houseRng.range(2.4f, 3.4f);
                            h.halfZ = houseRng.range(2.0f, 2.6f);
                            h.height = houseRng.range(2.5f, 2.9f);
                            h.roof = h.halfZ * houseRng.range(1.25f, 1.5f);
                            break;
                        case BuildingType::Townhouse:
                            h.halfX = houseRng.range(2.1f, 2.8f);
                            h.halfZ = houseRng.range(2.8f, 3.8f);
                            h.height = houseRng.range(4.6f, 5.2f);
                            h.roof = h.halfX * houseRng.range(1.5f, 1.8f);
                            break;
                        case BuildingType::Longhouse:
                            h.halfX = houseRng.range(3.4f, 4.4f);
                            h.halfZ = houseRng.range(2.2f, 2.8f);
                            h.height = houseRng.range(4.4f, 5.0f);
                            h.roof = h.halfZ * houseRng.range(1.2f, 1.4f);
                            break;
                        case BuildingType::Tower:
                            h.halfX = h.halfZ = houseRng.range(2.3f, 2.9f);
                            h.height = houseRng.range(7.0f, 9.0f);
                            h.roof = houseRng.range(5.5f, 7.0f);
                            houseRng.next();   // autant de tirages qu'une maison : la forge d'après ne bouge pas
                            break;
                    }
                    break;
            }
            // Recul du centre de la maison : l'écart, plus la demi-épaisseur de
            // la maison dans cette direction (son coin le plus proche, si la
            // direction est en biais), plus la marge de 50 cm des contrôles.
            const float ax = std::fabs(slot.nx), az = std::fabs(slot.nz);
            const float back = slot.gap + (h.halfX + 0.5f) * ax + (h.halfZ + 0.5f) * az;
            h.x = slot.ax + slot.nx * back;
            h.z = slot.az + slot.nz * back;
            h.radius = std::hypot(h.halfX, h.halfZ);
            float y = 0.0f;
            if (!roomFor(h, false, y)) {
                if (outlying(h.trade, slot, k < ringSlots)) {   // trop grande pour cet emplacement : aux suivants
                    from = want + 1;
                    --k;
                }
                continue;
            }
            h.y = y;
            h.doorSouth = want < wanted.size() || h.z < slot.az;   // la porte donne sur la place, sur la rue
            commit(h);
            ++houses;
            towered = towered || h.building == BuildingType::Tower;
            // Chapelle : clocher rond à un bout de la nef (à l'ouest, sinon à
            // l'est ; sans clocher si aucun ne tient).
            if (h.trade == Trade::Chapel) {
                Prop bell = h;
                bell.building = BuildingType::Tower;
                bell.halfX = bell.halfZ = houseRng.range(1.9f, 2.2f);
                bell.height = houseRng.range(9.5f, 11.0f);
                bell.roof = houseRng.range(5.0f, 6.0f);
                bell.radius = bell.halfX * 1.42f;
                bell.seed = hash32(h.seed + 17U);
                for (float side : {-1.0f, 1.0f}) {
                    bell.x = h.x + side * (h.halfX + bell.halfX - 0.2f);
                    bell.z = h.z - 0.3f;
                    placed.pop_back();   // la nef touche son clocher
                    float by = 0.0f;
                    const bool ok = roomFor(bell, false, by);
                    placed.push_back(h);
                    if (!ok) continue;
                    bell.y = std::min(by, h.y);
                    commit(bell);
                    break;
                }
            }
            if (want < wanted.size()) {
                if (wanted[want].place >= 0) named_.push_back(NamedBuilding{wanted[want].place, h.x, h.z + h.halfZ + 1.2f});
                wanted.erase(wanted.begin() + static_cast<std::ptrdiff_t>(want));
            }
            // Lumières : fenêtres éclairées (une lumière par façade, devant
            // elle), lanterne près de la porte (même tirage que le rendu ;
            // toujours à l'auberge, jamais à la chapelle, à la forge, à
            // l'écurie), foyer de la forge.
            const bool tower = h.building == BuildingType::Tower;
            const bool lantern = h.doorSouth && !tower && h.trade != Trade::Chapel && h.trade != Trade::Forge && h.trade != Trade::Stable;
            float glow = tower ? 0.5f : (h.building == BuildingType::Cottage ? 0.75f : 1.0f);
            if (h.trade == Trade::Inn) glow = 1.3f;
            if (h.trade == Trade::Stable) glow = 0.0f;
            for (float side : {1.0f, -1.0f}) {
                if (glow <= 0.0f) break;
                LightPoint l;
                l.kind = LightPoint::Kind::Window;
                l.x = h.x;
                l.y = h.y + 1.4f;
                l.z = h.z + side * (h.halfZ + 0.9f);
                l.radius = tower ? 3.0f : h.halfX + 2.5f;
                l.intensity = glow * (side > 0.0f ? 1.0f : 0.8f);
                lights_.push_back(l);
            }
            if (lantern && (h.trade == Trade::Inn || unitFloat(hash2(5, 0, h.seed + 131U)) < 0.5f)) {
                LightPoint l;
                l.kind = LightPoint::Kind::Lantern;
                l.x = h.x + h.halfX + 0.35f;
                l.y = h.y + 1.5f;
                l.z = h.z + h.halfZ + 0.55f;
                l.radius = 6.0f;
                l.intensity = 1.3f;
                l.phase = unitFloat(h.seed) * 6.28f;
                lights_.push_back(l);
            }
            if (h.trade == Trade::Forge) {
                LightPoint l;
                l.kind = LightPoint::Kind::Lantern;
                l.x = h.x;
                l.y = h.y + 0.8f;
                l.z = h.z + h.halfZ + 0.6f;
                l.radius = 7.0f;
                l.intensity = 1.8f;
                l.flicker = 1.3f;
                l.glow = 1.2f;
                l.phase = unitFloat(h.seed + 3U) * 6.28f;
                lights_.push_back(l);
            }
        }
        // Étals de marché : en cercle sur la place, hors des rues qui la
        // traversent, comptoir vers le sud.
        if (place.site == Site::Town && trades.stalls > 0 && place.plaza >= 6.0f) {
            const float a0 = houseRng.range(0.0f, 2.0f * kPi);
            for (int i = 0; i < trades.stalls; ++i) {
                const float a = a0 + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(trades.stalls);
                Prop st;
                st.kind = PropKind::Building;
                st.building = BuildingType::Cottage;
                st.trade = Trade::Stall;
                st.seed = hash32(placeSeed + 7777U + static_cast<std::uint32_t>(i) * 131U);
                st.halfX = houseRng.range(1.25f, 1.45f);
                st.halfZ = houseRng.range(0.7f, 0.8f);
                st.height = 2.1f;
                st.roof = 0.5f;
                st.radius = std::hypot(st.halfX, st.halfZ);
                st.x = place.x + std::cos(a) * place.plaza * 0.62f;
                st.z = place.z + std::sin(a) * place.plaza * 0.62f;
                float y = 0.0f;
                if (std::hypot(st.x - place.x, st.z - place.z) < st.radius + 1.5f || !roomFor(st, true, y)) continue;
                st.y = y;
                commit(st);
            }
        }
        // Enceinte (ville fortifiée) : l'enveloppe convexe des maisons élargie
        // de 5 m (au plus au bord de la ville), en tronçons de ~1,2 m ;
        // ouverte sur l'eau, les ponts, là où passe une route ou une rue
        // principale (portes ; les ruelles s'arrêtent au mur) et vers le
        // quai ; une tour à chaque bout de muraille et toutes les ~22 m. Une
        // muraille de moins de 5 m n'est pas construite.
        if (place.walls && !placed.empty()) {
            std::vector<std::pair<float, float>> cloud;
            for (const Prop& o : placed) {
                for (float sx : {-1.0f, 1.0f}) {
                    for (float sz : {-1.0f, 1.0f}) {
                        cloud.emplace_back(o.x + sx * (o.halfX + 5.0f), o.z + sz * o.halfZ);
                        cloud.emplace_back(o.x + sx * o.halfX, o.z + sz * (o.halfZ + 5.0f));
                        cloud.emplace_back(o.x + sx * (o.halfX + 3.54f), o.z + sz * (o.halfZ + 3.54f));
                    }
                }
            }
            // Enveloppe convexe (chaîne monotone d'Andrew), sens trigonométrique.
            std::sort(cloud.begin(), cloud.end());
            std::vector<std::pair<float, float>> hull(2 * cloud.size());
            size_t h = 0;
            auto cross = [](const std::pair<float, float>& o, const std::pair<float, float>& a, const std::pair<float, float>& b) {
                return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first);
            };
            for (size_t k = 0; k < cloud.size(); ++k) {
                while (h >= 2 && cross(hull[h - 2], hull[h - 1], cloud[k]) <= 0.0f) --h;
                hull[h++] = cloud[k];
            }
            for (size_t k = cloud.size() - 1, low = h + 1; k-- > 0;) {
                while (h >= low && cross(hull[h - 2], hull[h - 1], cloud[k]) <= 0.0f) --h;
                hull[h++] = cloud[k];
            }
            hull.resize(h - 1);
            for (auto& v : hull) {   // au plus au bord de la ville
                const float d = std::hypot(v.first - place.x, v.second - place.z), most = place.radius - 1.4f;
                if (d > most) {
                    v.first = place.x + (v.first - place.x) * most / d;
                    v.second = place.z + (v.second - place.z) * most / d;
                }
            }
            float perimeter = 0.0f;
            for (size_t k = 0; k < hull.size(); ++k) {
                const auto& a = hull[k];
                const auto& b = hull[(k + 1) % hull.size()];
                perimeter += std::hypot(b.first - a.first, b.second - a.second);
            }
            const int count = std::max(12, static_cast<int>(std::ceil(perimeter / 1.2f)));
            const float piece = perimeter / static_cast<float>(count);
            // Tronçons : milieu et direction le long de l'enveloppe.
            std::vector<float> px(static_cast<size_t>(count)), pz(static_cast<size_t>(count)), ex(static_cast<size_t>(count)), ez(static_cast<size_t>(count));
            {
                size_t edge = 0;
                float edgeStart = 0.0f;
                for (int i = 0; i < count; ++i) {
                    const float at = (static_cast<float>(i) + 0.5f) * piece;
                    float length = 0.0f;
                    for (;;) {
                        const auto& a = hull[edge];
                        const auto& b = hull[(edge + 1) % hull.size()];
                        length = std::hypot(b.first - a.first, b.second - a.second);
                        if (at <= edgeStart + length || edge + 1 == hull.size()) break;
                        edgeStart += length;
                        ++edge;
                    }
                    const auto& a = hull[edge];
                    const auto& b = hull[(edge + 1) % hull.size()];
                    const float t = std::clamp((at - edgeStart) / std::max(length, 1e-4f), 0.0f, 1.0f);
                    px[static_cast<size_t>(i)] = a.first + (b.first - a.first) * t;
                    pz[static_cast<size_t>(i)] = a.second + (b.second - a.second) * t;
                    ex[static_cast<size_t>(i)] = (b.first - a.first) / std::max(length, 1e-4f);
                    ez[static_cast<size_t>(i)] = (b.second - a.second) / std::max(length, 1e-4f);
                }
            }
            static constexpr float kHeights[3] = {3.4f, 4.2f, 5.0f};
            const float wallHeight = kHeights[std::min<int>(place.tier, 2)];
            const auto tint = static_cast<std::uint8_t>(hash32(placeSeed + 61U) % 4U);
            auto pointAt = [&](int i, float& x, float& z) {
                x = px[static_cast<size_t>(i)];
                z = pz[static_cast<size_t>(i)];
            };
            auto wrap = [&](int i) { return ((i % count) + count) % count; };
            std::vector<char> shut(static_cast<size_t>(count), 1);
            for (int i = 0; i < count; ++i) {
                if (island_.coastDistance(px[static_cast<size_t>(i)], pz[static_cast<size_t>(i)]) > -0.8f ||
                    island_.bridgeAt(px[static_cast<size_t>(i)], pz[static_cast<size_t>(i)], nullptr)) {
                    shut[static_cast<size_t>(i)] = 0;
                }
            }
            // Ouvre les tronçons que coupe le segment (ax,az)-(bx,bz), et leurs
            // voisins jusqu'à halfWidth.
            auto openAcross = [&](float ax, float az, float bx, float bz, float halfWidth) {
                const int reach = static_cast<int>(std::ceil(halfWidth / piece));
                for (int i = 0; i < count; ++i) {
                    const float half = 0.5f * piece;
                    const float cx = px[static_cast<size_t>(i)] - ex[static_cast<size_t>(i)] * half, cz = pz[static_cast<size_t>(i)] - ez[static_cast<size_t>(i)] * half;
                    const float dx = px[static_cast<size_t>(i)] + ex[static_cast<size_t>(i)] * half, dz = pz[static_cast<size_t>(i)] + ez[static_cast<size_t>(i)] * half;
                    auto side = [](float ox, float oz, float ux, float uz, float qx, float qz) { return (ux - ox) * (qz - oz) - (uz - oz) * (qx - ox); };
                    if ((side(ax, az, bx, bz, cx, cz) > 0.0f) == (side(ax, az, bx, bz, dx, dz) > 0.0f)) continue;
                    if ((side(cx, cz, dx, dz, ax, az) > 0.0f) == (side(cx, cz, dx, dz, bx, bz) > 0.0f)) continue;
                    for (int d = -reach; d <= reach; ++d) shut[static_cast<size_t>(wrap(i + d))] = 0;
                }
            };
            static const std::vector<RoadNetwork::Route> kNoRoutes;
            for (const RoadNetwork::Route& route : roads != nullptr ? roads->routes() : kNoRoutes) {
                if (route.kind == 4) continue;
                for (size_t j = 0; j + 1 < route.x.size(); ++j) {
                    if (std::hypot(route.x[j] - place.x, route.z[j] - place.z) > place.radius + 40.0f) continue;
                    openAcross(route.x[j], route.z[j], route.x[j + 1], route.z[j + 1], route.halfWidth + 1.4f);
                }
            }
            for (const Bridge& b : island_.bridges()) {   // chemin du quai
                if (b.pier && std::hypot(b.ax - place.x, b.az - place.z) < place.radius + 70.0f) openAcross(place.x, place.z, b.ax, b.az, 2.5f);
            }
            // Murailles : suites de tronçons fermés (en partant après une ouverture).
            int first = 0;
            while (first < count && shut[static_cast<size_t>(first)]) ++first;
            const bool whole = first == count;
            std::vector<char> covered(static_cast<size_t>(count), 0);
            std::vector<int> run;
            auto build = [&]() {
                const int len = static_cast<int>(run.size());
                if (len < 4) return;
                // Tour ronde sans porte au tronçon t : false si elle ne tient
                // pas (eau, route, maison).
                auto towerAt = [&](int t, Prop& tower) {
                    tower = Prop{};
                    tower.kind = PropKind::Building;
                    tower.building = BuildingType::Tower;
                    tower.seed = hash32(placeSeed + 9001U + static_cast<std::uint32_t>(t) * 977U);
                    Random tr{tower.seed};
                    tower.halfX = tower.halfZ = tr.range(1.9f, 2.2f);
                    tower.height = wallHeight + tr.range(2.6f, 3.6f);
                    tower.roof = tr.range(3.2f, 4.2f);
                    tower.radius = tower.halfX * 1.42f;
                    tower.doorSouth = false;   // pas de porte : on entre par la muraille
                    tower.battlements = true;
                    tower.species = tint;
                    pointAt(t, tower.x, tower.z);
                    tower.y = island_.heightAt(tower.x, tower.z);
                    bool free = island_.coastDistance(tower.x, tower.z) < -tower.halfX &&
                                clearAround(tower.x, tower.z, tower.halfX, tower.halfZ, [&](float x, float z) { return roads == nullptr || roads->at(x, z) < 0.1f; });
                    for (const Prop& o : placed) {
                        free = free && (std::fabs(o.x - tower.x) > o.halfX + tower.halfX + 0.3f || std::fabs(o.z - tower.z) > o.halfZ + tower.halfZ + 0.3f);
                    }
                    return free;
                };
                auto raise = [&](int t, const Prop& tower) {
                    commit(tower);
                    for (int d = -3; d <= 3; ++d) {   // tronçons sous la tour
                        float x, z;
                        pointAt(wrap(t + d), x, z);
                        if (std::hypot(x - tower.x, z - tower.z) < tower.halfX - 0.2f) covered[static_cast<size_t>(wrap(t + d))] = 1;
                    }
                };
                // Une muraille finit toujours par une tour : si elle ne tient
                // pas au bout (bord de l'eau, maison), la muraille est
                // raccourcie jusqu'à la première place libre ; deux tours qui
                // se toucheraient : pas de muraille.
                size_t lo = 0, hi = run.size() - 1;
                if (!whole) {
                    Prop first, last;
                    while (lo < run.size() && !towerAt(run[lo], first)) ++lo;
                    while (hi > lo && !towerAt(run[hi], last)) --hi;
                    if (hi <= lo || std::hypot(first.x - last.x, first.z - last.z) < first.halfX + last.halfX + 0.5f) return;
                    raise(run[lo], first);
                    raise(run[hi], last);
                }
                const std::vector<int> kept(run.begin() + static_cast<std::ptrdiff_t>(lo), run.begin() + static_cast<std::ptrdiff_t>(hi) + 1);
                // Tours entre les bouts (toutes les ~22 m), si elles tiennent.
                const int n = static_cast<int>(kept.size());
                const int between = (n - 1) / 18;
                for (int t = 1; t <= between + (whole ? 1 : 0); ++t) {
                    const int at = kept[static_cast<size_t>(t * (n - 1) / (between + 1 + (whole ? 1 : 0)))];
                    Prop tower;
                    if (towerAt(at, tower)) raise(at, tower);
                }
                for (int i : kept) {
                    if (covered[static_cast<size_t>(i)]) continue;
                    Prop w;
                    w.kind = PropKind::Wall;
                    pointAt(i, w.x, w.z);
                    w.y = island_.heightAt(w.x, w.z);
                    w.yaw = std::atan2(-ex[static_cast<size_t>(i)], ez[static_cast<size_t>(i)]);   // vers l'extérieur (sens trigonométrique)
                    w.halfX = 0.5f * piece + 0.04f;   // un peu de chevauchement : pas de fente
                    w.halfZ = 1.0f;   // 2 m : un chemin de ronde lisible vu d'en haut
                    w.height = wallHeight;
                    w.radius = 1.0f;
                    w.seed = hash32(placeSeed + static_cast<std::uint32_t>(i) * 2654435761U);
                    w.model = i;
                    w.species = tint;
                    addMarker(w);
                }
            };
            for (int k = 0; k < count; ++k) {
                const int i = wrap(first + 1 + k);
                if (shut[static_cast<size_t>(i)]) {
                    run.push_back(i);
                    continue;
                }
                build();
                run.clear();
            }
            build();
        }
    }

    for (const PlaceArea& place : island_.places()) placeSite(place);
    static const std::vector<RiverNetwork::Polyline> kNoRivers;
    for (const RiverNetwork::Polyline& river : island_.rivers() ? island_.rivers()->rivers() : kNoRivers) {
        if (!river.spring) continue;
        PlaceArea spring;
        spring.site = Site::Spring;
        spring.x = river.x[0];
        spring.z = river.z[0];
        spring.plaza = river.halfWidth[0];
        placeSite(spring);
    }

    // Plus grandes emprises possibles : portée des recherches de voisins.
    float modelMax = 0.0f;
    for (float f : s.modelFootprints) modelMax = std::max(modelMax, f * s.modelScaleMax);
    maxRockRadius_ = std::max(s.rockSizeMax, modelMax);
    float crownMax = 0.0f;
    for (const TreeSpecies& sp : s.species) crownMax = std::max(crownMax, sp.heightMax * sp.crown * 1.15f);
    maxRadius_ = std::max({maxRockRadius_, crownMax, s.columnRadius * 1.35f, 0.55f, houseRadius});

    // Carte : la couverture de forêt vient du biome (réglages mélangés).
    // Bornes des facteurs des biomes : tirages rejetés d'emblée sans calculer
    // le biome (le plus souvent).
    maxTrees_ = maxRocks_ = maxLone_ = 1.0f;
    if (island.hasBiomes()) {
        maxTrees_ = std::max(maxTrees_, island.biome(-1).trees);   // réglages des biomes sans section
        maxRocks_ = std::max(maxRocks_, island.biome(-1).rocks);
        maxLone_ = std::max(maxLone_, island.biome(-1).lone);
        for (const BiomeSettings& b : island.biomes()) {
            maxTrees_ = std::max(maxTrees_, b.trees);
            maxRocks_ = std::max(maxRocks_, b.rocks);
            maxLone_ = std::max(maxLone_, b.lone);
        }
    }
    placeRoadLamps();
}

void PropPlacement::addMarker(const Prop& p) {
    const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(floorDiv(p.x, kCellSize))) << 32) |
                              static_cast<std::uint32_t>(floorDiv(p.z, kCellSize));
    markers_[key].push_back(p);
}

const std::vector<Prop>& PropPlacement::markersIn(int cx, int cz) const {
    static const std::vector<Prop> none;
    const auto it = markers_.find((static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) | static_cast<std::uint32_t>(cz));
    return it == markers_.end() ? none : it->second;
}

std::vector<Prop> PropPlacement::structures() const {
    std::vector<Prop> out;
    for (const auto& cell : markers_) {
        for (const Prop& p : cell.second) {
            if (p.kind == PropKind::Building || p.kind == PropKind::Wall) out.push_back(p);
        }
    }
    return out;
}

void PropPlacement::placeRoadLamps() {
    // Lampadaires le long des routes : chaque route est parcourue, un
    // lampadaire posé tous les `spacing` m (un peu au hasard), en alternant
    // les côtés. L'écart dépend de la zone : près d'un lieu (ville, fort),
    // sur une grande route, sur un chemin d'une région éclairée ; ailleurs,
    // aucun (régions sauvages, plongées dans le noir).
    const PropSettings& s = settings_;
    const RoadNetwork* roads = island_.roads();
    if (!roads) return;
    const std::vector<PlaceArea>& places = island_.places();
    const float regionThreshold = 0.5f + (0.5f - std::clamp(s.lampRegions, 0.0f, 1.0f)) * 0.35f;
    Random rng{hash32(s.seed * 977U + 5U)};
    for (const RoadNetwork::Route& route : roads->routes()) {
        const size_t n = route.x.size();
        if (n < 2) continue;
        std::vector<float> along(n, 0.0f);
        for (size_t i = 1; i < n; ++i) along[i] = along[i - 1] + std::hypot(route.x[i] - route.x[i - 1], route.z[i] - route.z[i - 1]);
        const float total = along.back();
        size_t seg = 0;
        float side = rng.next() < 0.5f ? -1.0f : 1.0f;
        for (float pos = rng.range(2.0f, 10.0f); pos < total;) {
            while (seg + 2 < n && along[seg + 1] < pos) ++seg;
            const float span = std::max(along[seg + 1] - along[seg], 1e-4f);
            const float t = std::clamp((pos - along[seg]) / span, 0.0f, 1.0f);
            const float dx = (route.x[seg + 1] - route.x[seg]) / span, dz = (route.z[seg + 1] - route.z[seg]) / span;
            const float cx = route.x[seg] + dx * span * t, cz = route.z[seg] + dz * span * t;
            // Zone : près d'un lieu habité (et sa sorte), grande route, région éclairée.
            bool town = false;
            std::uint8_t townKind = 0;
            for (const PlaceArea& p : places) {
                if (p.houses > 0 && std::hypot(p.x - cx, p.z - cz) < p.radius + 70.0f) {
                    town = true;
                    townKind = p.kind;
                    break;
                }
            }
            float spacing = 0.0f;
            if (town) spacing = s.lampTown;
            else if (route.kind == 1) spacing = s.lampRoad;
            else if (fbm(cx * 0.0014f, cz * 0.0014f, s.seed + 4441U, 2) > regionThreshold) spacing = s.lampTrail;
            if (spacing <= 0.0f) {
                pos += 20.0f;
                continue;
            }
            pos += spacing * rng.range(0.85f, 1.15f);
            side = -side;
            Prop lamp;
            lamp.kind = PropKind::Lamp;
            lamp.x = cx - dz * side * (route.halfWidth + 0.7f);
            lamp.z = cz + dx * side * (route.halfWidth + 0.7f);
            lamp.radius = 0.25f;
            lamp.height = 2.6f;
            if (island_.coastDistance(lamp.x, lamp.z) > -1.5f || island_.bridgeAt(lamp.x, lamp.z, nullptr)) continue;
            if (island_.slopeAt(lamp.x, lamp.z) > 0.45f || roads->at(lamp.x, lamp.z) > 0.1f) continue;   // ni sur une autre route
            bool clear = true;
            const int lx = floorDiv(lamp.x, kCellSize), lz = floorDiv(lamp.z, kCellSize);
            for (int j = -1; j <= 1 && clear; ++j) {
                for (int i = -1; i <= 1 && clear; ++i) {
                    for (const Prop& o : markersIn(lx + i, lz + j)) {
                        Prop porch;
                        const bool hit = o.kind == PropKind::Building ? insideBuilding(o, lamp.x, lamp.z, 0.6f) || (porchOf(o, porch) && insideBuilding(porch, lamp.x, lamp.z, 0.6f))
                                                                      : distance(o.x, o.z, lamp.x, lamp.z) < o.radius + 1.0f;
                        if (hit) clear = false;
                    }
                }
            }
            if (!clear) continue;
            lamp.y = island_.heightAt(lamp.x, lamp.z);
            lamp.seed = hash32(static_cast<std::uint32_t>(std::lround(lamp.x * 11.0f)) ^ static_cast<std::uint32_t>(std::lround(lamp.z * 7.0f)));
            // Style selon la zone : villes (piliers, doubles lanternes de fer
            // forgé, potences), forts (braseros, torchères), grandes routes
            // (potences, piliers), chemins (torchères, potences).
            const float roll = unitFloat(hash32(lamp.seed + 3U));
            LampStyle style = LampStyle::Gallows;
            if (town && townKind == 3) style = roll < 0.5f ? LampStyle::Brazier : LampStyle::Torch;
            else if (town && townKind == 1) style = roll < 0.35f ? LampStyle::Double : roll < 0.75f ? LampStyle::Pillar : LampStyle::Gallows;
            else if (town) style = roll < 0.45f ? LampStyle::Pillar : roll < 0.6f ? LampStyle::Double : LampStyle::Gallows;
            else if (route.kind == 1) style = roll < 0.7f ? LampStyle::Gallows : LampStyle::Pillar;
            else style = roll < 0.6f ? LampStyle::Torch : LampStyle::Gallows;
            lamp.species = static_cast<std::uint8_t>(style);
            // Vers la route (potence) ; le long de la route (double lanterne).
            const float toX = (cx - lamp.x) / (route.halfWidth + 0.7f), toZ = (cz - lamp.z) / (route.halfWidth + 0.7f);
            lamp.yaw = std::atan2(toZ, toX);
            addMarker(lamp);
            // Lumière à la tête de chaque lanterne (même place que les glyphes).
            auto light = [&](float hx, float hy, float hz, float radius, float intensity, float flicker, float glow) {
                LightPoint l;
                l.kind = LightPoint::Kind::Lantern;
                l.x = hx;
                l.y = lamp.y + hy;
                l.z = hz;
                l.radius = radius;
                l.intensity = intensity;
                l.flicker = flicker;
                l.glow = glow;
                l.phase = unitFloat(hash32(lamp.seed + static_cast<std::uint32_t>(hx * 100.0f))) * 6.28f;
                lights_.push_back(l);
            };
            switch (style) {
                case LampStyle::Gallows: light(lamp.x + toX * 0.6f, 2.05f, lamp.z + toZ * 0.6f, 7.0f, 1.5f, 0.4f, 1.0f); break;
                case LampStyle::Pillar: light(lamp.x, 1.85f, lamp.z, 6.5f, 1.4f, 0.4f, 1.0f); break;
                case LampStyle::Double:
                    light(lamp.x - toZ * 0.65f, 2.35f, lamp.z + toX * 0.65f, 6.0f, 1.1f, 0.4f, 0.9f);
                    light(lamp.x + toZ * 0.65f, 2.35f, lamp.z - toX * 0.65f, 6.0f, 1.1f, 0.4f, 0.9f);
                    break;
                case LampStyle::Torch: light(lamp.x, 2.15f, lamp.z, 6.0f, 1.4f, 1.4f, 1.3f); break;
                case LampStyle::Brazier: light(lamp.x, 1.35f, lamp.z, 8.5f, 1.9f, 1.6f, 1.6f); break;
            }
        }
    }
    // Quais : une lanterne sur un pilier au bout, sur le tablier.
    for (const Bridge& b : island_.bridges()) {
        if (!b.pier) continue;
        const float length = std::max(b.length(), 1e-3f);
        const float ux = (b.bx - b.ax) / length, uz = (b.bz - b.az) / length;
        const float t = std::max(0.0f, 1.0f - 0.7f / length);
        Prop lamp;
        lamp.kind = PropKind::Lamp;
        lamp.x = b.ax + (b.bx - b.ax) * t - uz * (b.halfWidth - 0.2f);
        lamp.z = b.az + (b.bz - b.az) * t + ux * (b.halfWidth - 0.2f);
        lamp.y = b.deckHeight(t);
        lamp.radius = 0.25f;
        lamp.height = 2.6f;
        lamp.seed = hash32(static_cast<std::uint32_t>(std::lround(lamp.x * 11.0f)) ^ static_cast<std::uint32_t>(std::lround(lamp.z * 7.0f)));
        lamp.species = static_cast<std::uint8_t>(LampStyle::Pillar);
        addMarker(lamp);
        LightPoint l;
        l.kind = LightPoint::Kind::Lantern;
        l.x = lamp.x;
        l.y = lamp.y + 1.85f;
        l.z = lamp.z;
        l.radius = 7.5f;
        l.intensity = 1.5f;
        l.flicker = 0.4f;
        l.glow = 1.0f;
        l.phase = unitFloat(lamp.seed) * 6.28f;
        lights_.push_back(l);
    }
}

void PropPlacement::placeSite(const PlaceArea& place) {
    // Décor fait de ce que le jeu sait déjà dessiner : colonnes (entières ou
    // cassées), rochers, troncs couchés, braseros. Même tirage à chaque
    // chargement (graine : la position du lieu).
    if (place.site == Site::Town || place.site == Site::None || place.site == Site::Hall) return;
    const std::uint32_t seed = hash32(static_cast<std::uint32_t>(std::lround(place.x * 3.0f)) * 0x85ebca6bU ^
                                      static_cast<std::uint32_t>(std::lround(place.z * 5.0f)) ^ 0x51735U);
    Random rng{seed};
    std::uint32_t count = 0;
    // Gardé (vrai) s'il tient sur la terre ferme, en pente douce, hors des
    // routes et des maisons.
    const auto keep = [&](Prop p) {
        const auto offPath = [&](float x, float z) { return island_.pathAt(x, z) <= 0.1f; };
        if (!onLand(island_, p.x, p.z, p.radius) || island_.slopeAt(p.x, p.z) > 0.6f || !offPath(p.x, p.z)) return false;
        if (p.kind == PropKind::Building && !clearAround(p.x, p.z, p.halfX, p.halfZ, offPath)) return false;
        const int cx = floorDiv(p.x, kCellSize), cz = floorDiv(p.z, kCellSize);
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                for (const Prop& o : markersIn(cx + i, cz + j)) {
                    if (o.kind == PropKind::Building && insideBuilding(o, p.x, p.z, p.radius + 0.4f)) return false;
                }
            }
        }
        p.y = island_.heightAt(p.x, p.z);
        p.seed = hash32(seed + 7919U * ++count);
        if (p.yaw == 0.0f) p.yaw = rng.range(0.0f, 2.0f * kPi);
        addMarker(p);
        return true;
    };
    const auto column = [&](float x, float z, float radius, float height, bool broken) {
        Prop p;
        p.kind = PropKind::Column;
        p.x = x;
        p.z = z;
        p.radius = radius;
        p.broken = broken;
        p.height = height * (broken ? rng.range(0.35f, 0.7f) : 1.0f);
        keep(p);
    };
    const auto rock = [&](float x, float z, float radius) {
        Prop p;
        p.kind = PropKind::Rock;
        p.x = x;
        p.z = z;
        p.radius = radius;
        p.height = radius * rng.range(0.7f, 1.2f);
        keep(p);
    };
    const auto log = [&](float x, float z, float yaw) {
        Prop p;
        p.kind = PropKind::Log;
        p.x = x;
        p.z = z;
        p.yaw = yaw;
        p.radius = rng.range(0.9f, 1.3f);
        p.trunk = rng.range(0.16f, 0.24f);
        p.height = 2.0f * p.trunk;
        keep(p);
    };
    // Mur droit en tronçons de 2 m de (ax, az) à (bx, bz), du style de
    // `style` (plain, broken, palisade, hauteur, épaisseur, emprise) ; yaw :
    // vers l'extérieur (jamais 0 : keep le tirerait au hasard) ; une part
    // `holes` des tronçons manque.
    const auto tint = static_cast<std::uint8_t>(seed % 4U);
    const auto wallPiece = [&](Prop w, float x, float z, float yaw, float halfX, int index) {
        w.kind = PropKind::Wall;
        w.x = x;
        w.z = z;
        w.yaw = yaw;
        w.halfX = halfX + 0.04f;
        w.model = index;
        w.species = tint;
        keep(w);
    };
    const auto wallRun = [&](float ax, float az, float bx, float bz, float yaw, const Prop& style, float holes) {
        const float length = std::hypot(bx - ax, bz - az);
        const int n = std::max(1, static_cast<int>(std::lround(length / 2.0f)));
        for (int i = 0; i < n; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
            if (holes > 0.0f && rng.next() < holes) continue;
            wallPiece(style, ax + (bx - ax) * t, az + (bz - az) * t, yaw, 0.5f * length / static_cast<float>(n), i);
        }
    };
    // Feu (brasero sur trépied, ou torchère) et sa lumière ; à côté du point
    // voulu si une route y passe.
    const auto fire = [&](float x, float z, LampStyle style) {
        Prop p;
        p.kind = PropKind::Lamp;
        p.radius = 0.25f;
        p.height = 2.6f;
        p.species = static_cast<std::uint8_t>(style);
        static constexpr float kAside[][2] = {{0.0f, 0.0f},  {2.5f, 0.0f},  {-2.5f, 0.0f}, {0.0f, 2.5f},  {0.0f, -2.5f}, {4.0f, 0.0f},
                                              {-4.0f, 0.0f}, {-2.5f, 2.5f}, {2.5f, 2.5f},  {2.5f, -2.5f}, {-2.5f, -2.5f}};
        bool lit = false;
        for (size_t i = 0; i < std::size(kAside) && !lit; ++i) {
            p.x = x + kAside[i][0];
            p.z = z + kAside[i][1];
            lit = onLand(island_, p.x, p.z, 0.5f) && keep(p);
        }
        if (!lit) return;
        LightPoint l;
        l.kind = LightPoint::Kind::Lantern;
        l.x = p.x;
        l.y = island_.heightAt(p.x, p.z) + (style == LampStyle::Brazier ? 1.35f : 2.15f);
        l.z = p.z;
        l.radius = style == LampStyle::Brazier ? 8.5f : 6.0f;
        l.intensity = style == LampStyle::Brazier ? 1.9f : 1.4f;
        l.flicker = style == LampStyle::Brazier ? 1.6f : 1.4f;
        l.glow = style == LampStyle::Brazier ? 1.6f : 1.3f;
        l.phase = rng.range(0.0f, 6.28f);
        lights_.push_back(l);
    };
    const float x0 = place.x, z0 = place.z;
    switch (place.site) {
        case Site::Lighthouse: {
            // Tour au plus près du point de la carte (souvent au bord de
            // l'eau) : au centre, sinon à 6 puis 12 m, sur la terre ferme ;
            // feu au sommet, fenêtres éclairées.
            Prop h;
            h.kind = PropKind::Building;
            h.building = BuildingType::Tower;
            h.halfX = h.halfZ = 2.6f;
            h.height = 9.0f;
            h.roof = 5.5f;
            h.radius = std::hypot(h.halfX, h.halfZ);
            h.seed = seed;
            const auto fits = [&](float x, float z) {
                const float y = island_.heightAt(x, z);
                return clearAround(x, z, h.halfX + 0.5f, h.halfZ + 0.5f, [&](float px, float pz) {
                    return island_.coastDistance(px, pz) <= -1.0f && (island_.roads() == nullptr || island_.roads()->at(px, pz) < 0.1f) &&
                           std::fabs(island_.heightAt(px, pz) - y) <= 0.8f;
                });
            };
            bool found = fits(x0, z0);
            h.x = x0;
            h.z = z0;
            for (int i = 0; i < 16 && !found; ++i) {
                const float a = static_cast<float>(i % 8) * kPi / 4.0f, r = i < 8 ? 6.0f : 12.0f;
                h.x = x0 + std::cos(a) * r;
                h.z = z0 + std::sin(a) * r;
                found = fits(h.x, h.z);
            }
            if (!found) break;
            h.y = island_.heightAt(h.x, h.z);
            addMarker(h);
            LightPoint beacon;
            beacon.kind = LightPoint::Kind::Lantern;
            beacon.x = h.x;
            beacon.y = h.y + h.height + 0.6f;
            beacon.z = h.z;
            beacon.radius = 14.0f;
            beacon.intensity = 2.2f;
            beacon.flicker = 1.2f;
            beacon.glow = 2.0f;
            beacon.phase = rng.range(0.0f, 6.28f);
            lights_.push_back(beacon);
            for (float side : {1.0f, -1.0f}) {
                LightPoint l;
                l.kind = LightPoint::Kind::Window;
                l.x = h.x;
                l.y = h.y + 1.4f;
                l.z = h.z + side * (h.halfZ + 0.9f);
                l.radius = 3.0f;
                l.intensity = 0.5f;
                lights_.push_back(l);
            }
            break;
        }
        case Site::Ruin: {
            if (place.kind == 5) {
                // Ruines, donjon : murs écroulés d'une grande salle de 14 x 10 m
                // (crête irrégulière, pans tombés), trouée au sud, deux rangées
                // de colonnes surtout cassées, éboulis, brasero au milieu.
                const float north = z0 - 6.0f, south = z0 + 4.0f, west = x0 - 7.0f, east = x0 + 7.0f;
                Prop ruin;
                ruin.plain = true;
                ruin.broken = true;
                ruin.halfZ = 0.45f;
                ruin.height = rng.range(3.4f, 4.2f);
                ruin.radius = 0.7f;
                wallRun(west, north, east, north, -0.5f * kPi, ruin, 0.15f);
                wallRun(west, north, west, south, kPi, ruin, 0.3f);
                wallRun(east, north, east, south, 1.0e-4f, ruin, 0.3f);
                wallRun(west, south, x0 - 1.8f, south, 0.5f * kPi, ruin, 0.35f);
                wallRun(x0 + 1.8f, south, east, south, 0.5f * kPi, ruin, 0.35f);
                for (int i = 0; i < 3; ++i) {
                    for (float side : {-1.0f, 1.0f}) column(x0 + side * 3.2f, north + 2.2f + 2.8f * static_cast<float>(i), 0.38f, 3.6f, rng.next() < 0.65f);
                }
                for (int i = 0; i < 9; ++i) {   // pierres tombées des murs
                    const float a = rng.range(0.0f, 2.0f * kPi), d = rng.range(0.6f, 1.6f);
                    const bool side = rng.next() < 0.5f;
                    const float wx = side ? (rng.next() < 0.5f ? west : east) : rng.range(west, east);
                    const float wz = side ? rng.range(north, south) : (rng.next() < 0.6f ? north : south);
                    rock(wx + std::cos(a) * d, wz + std::sin(a) * d, rng.range(0.3f, 0.65f));
                }
                fire(x0, z0 - 1.0f, LampStyle::Brazier);
                break;
            }
            // Bois sacré : cercle de colonnes, la plupart cassées, autour d'un brasero.
            const int n = 7;
            const float start = rng.range(0.0f, 2.0f * kPi);
            for (int i = 0; i < n; ++i) {
                const float a = start + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n);
                column(x0 + std::cos(a) * 5.0f, z0 + std::sin(a) * 5.0f, 0.42f, rng.range(2.6f, 3.6f), rng.next() < 0.6f);
            }
            fire(x0, z0, LampStyle::Brazier);
            break;
        }
        case Site::Graves: {
            if (place.kind == 4) {
                // Nécropole : enclos de murs bas, porte au sud entre deux
                // piliers et deux torchères, allée jusqu'au grand clocher au
                // nord (sa cloche se voit), mausolées, rangées de tombes de
                // part et d'autre de l'allée.
                constexpr float hx = 17.0f, hz = 15.0f, gate = 2.2f;   // demi-côtés de l'enclos, demi-porte
                const float north = z0 - hz, south = z0 + hz, west = x0 - hx, east = x0 + hx;
                Prop tower;
                tower.kind = PropKind::Building;
                tower.building = BuildingType::Tower;
                tower.trade = Trade::Chapel;   // croix au sommet
                tower.bell = true;
                tower.halfX = tower.halfZ = 2.8f;
                tower.height = 15.0f;
                tower.roof = 6.5f;
                tower.radius = tower.halfX * 1.42f;
                tower.x = x0;
                tower.z = north + 4.5f;
                tower.yaw = 1.0f;   // (keep : 0 = tiré au hasard)
                keep(tower);
                // Mausolées : de part et d'autre du clocher, et un de chaque côté de l'allée.
                struct Box {
                    float x0, z0, x1, z1;
                };
                std::vector<Box> tombs;
                const auto tomb = [&](float x, float z, float halfX, float halfZ) {
                    Prop t;
                    t.kind = PropKind::Building;
                    t.building = BuildingType::Cottage;
                    t.trade = Trade::Tomb;
                    t.halfX = halfX;
                    t.halfZ = halfZ;
                    t.height = rng.range(2.6f, 3.0f);
                    t.roof = rng.range(1.5f, 1.9f);
                    t.radius = std::hypot(halfX, halfZ);
                    t.x = x;
                    t.z = z;
                    t.yaw = 1.0f;
                    keep(t);
                    tombs.push_back(Box{x - halfX - 0.6f, z - halfZ - 0.6f, x + halfX + 0.6f, z + halfZ + 0.6f});
                };
                tomb(x0 - 9.0f, north + 4.0f, 2.3f, 1.9f);
                tomb(x0 + 9.0f, north + 4.0f, 2.3f, 1.9f);
                tomb(west + 3.6f, z0 + 2.0f, 1.9f, 1.7f);
                tomb(east - 3.6f, z0 + 2.0f, 1.9f, 1.7f);
                Prop fence;
                fence.plain = true;
                fence.halfZ = 0.35f;
                fence.height = 2.0f;
                fence.radius = 0.6f;
                wallRun(west, north, east, north, -0.5f * kPi, fence, 0.0f);
                wallRun(west, north, west, south, kPi, fence, 0.0f);
                wallRun(east, north, east, south, 1.0e-4f, fence, 0.0f);
                wallRun(west, south, x0 - gate, south, 0.5f * kPi, fence, 0.0f);
                wallRun(x0 + gate, south, east, south, 0.5f * kPi, fence, 0.0f);
                for (float cx : {west, east}) {   // piliers d'angle, piliers de la porte
                    for (float cz : {north, south}) column(cx, cz, 0.55f, 2.6f, false);
                }
                column(x0 - gate, south, 0.6f, 3.2f, false);
                column(x0 + gate, south, 0.6f, 3.2f, false);
                fire(x0 - gate - 1.2f, south + 1.3f, LampStyle::Torch);
                fire(x0 + gate + 1.2f, south + 1.3f, LampStyle::Torch);
                fire(x0 - 2.4f, z0 + 2.0f, LampStyle::Brazier);   // loin du clocher : sa pierre reste grise
                fire(x0 + 2.4f, z0 + 2.0f, LampStyle::Brazier);
                // Tombes : stèle au nord, tombe au sud (1,8 m) ; allées de
                // 1,4 m entre les rangées, allée centrale de 4 m.
                for (float z = north + 10.0f; z < south - 2.4f; z += 3.2f) {
                    for (float side : {-1.0f, 1.0f}) {
                        for (float d = 3.2f; d < hx - 1.2f; d += 1.9f) {
                            if (rng.next() < 0.08f) continue;   // place vide
                            Prop g;
                            g.kind = PropKind::Grave;
                            g.x = x0 + side * d + rng.range(-0.12f, 0.12f);
                            g.z = z + rng.range(-0.1f, 0.1f);
                            g.halfX = rng.range(0.3f, 0.42f);
                            g.halfZ = 1.8f;
                            g.radius = g.halfX;
                            g.height = rng.range(0.7f, 1.15f);
                            const float shape = rng.next();
                            g.species = static_cast<std::uint8_t>(shape < 0.55f ? 0 : (shape < 0.8f ? 1 : 2));
                            g.broken = rng.next() < 0.12f;
                            g.yaw = 1.0f;
                            const Box plot{g.x - g.halfX - 0.1f, g.z - 0.2f, g.x + g.halfX + 0.1f, g.z + g.halfZ};
                            bool free = true;
                            for (const Box& r : tombs) free = free && (r.x1 < plot.x0 || plot.x1 < r.x0 || r.z1 < plot.z0 || plot.z1 < r.z0);
                            if (free) keep(g);
                        }
                    }
                }
                break;
            }
            // Champ de bataille : rangées de stèles (colonnes basses, parfois
            // brisées) ; un brasero à chaque bout.
            for (int row = 0; row < 4; ++row) {
                for (int col = 0; col < 6; ++col) {
                    const float x = x0 + (static_cast<float>(col) - 2.5f) * 2.4f + rng.range(-0.3f, 0.3f);
                    const float z = z0 + (static_cast<float>(row) - 1.5f) * 2.6f + rng.range(-0.25f, 0.25f);
                    if (rng.next() < 0.15f) continue;   // tombe sans stèle
                    column(x, z, 0.26f, rng.range(0.7f, 1.15f), rng.next() < 0.3f);
                }
            }
            fire(x0 - 8.5f, z0, LampStyle::Brazier);
            fire(x0 + 8.5f, z0, LampStyle::Brazier);
            break;
        }
        case Site::Camp: {
            // Repaire : palissade de pieux en cercle (12 m), ouverte au sud
            // entre deux torches ; tentes autour du feu de camp, troncs pour
            // s'asseoir.
            constexpr float R = 12.0f, gate = 0.2f;   // rayon, demi-porte (rad)
            const int pieces = static_cast<int>(std::lround((2.0f * kPi - 2.0f * gate) * R / 2.0f));
            const float step = (2.0f * kPi - 2.0f * gate) / static_cast<float>(pieces);
            Prop stakes;
            stakes.palisade = true;
            stakes.halfZ = 0.2f;
            stakes.height = rng.range(2.4f, 2.8f);
            stakes.radius = 1.0f;
            for (int i = 0; i < pieces; ++i) {
                const float a = 0.5f * kPi + gate + step * (static_cast<float>(i) + 0.5f);   // depuis la porte (sud), vers l'ouest
                wallPiece(stakes, x0 + std::cos(a) * R, z0 + std::sin(a) * R, a, R * std::sin(0.5f * step), i);
            }
            fire(x0 - 2.8f, z0 + R + 1.0f, LampStyle::Torch);
            fire(x0 + 2.8f, z0 + R + 1.0f, LampStyle::Torch);
            fire(x0, z0 + 2.0f, LampStyle::Brazier);
            for (int i = 0; i < 4; ++i) {
                const float a = 0.4f + 2.0f * kPi * static_cast<float>(i) / 4.0f;
                log(x0 + std::cos(a) * 2.6f, z0 + 2.0f + std::sin(a) * 2.6f, a + 0.5f * kPi);
            }
            static constexpr float kTents[][2] = {{-6.5f, -5.0f}, {0.0f, -7.5f}, {6.5f, -5.0f}, {-8.0f, 2.0f}, {8.0f, 2.0f}};
            for (const auto& at : kTents) {
                Prop t;
                t.kind = PropKind::Building;
                t.trade = Trade::Tent;
                t.halfX = rng.range(1.2f, 1.5f);
                t.halfZ = rng.range(1.6f, 1.9f);
                t.height = rng.range(1.9f, 2.3f);
                t.radius = std::hypot(t.halfX, t.halfZ);
                t.x = x0 + at[0] + rng.range(-0.5f, 0.5f);
                t.z = z0 + at[1] + rng.range(-0.4f, 0.4f);
                t.yaw = 1.0f;
                keep(t);
            }
            break;
        }
        case Site::Statue: {
            // Monument : grande stèle (arrondie, en ogive ou obélisque) sur un
            // socle à deux marches, gravée d'une inscription que personne ne
            // sait lire ; quelques pierres tombées autour.
            Prop m;
            m.kind = PropKind::Grave;
            m.x = x0;
            m.z = z0;
            m.halfX = rng.range(0.8f, 1.0f);
            m.halfZ = 0.0f;
            m.height = rng.range(4.2f, 5.0f);
            m.radius = m.halfX + 0.6f;
            const float shape = rng.next();
            m.species = static_cast<std::uint8_t>(shape < 0.3f ? 0 : (shape < 0.6f ? 2 : 3));
            m.yaw = 1.0f;
            keep(m);
            for (int i = 0; i < 4; ++i) {
                const float a = rng.range(0.0f, 2.0f * kPi);
                rock(x0 + std::cos(a) * rng.range(3.0f, 5.0f), z0 + std::sin(a) * rng.range(3.0f, 5.0f), rng.range(0.4f, 0.8f));
            }
            break;
        }
        case Site::Mine: {
            // Éboulis de rochers d'un côté, bois de soutènement, une torchère.
            const float side = rng.range(0.0f, 2.0f * kPi);
            for (int i = 0; i < 7; ++i) {
                const float a = side + rng.range(-0.7f, 0.7f), r = rng.range(5.0f, 8.0f);
                rock(x0 + std::cos(a) * r, z0 + std::sin(a) * r, rng.range(0.8f, 1.8f));
            }
            log(x0 + std::cos(side + 1.3f) * 4.0f, z0 + std::sin(side + 1.3f) * 4.0f, side);
            log(x0 + std::cos(side - 1.3f) * 4.0f, z0 + std::sin(side - 1.3f) * 4.0f, side + 0.3f);
            fire(x0 + std::cos(side) * 3.0f, z0 + std::sin(side) * 3.0f, LampStyle::Torch);
            break;
        }
        case Site::Cave: {
            // Cercle de gros rochers ouvert au sud (l'entrée), une torchère.
            for (int i = 0; i < 9; ++i) {
                const float a = 0.5f * kPi + 0.6f + (2.0f * kPi - 1.2f) * static_cast<float>(i) / 8.0f;   // trou vers +z
                rock(x0 + std::cos(a) * 5.0f, z0 + std::sin(a) * 5.0f, rng.range(1.3f, 2.0f));
            }
            fire(x0 + 2.0f, z0 + 5.5f, LampStyle::Torch);
            break;
        }
        case Site::Spring: {
            // Source d'une rivière : des pierres au bord du bassin, au plus
            // près de l'eau ; aucune là où le ruisseau en sort.
            const float start = rng.range(0.0f, 2.0f * kPi);
            for (int i = 0; i < 9; ++i) {
                const float a = start + 2.0f * kPi * (static_cast<float>(i) + rng.range(-0.3f, 0.3f)) / 9.0f;
                const float size = rng.next() < 0.3f ? rng.range(0.6f, 0.9f) : rng.range(0.25f, 0.5f);
                if (rng.next() < 0.2f) continue;
                for (float d = place.plaza + 0.7f * size; d < place.plaza + size + 1.0f; d += 0.15f) {
                    const float x = x0 + std::cos(a) * d, z = z0 + std::sin(a) * d;
                    if (!onLand(island_, x, z, 0.8f * size)) continue;
                    rock(x, z, 0.8f * size);
                    break;
                }
            }
            break;
        }
        default: break;
    }
}

float PropPlacement::forestFrom(float x, float z, float cover) const {
    // Forêt : grandes taches de bruit, là où il dépasse un seuil ; le bord
    // des massifs est progressif (bande de 0,06). Le seuil est choisi pour
    // qu'une part `cover` du sol soit en forêt : quantiles du bruit (somme de
    // 3 octaves, mesurée sur 400 000 points), de 5 % en 5 %.
    static constexpr float kQuantiles[21] = {0.150f, 0.270f, 0.315f, 0.348f, 0.374f, 0.398f, 0.420f,
                                             0.441f, 0.462f, 0.481f, 0.501f, 0.520f, 0.540f, 0.560f,
                                             0.581f, 0.603f, 0.627f, 0.653f, 0.685f, 0.731f, 0.850f};
    cover = std::clamp(cover, 0.0f, 1.0f);
    if (cover <= 0.0f) return 0.0f;
    const float q = (1.0f - cover) * 20.0f;
    const int k = std::min(static_cast<int>(q), 19);
    const float threshold = kQuantiles[k] + (kQuantiles[k + 1] - kQuantiles[k]) * (q - static_cast<float>(k)) - 0.03f;
    const float n = fbm(x * settings_.forestScale, z * settings_.forestScale, settings_.seed + 313U, 3);
    const float t = std::clamp((n - threshold) / 0.06f, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

int PropPlacement::pickSpecies(const BiomeMix& mix, std::uint32_t h) const {
    // Biome tiré au sort selon les poids du mélange (frontières : espèces
    // mêlées), puis espèce selon les poids du biome.
    const BiomeSettings* biome = &island_.biome(-1);
    float u = unitFloat(hash32(h + 4111U));
    for (int c = 0; c < mix.count; ++c) {
        biome = &island_.biome(mix.id[c]);
        if (u < mix.weight[c]) break;
        u -= mix.weight[c];
    }
    float total = 0.0f;
    for (const BiomeSettings::Species& w : biome->species) total += std::max(w.weight, 0.0f);
    if (total <= 0.0f) return 0;
    float v = unitFloat(hash32(h + 4127U)) * total;
    int chosen = biome->species.back().index;
    for (const BiomeSettings::Species& w : biome->species) {
        if (v < std::max(w.weight, 0.0f)) {
            chosen = w.index;
            break;
        }
        v -= std::max(w.weight, 0.0f);
    }
    const int count = static_cast<int>(settings_.species.size());
    return chosen >= 0 && chosen < count ? chosen : 0;
}

float PropPlacement::forestAt(float x, float z) const {
    const float cover = island_.hasBiomes() ? island_.biomeSettingsAt(x, z).forest : settings_.forestCover;
    return forestFrom(x, z, cover);
}

bool PropPlacement::nearLandmark(float x, float z, float radius) const {
    for (const Prop& l : landmarks_) {
        if (distance(x, z, l.x, l.z) < radius + l.radius + kGap) return true;
    }
    return false;
}

// --- Rochers -------------------------------------------------------------

bool PropPlacement::rockCandidate(int sx, int sz, Candidate& out) const {
    const PropSettings& s = settings_;
    const std::uint32_t h = hash2(sx, sz, s.seed * 31U + island_.seed() + 101U);
    const int modelCount = static_cast<int>(s.modelFootprints.size());
    const float modelDensity = modelCount > 0 ? s.modelRockDensity : 0.0f;
    const float total = s.rockDensity + modelDensity;
    const float chance = total * kRockSlot * kRockSlot / 1000.0f;   // objets par place
    if (unitFloat(h) >= chance * maxRocks_) return false;
    // Facteur du biome, et bien moins de rochers au cœur des forêts.
    {
        const float cx = (static_cast<float>(sx) + 0.5f) * kRockSlot, cz = (static_cast<float>(sz) + 0.5f) * kRockSlot;
        float factor = 1.0f, cover = s.forestCover;
        if (island_.hasBiomes()) {
            const BiomeSettings b = island_.biomeSettingsAt(cx, cz);
            factor = b.rocks;
            cover = b.forest;
        }
        if (unitFloat(h) >= chance * factor) return false;
        factor *= 1.0f - (1.0f - s.forestRocks) * forestFrom(cx, cz, cover);
        if (unitFloat(h) >= chance * factor) return false;
    }

    Random rng{hash32(h ^ 0x68bc21ebU)};
    Prop p;
    p.x = (static_cast<float>(sx) + rng.next()) * kRockSlot;
    p.z = (static_cast<float>(sz) + rng.next()) * kRockSlot;
    p.yaw = rng.range(0.0f, 2.0f * kPi);
    p.seed = hash32(h + 977U);
    if (rng.next() * total < modelDensity) {
        // Rocher modélisé (Blender), avec l'emprise réelle du modèle.
        p.kind = PropKind::Model;
        p.model = static_cast<int>(rng.next() * static_cast<float>(modelCount)) % modelCount;
        p.scale = rng.range(s.modelScaleMin, s.modelScaleMax);
        p.radius = s.modelFootprints[static_cast<size_t>(p.model)] * p.scale;
    } else {
        // Rocher généré : les petits sont plus fréquents.
        const float t = rng.next();
        p.kind = PropKind::Rock;
        p.radius = s.rockSizeMin + (s.rockSizeMax - s.rockSizeMin) * t * t;
        p.height = p.radius * rng.range(0.7f, 1.3f);
    }
    out.prop = p;
    out.priority = hash32(h + 17U);
    return true;
}

bool PropPlacement::rockAlive(int sx, int sz, Prop* prop) const {
    Candidate c;
    if (!rockCandidate(sx, sz, c)) return false;
    const Prop& p = c.prop;
    if (distance(p.x, p.z, spawnX_, spawnZ_) < p.radius + kSpawnClearance) return false;
    if (ruinRadius_ > 0.0f && distance(p.x, p.z, ruinX_, ruinZ_) < ruinRadius_ + p.radius) return false;
    if (nearLandmark(p.x, p.z, p.radius)) return false;
    if (island_.placeClearing(p.x, p.z) > 0.01f) return false;   // clairière d'un lieu
    if (!onLand(island_, p.x, p.z, p.radius)) return false;
    if (island_.slopeAt(p.x, p.z) > 0.5f) return false;   // pas sur une falaise
    if (island_.pathAt(p.x, p.z) > 0.2f) return false;    // sentiers dégagés
    const int mx = floorDiv(p.x, kCellSize), mz = floorDiv(p.z, kCellSize);   // ni sur un lampadaire
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            for (const Prop& o : markersIn(mx + i, mz + j)) {
                if (o.kind == PropKind::Lamp && distance(p.x, p.z, o.x, o.z) < p.radius + o.radius + kGap) return false;
            }
        }
    }
    // Voisins qui le chevaucheraient et passent avant lui.
    const int n = static_cast<int>(std::ceil((p.radius + maxRockRadius_ + kGap) / kRockSlot));
    for (int dz = -n; dz <= n; ++dz) {
        for (int dx = -n; dx <= n; ++dx) {
            if (dx == 0 && dz == 0) continue;
            Candidate o;
            if (!rockCandidate(sx + dx, sz + dz, o)) continue;
            if (distance(p.x, p.z, o.prop.x, o.prop.z) >= p.radius + o.prop.radius + kGap) continue;
            if (before(o.priority, sx + dx, sz + dz, c.priority, sx, sz)) return false;
        }
    }
    if (prop != nullptr) {
        *prop = p;
        prop->y = island_.heightAt(p.x, p.z);
    }
    return true;
}

// --- Arbres --------------------------------------------------------------

bool PropPlacement::treeCandidate(int sx, int sz, Candidate& out) const {
    const PropSettings& s = settings_;
    if (s.treeDensity <= 0.0f && s.loneTreeDensity <= 0.0f) return false;
    const std::uint32_t h = hash2(sx, sz, s.seed * 53U + island_.seed() + 7741U);
    const float perSlot = kTreeSlot * kTreeSlot / 1000.0f;
    if (unitFloat(h) >= std::max(s.treeDensity, s.loneTreeDensity * maxLone_) * maxTrees_ * perSlot) return false;
    const float cx = (static_cast<float>(sx) + 0.5f) * kTreeSlot, cz = (static_cast<float>(sz) + 0.5f) * kTreeSlot;
    float cover = s.forestCover, factor = 1.0f, lone = s.loneTreeDensity;
    BiomeMix mix;
    if (island_.hasBiomes()) {
        mix = island_.biomeMix(cx, cz);
        const BiomeSettings b = island_.blend(mix);
        cover = b.forest;
        factor = b.trees;
        lone *= b.lone;
    }
    const float forest = forestFrom(cx, cz, cover);
    const float density = (lone + (s.treeDensity - lone) * forest) * factor;
    if (unitFloat(h) >= density * perSlot) return false;

    // Espèce : selon les biomes du point (hasards à part, pour ne pas changer
    // les autres tirages).
    const int species = pickSpecies(mix, h);
    const TreeSpecies& sp = s.species[static_cast<size_t>(species)];
    Random rng{hash32(h ^ 0x2545f491U)};
    Prop p;
    p.kind = PropKind::Tree;
    p.species = static_cast<std::uint8_t>(species);
    p.x = (static_cast<float>(sx) + rng.range(0.1f, 0.9f)) * kTreeSlot;
    p.z = (static_cast<float>(sz) + rng.range(0.1f, 0.9f)) * kTreeSlot;
    // En forêt, les arbres sont plus hauts ; isolés, plus trapus.
    p.height = rng.range(sp.heightMin, sp.heightMax) * (0.85f + 0.15f * forest);
    p.radius = p.height * sp.crown * rng.range(0.85f, 1.15f);
    p.trunk = (0.1f + 0.025f * p.height) * sp.trunk;
    p.yaw = rng.range(0.0f, 2.0f * kPi);
    p.seed = hash32(h + 31337U);
    out.prop = p;
    out.priority = hash32(h + 29U);
    return true;
}

bool PropPlacement::treeAlive(int sx, int sz, Prop* prop) const {
    Candidate c;
    if (!treeCandidate(sx, sz, c)) return false;
    const Prop& p = c.prop;
    // Sur l'herbe, pas trop près du sable : le feuillage ne doit pas
    // déborder sur la plage.
    if (island_.groundAt(p.x, p.z) != Ground::Grass) return false;
    if (island_.coastDistance(p.x, p.z) > -(island_.beachWidth() + p.radius)) return false;
    if (distance(p.x, p.z, spawnX_, spawnZ_) < kSpawnClearance + p.radius * 0.5f) return false;
    if (ruinRadius_ > 0.0f && distance(p.x, p.z, ruinX_, ruinZ_) < ruinRadius_ + p.radius * 0.6f) return false;
    if (nearLandmark(p.x, p.z, p.radius * 0.6f)) return false;
    if (island_.placeClearing(p.x, p.z) > 0.01f) return false;   // clairière d'un lieu
    if (island_.slopeAt(p.x, p.z) > 0.5f) return false;   // pas sur une falaise
    if (island_.pathAt(p.x, p.z) > 0.05f) return false;   // sentiers dégagés
    // Le feuillage non plus ne recouvre pas les sentiers (vue de dessus, il
    // les cacherait) : 4 points sur le bord de la couronne.
    for (int k = 0; k < 4; ++k) {
        const float a = p.yaw + static_cast<float>(k) * 0.5f * kPi, r = p.radius * 0.8f;
        if (island_.pathAt(p.x + std::cos(a) * r, p.z + std::sin(a) * r) > 0.05f) return false;
    }
    // Pas de tronc dans un rocher (le feuillage peut le surplomber).
    const int nr = static_cast<int>(std::ceil((maxRockRadius_ + p.trunk + kGap) / kRockSlot));
    const int rx = floorDiv(p.x, kRockSlot), rz = floorDiv(p.z, kRockSlot);
    for (int dz = -nr; dz <= nr; ++dz) {
        for (int dx = -nr; dx <= nr; ++dx) {
            Candidate o;
            if (!rockCandidate(rx + dx, rz + dz, o)) continue;   // test rapide avant le test complet
            if (distance(p.x, p.z, o.prop.x, o.prop.z) >= o.prop.radius + p.trunk + kGap) continue;
            if (rockAlive(rx + dx, rz + dz, nullptr)) return false;
        }
    }
    // Deux troncs trop proches : le plus prioritaire reste.
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dz == 0) continue;
            Candidate o;
            if (!treeCandidate(sx + dx, sz + dz, o)) continue;
            if (distance(p.x, p.z, o.prop.x, o.prop.z) >= kTreeSpacing) continue;
            if (before(o.priority, sx + dx, sz + dz, c.priority, sx, sz)) return false;
        }
    }
    if (prop != nullptr) {
        *prop = p;
        prop->y = island_.heightAt(p.x, p.z);
    }
    return true;
}

// --- Bois mort : souches et troncs couchés --------------------------------

bool PropPlacement::woodCandidate(int sx, int sz, Candidate& out) const {
    const PropSettings& s = settings_;
    if (s.woodDensity <= 0.0f && s.loneWoodDensity <= 0.0f) return false;
    const std::uint32_t h = hash2(sx, sz, s.seed * 71U + island_.seed() + 9173U);
    const float cx = (static_cast<float>(sx) + 0.5f) * kWoodSlot;
    const float cz = (static_cast<float>(sz) + 0.5f) * kWoodSlot;
    const float density = s.loneWoodDensity + (s.woodDensity - s.loneWoodDensity) * forestAt(cx, cz);
    if (unitFloat(h) >= density * kWoodSlot * kWoodSlot / 1000.0f) return false;

    Random rng{hash32(h ^ 0x7f4a7c15U)};
    Prop p;
    p.x = (static_cast<float>(sx) + rng.range(0.15f, 0.85f)) * kWoodSlot;
    p.z = (static_cast<float>(sz) + rng.range(0.15f, 0.85f)) * kWoodSlot;
    p.yaw = rng.range(0.0f, 2.0f * kPi);
    p.seed = hash32(h + 4441U);
    if (rng.next() < 0.5f) {
        p.kind = PropKind::Stump;
        p.radius = rng.range(0.22f, 0.4f);
        p.height = rng.range(0.25f, 0.6f);
    } else {
        p.kind = PropKind::Log;
        p.radius = rng.range(0.8f, 1.6f);       // demi-longueur : emprise pour l'espacement
        p.trunk = rng.range(0.14f, 0.26f);      // rayon du tronc
        p.height = 2.0f * p.trunk;
    }
    out.prop = p;
    out.priority = hash32(h + 37U);
    return true;
}

bool PropPlacement::blockedByRockOrTree(float x, float z, float radius) const {
    const int nr = static_cast<int>(std::ceil((maxRockRadius_ + radius + kGap) / kRockSlot));
    const int rx = floorDiv(x, kRockSlot), rz = floorDiv(z, kRockSlot);
    for (int dz = -nr; dz <= nr; ++dz) {
        for (int dx = -nr; dx <= nr; ++dx) {
            Candidate o;
            if (!rockCandidate(rx + dx, rz + dz, o)) continue;
            if (distance(x, z, o.prop.x, o.prop.z) >= o.prop.radius + radius + kGap) continue;
            if (rockAlive(rx + dx, rz + dz, nullptr)) return true;
        }
    }
    const int nt = static_cast<int>(std::ceil((radius + 0.5f) / kTreeSlot));
    const int tx = floorDiv(x, kTreeSlot), tz = floorDiv(z, kTreeSlot);
    for (int dz = -nt; dz <= nt; ++dz) {
        for (int dx = -nt; dx <= nt; ++dx) {
            Candidate o;
            if (!treeCandidate(tx + dx, tz + dz, o)) continue;
            if (distance(x, z, o.prop.x, o.prop.z) >= o.prop.trunk + radius + 0.2f) continue;
            if (treeAlive(tx + dx, tz + dz, nullptr)) return true;
        }
    }
    return false;
}

bool PropPlacement::woodAlive(int sx, int sz, Prop* prop) const {
    Candidate c;
    if (!woodCandidate(sx, sz, c)) return false;
    const Prop& p = c.prop;
    if (island_.groundAt(p.x, p.z) != Ground::Grass) return false;
    if (distance(p.x, p.z, spawnX_, spawnZ_) < kSpawnClearance + p.radius) return false;
    if (ruinRadius_ > 0.0f && distance(p.x, p.z, ruinX_, ruinZ_) < ruinRadius_ + p.radius) return false;
    if (island_.placeClearing(p.x, p.z) > 0.01f) return false;   // clairière d'un lieu
    if (island_.slopeAt(p.x, p.z) > 0.35f) return false;
    if (island_.pathAt(p.x, p.z) > 0.2f) return false;
    // Tronc couché : ses deux bouts aussi sur l'herbe, à plat.
    if (p.kind == PropKind::Log) {
        const float ex = std::cos(p.yaw) * p.radius, ez = std::sin(p.yaw) * p.radius;
        for (float sgn : {-1.0f, 1.0f}) {
            const float x = p.x + sgn * ex, z = p.z + sgn * ez;
            if (island_.groundAt(x, z) != Ground::Grass || island_.slopeAt(x, z) > 0.35f) return false;
            if (std::fabs(island_.heightAt(x, z) - island_.heightAt(p.x, p.z)) > 0.25f) return false;
        }
    }
    if (blockedByRockOrTree(p.x, p.z, p.kind == PropKind::Log ? p.radius : p.radius + 0.1f)) return false;
    if (prop != nullptr) {
        *prop = p;
        prop->y = island_.heightAt(p.x, p.z);
    }
    return true;
}

// --- Case ----------------------------------------------------------------

void PropPlacement::cellProps(int cx, int cz, std::vector<Prop>& out) const {
    const float x0 = static_cast<float>(cx) * kCellSize;
    const float z0 = static_cast<float>(cz) * kCellSize;
    const auto inCell = [&](const Prop& p) { return p.x >= x0 && p.x < x0 + kCellSize && p.z >= z0 && p.z < z0 + kCellSize; };

    for (const Prop& l : landmarks_) {
        if (inCell(l)) out.push_back(l);
    }
    const std::vector<Prop>& marked = markersIn(cx, cz);
    out.insert(out.end(), marked.begin(), marked.end());
    // Case hors de la carte : rien (évite des calculs inutiles au large).
    if (!island_.bounds().overlaps(x0, z0, x0 + kCellSize, z0 + kCellSize)) return;

    // Les places sont alignées sur les cases : chaque place appartient à une
    // seule case, et son objet a son centre dans la place.
    const int rocksPerCell = static_cast<int>(kCellSize / kRockSlot);
    for (int j = 0; j < rocksPerCell; ++j) {
        for (int i = 0; i < rocksPerCell; ++i) {
            Prop p;
            if (rockAlive(cx * rocksPerCell + i, cz * rocksPerCell + j, &p)) out.push_back(p);
        }
    }
    const int treesPerCell = static_cast<int>(kCellSize / kTreeSlot);
    for (int j = 0; j < treesPerCell; ++j) {
        for (int i = 0; i < treesPerCell; ++i) {
            Prop p;
            if (treeAlive(cx * treesPerCell + i, cz * treesPerCell + j, &p)) out.push_back(p);
        }
    }
    const int woodPerCell = static_cast<int>(kCellSize / kWoodSlot);
    for (int j = 0; j < woodPerCell; ++j) {
        for (int i = 0; i < woodPerCell; ++i) {
            Prop p;
            if (woodAlive(cx * woodPerCell + i, cz * woodPerCell + j, &p)) out.push_back(p);
        }
    }
}

}  // namespace world
