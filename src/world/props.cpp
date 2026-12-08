#include "world/props.h"

#include "world/island.h"
#include "world/noise.h"
#include "world/roads.h"

#include <algorithm>
#include <cmath>

namespace world {

namespace {

constexpr float kPi = 3.14159265f;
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

    // Repères : cercle de colonnes (ruine) et socle du brasier en son centre.
    // Île de test : à mi-chemin entre le centre et le nord. Carte : à 20 m au
    // nord du départ (ruine de test, en attendant les lieux de la carte).
    if (s.columns > 0) {
        const float jitter = rng.range(-0.2f, 0.2f);
        const float cx = island.hasMap() ? spawnX + jitter * 15.0f : jitter * r;
        const float cz = island.hasMap() ? spawnZ - 20.0f : -0.35f * r;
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

    // Maisons : en couronne autour de la place de chaque lieu, alignées sur
    // les axes (façades vers le sud ou le nord, faîte est-ouest). Une place
    // est sautée si la maison tomberait sur une route (les rues arrivent
    // ainsi sur la place), dans l'eau, sur une pente, ou chevaucherait une
    // voisine.
    float houseRadius = 0.0f;
    for (const PlaceArea& place : island_.places()) {
        if (place.houses <= 0) continue;
        const std::uint32_t placeSeed = hash32(static_cast<std::uint32_t>(std::lround(place.x * 3.0f)) * 0x9e3779b9U ^
                                               static_cast<std::uint32_t>(std::lround(place.z * 5.0f)));
        Random houseRng{placeSeed};
        std::vector<Prop> placed;
        const float start = houseRng.range(0.0f, 2.0f * kPi);
        // Deux couronnes si les maisons ne tiennent pas dans la première.
        for (int k = 0; k < place.houses * 2 && static_cast<int>(placed.size()) < place.houses; ++k) {
            Prop h;
            h.kind = PropKind::Building;
            h.seed = hash32(placeSeed + static_cast<std::uint32_t>(k) * 7919U);
            // Sorte : une tour par lieu (essayée d'abord), puis un mélange.
            const float pick = houseRng.next();
            if (placed.empty() && k < 2 && place.houses >= 3 && place.plaza >= 9.0f) {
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
                    break;
            }
            const int ring = k < place.houses ? 0 : 1;
            const float angle = start + 2.0f * kPi * (static_cast<float>(k % place.houses) + 0.5f * static_cast<float>(ring)) /
                                            static_cast<float>(place.houses) +
                                houseRng.range(-0.12f, 0.12f);
            const float reach = std::max(place.plaza, 4.0f) + 2.5f + static_cast<float>(ring) * 9.0f;
            // Distance du centre au bord de la maison dans cette direction.
            const float ca = std::cos(angle), sa = std::sin(angle);
            const float edge = std::min(h.halfX / std::max(std::fabs(ca), 1e-3f), h.halfZ / std::max(std::fabs(sa), 1e-3f));
            h.x = place.x + ca * (reach + edge);
            h.z = place.z + sa * (reach + edge);
            h.radius = std::hypot(h.halfX, h.halfZ);
            if (std::hypot(h.x - place.x, h.z - place.z) + h.radius > place.radius) continue;   // hors de la clairière
            bool ok = true;
            const float cornersX[5] = {0.0f, -1.0f, 1.0f, -1.0f, 1.0f}, cornersZ[5] = {0.0f, -1.0f, -1.0f, 1.0f, 1.0f};
            const float y = island_.heightAt(h.x, h.z);
            for (int c = 0; c < 5 && ok; ++c) {
                const float x = h.x + cornersX[c] * (h.halfX + 0.5f), z = h.z + cornersZ[c] * (h.halfZ + 0.5f);
                ok = island_.coastDistance(x, z) < -1.0f && island_.pathAt(x, z) < 0.1f &&
                     std::fabs(island_.heightAt(x, z) - y) < 0.8f;
            }
            for (const Prop& o : placed) {
                ok = ok && (std::fabs(o.x - h.x) > o.halfX + h.halfX + 1.5f || std::fabs(o.z - h.z) > o.halfZ + h.halfZ + 1.5f);
            }
            if (!ok) continue;
            h.y = y;
            h.doorSouth = h.z < place.z;   // la porte donne sur la place
            placed.push_back(h);
            houseRadius = std::max(houseRadius, h.radius);
            addMarker(h);
            // Lumières : fenêtres éclairées (une lumière par façade, devant
            // elle), lanterne près de la porte (même tirage que le rendu).
            const bool tower = h.building == BuildingType::Tower;
            const float glow = tower ? 0.5f : (h.building == BuildingType::Cottage ? 0.75f : 1.0f);
            for (float side : {1.0f, -1.0f}) {
                LightPoint l;
                l.kind = LightPoint::Kind::Window;
                l.x = h.x;
                l.y = h.y + 1.4f;
                l.z = h.z + side * (h.halfZ + 0.9f);
                l.radius = tower ? 3.0f : h.halfX + 2.5f;
                l.intensity = glow * (side > 0.0f ? 1.0f : 0.8f);
                lights_.push_back(l);
            }
            if (h.doorSouth && !tower && unitFloat(hash2(5, 0, h.seed + 131U)) < 0.5f) {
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
        }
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
            if (island_.slopeAt(lamp.x, lamp.z) > 0.45f) continue;
            bool clear = true;
            const int lx = floorDiv(lamp.x, kCellSize), lz = floorDiv(lamp.z, kCellSize);
            for (int j = -1; j <= 1 && clear; ++j) {
                for (int i = -1; i <= 1 && clear; ++i) {
                    const auto it = markers_.find((static_cast<std::uint64_t>(static_cast<std::uint32_t>(lx + i)) << 32) |
                                                  static_cast<std::uint32_t>(lz + j));
                    if (it == markers_.end()) continue;
                    for (const Prop& o : it->second) {
                        const bool hit = o.kind == PropKind::Building ? insideBuilding(o, lamp.x, lamp.z, 0.6f)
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
    const auto marked = markers_.find((static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) |
                                      static_cast<std::uint32_t>(cz));
    if (marked != markers_.end()) out.insert(out.end(), marked->second.begin(), marked->second.end());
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
